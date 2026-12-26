// Both pages use this file. The host is also a speaker.
import {Clock, Player} from "./engine.js";

export const $ = id => document.getElementById(id);
const host = document.body.dataset.role === "host";
const fragment = location.hash.slice(1);
history.replaceState(null, "", location.pathname);
function get(key) { try { return sessionStorage.getItem(key); } catch { return null; } }
function put(key, value) {
  try { if (value) sessionStorage.setItem(key,value); else sessionStorage.removeItem(key); }
  catch {} // private browsing may disallow storage
}
let token = fragment || get(host ? "desk" : "resume") || "";
if (host && fragment) put("desk", fragment);
let name = get("name") || (/iPhone/.test(navigator.userAgent) ? "iPhone" :
  /Android/.test(navigator.userAgent) ? "Android" : "Browser speaker");
let attempt = 0, retry = 0, ping = 0, statTimer = 0;
let intentional = false, joined = false;
export const clock = new Clock();
export const player = new Player(clock, refresh);
export const room = {id:null, socket:null, state:{mode:"idle"}, invite:null};
export const events = new EventTarget();
const fire = (type, detail) => events.dispatchEvent(new CustomEvent(type,{detail}));

export function notice(message="") {
  $("notice").textContent = message;
  $("notice").hidden = !message;
}
function label(message,good=false) {
  $("link").textContent = message;
  $("link").classList.toggle("good",good);
}
export function send(obj) {
  if (room.socket?.readyState !== WebSocket.OPEN) return false;
  room.socket.send(JSON.stringify(obj));
  return true;
}
function speakerConfig(cfg) {
  player.configure(cfg);
  if (host) return;
  $("myVolume").value = cfg.volume;
  $("myLevel").textContent = cfg.volume+"%";
  $("myRoute").value = cfg.route;
  if (document.activeElement !== $("myTrim")) $("myTrim").value = cfg.trim;
}
function report() {
  if (!joined) return;
  send(player.report());
  refresh();
}
export function refresh() {
  if (!joined) return;
  const rtt = clock.rtt === null ? "…" : clock.rtt.toFixed(1) + " ms";
  const text = "Round trip " + rtt + "  ·  Late " + player.late + "  ·  Missing " + player.gaps;
  $("stats").textContent = text;
  if (host) {
    label("Room open",true);
    fire("audio");
    return;
  }
  const ready = player.ready, s = room.state;
  const paused = player.ctx?.state !== "running";
  label(paused ? "Tap to resume" : ready ? "Connected" : "Syncing", ready);
  $("resume").hidden = !paused;
  $("myRoute").querySelector("optgroup").disabled = s.channels !== 6;
  if (document.activeElement!==$("myRoute")) {
    $("myRoute").value = s.channels!==6 && ["Centre","LFE","Surround L","Surround R"].includes(player.cfg.route) ? "Stereo" : player.cfg.route;
  }
  $("now").textContent = paused ? "Sound paused" : !ready ? "Syncing…" :
    ({idle:"Ready", test:"Sound check", measure:"Measuring", file:"Playing", mic:"Microphone", share:"Shared audio"})[s.mode];
  $("detail").textContent = paused ? "Tap below to enable this speaker again." :
    !ready ? "Checking the laptop clock…" :
    s.mode === "idle" ? "Start playback on the laptop." :
    s.mode === "measure" && s.target !== room.id ? "Quiet while another speaker is measured." :
    s.mode === "test" ? "Listen for one click per second." : s.title;
}
function probe() {
  if (!joined) return;
  send({t:"ping",a:performance.now()});
  ping = window.setTimeout(probe, clock.samples.length<9 ? 95 : 1050);
}
function incoming(event) {
  if (event.data instanceof ArrayBuffer) { player.receive(event.data); return; }
  const m = JSON.parse(event.data);
  switch(m.t) {
    case "welcome":
      joined = true;
      attempt = 0;
      room.id = m.id;
      room.invite = m.invite;
      if (!host) {
        token = m.resume;
        put("resume",token);
        $("joinPanel").hidden = true;
        $("listening").hidden = false;
        $("myName").textContent = name;
        $("join").disabled = false;
      }
      speakerConfig(m.cfg);
      clock.reset();
      probe();
      statTimer = window.setInterval(report, 1200);
      notice();
      refresh();
      fire("welcome",m);
      break;
    case "pong":
      clock.observe(m,performance.now());
      if (clock.samples.length === 3) report();
      break;
    case "state":
      room.state = m;
      player.update(m,host);
      refresh();
      fire("state",m);
      break;
    case "config": speakerConfig(m.cfg); break;
    case "speakers": fire("speakers",m); break;
  }
}
function connect() {
  if (intentional) return;
  clearTimeout(retry);
  label(attempt ? "Reconnecting" : "Connecting");
  const socket = new WebSocket((location.protocol==="https:" ? "wss://" : "ws://") + location.host + "/socket");
  room.socket = socket;
  socket.binaryType = "arraybuffer";
  socket.onopen = () => send({t:"join",role:host ? "host" : "speaker",name,token});
  socket.onmessage = incoming;
  socket.onclose = e => {
    joined = false;
    room.socket = null;
    clearTimeout(ping);
    clearInterval(statTimer);
    player.reset();
    clock.reset();
    fire("offline");
    label("Disconnected");
    if (intentional) return;
    if ([4001,4003,4004,4005,4008].includes(e.code)) {
      if (host) {
        notice("Open the new private host link in the Python window.");
      } else {
        token = "";
        put("resume","");
        $("joinPanel").hidden = false;
        $("listening").hidden = true;
        $("codeBox").hidden = false;
        $("code").required = true;
        $("join").disabled = false;
        notice(e.code===4003 ? "Check the room code and ask the laptop to unlock the room. After six wrong attempts, wait a minute." : e.reason);
      }
    } else {
      label("Reconnecting");
      if (!host) $("detail").textContent = "Waiting for the laptop. Reconnecting automatically…";
      retry = window.setTimeout(connect, Math.min(8000,500*2**Math.min(attempt++,4)));
    }
  };
}
document.addEventListener("visibilitychange", () => {
  if (!document.hidden && joined) {
    if (performance.now() - clock.last > 6000) { clock.reset(); player.reset(); }
    clearTimeout(ping);
    probe();
    refresh();
  }
});
if (host) {
  // Let studio.js attach its event handlers before opening the room.
  queueMicrotask(() => token ? connect() : notice("Open the private link printed in the Python window."));
} else {
  $("name").value = name;
  $("codeBox").hidden = !!token;
  $("code").required = !token;
  $("privacy").textContent = location.protocol === "https:" ? "Encrypted connection to the host." :
    "Unencrypted test room. Use only on trusted Wi-Fi.";
  $("joinForm").onsubmit = async e => {
    e.preventDefault();
    notice();
    $("join").disabled = true;
    name = $("name").value.trim() || "Speaker";
    put("name",name);
    try {
      await player.enable();
      if (!$("codeBox").hidden) token = $("code").value.trim();
      connect();
    } catch (err) {
      $("join").disabled = false;
      notice(err.message);
    }
  };
  $("resume").onclick = async () => {
    try { await player.enable(); report(); } catch(err) { notice(err.message); }
  };
  $("myVolume").oninput = e => {
    $("myLevel").textContent = e.target.value+"%";
    send({t:"set",id:room.id,volume:+e.target.value});
  };
  $("myRoute").onchange = e => send({t:"set",id:room.id,route:e.target.value});
  $("myTrim").onchange = e => {
    e.target.value = Math.max(-200,Math.min(200,+e.target.value));
    send({t:"set",id:room.id,trim:+e.target.value});
  };
  $("leave").onclick = () => {
    intentional = true;
    put("resume","");
    room.socket?.close();
    player.flush();
    location.replace("/");
  };
}
