// Only the loopback host gets this module.
import {$, events, player, room, send, notice} from "./app.js";
import {analyse} from "./measure.js";

const modes = {
  test: ["Sound check","Listen for one short click per second on every speaker.","Play test"],
  file: ["Play a file","Choose a local recording you have permission to share.","Play file"],
  mic: ["Microphone","Speak into the laptop mic. Keep other speakers away to avoid feedback.","Start microphone"],
  share: ["Share audio","Choose another tab or screen and enable audio sharing. Only audio is sent.","Choose source"]
};
let mode = "test", busy = false, connected = false;
let pipeline = null, version = 0, pausedAt = 0;
let selected = null, measuring = false;
const rows = new Map();
const live = () => room.state.mode !== "idle";
const secs = n => Math.floor(n/60) + ":" + String(Math.floor(n%60)).padStart(2,"0");
const fail = err => notice(err.name === "NotAllowedError" ?
  "Access was cancelled or blocked. Check this tab’s microphone or sharing permission." : err.message);

function update() {
  const active = live();
  $("profile").disabled = !connected || active || busy || measuring;
  $("profile").value = room.state.profile || "stable";
  $("heading").textContent = measuring ? "Sound measurement" : modes[mode][0];
  $("explain").textContent = measuring ? "Stay quiet for nine seconds. The two speakers will play different test pulses." : modes[mode][1];
  $("phase").textContent = !connected ? "CONNECTING" : active ? "ON AIR" :
    pausedAt && mode === "file" ? "PAUSED" : "READY";
  $("play").disabled = !connected || busy || (mode==="file" && !selected);
  $("play").hidden = measuring || (active && mode!=="file");
  $("play").classList.toggle("pause",active && mode==="file");
  $("play").textContent = active && mode==="file" ? "Pause" :
    pausedAt && mode==="file" ? "Resume" : modes[mode][2];
  $("stop").hidden = !(busy || active || measuring || pausedAt);
  $("choose").hidden = mode!=="file" || active || measuring;
  $("progressBox").hidden = !(active && pipeline?.audio && mode==="file");
  $("scope").hidden = mode!=="test" || measuring;
  for (const b of document.querySelectorAll("[data-mode]")) {
    b.setAttribute("aria-pressed",String(b.dataset.mode===mode));
    b.disabled = busy || measuring;
  }
  $("playingOn").textContent = active && ["mic","share"].includes(mode) ? "Laptop monitor muted" :
    active && mode==="file" ? (room.state.channels===6 ? "5.1 input" : "Stereo output") : "";
  for (const opt of document.querySelectorAll("#people optgroup")) opt.disabled = room.state.channels!==6;
}
function shutdown() {
  if (!pipeline) return;
  const p = pipeline;
  pipeline = null;
  clearTimeout(p.timer);
  if (p.stream) for (const t of p.stream.getTracks()) t.stop();
  p.node?.port.close();
  p.source?.disconnect();
  p.node?.disconnect();
  if (p.audio) {
    p.audio.pause();
    p.audio.removeAttribute("src");
    p.audio.load();
  }
  if (p.url) URL.revokeObjectURL(p.url);
  if (p.ctx?.state !== "closed") p.ctx?.close().catch(()=>{});
}
function reset({pause=false,tell=true}={}) {
  version++;
  pausedAt = pause && pipeline?.audio ? Math.max(0.001, pipeline.audio.currentTime-(room.state.lead||520)/1000) : 0;
  shutdown();
  measuring = busy = false;
  if (tell && connected) send({t:"stop"});
  room.state.mode = "idle";
  player.reset();
  update();
}
function selection(b) {
  if (mode===b.dataset.mode) return;
  reset();
  notice();
  mode = b.dataset.mode;
  update();
}
for (const tab of document.querySelectorAll("[data-mode]")) tab.onclick = () => selection(tab);
$("file").onchange = e => {
  selected = e.target.files[0] || null;
  pausedAt = 0;
  $("track").textContent = selected ? selected.name : "Choose a file you can share.";
  update();
};
$("stop").onclick = () => { reset(); notice(); };
$("master").oninput = e => {
  $("level").textContent = e.target.value+"%";
  send({t:"master",value:+e.target.value});
};
$("lock").onclick = () => send({t:"lock",value:!room.state.locked});
$("localTest").onclick = () => window.open("/", "_blank", "noopener,noreferrer");
$("closeResult").onclick = () => $("result").hidden = true;
$("seek").onchange = e => {
  if (pipeline?.audio) pipeline.audio.currentTime = +e.target.value;
};
function permission(which) {
  if (which==="file") return Promise.resolve(null);
  const media = navigator.mediaDevices;
  if (which==="share") {
    if (!media?.getDisplayMedia) throw new Error("Tab capture needs a supported desktop browser. Try Chrome or Edge.");
    return media.getDisplayMedia({video:true,audio:true,systemAudio:"include",selfBrowserSurface:"exclude"});
  }
  if (!media?.getUserMedia) throw new Error("Open the laptop link in Edge or Chrome to allow microphone access.");
  return media.getUserMedia({audio:{echoCancellation:false,noiseSuppression:false,autoGainControl:false},video:false});
}
async function capture(which, id, onFrame) {
  // Request permissions during the user's click, before any awaited work.
  const request = permission(which);
  const stream = await request;
  if (id!==version) { stream?.getTracks().forEach(t => t.stop()); return null; }
  const p = pipeline = {stream};
  if (stream && !stream.getAudioTracks().length)
    throw new Error("No audio was shared. Choose a tab and tick Share tab audio.");
  p.ctx = new AudioContext({sampleRate:48000});
  if (p.ctx.sampleRate!==48000 || !p.ctx.audioWorklet)
    throw new Error("This host needs 48 kHz AudioWorklet. Use the printed laptop link in Edge or Chrome.");
  await Promise.all([p.ctx.resume(),p.ctx.audioWorklet.addModule("/capture.js")]);
  if (id!==version) return null;
  p.node = new AudioWorkletNode(p.ctx,"capture",{numberOfInputs:1,numberOfOutputs:1,outputChannelCount:[2]});
  p.node.onprocessorerror = () => {
    if (id===version) { reset(); notice("Audio capture stopped. Try the source again."); }
  };
  p.node.port.onmessage = e => { if (id===version && pipeline===p) onFrame(e.data); };
  if (which==="file") {
    p.audio = new Audio();
    p.url = URL.createObjectURL(selected);
    p.audio.src = p.url;
    p.source = p.ctx.createMediaElementSource(p.audio);
    p.audio.onended = () => {
      // Let the last scheduled blocks reach the speakers.
      p.timer = setTimeout(() => {
        if (id===version) { send({t:"finish"}); shutdown(); }
      },100);
    };
    p.audio.onerror = () => {
      if (id===version && pipeline===p) { reset(); notice("Couldn’t decode this file. Try an MP3 or PCM WAV."); }
    };
    if (pausedAt) p.audio.currentTime = pausedAt;
  } else {
    p.source = p.ctx.createMediaStreamSource(stream);
    for (const t of stream.getTracks()) t.onended = () => {
      if (id===version && pipeline===p) reset();
    };
  }
  return p;
}
function wire(p) {
  p.source.connect(p.node);
  // The worklet's output is silent. Local playback comes back through Player.
  p.node.connect(p.ctx.destination);
}
$("play").onclick = async () => {
  if (busy) return;
  if (live()) { reset({pause:true}); return; }
  const id = ++version;
  busy = true; notice(); update();
  try {
    if (mode==="test") {
      await player.enable();
      if (id===version) send({t:"start",mode,title:"Sound check"});
    } else {
      const [,p] = await Promise.all([player.enable(),capture(mode,id,frame => {
        if (room.socket?.readyState===1 && room.socket.bufferedAmount < 128*1024)
          room.socket.send(frame);
      })]);
      if (id!==version || !p) return;
      send({t:"start",mode,title:mode==="file" ? selected.name : modes[mode][0]});
      wire(p);
      if (p.audio) { await p.audio.play(); pausedAt = 0; }
    }
  } catch(err) {
    if (id===version) { reset(); fail(err); }
  } finally {
    if (id===version) { busy = false; update(); }
  }
};

function showResult(result,who) {
  const {median,p95,spread,rows:matches} = result;
  const suggested = Math.round((who.cfg.trim-median)*10)/10;
  const safe = spread<12 && Math.abs(suggested)<=200 && matches.length>=6;
  $("result").hidden = false;
  $("measurement").textContent = who.name + " reached the mic " + Math.abs(median).toFixed(1) +
    " ms " + (median>=0 ? "later" : "earlier") + " than the laptop (median of " + matches.length +
    " pairs). Absolute p95 " + p95.toFixed(1) + " ms. " +
    (safe ? "Suggested delay setting " + suggested + " ms. Repeat the test after applying." :
    "The readings varied or were outside the adjustment range. Check placement and measure again.");
  $("apply").hidden = !safe;
  $("apply").onclick = () => {
    send({t:"set",id:who.id,trim:suggested});
    $("apply").hidden = true;
    $("measurement").textContent += " Delay sent. Measure again to verify.";
  };
  $("export").hidden = false;
  $("export").onclick = () => {
    const csv = "mic_time_s,phone_minus_laptop_ms\n" + matches.map(x=>x.time+","+x.delta).join("\n");
    const url = URL.createObjectURL(new Blob([csv],{type:"text/csv"}));
    const link = document.createElement("a");
    link.href = url; link.download = "synccast-measurement.csv"; link.click();
    setTimeout(()=>URL.revokeObjectURL(url),2000);
  };
}
async function measure(who) {
  if (busy || measuring) return;
  if (!confirm("This stops playback. Set both speakers to a comfortable volume and keep them equally far from the microphone if possible. The laptop listens for nine seconds. Mic audio stays in this tab. Continue?")) return;
  if (live()) reset();
  notice(); $("result").hidden = true;
  const id = ++version;
  const recording = [];
  busy = measuring = true; update();
  try {
    const [,p] = await Promise.all([player.enable(),capture("measure",id,data=>{
      if (recording.length<300) recording.push(data);
    })]);
    if (!p || id!==version) return;
    wire(p);
    send({t:"start",mode:"measure",target:who.id});
    p.timer = setTimeout(()=>{
      if (id!==version) return;
      shutdown(); reset();
      try { showResult(analyse(recording),who); }
      catch(err) { fail(err); }
    }, 9100);
  } catch(err) {
    if (id===version) { reset(); fail(err); }
  }
}
function list({people,lead}) {
  const present = new Set(people.map(p=>p.id));
  for (const [key,row] of rows) if (!present.has(key)) {
    row.remove(); rows.delete(key);
  }
  $("count").textContent = people.length;
  $("buffer").textContent = "Shared buffer · " + lead + " ms";
  for (const p of people) {
    let row = rows.get(p.id);
    if (!row) {
      row = $("row").content.firstElementChild.cloneNode(true);
      rows.set(p.id,row);
      $("people").append(row);
      const set = data => send({t:"set",id:p.id,...data});
      row.querySelector(".name").textContent = p.name;
      row.querySelector(".individual").oninput = e => {
        row.querySelector("output").textContent = e.target.value+"%";
        set({volume:+e.target.value});
      };
      row.querySelector(".route").onchange = e => set({route:e.target.value});
      row.querySelector(".trim").onchange = e => {
        e.target.value = Math.max(-200,Math.min(200,+e.target.value));
        set({trim:+e.target.value});
      };
      if (p.id==="desk") {
        row.classList.add("laptop");
        row.querySelector(".extras").hidden = true;
      } else {
        row.querySelector(".remove").onclick = () => {
          if (confirm("Disconnect "+p.name+" and lock the room to new speakers?"))
            send({t:"remove",id:p.id});
        };
      }
    }
    row.querySelector("optgroup").disabled = room.state.channels!==6;
    const status = row.querySelector(".info");
    const s = p.stats;
    status.textContent = p.id==="desk" ? (player.muteLocal ? "Monitor muted" : "Host · local output") :
      s.ready ? "Ready · "+ (s.rtt??0).toFixed(1) + " ms round trip" : "Waiting for sound";
    status.title = "Late " + (s.late||0) + " · Missing " + (s.gaps||0) +
      (s.stamp ? " · Output timestamp" : " · Estimated output");
    for (const [cls,key] of [[".individual","volume"],[".route","route"],[".trim","trim"]]) {
      const input = row.querySelector(cls);
      const fallback = key==="route" && room.state.channels!==6 &&
        ["Centre","LFE","Surround L","Surround R"].includes(p.cfg.route);
      if (document.activeElement!==input || input.type==="range")
        input.value = fallback ? "Stereo" : p.cfg[key];
    }
    row.querySelector("output").textContent = p.cfg.volume+"%";
    row.querySelector(".measure").onclick = () => measure(p);
    row.querySelector(".measure").disabled = !s.ready || measuring;
  }
}
$("profile").onchange = e => send({t:"profile",value:e.target.value});
events.addEventListener("welcome", ({detail}) => {
  connected = true;
  const {url,pin,qr,local} = detail.invite;
  $("url").textContent = url; $("pin").textContent = pin;
  $("qr").setAttribute("viewBox","0 0 "+qr.size+" "+qr.size);
  $("qr").querySelector("path").setAttribute("d",qr.path);
  $("qr").hidden = local;
  if (local) {
    $("qr").setAttribute("display","none");
    document.querySelector(".steps").textContent = "Laptop only. Click Open test speaker below and enter the room code in the new tab.";
  }
  $("network").textContent = local ? "Connect to Wi-Fi and restart for phones. See START_HERE.txt." :
    url.startsWith("https:") ? "Encrypted speaker link. Share the code only with your group." :
    "Unencrypted test room. Use trusted Wi-Fi and non-sensitive audio only.";
  $("lock").disabled = false;
  update();
});
events.addEventListener("state",({detail:s}) => {
  $("master").value = s.master;
  $("level").textContent = s.master+"%";
  $("lock").textContent = s.locked ? "Unlock room" : "Lock room";
  $("pairInfo").hidden = s.locked;
  $("private").hidden = !s.locked;

  update();
});
events.addEventListener("speakers",e => list(e.detail));
events.addEventListener("offline",() => {
  connected = false;
  reset({tell:false});
  $("lock").disabled = true;
  $("pairInfo").hidden = true;
  $("people").replaceChildren(); rows.clear();
  $("count").textContent = "0";
});
setInterval(()=>{
  const a = pipeline?.audio;
  if (a && Number.isFinite(a.duration)) {
    $("seek").max = a.duration;
    if (!$("seek").matches(":active")) $("seek").value = a.currentTime;
    $("elapsed").textContent = secs(a.currentTime);
    $("length").textContent = secs(a.duration);
  }
}, 300);

// A static shape at rest. During playback it pulses on the shared test beat.
function drawScope() {
  const pen = $("scope").getContext("2d");
  pen.clearRect(0,0,300,190);
  const phase = player.next && live() ? (player.lastSeq*0.04+player.ctx.currentTime-player.next+100)%1 : 0;
  for (let i=0;i<33;i++) {
    const f = (i-16)/16;
    const amp = 6+Math.pow(Math.cos(f*Math.PI/2),2)*(48+85*(0.5+0.5*Math.cos(i*1.16)));
    const height = amp*(live() ? .50 + .5*Math.exp(-phase*7) : 1);
    pen.beginPath();
    pen.lineCap="round"; pen.lineWidth=5.6;
    pen.strokeStyle = "rgba(194,175,255,"+(0.32+0.62*(1-Math.abs(f)))+")";
    pen.moveTo(6+9*i,95-height/2);pen.lineTo(6+9*i,95+height/2);pen.stroke();
  }
}
drawScope();
setInterval(()=>{ if (!$("scope").hidden && !document.hidden && live()) drawScope(); },100);
update();
