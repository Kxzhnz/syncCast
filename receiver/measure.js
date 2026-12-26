// A single microphone hears BOTH speakers. Its common recording delay cancels.
// Find two distinct 20 ms sweeps at 16 kHz, using in-phase and quadrature
// matched filters. These signals match host/sound.py.
function reference(low, high) {
  const sin = [], cos = [];
  for (let i=0; i<320; i++) {
    const envelope = Math.sin(Math.PI*i/320)**2;
    const phase = 2*Math.PI*i/16000 * (low + (high-low)*i/640);
    sin.push(envelope*Math.sin(phase));
    cos.push(envelope*Math.cos(phase));
  }
  return [sin, cos];
}

function findPulses(recording, low, high) {
  const [s,c] = reference(low,high);
  // Keep the highest correlation in each 50 ms region. This limits memory.
  const peaks = [];
  for (let i=0; i+320<recording.length; i++) {
    let a=0, b=0;
    for (let j=0; j<320; j++) {
      a += recording[i+j]*s[j];
      b += recording[i+j]*c[j];
    }
    const power = a*a+b*b;
    const k = Math.floor(i / 800);
    if (!peaks[k] || power > peaks[k].power) peaks[k] = {i,power};
  }
  const clean = [];
  for (const peak of peaks.sort((a,b) => b.power-a.power)) {
    if (clean.length === 9 || peak.power < 0.00001 || peak.power < peaks[0].power*0.012) break;
    if (clean.some(p => Math.abs(p.i-peak.i)<10000)) continue;
    let energy = 0;
    for (let j=0;j<320;j++) energy += recording[peak.i+j]**2;
    if (peak.power / (60*energy+1e-9) > 0.045) clean.push(peak);
  }
  return clean.sort((a,b) => a.i-b.i);
}

export function analyse(blocks) {
  const mono = new Float32Array(blocks.length * 640);
  for (let i=0; i<blocks.length; i++) {
    const frame = new DataView(blocks[i]);
    if (i && frame.getUint32(0,true) !== new DataView(blocks[i-1]).getUint32(0,true)+1)
      throw new Error("The microphone missed a block. Close other audio apps and repeat.");
    for (let j=0;j<640;j++) mono[i*640+j] = frame.getInt16(4+12*j,true)/32768;
  }
  const ref = findPulses(mono,800,2700);
  const other = findPulses(mono,3200,6050);
  const rows = [];
  for (const first of ref) {
    const second = other.find(p => Math.abs(p.i-first.i) < 16*245);
    if (second) rows.push({time:first.i/16000, delta:(second.i-first.i)/16});
  }
  if (rows.length < 5) throw new Error("Too few clear pairs. Check both volumes and try a quieter room.");
  const sort = xs => [...xs].sort((a,b) => a-b);
  const ordered = sort(rows.map(p => p.delta));
  const median = ordered[Math.floor(rows.length/2)];
  const p95 = sort(ordered.map(Math.abs))[Math.ceil(rows.length*0.95)-1];
  const spread = ordered[ordered.length-1] - ordered[0];
  return {rows,median,p95,spread};
}
