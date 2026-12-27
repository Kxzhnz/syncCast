import sys,subprocess,asyncio,struct,urllib.request
from pathlib import Path
sys.path.insert(0,str(Path('../vendor').resolve()))
from websockets.asyncio.client import connect

async def check(address):
    root='http://'+address
    for file in ('speaker.html','mark.svg','site.css','app.js','engine.js'):
        url=root+'/'+(file if file!='speaker.html' else '')
        with urllib.request.build_opener(urllib.request.ProxyHandler({})).open(url,timeout=3) as r:
            assert r.read()==Path('phone',file).read_bytes()
    print("All five embedded receiver assets match the originals.")
    def client():
        return connect('ws://'+address+'/socket',origin=root,proxy=None,compression=None,close_timeout=.4)
    async with client() as bad:
        await bad.send('JOIN 123456 wrong')
        assert await bad.recv()=='DENIED'
    def choose(i,allow):
        print(i,allow,file=p.stdin,flush=True)
        assert p.stdout.readline().strip()=='done'
    async def request(ws,code):
        await ws.send('JOIN '+code+' Phone')
        msg=await ws.recv()
        assert msg.startswith('WAIT ')
        return int(msg.split()[1])
    async with client() as denied:
        i=await request(denied,'314159')
        try:
            await asyncio.wait_for(denied.recv(),.2)
            raise AssertionError("audio or state leaked while waiting")
        except asyncio.TimeoutError:pass
        choose(i,0)
        assert await denied.recv()=='DENIED'
    async with client() as waiting:
        await request(waiting,'test-room-token')
        choose(0,0)
        assert await waiting.recv()=='DENIED'
    async with client() as locked:
        await locked.send('JOIN 314159 Phone')
        assert await locked.recv()=='DENIED'
    choose(0,1)
    async with client() as removed:
        rid=await request(removed,'314159')
        choose(rid,1)
        assert await removed.recv()=='OK'
        choose(rid,0)
        await asyncio.wait_for(removed.wait_closed(),1)
    print("No preapproval data, deny, lock, unlock and removal passed")
    async def listen(ws,code):
        ident=await request(ws,code)
        choose(ident,1)
        assert await ws.recv()=='OK'
        assert (await ws.recv()).startswith('STATE 1 1 65')
        await ws.send('PING 3')
        packets={}
        gotClock=False
        while len(packets)<120:
            msg=await asyncio.wait_for(ws.recv(),2)
            if isinstance(msg,str):
                assert msg.startswith('PONG 3 ')
                gotClock=True
                continue
            assert len(msg)==1940
            epoch,seq,due,rate=struct.unpack_from('<IIdI',msg)
            assert epoch==1 and rate==48000 and struct.unpack_from('<h',msg,20)[0]==1234
            packets[seq]=due
        assert gotClock
        return packets
    async with client() as first,client() as second:
        a,b=await asyncio.gather(listen(first,'314159'),listen(second,'test-room-token'))
        shared=sorted(a.keys() & b.keys())
        assert len(shared)>=100 and all(a[x]==b[x] for x in shared)
        assert all(abs(a[y]-a[x]-10*(y-x))<0.001 for x,y in zip(shared,shared[1:]))
        print('PIN, QR, bad code rejection, clock replies, and two matching 10 ms streams passed.',len(shared),'shared deadlines')
p=subprocess.Popen(['./build/loopback'],stdin=subprocess.PIPE,stdout=subprocess.PIPE,text=True)
try:
    asyncio.run(check(p.stdout.readline().strip()))
finally:
    p.terminate();p.wait()
