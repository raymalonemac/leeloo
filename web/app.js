(function(){
'use strict';
const APP='leeloo';
const $=id=>document.getElementById(id);
const clamp01=v=>v<0?0:v>1?1:v;
const NN=['C','C#','D','D#','E','F','F#','G','G#','A','A#','B'];
const nn=n=>NN[((Math.round(n)%12)+12)%12]+(Math.floor(Math.round(n)/12)-1);
const MODELS=['Modal','String','Strings'];
const TEAL='#2fb8c4',ORANGE='#f0993c',RED='#dc3b63',GREEN='#7ee0a8';
const K={contour:0,bow:1,blow:2,strike:3,coarse:4,fine:5,fmAmt:6,flow:7,mallet:8,bowTimbre:9,blowTimbre:10,strikeTimbre:11,
  geometry:12,brightness:13,damping:14,position:15,space:16,model:17,easter:18,fm:19,noteMode:20};
const KNAMES=['contour','bow','blow','strike','coarse','fine','fmAmt','flow','mallet','bowTimbre','blowTimbre','strikeTimbre','geometry','brightness','damping','position','space'];

const DEF={contour:.5,bow:0,blow:0,strike:.8,coarse:.5,fine:0,fmAmt:0,flow:.5,mallet:.5,bowTimbre:.5,blowTimbre:.5,strikeTimbre:.5,
  geometry:.4,brightness:.5,damping:.6,position:.3,space:.4,trims:[0,0,0,0,0,0,0,0,0,0],lfo:.25,model:0,easter:false,
  outL:true,outR:true,vol:.8,inGain:1,route:2,vel:.85,oct:0,midiIn:''};
let P;
try{P=Object.assign(JSON.parse(JSON.stringify(DEF)),JSON.parse(localStorage.getItem(APP)||'{}'));}catch(e){P=JSON.parse(JSON.stringify(DEF));}
let saveT=0;function save(){clearTimeout(saveT);saveT=setTimeout(()=>{try{localStorage.setItem(APP,JSON.stringify(P));}catch(e){}},300);}

/* ---------- audio ---------- */
let ctx=null,node=null,analyser=null,micSrc=null,micStream=null,lfoVal=0,exLevel=0,resLevel=0;
let noteMode=false,lastNote=null,gateOn=false;
const WASM_B64='__WASM__';
const WORKLET_SRC=__WORKLET__;
function b64(s){const b=atob(s),u=new Uint8Array(b.length);for(let i=0;i<b.length;i++)u[i]=b.charCodeAt(i);return u.buffer;}
function status(t,err){const s=$('status');s.textContent=t;s.className=err?'err':'';}
function post(m){if(node)node.port.postMessage(m);}
function sendKnobs(){post({t:'k',base:KNAMES.map(k=>P[k])});}
function sendTrims(){post({t:'trim',d:P.trims,fm:P.fmAmt});}
function sendOut(){post({t:'out',l:P.outL,r:P.outR,vol:P.vol,gain:P.inGain,route:P.route});}
function pushAll(){sendKnobs();sendTrims();post({t:'lfo',hz:P.lfo});post({t:'p',id:K.model,v:P.model});post({t:'p',id:K.easter,v:P.easter?1:0});sendOut();}
let starting=null;
function ensureAudio(){
  if(ctx){if(ctx.state!=='running')ctx.resume();return Promise.resolve();}
  if(starting)return starting;
  starting=(async()=>{
    try{
      const AC=window.AudioContext||window.webkitAudioContext;
      ctx=new AC({latencyHint:'interactive'});
      const url=URL.createObjectURL(new Blob([WORKLET_SRC],{type:'text/javascript'}));
      await ctx.audioWorklet.addModule(url);
      node=new AudioWorkletNode(ctx,'leeloo',{numberOfInputs:1,numberOfOutputs:1,outputChannelCount:[2],processorOptions:{wasm:b64(WASM_B64)}});
      node.port.onmessage=ev=>{const d=ev.data;if(d.lfo!=null){lfoVal=d.lfo;exLevel=d.ex;resLevel=d.res;}};
      analyser=ctx.createAnalyser();analyser.fftSize=2048;
      node.connect(analyser);analyser.connect(ctx.destination);
      pushAll();
      if(ctx.state!=='running')await ctx.resume();
      status('Sound on. Hold PLAY or the keys; bow and blow sustain while held.');
    }catch(e){status('Audio could not start: '+e.message,true);ctx=null;}
  })();
  return starting;
}
['pointerdown','keydown'].forEach(t=>addEventListener(t,()=>ensureAudio(),{capture:true}));

const held=new Set();
function noteOn(n,vel){ensureAudio().then(()=>post({t:'note',n,vel:vel==null?P.vel:vel}));held.add(n);noteMode=true;lastNote=n;gateOn=true;renderAll();show('NOTE',nn(n));}
function noteOff(n){held.delete(n);if(!held.size&&!playHeld){post({t:'gate',on:false});gateOn=false;}}
let playHeld=false;
function playDown(){playHeld=true;ensureAudio().then(()=>post({t:'gate',on:true}));gateOn=true;show('PLAY',noteMode&&lastNote!=null?nn(lastNote):nn(coarseNote()));}
function playUp(){playHeld=false;if(!held.size){post({t:'gate',on:false});gateOn=false;}}
function strike(){playDown();setTimeout(playUp,60);}
function coarseNote(){return Math.round(P.coarse*60)+30;}
async function toggleMic(){
  await ensureAudio();if(!ctx)return;
  if(micSrc){micSrc.disconnect();micStream.getTracks().forEach(t=>t.stop());micSrc=null;micStream=null;renderAll();show('MIC IN','OFF');return;}
  try{
    micStream=await navigator.mediaDevices.getUserMedia({audio:{echoCancellation:false,noiseSuppression:false,autoGainControl:false}});
    micSrc=ctx.createMediaStreamSource(micStream);micSrc.connect(node);renderAll();show('MIC IN','ON · '+['','blow','strike','blow + strike'][P.route]);
  }catch(e){status('Microphone not available: '+e.message,true);}
}

/* ---------- MIDI in (Chrome / Edge) ---------- */
let midi=null,midiPort=null;
function fillMidi(){
  const s=$('midiIn');s.innerHTML='';s.add(new Option(midi?'MIDI in — none':'MIDI in — n/a',''));
  if(midi)midi.inputs.forEach(p=>s.add(new Option(p.name,p.id)));
  if(midi&&!P.midiIn&&midi.inputs.size)P.midiIn=midi.inputs.values().next().value.id;
  s.value=midi&&midi.inputs.get(P.midiIn)?P.midiIn:'';bindMidi();
}
function bindMidi(){
  if(midiPort)midiPort.onmidimessage=null;
  midiPort=midi&&P.midiIn?midi.inputs.get(P.midiIn)||null:null;
  if(midiPort)midiPort.onmidimessage=ev=>{
    const [s,a,b]=ev.data,t=s&0xF0;
    if(t===0x90&&b>0)noteOn(a,b/127);
    else if(t===0x80||(t===0x90&&b===0))noteOff(a);
    else if(t===0xE0){const v=((b<<7)|a)-8192;post({t:'bend',v:v/8192*2});}
  };
}
$('midiIn').onchange=e=>{P.midiIn=e.target.value;save();bindMidi();};
if(navigator.requestMIDIAccess)navigator.requestMIDIAccess().then(m=>{midi=m;m.onstatechange=fillMidi;fillMidi();},()=>fillMidi());else fillMidi();

/* ---------- panel (1600 x 1192, fitted to the panel file's drill layer) ---------- */
const PW=1600,PH=1192;
const panel=$('panel');
const renders=[];
function renderAll(){renders.forEach(f=>f());info();}
let readT=0;
function show(l,v){$('rl').textContent=l;$('rv').textContent=v;clearTimeout(readT);readT=setTimeout(idleRead,2400);}
function idleRead(){$('rl').textContent=noteMode?'NOTE':'PITCH (COARSE)';$('rv').textContent=noteMode&&lastNote!=null?nn(lastNote):nn(coarseNote());}
function info(){
  const sep='<i>/</i>';
  $('info').innerHTML=[P.easter?'ominous voice':MODELS[P.model]+' resonator',noteMode?'notes':'coarse knob',micSrc?'mic → '+['','blow','strike','both'][P.route]:'internal exciters'].join(sep);
  $('rs').innerHTML='MODEL <b>'+(P.easter?'OMINOUS':MODELS[P.model].toUpperCase())+'</b>';
  $('rs2').innerHTML='SPACE <b>'+Math.round(P.space*100)+'%</b>';
}
/*@KIT*/
const pct=v=>Math.round(v*100)+'%';
const pk=(key,o)=>Object.assign({get:()=>P[key],set:v=>{P[key]=v;sendKnobs();},def:DEF[key]},o);

// hardware under the knobs
const JK_LEFT=[[98.8,597],[210.7,597],[98.8,741.3],[210.7,741.3],[98.8,885.7],[210.7,885.7],[98.8,1030],[210.7,1030]];
const TRIMX=[355.1,475.7,596.2,716.8,837.4,1017.9,1138.5,1259,1379.7,1500.2];
JK_LEFT.forEach(([x,y])=>hwEl('jk',x,y,38));
TRIMX.forEach(x=>hwEl('jk',x,1030,38));
hwEl('bbn',154.8,405.7,40);
hwEl('ledh',596.2,535.2,15);hwEl('ledh',1259,535.2,15);
screws([[69.1,27.4,13],[1529.7,27.4,-21],[69,1163.5,37],[1529.8,1163.6,-4]],21);

// knobs
const R_TOP=60,R_BIG=92,R_MID=60,R_TRIM=40;
knob(panel,pk('contour',{x:154.7,y:196.5,r:R_TOP,min:0,max:1,step:.001,label:'CONTOUR',fmt:pct}));
knob(panel,pk('bow',{x:375.3,y:196.5,r:R_TOP,min:0,max:1,step:.001,label:'BOW',fmt:pct}));
knob(panel,pk('blow',{x:596.2,y:196.5,r:R_TOP,min:0,max:1,step:.001,label:'BLOW',fmt:pct}));
knob(panel,pk('strike',{x:817.2,y:196.5,r:R_TOP,min:0,max:1,step:.001,label:'STRIKE',fmt:pct}));
knob(panel,pk('coarse',{x:1038.1,y:196.5,r:R_TOP,min:0,max:1,step:1/60,label:'COARSE',fmt:v=>noteMode?'transpose '+((Math.round(v*60)-30)>0?'+':'')+(Math.round(v*60)-30):nn(Math.round(v*60)+30)}));
knob(panel,pk('fine',{x:1259,y:196.5,r:R_TOP,min:-1,max:1,step:.001,label:'FINE',fmt:v=>(v>=0?'+':'')+(v*Math.abs(v)*200).toFixed(0)+' ct'}));
const fmK=knob(panel,{x:1480,y:196.5,r:R_TRIM+6,min:-1,max:1,step:.01,label:'FM (VIBRATO)',def:0,get:()=>P.fmAmt,set:v=>{P.fmAmt=v;sendTrims();},fmt:v=>(v>0?'+':'')+Math.round(v*100)+'%'});fmK.classList.add('trim');
knob(panel,pk('flow',{x:443.1,y:448.4,r:R_BIG,min:0,max:1,step:.001,label:'FLOW',fmt:pct}));
knob(panel,pk('mallet',{x:749.4,y:448.3,r:R_BIG,min:0,max:1,step:.001,label:'MALLET',fmt:pct}));
knob(panel,pk('geometry',{x:1105.9,y:448.4,r:R_BIG,min:0,max:1,step:.001,label:'GEOMETRY',fmt:pct}));
knob(panel,pk('brightness',{x:1412.2,y:448.4,r:R_BIG,min:0,max:1,step:.001,label:'BRIGHTNESS',fmt:pct}));
knob(panel,pk('bowTimbre',{x:375.4,y:700.2,r:R_MID,min:0,max:1,step:.001,label:'BOW TIMBRE',fmt:pct}));
knob(panel,pk('blowTimbre',{x:596.3,y:700.2,r:R_MID,min:0,max:1,step:.001,label:'BLOW TIMBRE',fmt:pct}));
knob(panel,pk('strikeTimbre',{x:817.2,y:700.2,r:R_MID,min:0,max:1,step:.001,label:'STRIKE TIMBRE',fmt:pct}));
knob(panel,pk('damping',{x:1038.1,y:700.2,r:R_MID,min:0,max:1,step:.001,label:'DAMPING',fmt:pct}));
knob(panel,pk('position',{x:1259,y:700.2,r:R_MID,min:0,max:1,step:.001,label:'POSITION',fmt:pct}));
knob(panel,pk('space',{x:1480,y:700.2,r:R_MID,min:0,max:1,step:.001,label:'SPACE',fmt:v=>v<.05?'dry':v>.95?'frozen':pct(v)}));
const TRIMN=['BOW TIMBRE','FLOW','BLOW TIMBRE','MALLET','STRIKE TIMBRE','DAMPING','GEOMETRY','POSITION','BRIGHTNESS','SPACE'];
TRIMX.forEach((x,i)=>{const k=knob(panel,{x,y:885.7,r:R_TRIM,min:-1,max:1,step:.01,label:TRIMN[i]+' LFO',def:0,
  get:()=>P.trims[i],set:v=>{P.trims[i]=v;sendTrims();},fmt:v=>(v>0?'+':'')+Math.round(v*100)+'%'});k.classList.add('trim');});

// PLAY button (hold), LEDs
const playHot=hot(154.8,405.7,42,'big',null,'Play (hold)');
playHot.addEventListener('pointerdown',e=>{e.preventDefault();playHot.setPointerCapture(e.pointerId);playDown();});
['pointerup','pointercancel'].forEach(t=>playHot.addEventListener(t,()=>playUp()));
const exLed=led(596.2,535.2,16),resLed=led(1259,535.2,16);

// jacks
const jr={};
[['vOct',98.8,597],['fmIn',210.7,597],['gate',98.8,741.3],['str',210.7,741.3],['blowIn',98.8,885.7],['strikeIn',210.7,885.7],['outL',98.8,1030],['outR',210.7,1030]]
  .forEach(([k,x,y])=>{const r=ring(x,y,32);r.classList.add('jack');jr[k]=r;});
const cvRings=TRIMX.map(x=>{const r=ring(x,1030,32);r.classList.add('jack');return r;});
hot(98.8,597,34,'',()=>{noteMode=false;post({t:'p',id:K.noteMode,v:0});renderAll();show('V/OCT','COARSE knob');},'Back to the COARSE knob pitch');
hot(98.8,741.3,34,'',()=>strike(),'Gate (strike)');
hot(98.8,885.7,34,'',()=>setRoute(P.route^1),'Mic excites BLOW');
hot(210.7,885.7,34,'',()=>setRoute(P.route^2),'Mic excites STRIKE');
hot(98.8,1030,34,'',()=>{P.outL=!P.outL;sendOut();save();renderAll();},'OUT L');
hot(210.7,1030,34,'',()=>{P.outR=!P.outR;sendOut();save();renderAll();},'OUT R');
function setRoute(r){P.route=r||2;sendOut();save();if(!micSrc)toggleMic();renderAll();show('MIC EXCITES',['','blow','strike','blow + strike'][P.route]);}
renders.push(()=>{
  setRing(jr.vOct,TEAL,noteMode);
  setRing(jr.blowIn,ORANGE,!!micSrc&&(P.route&1));setRing(jr.strikeIn,ORANGE,!!micSrc&&(P.route&2));
  setRing(jr.outL,'#16968c',P.outL);setRing(jr.outR,'#6a4fd6',P.outR);
});

/* ---------- side panel ---------- */
chips($('models'),MODELS.map((m,i)=>[i,m]),()=>P.easter?-1:P.model,v=>{P.easter=false;post({t:'p',id:K.easter,v:0});P.model=v;post({t:'p',id:K.model,v});save();renderAll();show('RESONATOR',MODELS[v]);});
chips($('easter'),[[true,'ON'],[false,'OFF']],()=>P.easter,v=>{P.easter=v;post({t:'p',id:K.easter,v:v?1:0});save();renderAll();show('OMINOUS',v?'ON':'OFF');});
chips($('route'),[[1,'Blow'],[2,'Strike'],[3,'Both']],()=>P.route,v=>setRoute(v));
sideKnob('VOLUME',pk('vol',{min:0,max:1,step:.01,fmt:pct,set:v=>{P.vol=v;sendOut();}}),'#16968c');
sideKnob('VELOCITY',pk('vel',{min:.05,max:1,step:.01,fmt:pct,set:v=>{P.vel=v;}}),'#6a4fd6');
sideKnob('MIC GAIN',pk('inGain',{min:0,max:4,step:.05,fmt:v=>'×'+v.toFixed(2),set:v=>{P.inGain=v;sendOut();}}),'#1fa9c2');
sideKnob('LFO RATE',pk('lfo',{min:.02,max:8,step:.01,fmt:v=>v.toFixed(2)+' Hz',set:v=>{P.lfo=v;post({t:'lfo',hz:v});}}),'#6a4fd6');
const playBtn=$('play');
playBtn.addEventListener('pointerdown',e=>{e.preventDefault();playBtn.setPointerCapture(e.pointerId);playBtn.classList.add('on');playDown();});
['pointerup','pointercancel'].forEach(t=>playBtn.addEventListener(t,()=>{playBtn.classList.remove('on');playUp();}));
$('mic').onclick=()=>toggleMic();
renders.push(()=>{$('mic').classList.toggle('on',!!micSrc);});

/* ---------- keyboard ---------- */
const kb=$('kb'),keyEls={};
const WH=[0,2,4,5,7,9,11],BK={1:0,3:1,6:3,8:4,10:5};
function buildKb(){
  kb.innerHTML='';const base=48+12*P.oct;
  for(let o=0;o<2;o++)WH.forEach(s=>{const n=base+o*12+s,k=document.createElement('div');k.className='wk';k.dataset.n=n;if(s===0)k.innerHTML='<span>'+nn(n)+'</span>';kb.appendChild(k);keyEls[n]=k;});
  const top=base+24,k=document.createElement('div');k.className='wk';k.dataset.n=top;k.innerHTML='<span>'+nn(top)+'</span>';kb.appendChild(k);keyEls[top]=k;
  for(let o=0;o<2;o++)Object.entries(BK).forEach(([s,i])=>{const n=base+o*12+ +s,k=document.createElement('div');k.className='bk';k.dataset.n=n;k.style.left='calc('+((o*7+i+1)/15*100)+'% - 3.1%)';kb.appendChild(k);keyEls[n]=k;});
  $('octV').textContent=(P.oct>0?'+':'')+P.oct;
}
const ptrNote={};
kb.addEventListener('pointerdown',e=>{const k=e.target.closest('[data-n]');if(!k)return;e.preventDefault();kb.setPointerCapture(e.pointerId);const n=+k.dataset.n;ptrNote[e.pointerId]=n;k.classList.add('dn');noteOn(n);});
const kbUp=e=>{const n=ptrNote[e.pointerId];if(n==null)return;delete ptrNote[e.pointerId];if(keyEls[n])keyEls[n].classList.remove('dn');noteOff(n);};
kb.addEventListener('pointerup',kbUp);kb.addEventListener('pointercancel',kbUp);
$('octDn').onclick=()=>{P.oct=Math.max(-3,P.oct-1);save();buildKb();};
$('octUp').onclick=()=>{P.oct=Math.min(3,P.oct+1);save();buildKb();};
const KEYMAP={KeyA:0,KeyW:1,KeyS:2,KeyE:3,KeyD:4,KeyF:5,KeyT:6,KeyG:7,KeyY:8,KeyH:9,KeyU:10,KeyJ:11,KeyK:12,KeyO:13,KeyL:14,KeyP:15,Semicolon:16};
const keyNote={};
addEventListener('keydown',e=>{
  if(e.repeat||e.metaKey||e.ctrlKey||e.altKey||e.target.tagName==='SELECT')return;
  if(e.code==='Space'){e.preventDefault();playBtn.classList.add('on');playDown();return;}
  if(e.code==='KeyZ'){P.oct=Math.max(-3,P.oct-1);save();buildKb();return;}
  if(e.code==='KeyX'){P.oct=Math.min(3,P.oct+1);save();buildKb();return;}
  if(e.code in KEYMAP){const n=60+12*P.oct+KEYMAP[e.code];keyNote[e.code]=n;if(keyEls[n])keyEls[n].classList.add('dn');noteOn(n);}
});
addEventListener('keyup',e=>{
  if(e.code==='Space'){playBtn.classList.remove('on');playUp();return;}
  const n=keyNote[e.code];if(n==null)return;delete keyNote[e.code];if(keyEls[n])keyEls[n].classList.remove('dn');noteOff(n);
});

/* ---------- scope + LEDs ---------- */
const sc=$('scope'),sctx=sc.getContext('2d');let buf=null;
function fitViz(){const r=devicePixelRatio||1;sc.width=sc.clientWidth*r;sc.height=sc.clientHeight*r;}
addEventListener('resize',fitViz);fitViz();
function frame(){
  const W=sc.width,H=sc.height;sctx.clearRect(0,0,W,H);
  if(analyser){if(!buf)buf=new Float32Array(analyser.fftSize);analyser.getFloatTimeDomainData(buf);
    let z=0;for(let i=1;i<buf.length/2;i++)if(buf[i-1]<0&&buf[i]>=0){z=i;break;}
    sctx.strokeStyle='#6a4fd6';sctx.lineWidth=1.6*(devicePixelRatio||1);sctx.beginPath();
    const N=Math.min(1024,buf.length-z);for(let i=0;i<N;i++){const x=i/N*W,y=H/2-buf[z+i]*H*.45;i?sctx.lineTo(x,y):sctx.moveTo(x,y);}sctx.stroke();}
  setLed(exLed,GREEN,Math.min(1,exLevel*1.6));setLed(resLed,RED,Math.min(1,resLevel*1.6));
  $('exL').textContent=Math.round(exLevel*100);$('reL').textContent=Math.round(resLevel*100);
  playHot.classList.toggle('on',gateOn);
  cvRings.forEach((r,i)=>{const d=P.trims[i];r.style.setProperty('--c',d>=0?'#5ef2c8':'#ff8fd1');r.style.opacity=Math.abs(d)*(0.35+0.65*(lfoVal*Math.sign(d||1)*.5+.5));});
  jr.fmIn.style.setProperty('--c',P.fmAmt>=0?'#5ef2c8':'#ff8fd1');jr.fmIn.style.opacity=Math.abs(P.fmAmt)*(0.35+0.65*(lfoVal*.5+.5));
  requestAnimationFrame(frame);
}
buildKb();renderAll();idleRead();requestAnimationFrame(frame);
})();
