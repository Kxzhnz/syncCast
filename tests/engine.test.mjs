import {test} from "node:test";
import assert from "node:assert/strict";
import {Clock,Player,schedule} from "../receiver/engine.js";
import {analyse} from "../receiver/measure.js";
import {readFileSync} from "node:fs";
import vm from "node:vm";

test("Clock filters asymmetric outliers and estimates server time",()=>{
  const clock = new Clock();
  for(let i=0;i<15;i++){
    const a = 1000+i*500;
    const b = a+105+(i%3===2 ? 40:0);
    clock.observe({a,b,c:b+2},b+2-100+5);
  }
  assert.equal(clock.ready,true);
  assert.equal(clock.rtt,10);
  assert.equal(clock.offset,100);
  clock.observe({a:0,b:0,c:0},9000);
  assert.equal(clock.offset,100);
});

test("Adjacent blocks track 100 ppm of simulated drift for 30 minutes",()=>{
  let next=null,worst=0;
  for(let i=0;i<45000;i++){
    const target=0.5+i*.040004;
    const slot=schedule(target,next,target-.5);
    if(i>0) assert.equal(slot.start,next);
    worst=Math.max(worst,Math.abs(slot.start-target));
    next=slot.start+slot.duration;
  }
  assert.ok(worst<.001);
  assert.equal(schedule(20,18.5,19.4).reset,true);
});

function makeFrame(epoch,seq,due) {
  const raw = new ArrayBuffer(7696);
  const d = new DataView(raw);
  d.setUint32(0,epoch,true);
  d.setUint32(4,seq,true);
  d.setFloat64(8,due,true);
  d.setInt16(16,8192,true);
  d.setInt16(18,-4096,true);
  return raw;
}
test("Receiver schedules once, selects channels and discards stale or missing blocks",()=>{
  const p = new Player({ready:true,offset:100},()=>{});
  const scheduled=[];
  p.state={epoch:7,mode:"test"};
  p.cfg={trim:0,route:"Right"};
  const stamp = performance.now();
  p.ctx={currentTime:1.02,state:"running",
    getOutputTimestamp:()=>({contextTime:1,performanceTime:stamp}),
    createBuffer:()=>{const data=[new Float32Array(1920),new Float32Array(1920)];return {getChannelData:n=>data[n]};},
    createBufferSource:()=>({playbackRate:{},connect(){},stop(){},start(at){scheduled.push([this.buffer,at]);}})};
  p.receive(makeFrame(7,1,stamp+600));
  p.receive(makeFrame(7,1,stamp+600));
  p.receive(makeFrame(6,2,stamp+640));
  p.receive(makeFrame(7,3,stamp+680));
  p.receive(makeFrame(7,4,stamp-20));
  assert.equal(p.gaps,1);
  assert.equal(p.late,1);
  assert.equal(p.blocks,2);
  assert.equal(scheduled[0][1],1.5);
  assert.equal(scheduled[0][0].getChannelData(0)[0],-0.125);
  assert.equal(scheduled[0][0].getChannelData(1)[0],-0.125);
  assert.equal(p.report().pressure,true);
  assert.equal(p.report().pressure,false);
  p.reset();
  assert.equal(p.sources.size,0);
});

test("The actual worklet packs 128-sample renders into 40 ms stereo blocks",()=>{
  let Source;
  const frames=[];
  const context={registerProcessor:(name,cls)=>{Source=cls;},
    AudioWorkletProcessor:class {constructor(){this.port={postMessage:x=>frames.push(x)};}}};
  vm.runInNewContext(readFileSync(new URL("../receiver/capture.js",import.meta.url),"utf8"),context);
  const processor=new Source();
  for(let i=0;i<30;i++) processor.process([[new Float32Array(128).fill(.25),new Float32Array(128).fill(-.5)]]);
  assert.equal(frames.length,2);
  assert.equal(frames[0].byteLength,7684);
  const d=new DataView(frames[1]);
  assert.equal(d.getUint32(0,true),1);
  assert.equal(d.getInt16(4,true),8192);
  assert.equal(d.getInt16(6,true),-16384);
});

// Synthesize microphone observations with known offsets. No real devices here.
function recording(deltaMs) {
  const pcm=new Float32Array(48000*9);
  let seed=123456;
  for(let i=0;i<pcm.length;i++) {
    seed=(seed*16807)%2147483647;
    pcm[i]=(seed/2147483647-.5)*0.015;
  }
  function chirp(start,f0,f1,level) {
    for(let i=0;i<960;i++) {
      const t=i/48000;
      pcm[start+i]+=level*Math.sin(Math.PI*i/960)**2*Math.sin(2*Math.PI*(f0*t+(f1-f0)*t*t/.04));
    }
  }
  for(let i=0;i<9;i++) {
    const t=i*48000+23945;
    chirp(t,800,2700,.3);
    if(deltaMs!==null){
      chirp(t+Math.round(deltaMs*48),3200,6050,.09);
      chirp(t+Math.round(deltaMs*48)+1200,3200,6050,.025);
    }
  }
  const blocks=[];
  for(let i=0;i<225;i++) {
    const bytes = new ArrayBuffer(7684), d=new DataView(bytes);
    d.setUint32(0,i,true);
    for(let j=0;j<1920;j++) d.setInt16(4+j*4,pcm[i*1920+j]*32767,true);
    blocks.push(bytes);
  }
  return blocks;
}
for(const delta of [-15.5,0,7.625,61]) {
  test("Microphone estimator recovers a synthetic "+delta+" ms offset",()=>{
    const r=analyse(recording(delta));
    assert.ok(Math.abs(r.median-delta)<=0.125);
    assert.equal(r.rows.length,9);
  });
}
test("Microphone estimator refuses a missing phone",()=>{
  assert.throws(()=>analyse(recording(null)),/Too few clear pairs/);
});
