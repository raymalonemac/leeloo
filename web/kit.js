/* ===== shared panel + side-panel kit (Billes / Shimmers / Leeloo / Tresses) ===== */
function place(el,x,y,r){el.style.left=(x-r)/PW*100+'%';el.style.top=(y-r)/PH*100+'%';el.style.width=2*r/PW*100+'%';el.style.height=2*r/PH*100+'%';}
function hwEl(cls,x,y,r){const d=document.createElement('div');d.className=cls;place(d,x,y,r);panel.appendChild(d);return d;}
function screws(list,r){list.forEach(([x,y,a])=>{const d=document.createElement('div');d.className='knurl';d.innerHTML='<i><b></b></i>';d.style.setProperty('--a',a+'deg');place(d,x,y,r);panel.appendChild(d);});}
/* ---------- 3D knob ---------- */
function knob(host,o){
  const el=document.createElement('div');el.className='mk';
  el.innerHTML='<div class="shadow"></div><div class="rot"><div class="sk"></div><div class="slots"></div></div><div class="hl"></div><div class="cap"></div><div class="rot"><div class="ptr"></div></div>';
  if(o.px){el.style.width=el.style.height=o.px+'px';el.style.position='relative';}else place(el,o.x,o.y,o.r);
  const rots=el.querySelectorAll('.rot');
  const curF=()=>o.values?Math.max(0,o.values.indexOf(o.get()))/(o.values.length-1):clamp01((o.get()-o.min)/(o.max-o.min));
  const angle=()=>o.angles?o.angles[Math.max(0,o.values.indexOf(o.get()))]:-150+curF()*300;
  const fmt=()=>o.fmt?o.fmt(o.get()):o.get();
  const locked=()=>!!(o.locked&&o.locked());
  function render(){const a=angle();rots.forEach(r=>r.style.transform='rotate('+a+'deg)');el.classList.toggle('locked',locked());}
  function apply(f){
    f=clamp01(f);let v;
    if(o.values)v=o.values[Math.round(f*(o.values.length-1))];
    else{v=o.min+f*(o.max-o.min);if(o.step)v=Math.round(v/o.step)*o.step;v=+Math.min(o.max,Math.max(o.min,v)).toFixed(4);}
    if(v!==o.get()){o.set(v);save();renderAll();}
    show(o.label,fmt());
  }
  let y0=0,f0=0;
  el.addEventListener('pointerdown',ev=>{
    if(locked()){show(o.label,'LOCKED');return;}
    el.setPointerCapture(ev.pointerId);y0=ev.clientY;f0=curF();show(o.label,fmt());el.classList.add('grab');
    const mv=e=>apply(f0+(y0-e.clientY)/(e.shiftKey?900:(o.values?120:230)));
    const up=()=>{el.classList.remove('grab');el.removeEventListener('pointermove',mv);el.removeEventListener('pointerup',up);el.removeEventListener('pointercancel',up);};
    el.addEventListener('pointermove',mv);el.addEventListener('pointerup',up);el.addEventListener('pointercancel',up);
  });
  el.addEventListener('wheel',e=>{if(locked())return;e.preventDefault();
    if(o.values){const i=o.values.indexOf(o.get())+(e.deltaY<0?1:-1);apply(i/(o.values.length-1));}
    else apply(curF()-e.deltaY/(e.shiftKey?6000:1500));},{passive:false});
  el.addEventListener('dblclick',()=>{if(locked())return;o.set(o.def);save();renderAll();show(o.label,fmt());});
  el.addEventListener('pointerenter',()=>show(o.label,fmt()));
  host.appendChild(el);renders.push(render);return el;
}
function hot(x,y,r,cls,fn,title){const d=document.createElement('div');d.className='hot '+(cls||'');place(d,x,y,r);if(title)d.title=title;if(fn)d.addEventListener('click',fn);panel.appendChild(d);return d;}
function led(x,y,r){const d=document.createElement('div');d.className='pled';place(d,x,y,r);panel.appendChild(d);return d;}
function setLed(d,c,v){d.style.setProperty('--c',c);d.style.opacity=v;}
function ring(x,y,r){const d=document.createElement('div');d.className='ring';place(d,x,y,r);panel.appendChild(d);return d;}
function setRing(d,c,on){d.style.setProperty('--c',c);d.classList.toggle('on',!!on);}

function sideKnob(label,o,color){
  const w=document.createElement('div');w.className='sf';if(color)w.style.setProperty('--c',color);
  w.innerHTML='<div class="sfv"></div><div class="sft"><div class="sfl"></div><div class="sfth"><i></i></div></div><div class="sfn"></div>';
  w.querySelector('.sfn').textContent=label;$('sideKnobs').appendChild(w);
  const tr=w.querySelector('.sft'),fl=w.querySelector('.sfl'),th=w.querySelector('.sfth'),vl=w.querySelector('.sfv');
  const fmt=()=>o.fmt?o.fmt(o.get()):o.get();
  function render(){const f=clamp01((o.get()-o.min)/(o.max-o.min));fl.style.height=f*100+'%';th.style.bottom=f*100+'%';vl.textContent=fmt();}
  function setFrom(ev){const r=tr.getBoundingClientRect();const f=clamp01(1-(ev.clientY-r.top)/r.height);
    let v=o.min+f*(o.max-o.min);if(o.step)v=Math.round(v/o.step)*o.step;v=+Math.min(o.max,Math.max(o.min,v)).toFixed(4);
    if(v!==o.get()){o.set(v);save();renderAll();}show(label,fmt());}
  tr.addEventListener('pointerdown',ev=>{tr.setPointerCapture(ev.pointerId);tr.classList.add('grab');setFrom(ev);
    const mv=e=>setFrom(e),up=()=>{tr.classList.remove('grab');tr.removeEventListener('pointermove',mv);tr.removeEventListener('pointerup',up);tr.removeEventListener('pointercancel',up);};
    tr.addEventListener('pointermove',mv);tr.addEventListener('pointerup',up);tr.addEventListener('pointercancel',up);});
  tr.addEventListener('dblclick',()=>{o.set(o.def);save();renderAll();show(label,fmt());});
  renders.push(render);
}
function chips(host,opts,get,set){opts.forEach(([v,l])=>{const b=document.createElement('button');b.textContent=l;b.onclick=()=>set(v);host.appendChild(b);renders.push(()=>b.classList.toggle('on',get()===v));});}
const EYE='<svg viewBox="0 0 24 24"><path d="M2 12s3.6-7 10-7 10 7 10 7-3.6 7-10 7S2 12 2 12z"/><circle cx="12" cy="12" r="3"/></svg>';
const EYE_OFF='<svg viewBox="0 0 24 24"><path d="M2 12s3.6-7 10-7 10 7 10 7-3.6 7-10 7S2 12 2 12z"/><circle cx="12" cy="12" r="3"/><path d="M4 20L20 4"/></svg>';
function setSolo(on){document.body.classList.toggle('solo',on);$('hideBtn').innerHTML=on?EYE_OFF:EYE;try{localStorage.setItem(APP+'Solo',on?'1':'');}catch(e){}if(!on)setTimeout(fitViz,30);}
$('hideBtn').innerHTML=EYE;
/* panel zoom 50–200% */
let zoom=1;try{zoom=+(localStorage.getItem(APP+'Zoom')||1)||1;}catch(e){}
const zf=$('zf'),zl=zf.querySelector('.zl'),zt=zf.querySelector('.zt'),rack=document.querySelector('.rack');
function setZoom(z){zoom=Math.min(2,Math.max(.5,Math.round(z*100)/100));rack.style.setProperty('--z',zoom);
  const f=(zoom-.5)/1.5;zl.style.width=f*100+'%';zt.style.left=f*100+'%';$('zv').textContent=Math.round(zoom*100)+'%';
  try{localStorage.setItem(APP+'Zoom',zoom);}catch(e){}
  setTimeout(()=>{try{fitViz();}catch(e){}},30);}
function zFrom(ev){const r=zf.getBoundingClientRect();setZoom(.5+clamp01((ev.clientX-r.left)/r.width)*1.5);}
zf.addEventListener('pointerdown',ev=>{zf.setPointerCapture(ev.pointerId);zf.classList.add('grab');zFrom(ev);
  const mv=e=>zFrom(e),up=()=>{zf.classList.remove('grab');zf.removeEventListener('pointermove',mv);zf.removeEventListener('pointerup',up);zf.removeEventListener('pointercancel',up);};
  zf.addEventListener('pointermove',mv);zf.addEventListener('pointerup',up);zf.addEventListener('pointercancel',up);});
zf.addEventListener('dblclick',()=>setZoom(1));
zf.addEventListener('wheel',e=>{e.preventDefault();setZoom(zoom-e.deltaY/1000);},{passive:false});
$('fitBtn').onclick=()=>setZoom(1);
setZoom(zoom);
$('hideBtn').onclick=()=>setSolo(!document.body.classList.contains('solo'));
try{if(localStorage.getItem(APP+'Solo'))setSolo(true);}catch(e){}
