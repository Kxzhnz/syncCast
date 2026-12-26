// This code only runs in the laptop's audio worklet. Its output is silent.
// A block contains a sequence number and one or three stereo pairs.
class Capture extends AudioWorkletProcessor {
  constructor() {
    super();
    this.seq = 0;
    this.empty(1);
  }
  empty(pairs) {
    this.pairs = pairs;
    this.bytes = new ArrayBuffer(4 + pairs*7680);
    this.view = new DataView(this.bytes);
    this.pos = 0;
  }
  process(inputs) {
    const input = inputs[0];
    if (!input?.length) return true;
    const pairs = input.length === 6 ? 3 : 1;
    if (pairs !== this.pairs) this.empty(pairs);
    for (let i=0; i<input[0].length; i++) {
      for (let k=0;k<pairs;k++) {
        const left = input[2*k][i];
        const right = input[2*k+1] ? input[2*k+1][i] : left;
        const p = 4 + this.pos*4 + k*7680;
        this.view.setInt16(p,Math.max(-32768,Math.min(32767,left*32768)),true);
        this.view.setInt16(p+2,Math.max(-32768,Math.min(32767,right*32768)),true);
      }
      if (++this.pos === 1920) {
        this.view.setUint32(0,this.seq++,true);
        this.port.postMessage(this.bytes, [this.bytes]);
        this.empty(pairs);
      }
    }
    return true;
  }
}
registerProcessor("capture", Capture);
