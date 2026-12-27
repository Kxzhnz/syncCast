import {Handshake,textBytes,decode,audioBytes} from "./secure.js";
import {Clock,Player} from "./engine.js";
const $=id=>document.getElementById(id);
const clock=new Clock(), player=new Player(clock,refresh);
let code=location.hash.slice(1).toLowerCase(),records,ws,active=false,joined=false;
let attempts=0,pinging,retry,timeout,serial=0;
const sent=new Map();
history.replaceState(null,"","/");
$("name").value=/iPhone/.test(navigator.userAgent)?"iPhone":/Android/.test(navigator.userAgent)?"Android":"Speaker";
$("codeBox").hidden=!!code;
$("code").required=!code;
$("privacy").textContent="Audio and control messages are encrypted. The HTTP page is unauthenticated. Use trusted private Wi-Fi only.";
function notice(text=""){
  $("notice").textContent=text;
  $("notice").hidden=!text;
}
function label(s,ok=false){
  $("link").textContent=s;
  $("link").classList.toggle("good",ok);
}
function refresh(){
  if(!joined)return;
  const paused=player.ctx?.state!=="running";
  const mode=player.state.mode;
  label(paused?"Paused":clock.ready?"Connected":"Syncing",player.ready);
  $("resume").hidden=!paused;
  $("now").textContent=paused?"Enable sound":!clock.ready?"Syncing…":
    ({idle:"Ready",test:"Sound check",file:"Playing",share:"PC audio"})[mode];
  $("detail").textContent=mode==="idle"?"Start audio on the laptop.":"Keep this tab visible while listening.";
  $("stats").textContent="Round trip "+(clock.rtt??0).toFixed(1)+" ms · Late "+player.late+" · Missing "+player.gaps;
}
function ping(){
  clearTimeout(pinging);
  if(!joined||ws.readyState!==1)return;
  sent.set(++serial,performance.now());
  if(sent.size>24)sent.delete(sent.keys().next().value);
  ws.send(records.seal(1,textBytes("PING "+serial)));
  ws.send(records.seal(1,textBytes("LATE "+player.late)));
  pinging=setTimeout(ping,clock.samples.length<10?70:1100);
  refresh();
}
function open(){
  if(!active)return;
  label(attempts?"Retrying":"Joining");
  const s=ws=new WebSocket("ws://"+location.host+"/socket");
  s.binaryType="arraybuffer";
  timeout=setTimeout(()=>s.close(),8000);
  let keys,hand=new Handshake(code);
  s.onmessage=e=>{
    if(ws!==s)return;
    let message;
    try{
      if(typeof e.data==="string")throw Error("Plaintext message rejected");
      if(!keys){
        const step=hand.next(e.data);s.send(step.send);
        if(step.records){
          records=keys=step.records;
          s.send(keys.seal(1,textBytes("JOIN "+($("name").value.replace(/[^ -~]/g,"").trim()||"Speaker"))));
        }
        return;
      }
      const result=keys.open(e.data);
      if(result.type===2){if(!joined)throw Error("Unexpected audio");player.receive(audioBytes(result.data));return;}
      if(result.type!==1)throw Error("Invalid message type");
      message=decode(result.data);
    }catch(error){
      active=false;player.reset();notice(error.message);if(!keys){code="";$("code").value="";}s.close();return;
    }
    const [op,a,b,c]=message.split(" ");
    if(op==="WAIT"){
      clearTimeout(timeout);
      timeout=setTimeout(()=>s.close(),35000);
      label("Waiting");
      document.activeElement?.blur();
      notice("Request #"+a+" • Ask the host to allow this number within 30 seconds.");
      $("notice").scrollIntoView({block:"center"});
    }else if(op==="DENIED"){
      active=false;code="";$("codeBox").hidden=false;$("code").required=true;
      $("joinPanel").hidden=false;$("listening").hidden=true;
      $("join").disabled=false;
      notice("Request declined or expired. Scan the current QR again, or check the invitation, lock and speaker limit.");
      s.close();
    }else if(op==="OK"){
      clearTimeout(timeout);
      joined=true;attempts=0;clock.reset();sent.clear();notice();
      $("myName").textContent=$("name").value||"Speaker";
      $("joinPanel").hidden=true;$("listening").hidden=false;
      ping();
    }else if(op==="PONG"&&sent.has(+a)){
      clock.observe({a:sent.get(+a),b:+b,c:+c},performance.now());
      sent.delete(+a);refresh();
    }else if(op==="STATE"){
      player.update({epoch:+a,mode:["idle","test","file","share"][+b],master:+c,channels:2},false);
      refresh();
    }
  };
  s.onclose=()=>{
    if(ws!==s)return;
    clearTimeout(timeout);clearTimeout(pinging);
    keys?.clear();records=null;hand=null;
    if(active){
      if(!keys){code="";$("code").value="";}
      active=false;
      $("joinPanel").hidden=false;$("listening").hidden=true;
      notice("Disconnected. Tap Join to request access again.");
    }
    joined=false;player.reset();clock.reset();label("Offline");
    $("joinPanel").hidden=false;$("listening").hidden=true;
    if(!code){$("codeBox").hidden=false;$("code").required=true;}

  };
}
$("joinForm").onsubmit=async e=>{
  e.preventDefault();if(active)return;
  try{
    if(!code)code=$("code").value.trim().toLowerCase();
    if(!/^[0-9a-f]{32}$/.test(code))throw Error("Scan the QR code or enter the full 32-character key.");
    await player.enable();active=true;open();
  }catch(error){active=false;notice(error.message);}
};
$("myVolume").oninput=e=>{
  $("myLevel").textContent=e.target.value+"%";
  player.configure({...player.cfg,volume:+e.target.value});
};
$("myRoute").onchange=e=>player.configure({...player.cfg,route:e.target.value});
$("myTrim").onchange=e=>{
  const ms=Math.min(200,Math.max(-40,+e.target.value||0));
  e.target.value=ms;player.configure({...player.cfg,trim:ms});
};
$("leave").onclick=()=>{active=false;clearTimeout(retry);ws?.close();player.flush();location.reload();};
$("resume").onclick=()=>player.enable().then(refresh).catch(e=>notice(e.message));
document.addEventListener("visibilitychange",()=>{
  if(!document.hidden&&joined){player.reset();clock.reset();ping();}
});
