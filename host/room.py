"""A room has one controller. All clients, including that controller, are speakers."""
import asyncio
from collections import deque
import json
import math
import secrets
import struct

from websockets.exceptions import ConnectionClosed

from .network import qr_path
from .sound import BLOCK_MS, HEADER, PCM_BYTES, PROFILES, Timing, now_ms, signal

MAX_SPEAKERS = 12  # resource cap, not a tested capacity guarantee
LIVE = {"file", "mic", "share"}
EXTRA_ROUTES = {"Centre": 1, "LFE": 1, "Surround L": 2, "Surround R": 2}
ROUTES = {"Stereo", "Left", "Right", "Mono"} | EXTRA_ROUTES.keys()


def encode(data):
    return json.dumps(data, separators=(",", ":"))


def bounded(value, lo, hi, default=0):
    if type(value) not in (float, int) or not lo <= value <= hi:
        return default
    return value


def clean(value, limit=30):
    return "".join(c for c in str(value) if c.isprintable()).strip()[:limit]


def equal_secret(left, right):
    return isinstance(left, str) and left.isascii() and secrets.compare_digest(left, right)


class Speaker:
    def __init__(self, key, name):
        self.key, self.name = key, name
        self.token = secrets.token_urlsafe(24)
        self.cfg = {"volume": 85, "trim": 0, "route": "Stereo"}
        self.stats = {}
        self.ws = self.queue = None
        self.seen = now_ms()

    def send(self, obj):
        if self.queue is None:
            return
        payload = obj if isinstance(obj, bytes) else encode(obj)
        try:
            self.queue.put_nowait(payload)
        except asyncio.QueueFull:
            # Never let one congested Wi-Fi link hold up every other speaker.
            # A missing sequence is silence. Reconnect if even controls can't fit.
            if isinstance(payload, str):
                self.ws.transport.abort()


class Room:
    def __init__(self, url, local_only=False):
        self.url = url
        self.local_only = local_only
        self.admin = secrets.token_urlsafe(32)
        self.pin = f"{secrets.randbelow(1000000):06d}"
        self.ticket = secrets.token_urlsafe(24)
        self.invite = {"url": url, "pin": self.pin,
                       "qr": qr_path(url + "#" + self.ticket), "local": local_only}
        self.host = Speaker("desk", "This laptop")
        self.users = {"desk": self.host}
        self.failures = deque(maxlen=64)
        self.locked = False
        self.master = 55
        self.channels = 2
        self.mode, self.title, self.epoch = "idle", "", 0
        self.profile = "stable"
        self.timing = Timing(now_ms(), self.profile)
        self.target = self.ending = None
        self.changed = asyncio.Event()

    def online(self):
        return [p for p in self.users.values() if p.ws is not None]

    def state(self):
        return {"t": "state", "epoch": self.epoch, "mode": self.mode,
                "title": self.title, "master": self.master, "locked": self.locked,
                "profile": self.profile, "target": self.target, "lead": round(self.timing.lead), "channels": self.channels}

    def broadcast(self, data):
        for p in self.online():
            p.send(data)

    def roster(self):
        self.host.send({"t": "speakers", "lead": round(self.timing.lead),
                        "people": [{"id": p.key, "name": p.name, "cfg": p.cfg,
                                    "stats": p.stats} for p in self.online()]})

    def change(self, mode="idle", title="", target=None):
        self.epoch = (self.epoch + 1) % (2**32)
        self.mode, self.title, self.target = mode, title, target
        self.channels = 2
        self.timing = Timing(now_ms(), "stable" if mode == "measure" else self.profile)
        self.ending = None
        self.changed.set()
        self.broadcast(self.state())

    def authenticate(self, msg, ip, local):
        token = msg.get("token")
        if msg.get("t") != "join":
            return None
        if msg.get("role") == "host":
            return self.host if local and equal_secret(token, self.admin) else None
        for p in self.users.values():
            if p != self.host and equal_secret(token, p.token):
                return p
        if self.locked or len(self.online()) >= MAX_SPEAKERS:
            return None
        # Six failed PIN attempts per IP per minute. The QR token skips PIN entry.
        now = now_ms()
        if not equal_secret(token, self.ticket):
            recent = [src for t, src in self.failures if t > now-60000]
            if recent.count(ip) >= 6 or len(recent) >= 48:
                return None
            if not equal_secret(token, self.pin):
                self.failures.append((now, ip))
                return None
        if len(self.users) > 40:
            return None
        key = secrets.token_hex(5)
        name = clean(msg.get("name", ""), 22) or "Speaker"
        p = self.users[key] = Speaker(key, name)
        return p

    async def connection(self, ws, local):
        ip = ws.remote_address[0]
        try:
            raw = await asyncio.wait_for(ws.recv(), timeout=7)
            if not isinstance(raw, str) or len(raw) > 600:
                raise ValueError
            msg = json.loads(raw)
            if not isinstance(msg, dict):
                raise ValueError
            peer = self.authenticate(msg, ip, local)
            if peer is None:
                await ws.close(4003, "Check the code or ask the host to unlock the room.")
                return
        except (ConnectionClosed, asyncio.TimeoutError, ValueError, RecursionError):
            return
        old = peer.ws
        if old:
            if peer is self.host:
                self.change()
            asyncio.create_task(old.close(4001, "Replaced by a new connection"))
        peer.ws, peer.queue, peer.stats = ws, asyncio.Queue(32), {}
        async def drain(q):
            while True:
                await ws.send(await q.get())
        writer = asyncio.create_task(drain(peer.queue))
        peer.send({"t": "welcome", "id": peer.key, "cfg": peer.cfg,
                   "resume": peer.token if peer != self.host else None,
                   "invite": self.invite if peer == self.host else None})
        peer.send(self.state())
        self.roster()
        try:
            window, messages = now_ms(), 0
            async for raw in ws:
                received = now_ms()
                if peer.ws is not ws:
                    break
                if received - window > 1000:
                    window, messages = received, 0
                messages += 1
                if messages > 220:
                    await ws.close(4008, "Message limit")
                    break
                if isinstance(raw, bytes):
                    if peer != self.host or len(raw) not in (4 + PCM_BYTES, 4 + PCM_BYTES * 3):
                        await ws.close(4004, "Invalid audio source")
                        break
                    self.feed(raw, received)
                elif len(raw) <= 2048:
                    msg = json.loads(raw)
                    if isinstance(msg, dict):
                        self.control(peer, msg, received)
        except (ConnectionClosed, ValueError, RecursionError):
            pass
        finally:
            writer.cancel()
            await asyncio.gather(writer, return_exceptions=True)
            if peer.ws is ws:
                peer.ws = peer.queue = None
                peer.seen = now_ms()
                if peer == self.host or self.target == peer.key:
                    self.change()
                self.roster()

    def control(self, peer, msg, received):
        cmd = msg.get("t")
        if cmd == "ping":
            peer.send({"t": "pong", "a": bounded(msg.get("a"), 0, 1e13),
                       "b": received, "c": now_ms()})
        elif cmd == "stats":
            peer.stats = {
                "rtt": bounded(msg.get("rtt"), 0, 1e5, None),
                "ready": msg.get("ready") is True,
                "late": bounded(msg.get("late"), 0, 1e8),
                "gaps": bounded(msg.get("gaps"), 0, 1e8),
                "margin": bounded(msg.get("margin"), -1e6, 1e6, None),
                "stamp": msg.get("stamp") is True,
            }
            if (self.mode not in ("idle", "measure") and peer.stats["ready"]
                    and peer.stats["margin"] is not None):
                self.timing.adapt(received, peer.stats["margin"], msg.get("pressure") is True)
        elif cmd == "set":
            user = self.users.get(clean(msg.get("id")))
            if user is None or (peer != self.host and user != peer):
                return
            cfg = user.cfg
            if "volume" in msg:
                cfg["volume"] = int(bounded(msg["volume"], 0, 100, cfg["volume"]))
            if "trim" in msg:
                cfg["trim"] = round(bounded(msg["trim"], -200, 200, cfg["trim"]), 1)
            if clean(msg.get("route")) in ROUTES:
                cfg["route"] = msg["route"]
            user.send({"t": "config", "cfg": cfg})
            self.roster()
        elif peer == self.host:
            if cmd == "profile":
                profile = msg.get("value")
                if self.mode == "idle" and isinstance(profile, str) and profile in PROFILES:
                    self.profile = profile
                    self.change()
                    self.roster()
            elif cmd == "start":
                mode = clean(msg.get("mode"))
                target = clean(msg.get("target"))
                if mode == "measure" and target != "desk" and target in self.users and self.users[target].ws:
                    self.change(mode, "Measuring two speakers", target)
                elif mode in LIVE | {"test"}:
                    self.change(mode, clean(msg.get("title"), 90))
            elif cmd == "stop":
                self.change()
            elif cmd == "finish" and self.mode in LIVE:
                self.ending = received + self.timing.lead + 330
            elif cmd == "master":
                self.master = int(bounded(msg.get("value"), 0, 100, self.master))
                self.broadcast(self.state())
            elif cmd == "lock":
                self.locked = msg.get("value") is True
                self.broadcast(self.state())
            elif cmd == "remove":
                other = self.users.get(clean(msg.get("id")))
                if other and other != self.host:
                    self.locked = True
                    del self.users[other.key]
                    if other.ws:
                        asyncio.create_task(other.ws.close(4005, "Removed by host"))
                    if self.target == other.key:
                        self.change()
                    else:
                        self.broadcast(self.state())
                    self.roster()

    def feed(self, raw, arrived):
        """The authenticated controller streams 40 ms capture blocks."""
        if self.mode not in LIVE or self.ending:
            return
        seq, = struct.unpack_from("<I", raw)
        tm = self.timing
        if seq <= tm.last_seq:
            return
        # Reset after a long suspend rather than replaying stale buffered audio.
        if tm.last_seq >= 0 and abs(arrived - tm.origin - seq * BLOCK_MS) > 420:
            self.change(self.mode, self.title)
            tm = self.timing
        due = tm.deadline(seq, arrived, True)
        header = HEADER.pack(self.epoch, seq, due)
        channels = 6 if len(raw) == 4 + PCM_BYTES * 3 else 2
        if channels != self.channels:
            self.channels = channels
            self.broadcast(self.state())
        if channels == 2:
            self.broadcast(header + raw[4:])
        else:
            # Web Audio 5.1 order is L/R, C/LFE, SL/SR. A phone receives
            # only the stereo pair that contains the channel it asked for.
            pairs = [header + raw[offset:offset+PCM_BYTES]
                     for offset in range(4, len(raw), PCM_BYTES)]
            for p in self.online():
                p.send(pairs[EXTRA_ROUTES.get(p.cfg["route"], 0)])

    async def run(self):
        last_roster = 0
        while True:
            now = now_ms()
            if now - last_roster >= 1000:
                last_roster = now
                for key, user in list(self.users.items()):
                    if user != self.host and not user.ws and now - user.seen > 180_000:
                        del self.users[key]
                self.roster()
            if self.ending is not None and now >= self.ending:
                self.change()
            if self.mode == "idle":
                self.changed.clear()
                try:
                    await asyncio.wait_for(self.changed.wait(), 1)
                except asyncio.TimeoutError:
                    pass
                continue
            wait = 0.08
            if self.mode in ("test", "measure"):
                tm = self.timing
                seq = math.floor((now - tm.origin) / BLOCK_MS)
                # The deadline derives from position in the stream, never from
                # how many times the event loop happened to wake up.
                if seq > tm.last_seq:
                    for n in range(max(seq-4, tm.last_seq+1), seq+1):
                        due = tm.deadline(n, now, False)
                        header = HEADER.pack(self.epoch, n, due)
                        for p in self.online():
                            audio = signal(n, self.mode, p == self.host, p.key == self.target)
                            p.send(header + audio)
                wait = max(0.001, (tm.origin + (seq+1)*BLOCK_MS - now_ms()) / 1000)
                if self.mode == "measure" and seq >= 25*9:
                    self.change()
            await asyncio.sleep(wait)
