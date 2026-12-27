import {test} from "node:test";
import assert from "node:assert/strict";
import {Clock,Player,schedule} from "../phone/engine.js";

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
  for(let i=0;i<180000;i++){
    const target=0.5+i*.010001;
    const slot=schedule(target,next,target-.5);
    if(i>0) assert.equal(slot.start,next);
    worst=Math.max(worst,Math.abs(slot.start-target));
    next=slot.start+slot.duration;
  }
  assert.ok(worst<.001);
  assert.equal(schedule(20,18.5,19.4).reset,true);
});

function makeFrame(epoch,seq,due) {
  const raw = new ArrayBuffer(1940);
  const d = new DataView(raw);
  d.setUint32(0,epoch,true);
  d.setUint32(4,seq,true);
  d.setFloat64(8,due,true);
  d.setUint32(16,48000,true);
  d.setInt16(20,8192,true);
  d.setInt16(22,-4096,true);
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
    createBuffer:()=>{const data=[new Float32Array(480),new Float32Array(480)];return {getChannelData:n=>data[n]};},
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

