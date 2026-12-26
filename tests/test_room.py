"""No downloads, speakers or external network required. Run from project root."""
import asyncio
from contextlib import AsyncExitStack
import json
import random
import socket
import struct
import unittest
from urllib.request import build_opener, ProxyHandler
from urllib.error import HTTPError

import start  # locates the bundled modules
from websockets.asyncio.client import connect
from websockets.asyncio.server import serve
from websockets.exceptions import ConnectionClosed, InvalidStatus
from host.httpd import assets
from host.network import local_ip, qr_path
from host.room import Room, MAX_SPEAKERS
from host.sound import LOW, HIGH, SILENCE, HEADER, Timing, now_ms, signal


async def fetch(ws, kind, condition=lambda m: True):
    async def read():
        while True:
            data = await ws.recv()
            if isinstance(data,bytes):
                if kind == "pcm" and condition(data):
                    return data
            else:
                obj = json.loads(data)
                if kind == obj["t"] and condition(obj):
                    return obj
    return await asyncio.wait_for(read(),3)


async def tell(ws, **msg):
    await ws.send(json.dumps(msg))


class Logic(unittest.TestCase):
    def test_audio(self):
        self.assertEqual(HEADER.size,16)
        self.assertEqual(len(LOW),7680)
        self.assertNotEqual(LOW, HIGH)
        self.assertEqual(signal(1,"test",True,False),SILENCE)
        self.assertEqual(signal(25,"test",False,False),LOW)
        self.assertEqual(signal(0,"measure",False,True),HIGH)
        self.assertEqual(signal(0,"measure",False,False),SILENCE)
        self.assertEqual(signal(0,"measure",True,False),LOW)

    def test_addresses(self):
        self.assertTrue(local_ip("192.168.4.5"))
        self.assertFalse(local_ip("127.0.0.1"))
        self.assertFalse(local_ip("0.0.0.0"))
        self.assertFalse(local_ip("224.0.0.1"))
        self.assertFalse(local_ip("test.invalid"))

    def test_deadlines_do_not_accumulate_wake_errors(self):
        tm = Timing(3200)
        for n in range(750):
            self.assertEqual(tm.deadline(n,3200+n*40+random.random(),False),3720+n*40)

    def test_adaptation(self):
        tm = Timing(0)
        tm.adapt(2000,80,True)
        self.assertEqual(tm.goal,600)
        times = [tm.deadline(n,n*40,False) for n in range(1500)]
        self.assertEqual(tm.lead,600)
        self.assertTrue(all(39.94<b-a<40.09 for a,b in zip(times,times[1:])))
        tm.adapt(70000,550,False)
        self.assertEqual(tm.goal,580)

    def test_low_latency_profiles(self):
        for profile, initial, floor in [("balanced",150,100),("experimental",80,60)]:
            tm=Timing(0,profile)
            self.assertEqual(tm.deadline(0,0,False),initial)
            tm.adapt(2000,0,True)
            self.assertEqual(tm.goal,initial+80)
            for n in range(1,20):
                tm.adapt(2000+n*21000,500,False)
            self.assertEqual(tm.goal,floor)

    def test_profile_control(self):
        r=Room("http://127.0.0.1:12345/")
        r.control(r.host,{"t":"profile","value":"balanced"},0)
        self.assertEqual(r.timing.lead,150)
        r.change("test")
        r.control(r.host,{"t":"profile","value":"experimental"},0)
        self.assertEqual(r.profile,"balanced")
        r.change("measure")
        self.assertEqual(r.timing.lead,520)

    def test_capture_clock(self):
        tm=Timing(0)
        for seq in range(7500):  # five simulated minutes
            actual=seq*40.004
            when=tm.deadline(seq,actual,True)
        self.assertLess(abs((when-actual)-520),2)

    def test_pin_limit(self):
        r=Room("http://127.0.0.1:12345/")
        for _ in range(6):
            self.assertIsNone(r.authenticate({"t":"join","token":"wrong"},"phone",False))
        self.assertIsNone(r.authenticate({"t":"join","token":r.pin},"phone",False))
        self.assertIsNotNone(r.authenticate({"t":"join","token":r.ticket},"phone",False))
        self.assertTrue(r.invite["qr"]["path"].startswith("M4 4"))

    def test_queue_limit(self):
        from host.room import Speaker
        p=Speaker("test","A")
        p.queue=asyncio.Queue(maxsize=2)
        p.send(b"1"); p.send(b"2"); p.send(b"3")
        self.assertEqual(p.queue.qsize(),2)


class Network(unittest.IsolatedAsyncioTestCase):
    async def asyncSetUp(self):
        self.stack=AsyncExitStack()
        self.r=Room("http://127.0.0.1:8888/",True)
        self.local=await self.listen(True)
        self.lan=await self.listen(False)  # separate listener, simulated on localhost
        self.task=asyncio.create_task(self.r.run())

    async def listen(self, local):
        listener=socket.socket()
        listener.bind(("127.0.0.1",0))
        addr="127.0.0.1:"+str(listener.getsockname()[1])
        async def handle(ws):
            await self.r.connection(ws,local)
        await self.stack.enter_async_context(serve(handle,sock=listener,compression=None,
            process_request=assets(addr,False,local),close_timeout=0.3,max_size=24576 if local else 2048))
        return addr

    async def asyncTearDown(self):
        self.task.cancel()
        await asyncio.gather(self.task,return_exceptions=True)
        await self.stack.aclose()

    async def client(self,host=False,key=None,force_lan=False):
        addr=self.local if host and not force_lan else self.lan
        ws=await self.stack.enter_async_context(connect("ws://"+addr+"/socket",
            origin="http://"+addr,proxy=None,compression=None,close_timeout=0.3))
        await tell(ws,t="join",role="host" if host else "speaker",
                   token=key or (self.r.admin if host else self.r.pin),name="Test")
        hello=await fetch(ws,"welcome")
        state=await fetch(ws,"state")
        self.assertEqual(state["mode"],self.r.mode)
        return ws,hello

    async def test_http(self):
        def get(addr,path):
            try:
                with build_opener(ProxyHandler({})).open("http://"+addr+path,timeout=3) as res:
                    return res.status,res.read()
            except HTTPError as exc:
                return exc.code,exc.read()
        for path in ["/","/engine.js","/app.js","/mark.svg","/site.css"]:
            status,data=await asyncio.to_thread(get,self.lan,path)
            self.assertEqual(status,200)
            self.assertNotIn(self.r.admin.encode(),data)
        for path in ["/desk","/capture.js","/studio.js","/guide","/measure.js"]:
            self.assertEqual((await asyncio.to_thread(get,self.local,path))[0],200)
            self.assertEqual((await asyncio.to_thread(get,self.lan,path))[0],404)
        for path in ["/start.py","/host/room.py","/../README.md"]:
            self.assertEqual((await asyncio.to_thread(get,self.local,path))[0],404)

    async def test_origin_check(self):
        with self.assertRaises(InvalidStatus):
            async with connect("ws://"+self.lan+"/socket",origin="https://example.invalid",proxy=None):
                self.fail("Foreign origin was accepted")

    async def test_bad_code_and_host_isolation(self):
        with self.assertRaises(ConnectionClosed):
            await self.client(key="invalid")
        with self.assertRaises(ConnectionClosed):
            await self.client(host=True,force_lan=True)
        phone,msg=await self.client()
        self.assertIsNone(msg["invite"])
        await tell(phone,t="start",mode="test")
        await tell(phone,t="master",value=0)
        await tell(phone,t="set",id="desk",volume=0)
        await tell(phone,t="ping",a=100)
        pong=await fetch(phone,"pong")
        self.assertGreaterEqual(pong["c"],pong["b"])
        self.assertEqual(self.r.mode,"idle")
        self.assertEqual(self.r.master,55)
        self.assertEqual(self.r.host.cfg["volume"],85)
        await phone.send(b"speaker audio forbidden")
        with self.assertRaises(ConnectionClosed):
            await fetch(phone,"pcm")

    async def test_three_identical_streams(self):
        host,hello=await self.client(True)
        self.assertEqual(hello["invite"]["pin"],self.r.pin)
        one,_=await self.client()
        two,_=await self.client(key=self.r.ticket)
        await tell(host,t="start",mode="test",title="Sound check")
        streams=[host,one,two]
        for s in streams:
            await fetch(s,"state",lambda m:m["mode"]=="test")
        first=await asyncio.gather(*(fetch(s,"pcm") for s in streams))
        self.assertEqual(len(set(first)),1)
        epoch,seq,due=HEADER.unpack_from(first[0])
        self.assertEqual(seq,0)
        self.assertGreater(due,now_ms())
        self.assertEqual(first[0][16:],LOW)
        for i in range(1,27):
            data=await asyncio.gather(*(fetch(s,"pcm") for s in streams))
            self.assertEqual(len(set(data)),1)
            head=HEADER.unpack_from(data[0])
            self.assertEqual(head[:2],(epoch,i))
            self.assertAlmostEqual(head[2],due+40*i,places=4)
        await tell(host,t="stop")
        for s in streams:
            await fetch(s,"state",lambda m:m["mode"]=="idle")

    async def test_volume_lock_and_resume(self):
        host,_=await self.client(True)
        speaker,hello=await self.client()
        await tell(host,t="set",id=hello["id"],trim=-10.5,route="Right",volume=45)
        self.assertEqual((await fetch(speaker,"config"))["cfg"]["volume"],45)
        await tell(host,t="master",value=23)
        await fetch(speaker,"state",lambda m:m["master"]==23)
        await tell(host,t="lock",value=True)
        await fetch(speaker,"state",lambda m:m["locked"])
        with self.assertRaises(ConnectionClosed):
            await self.client()
        await speaker.close()
        ws,resumed=await self.client(key=hello["resume"])
        self.assertEqual(resumed["cfg"]["route"],"Right")
        self.assertEqual(resumed["cfg"]["trim"],-10.5)
        self.assertEqual(resumed["id"],hello["id"])
        await tell(host,t="remove",id=resumed["id"])
        with self.assertRaises(ConnectionClosed):
            await fetch(ws,"pcm")
        with self.assertRaises(ConnectionClosed):
            await self.client(key=hello["resume"])

    async def test_live_source_round_trip_and_host_loss(self):
        host,_=await self.client(True)
        phone,_=await self.client()
        for kind in ("file","mic","share"):
            await tell(host,t="start",mode=kind,title="Synthetic input")
            await fetch(phone,"state",lambda m:m["mode"]==kind)
            for i in range(3):
                await host.send(struct.pack("<I",i)+HIGH)
                block=await fetch(phone,"pcm")
                self.assertEqual(block[16:],HIGH)
                self.assertEqual(HEADER.unpack_from(block)[1],i)
        await host.close()
        await fetch(phone,"state",lambda m:m["mode"]=="idle")

    async def test_surround_routing(self):
        host,_=await self.client(True)
        phone,hello=await self.client()
        centre,hello2=await self.client()
        await tell(host,t="set",id=hello["id"],route="Surround R")
        await tell(host,t="set",id=hello2["id"],route="Centre")
        await tell(host,t="start",mode="file")
        await host.send(struct.pack("<I",0)+LOW+HIGH+SILENCE)
        state=await fetch(phone,"state",lambda s:s.get("channels")==6)
        self.assertEqual(state["mode"],"file")
        front,back,voice=await asyncio.gather(*(fetch(s,"pcm") for s in (host,phone,centre)))
        self.assertEqual(front[16:],LOW)
        self.assertEqual(back[16:],SILENCE)
        self.assertEqual(voice[16:],HIGH)
        self.assertEqual(front[:16],back[:16])

    async def test_distinct_measurement_streams(self):
        host,_=await self.client(True)
        target,hello=await self.client()
        other,_=await self.client()
        await tell(host,t="start",mode="measure",target=hello["id"])
        a,b,c=await asyncio.gather(*(fetch(s,"pcm") for s in (host,target,other)))
        self.assertEqual((a[16:],b[16:],c[16:]),(LOW,HIGH,SILENCE))
        self.assertEqual(a[:16],b[:16])
