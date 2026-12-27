import assert from "node:assert/strict";
import fs from "node:fs";
import vm from "node:vm";
import {spawn} from "node:child_process";
import {createInterface} from "node:readline";
import {once} from "node:events";
import {createCipheriv,randomBytes} from "node:crypto";
import WebSocket from "../third_party/ws/wrapper.mjs";
import {Handshake,Records,textBytes,decode,audioBytes} from "../phone/secure.js";
const sandbox={crypto:globalThis.crypto,setTimeout,clearTimeout,navigator:{appName:"Netscape",userAgent:"Test"}};
sandbox.window=sandbox;sandbox.self=sandbox;vm.createContext(sandbox);
vm.runInContext(fs.readFileSync("phone/forge.js","utf8"),sandbox);
globalThis.forge=sandbox.forge;
const key=randomBytes(32),binary=b=>String.fromCharCode(...b);
const dir=binary(key),other=binary(randomBytes(32));
const tx=new Records(dir,other),rx=new Records(other,dir);
const data="a".repeat(1940);
const packet=tx.seal(2,data);
const iv=Buffer.alloc(12),c=createCipheriv("aes-256-gcm",key,iv);
c.setAAD(packet.subarray(0,5));const expected=Buffer.concat([c.update(data),c.final(),c.getAuthTag()]);
assert.deepEqual(Buffer.from(packet.subarray(5)),expected);
assert.equal(rx.open(packet).data,data);
assert.throws(()=>rx.open(packet),/replayed/);
const next=tx.seal(2,data),bad=next.slice();bad[10]^=1;
assert.throws(()=>rx.open(bad),/Unauthenticated/);
assert.equal(rx.open(next).data,data);
assert.throws(()=>new Records(dir,other).open(packet));
console.log("Independent Node/OpenSSL AES-GCM known-input comparison, tag failure, replay and wrong key rejection passed.");
let times=[],opens=[];
for(let i=0;i<2500;i++){
 const start=performance.now(),rec=tx.seal(2,data),mid=performance.now();rx.open(rec);
 if(i>=200){times.push(performance.now()-start);opens.push(performance.now()-mid);}
}
times.sort((a,b)=>a-b);opens.sort((a,b)=>a-b);
console.log("Forge open 1940 B, median",opens[Math.floor(opens.length/2)].toFixed(4),"ms, p95",opens[Math.floor(opens.length*.95)].toFixed(4),"ms");
console.log("Forge seal + open 1940 B, median",times[Math.floor(times.length/2)].toFixed(4),"ms, p95",times[Math.floor(times.length*.95)].toFixed(4),"ms");
const proc=spawn("./build/loopback",{stdio:["pipe","pipe","inherit"]});
const lines=createInterface({input:proc.stdout})[Symbol.asyncIterator]();
const host=(await lines.next()).value,psk="0123456789abcdef0123456789abcdef";
const root="http://"+host;
const delay=ms=>new Promise(r=>setTimeout(r,ms));
async function choose(id,allow){proc.stdin.write(id+" "+allow+"\n");assert.equal((await lines.next()).value,"done");}
async function conn(origin=root){
 const ws=new WebSocket("ws://"+host+"/socket",{origin,perMessageDeflate:false});
 const queue=[];let closed=false;
 ws.on("message",(b,binary)=>queue.push({b:Uint8Array.from(b),binary}));
 ws.on("close",()=>closed=true);
 ws.on("error",()=>{});
 await once(ws,"open");
 return {ws,queue,closed:()=>closed,async read(){
   const deadline=performance.now()+5000;
   while(!queue.length && !closed && performance.now()<deadline)await delay(2);
   if(!queue.length)throw Error(closed?"closed":"timeout");
   const item=queue.shift();assert(item.binary);return item.b;
 }};
}
async function closeWait(s){
 const stop=performance.now()+2000;
 while(!s.closed()&&performance.now()<stop)await delay(5);
 assert(s.closed(),"expected closed");
}
async function handshake(s,code=psk,tamper=false){
 const h=new Handshake(code);
 let step=h.next(await s.read());s.ws.send(step.send);
 step=h.next(await s.read());if(tamper)step.send[40]^=1;s.ws.send(step.send);
 s.records=step.records;
}
function send(s,msg){const wire=s.records.seal(1,textBytes(msg));s.ws.send(wire);return wire;}
async function rec(s){const m=s.records.open(await s.read());return m.type===1?decode(m.data):audioBytes(m.data);}
async function request(s,code=psk){await handshake(s,code);send(s,"JOIN Phone");const m=await rec(s);assert.match(m,/^WAIT [0-9]+$/);return +m.split(" ")[1];}
async function approved(){const s=await conn(),id=await request(s);await choose(id,1);assert.equal(await rec(s),"OK");return {s,id};}
try{
 for(const file of ["speaker.html","forge.js","secure.js","engine.js","app.js","site.css","mark.svg"]){
  const r=await fetch(root+"/"+(file==="speaker.html"?"":file));
  assert(r.ok);assert.deepEqual(Buffer.from(await r.arrayBuffer()),fs.readFileSync("phone/"+file));
 }
 console.log("7 embedded assets verified");
 let s=await conn();
 s.ws.send("JOIN "+psk+" Phone");await closeWait(s);
 s=await conn();const wrong=new Handshake("deadbeef".repeat(4));s.ws.send(wrong.next(await s.read()).send);await closeWait(s);
 s=await conn();await handshake(s,psk,true);await closeWait(s);
 s=await conn();const hand=new Handshake(psk);s.ws.send(hand.next(await s.read()).send);
 const fake=await s.read();fake[280]^=1;
 assert.throws(()=>hand.next(fake),/authentication failed/);s.ws.terminate();await closeWait(s);
 console.log("Plaintext downgrade, wrong invitation, modified key exchange and forged host proof rejected");
 s=await conn();let id=await request(s);await delay(160);assert.equal(s.queue.length,0);await choose(id,0);assert.equal(await rec(s),"DENIED");await closeWait(s);
 s=await conn();id=await request(s);await choose(0,0);assert.equal(await rec(s),"DENIED");await closeWait(s);
 s=await conn();await closeWait(s);await choose(0,1);
 let a=await approved(),b=await approved();
 assert.notEqual(a.s.records.rx,b.s.records.rx);
 send(a.s,"PING 3");send(b.s,"PING 3");
 async function listen(s){
  let pts=new Map(),pong=false;
  while(pts.size<120){
    const m=await rec(s);
    if(typeof m==="string"){if(m.startsWith("PONG 3 "))pong=true;continue;}
    const d=new DataView(m);assert.equal(m.byteLength,1940);assert.equal(d.getInt16(20,true),1234);
    pts.set(d.getUint32(4,true),d.getFloat64(8,true));
  }
  assert(pong);return pts;
 }
 const [x,y]=await Promise.all([listen(a.s),listen(b.s)]),shared=[...x.keys()].filter(k=>y.has(k));
 // first socket was approved before second key exchange. Compare overlap or another window.
 assert(shared.length>=30&&shared.every(k=>x.get(k)===y.get(k)));
 console.log("Encrypted streams share",shared.length,"identical deadlines");
 const repeat=send(a.s,"PING 7");a.s.ws.send(repeat);await closeWait(a.s);
 let corrupt=b.s.records.seal(1,textBytes("PING 8"));corrupt[6]^=1;b.s.ws.send(corrupt);await closeWait(b.s);
 console.log("Host disconnects on replay and tampered ciphertext");
 let c=await approved();await choose(c.id,0);await closeWait(c.s);
 s=await conn();id=await request(s);assert(id!==c.id);await choose(id,0);assert.equal(await rec(s),"DENIED");await closeWait(s);
 console.log("Removal revokes the socket; reconnect requires fresh key and approval. Passed.");
 await choose(0,2);
 s=await conn();let old=new Handshake(psk);s.ws.send(old.next(await s.read()).send);await closeWait(s);
 s=await conn();id=await request(s,"abcdef0123456789abcdef0123456789");await choose(id,0);assert.equal(await rec(s),"DENIED");await closeWait(s);
 console.log("Room rotation invalidates the previous invitation.");
}finally{proc.kill();lines.return();}
