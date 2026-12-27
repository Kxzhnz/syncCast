// The server and every tab have different stopwatches. All numbers in Clock
// are milliseconds. AudioContext uses seconds, so convert at the boundary.
const clamp = (x, lo, hi) => Math.max(lo, Math.min(hi, x));
const median = xs => [...xs].sort((a,b) => a-b)[Math.floor(xs.length/2)];

export class Clock {
  constructor() { this.reset(); }
  reset() {
    this.samples = [];
    this.offset = null;
    this.rtt = null;
    this.last = 0;
  }
  observe({a,b,c}, d) {
    const rtt = d - a - (c - b);
    if (![a,b,c,d,rtt].every(Number.isFinite) || rtt < -2 || rtt > 1200) return;
    const offset = ((b-a) + (c-d)) / 2;
    if (d - this.last > 10000) this.reset();
    this.last = d;
    this.samples.push({rtt: Math.max(0,rtt), offset});
    if (this.samples.length > 18) this.samples.shift();
    const fastest = [...this.samples].sort((u,v) => u.rtt-v.rtt)
      .slice(0, Math.max(1, Math.ceil(this.samples.length / 3)));
    const estimate = median(fastest.map(s => s.offset));
    this.rtt = median(fastest.map(s => s.rtt));
    // A single busy Wi-Fi trip mustn't move the entire playback timeline.
    if (this.samples.length < 5 || Math.abs(estimate-this.offset) > 50) {
      this.offset = estimate;
    } else {
      this.offset += 0.25 * clamp(estimate - this.offset, -3, 3);
    }
  }
  get ready() { return this.samples.length >= 3; }
}

// Keep adjacent audio buffers touching. Gently lengthen or shorten the next
// one to track the shared timeline, instead of inserting a gap each time.
export function schedule(target, next, ctxNow) {
  const error = next === null ? 0 : target - next;
  const reset = next === null || next < ctxNow + 0.004 || Math.abs(error) > 0.055;
  const start = reset ? target : next;
  const duration = 0.010 + (reset ? 0 : clamp(error * 0.010, -0.00004, 0.00004));
  return {start, duration, reset};
}

export class Player {
  constructor(clock, onAudioState) {
    this.clock = clock;
    this.onAudioState = onAudioState;
    this.ctx = null;
    this.sources = new Set();
    this.cfg = {volume:85, trim:0, route:"Stereo"};
    this.state = {mode:"idle", epoch:-1, master:55};
    this.reset();
  }
  reset() {
    this.flush();
    this.lastSeq = null;
    this.minMargin = Infinity;
    this.late = this.gaps = this.blocks = this.resyncs = 0;
    this.pressure = this.stamped = false;
    this.preRoll = [];
  }
  flush() {
    for (const node of this.sources) {
      try { node.stop(); } catch {}
    }
    this.sources.clear();
    this.next = null;
  }
  // Call directly from a click so iOS and Android can enable the speaker.
  async enable() {
    if (!this.ctx || this.ctx.state === "closed") {
      const Audio = window.AudioContext || window.webkitAudioContext;
      if (!Audio) throw new Error("Open this page in Safari, Edge or Chrome.");
      this.ctx = new Audio({latencyHint:"interactive"});
      this.gain = this.ctx.createGain();
      this.gain.connect(this.ctx.destination);
      this.ctx.onstatechange = () => {
        if (this.ctx.state !== "running") this.flush();
        this.onAudioState();
      };
    }
    const unlocked = this.ctx.resume();
    const silent = this.ctx.createBufferSource();
    silent.buffer = this.ctx.createBuffer(1, 4, this.ctx.sampleRate);
    silent.connect(this.gain);
    silent.start();
    await unlocked;
    this.applyGain();
    if (this.ctx.state !== "running") throw new Error("Tap Enable sound to resume.");
  }
  applyGain() {
    if (!this.ctx) return;
    const level = this.state.master * this.cfg.volume / 10000;
    this.gain.gain.setTargetAtTime(this.muteLocal ? 0 : level, this.ctx.currentTime, 0.012);
  }
  configure(cfg) {
    if (cfg.trim !== this.cfg.trim || cfg.route !== this.cfg.route) this.flush();
    this.cfg = cfg;
    this.applyGain();
  }
  update(state, host) {
    if (this.state.epoch !== state.epoch) this.reset();
    this.state = state;
    // No capture feedback from the laptop's own microphone or shared audio.
    this.muteLocal = host && ["share","mic"].includes(state.mode);
    this.applyGain();
  }
  get ready() { return this.clock.ready && this.ctx?.state === "running"; }
  // Translate the desired audible time into the browser's audio timeline.
  contextTarget(localMs) {
    const ctx = this.ctx;
    const now = performance.now();
    const s = ctx.getOutputTimestamp?.();
    if (s && s.contextTime > 0 && s.performanceTime > 0 &&
        Math.abs(now - s.performanceTime) < 350 && s.contextTime <= ctx.currentTime + 0.02) {
      this.stamped = true;
      return s.contextTime + (localMs - s.performanceTime) / 1000;
    }
    this.stamped = false;
    const output = (ctx.outputLatency || 0) + (ctx.baseLatency || 0);
    return ctx.currentTime + (localMs-now)/1000 - output;
  }
  receive(data) {
    if (!this.ctx || data.byteLength < 24 || data.byteLength > 3860 || data.byteLength % 4 !== 0 || this.state.mode === "idle") return;
    if (!this.ready) {
      this.preRoll.push(data);
      if (this.preRoll.length > 30) this.preRoll.shift();
      return;
    }
    for (const previous of this.preRoll.splice(0)) this.block(previous);
    this.block(data);
  }
  block(data) {
    const view = new DataView(data);
    if (view.getUint32(0,true) !== this.state.epoch) return;
    const seq = view.getUint32(4,true);
    if (this.lastSeq !== null && seq <= this.lastSeq) return;
    if (this.lastSeq !== null && seq !== this.lastSeq + 1) {
      this.gaps += seq - this.lastSeq - 1;
      this.next = null; // missing time stays silent
    }
    this.lastSeq = seq;
    const dueMs = view.getFloat64(8,true);
    const localMs = dueMs - this.clock.offset + this.cfg.trim;
    const target = this.contextTarget(localMs);
    const ctx = this.ctx;
    const margin = (target-ctx.currentTime)*1000;
    this.minMargin = Math.min(this.minMargin, margin);
    if (!Number.isFinite(target) || margin < 5 || margin > 1800) {
      this.late++;
      this.pressure = true;
      this.next = null;
      return;
    }
    const slot = schedule(target, this.next, ctx.currentTime);
    if (slot.reset && this.next !== null) {
      // The clock jumped or output route changed. Drop the old future queue.
      this.flush();
      this.resyncs++;
    }
    const rate = view.getUint32(16,true);
    const frames = (data.byteLength-20)/4;
    if(rate<8000 || rate>96000 || frames!==rate/100)return;
    const out = ctx.createBuffer(2, frames, rate);
    const left = out.getChannelData(0), right = out.getChannelData(1);
    const extra = ["Centre","LFE","Surround L","Surround R"].includes(this.cfg.route);
    const route = extra && this.state.channels !== 6 ? "Stereo" : this.cfg.route;
    const takeLeft = route === "Left" || route === "Centre" || route === "Surround L";
    const takeRight = route === "Right" || route === "LFE" || route === "Surround R";
    for (let i=0; i<frames; i++) {
      const l = view.getInt16(20+4*i,true)/32768;
      const r = view.getInt16(22+4*i,true)/32768;
      const mono = takeLeft ? l : takeRight ? r : (l+r)*0.5;
      left[i] = route === "Stereo" ? l : mono;
      right[i] = route === "Stereo" ? r : mono;
    }
    const src = ctx.createBufferSource();
    src.buffer = out;
    src.playbackRate.value = 0.010 / slot.duration;
    src.connect(this.gain);
    this.sources.add(src);
    src.onended = () => { this.sources.delete(src); src.disconnect(); };
    src.start(slot.start);
    this.next = slot.start + slot.duration;
    this.blocks++;
  }
  report() {
    const stat = {t:"stats", ready:this.ready, rtt:this.clock.rtt,
      late:this.late, gaps:this.gaps, pressure:this.pressure, stamp:this.stamped,
      margin:Number.isFinite(this.minMargin) ? Math.round(this.minMargin) : null};
    this.minMargin = Infinity;
    this.pressure = false;
    return stat;
  }
}
