'use strict';
const $ = id => document.getElementById(id);
const paths={
 wheel:'M12 2a10 10 0 1 0 .01 0 M2 10h20M12 22v-8M4 11l8 4 8-4',
 screen:'M3 4h18v13H3z M12 17v4m-4 0h8 M7 13l4-4 3 2 3-3',
 sliders:'M3 7h3m4 0h11M3 17h11m4 0h3M6 5h4v4H6zM14 15h4v4h-4z',
 expand:'M4 9V4h5m6 0h5v5M4 15v5h5m6 0h5v-5',
 music:'M9 17V5l11-2v12M9 17a3 3 0 1 1-6 0 3 3 0 1 1 6 0M20 15a3 3 0 1 1-6 0 3 3 0 1 1 6 0',
 target:'M12 3a9 9 0 1 0 .01 0 M12 8a4 4 0 1 0 .01 0 M12 1v4m0 14v4M1 12h4m14 0h4',
 pulse:'M1 12h6l3-9 4 18 3-9h6', battery:'M2 6h17v12H2z M22 10v4 M6 10v4m4-4v4m4-4v4',
 bolt:'M13 2 4 14h7l-1 8 10-13h-8Z', map:'M2 6l7-3 6 3 7-3v15l-7 3-6-3-7 3zM9 3v15m6-12v15',
 chart:'M3 3v17h18M6 14l5-6 4 4 6-7', cpu:'M5 5h14v14H5z M9 9h6v6H9z M9 2v3m6-3v3M9 19v3m6-3v3M2 9h3m-3 6h3m14-6h3m-3 6h3',
 log:'M8 6h13M8 12h13M8 18h13M3 6h.5M3 12h.5M3 18h.5',
 restart:'M3 10a9 9 0 1 1 2 8M3 4v6h6',next:'M5 5l10 7-10 7zM19 5v14',
 play:'M7 4l12 8-12 8z',pause:'M6 5h3v14H6zM15 5h3v14h-3z',
 temp:'M9 14V5a3 3 0 0 1 6 0v9a5 5 0 1 1-6 0M12 10v8',
 fan:'M12 10C1 6 17-4 14 9M14 12c4-11 14 5 1 2M12 14C23 18 7 28 10 15M10 12C6 23-4 7 9 10M12 10a2 2 0 1 0 .01 0',
 shield:'M12 2l9 4v6q-1 7-9 10-8-3-9-10V6zM8 12l3 3 5-6',
 radar:'M12 3a9 9 0 1 0 9 9M12 7a5 5 0 1 0 5 5M12 12l9-9'
};
const icon = name => `<svg viewBox="0 0 24 24" fill="${['play','pause'].includes(name)?'currentColor':'none'}" stroke="currentColor" stroke-width="1.75" stroke-linejoin="round" stroke-linecap="round" aria-hidden="true"><path d="${paths[name]}"/></svg>`;
document.querySelectorAll('[data-i]').forEach(i=>i.innerHTML=icon(i.dataset.i));
const time = t => (t>=60?'01:':'00:')+String(t%60).padStart(2,'0');
const put = (id,s) => $(id).textContent=s;
const tone = color => 'var(--'+color+')';
const point=(n,r)=>{
  const a=(140+n*260/120)*Math.PI/180;
  return [150+r*Math.cos(a),144+r*Math.sin(a)];
};
const arc = (id,r,color,w) => `<path id="${id}" d="M${point(0,r)}A${r} ${r} 0 1 1 ${point(120,r)}" pathLength="120" fill="none" stroke="${color}" stroke-width="${w}" stroke-linecap="round"/>`;
$('dial').innerHTML=arc('base',125,'#24394d',9)+arc('needle',125,'var(--cyan)',9)+
 Array.from({length:61},(_,i)=>{
   const n=i*2, [x,y]=point(n,88);
   return `<path d="M${point(n,113)}L${point(n,i%5?109:104)}" stroke="${i%5?'#47657d':'#92a9bf'}" stroke-width="1.5"/>`+
    (i%10?'':`<text x="${x}" y="${y+5}" fill="#aec3d7" font-size="13" text-anchor="middle">${n}</text>`);
 }).join('')+'<circle id="dot" r="6" fill="#dbfbff"/>';
function drawMap(d){
  const x=i=>31+(i%8)*28, y=i=>15+Math.floor(i/8)*28;
  let svg='';
  for(let i=0;i<64;i++){
    const closed=d.closures.includes(i);
    const color=closed?'#a34250':d.grid[i]==='#'?'#425268':'#1d2b3d';
    svg+=`<rect x="${x(i)-12}" y="${y(i)-12}" width="24" height="24" rx="4" fill="${color}"/>`;
    if(closed)svg+=`<path d="M${x(i)-5} ${y(i)-5}l10 10m0-10-10 10" stroke="white" stroke-width="2"/>`;
  }
  if(d.path.length)svg+=`<polyline points="${d.path.map(i=>x(i)+','+y(i)).join(' ')}" stroke="var(--cyan)" stroke-dasharray="5 5" stroke-width="2.7" stroke-linecap="round" stroke-linejoin="round" fill="none"/>`;
  if(!d.closures.includes(63))svg+='<path d="M222 217v-17h12l-3 4 3 4h-12" fill="var(--green)" stroke="var(--green)" stroke-width="2"/>';
  $('map').innerHTML=svg+`<g transform="translate(${x(d.cell)} ${y(d.cell)})"><circle r="12" fill="#3eddf945"/><circle r="7" fill="var(--cyan)" stroke="#ddfdff" stroke-width="2"/></g>`;
  put('routeStatus',d.cell===63?'Arrived':!d.path.length?'No path':d.t===70?'Travel incomplete':'A*  ·  '+(d.path.length-1)+' steps left');
  const r=Math.floor(d.cell/8),c=d.cell%8;
  put('location',`Cell (${r}, ${c})   ·   ${(12.934+.0005*r).toFixed(4)}° N   ${(77.534+.0005*c).toFixed(4)}° E`);
}
let frames, tick=0, mode='drive', playing=false, timer, startTime, startTick, stops;
function drawChart(){
  const x=t=>35+410*t/70, y=n=>130-1.15*n;
  let s='<g font-size="11" fill="#90a6bd">';
  for(let n=0;n<=100;n+=25)s+=`<text x="3" y="${y(n)+4}">${n}</text><path d="M35 ${y(n)}h410" stroke="#293848" stroke-dasharray="3 4"/>`;
  for(let t=0;t<=70;t+=10)s+=`<text x="${x(t)}" y="151" text-anchor="middle">${t}s</text>`;
  s+='</g>';
  for(const [key,color] of [['actual','cyan'],['soc','green']]){
    // A faint dashed preview shows the rest of the recorded trace.
    s+='<polyline points="'+frames.slice(tick).map(d=>[x(d.t),y(d[key])]).join(' ')+'" fill="none" stroke="'+tone(color)+'" stroke-width="1.6" opacity=".36" stroke-dasharray="4 4"/>';
    const pts=frames.slice(0,tick+1).map(d=>[x(d.t),y(d[key])]);
    const [a,b]=pts.at(-1);
    s+=`<polyline points="${pts.join(' ')}" fill="none" stroke="${tone(color)}" stroke-width="2.5" stroke-linejoin="round"/><circle cx="${a}" cy="${b}" fill="${tone(color)}" r="4"/>`;
  }
  $('chart').innerHTML=s;
}
function logRows(id,list){
  $(id).replaceChildren(...list.map(item=>{
    const b=document.createElement('button');
    b.className='event row';
    b.innerHTML=`<time>${time(item.t)}</time><u style="background:${tone(item.color)}"></u><span></span>`;
    b.lastChild.textContent=item.label;
    b.onclick=()=>{$('log').close(); seek(item.t)};
    return b;
  }));
}
function systems(d){
  const rows=[
    ['temp','Coolant',d.cool+' °C',d.cool>=90?'amber':'text'],
    ['battery','Battery temp',d.temp+' °C',d.temp>60?'red':'text'],
    ['fan','Cooling fan',d.fan?'On':'Off',d.fan?'cyan':'muted'],
    ['shield','CAN security',d.rejects?d.rejects+' rejected':'Clear',d.rejects?'amber':'green'],
    ['radar','Watchdog',d.flags&32?'Stale input':'Healthy',d.flags&32?'red':'green']
  ];
  $('systems').innerHTML=rows.map(([i,label,value,col])=>`<div class="row"><i>${icon(i)}</i>${label}<b style="color:${tone(col)}">${value}</b></div>`).join('');
}
function display(){
  const d=frames[tick];
  const color=tone({CRUISE:'cyan',SLOW:'amber',BRAKE:'red',STOPPED:'red'}[d.state]);
  put('speed',Math.round(d.actual));
  $('speed').title=d.actual.toFixed(2)+' km/h';
  $('needle').setAttribute('stroke-dasharray',d.actual+' 121');
  $('needle').setAttribute('stroke',color);
  const [cx,cy]=point(d.actual,125);
  $('dot').setAttribute('cx',cx); $('dot').setAttribute('cy',cy);
  put('state',d.state); $('state').style.setProperty('--tone',color);
  put('target',d.target); put('pwm',d.pwm.toFixed(1));put('soc',d.soc.toFixed(1));
  $('charge').style.width=d.soc+'%';
  $('charge').style.background=tone(d.soc<20?'amber':'green');
  put('regen',frames.slice(0,tick+1).reduce((n,f)=>n+Math.max(0,f.delta),0).toFixed(2));
  put('media','Music '+d.music);
  const alert=d.flags&16?'P0A7E · Battery fault':d.flags&32?'Sensor data stale':
    d.fusion?`Obstacle · ${d.fusion[0]} m · TTC ${d.fusion[1]} s`:d.flags&8?'V2V · Brake request':d.flags&2?'Low battery':d.flags&1?'Overspeed · Above 80 km/h':'';
  $('hazard').hidden=!alert;
  $('hazard').classList.toggle('caution',!(d.flags & (4|16|32)));
  put('hazard',alert);
  drawMap(d);drawChart();systems(d);
  logRows('events',d.history.slice(0,5));
  put('time',time(tick));
  $('seek').value=tick;
  $('seek').style.setProperty('--pct',tick/70*100+'%');
  $('seek').setAttribute('aria-valuetext',tick+' seconds');
  $('markers').querySelectorAll('button').forEach(b=>b.classList.toggle('past',+b.value<=tick));
  const lesson=lessons.findLast(l=>l[0]<=tick);
  put('now',mode==='present'?lesson[2]:tick===70?'Drive complete':d.reason[0].toUpperCase()+d.reason.slice(1)+'  ·  Request '+d.request+' km/h');
  $('lesson').hidden=mode!=='present';
  if(mode==='present'){
    put('mission',`Mission ${lesson[1]}  ·  ${time(lesson[0])}`);
    put('topic',lesson[2]);
    put('explain',lesson[3]+(lesson[0]===60?' '+d.obd.join(' · '):''));
  }
  controls();
}
function controls(){
  const title=playing?'Pause':tick===70?'Replay':'Play';
  $('play').innerHTML=icon(playing?'pause':tick===70?'restart':'play');
  $('play').title=title+' (Space)';
  $('play').setAttribute('aria-label',title);
  put('status',playing?'Playing':tick===70?'Complete':tick?'Paused':'Ready');
  put('continue',playing?'Pause':tick===70?'Replay':'Continue →');
}
function pause(){
  clearTimeout(timer);playing=false;controls();
}
function seek(t){
  pause();tick=Math.max(0,Math.min(70,t));display();
}
function start(){
  clearTimeout(timer);
  if(tick===70) tick=0;
  playing=true;
  startTime=performance.now();startTick=tick;
  display();schedule();
}
function schedule(){
  const due=startTime+1000*(tick+1-startTick)/Number($('rate').value);
  timer=setTimeout(()=>{
    tick++;
    if(tick===70 || (mode==='present' && stops.includes(tick)))playing=false;
    display();
    if(playing)schedule();
  },Math.max(0,due-performance.now()));
}
function loadMode(name){
  mode=name;
  document.querySelectorAll('nav button').forEach(b=>b.setAttribute('aria-pressed',b.dataset.mode===mode));
  $('choices').hidden=mode!=='cases';
  const key=mode==='cases'?$('scenario').value:'default';
  frames=decode(recordings[key]);
  put('description',cases[key][1]);
  const marks=mode==='cases'?
    frames.filter(d=>d.notices.length || d.t===cases[key][2]).map(d=>[d.t,0,d.notices[0]?.label||cases[key][0]]):lessons;
  stops=marks.map(m=>m[0]);
  $('markers').replaceChildren(...marks.filter(([t])=>t>0&&t<70).map(([t,,label])=>{
    const b=document.createElement('button');
    b.value=t;b.style.left=(100*t/70)+'%';b.title=time(t)+' · '+label;b.setAttribute('aria-label',b.title);
    b.onclick=()=>seek(t);return b;
  }));
  seek(0);
}
for(const [key,[name]] of Object.entries(cases))$('scenario').add(new Option(name,key));
$('scenario').value='low-battery';
$('scenario').onchange=()=>loadMode('cases');
$('jump').onclick=()=>seek(cases[$('scenario').value][2]);
document.querySelectorAll('nav button').forEach(b=>b.onclick=()=>loadMode(b.dataset.mode));
$('play').onclick=$('continue').onclick=()=>playing?pause():start();
$('restart').onclick=()=>seek(0);
$('next').onclick=()=>seek(stops.find(t=>t>tick)??70);
$('seek').oninput=e=>seek(+e.target.value);
$('rate').onchange=()=>{if(playing)start()};
$('allEvents').onclick=()=>{
  pause();
  const d=frames[tick];
  put('details',time(tick)+' · '+d.state+' · '+d.reason+
    '. The first active condition wins. Stale sensors inhibit driving.');
  const levels=[[32,'Watchdog'],[16,'Battery'],[4,'Obstacle'],[8,'V2V'],[2,'Low SOC'],[0,'Driver']];
  const winner=levels.findIndex(([mask])=>!mask || (mask & d.flags));
  $('priority').innerHTML=levels.map(([mask,label],i)=>
    '<span class="'+(i===winner?'selected':mask & d.flags?'active':'')+'">'+label+'</span>').join('');
  logRows('rows',d.history);
  $('log').showModal();
};
$('close').onclick=()=>$('log').close();
$('fullscreen').onclick=()=>document.fullscreenElement?document.exitFullscreen():document.documentElement.requestFullscreen();
document.addEventListener('keydown',e=>{
  if($('log').open||e.target.matches('select,input'))return;
  if(e.target.matches('button') && e.code==='Space')return;
  if(e.code==='Space'){e.preventDefault();$('play').click()}
  if(e.key==='ArrowRight')seek(tick+1);
  if(e.key==='ArrowLeft')seek(tick-1);
});
document.addEventListener('visibilitychange',()=>{if(document.hidden)pause()});
loadMode('drive');
