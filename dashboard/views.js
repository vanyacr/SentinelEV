import {flags,rejected,same,clock,sensors} from './recording.js';
export const el=id=>document.getElementById(id);
export const escapeText=text=>String(text).replace(/[&<>"']/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;',"'":'&#39;'}[c]));
const icons={
 dial:'M3 18a10 10 0 1 1 18 0H3 M12 14l5-6 M6 12h1m-1-4 1 1m5-4v1',
 chip:'M5 5h14v14H5z M9 9h6v6H9z M9 2v3m6-3v3m6 4h-2m2 6h-2M9 19v3m6-3v3M3 9h2m-2 6h2',
 chart:'M3 3v17h18M6 15l5-6 4 3 6-8',
 list:'M4 3h16v18H4z M8 8l1 1 2-2m2 1h4M8 13l1 1 2-2m2 1h4M8 17h9',
 present:'M3 4h18v13H3zM12 17v4m-5 0h10M10 8l5 2-5 3z',
 full:'M9 4H4v5m11-5h5v5M4 15v5h5m11-5v5h-5',
 edit:'M14 5l5 5M4 16 17 3l4 4L8 20l-5 1z',
 bolt:'M14 2 4 14h7l-1 8 10-13h-7z',
 map:'M3 5l6-2 6 2 6-2v16l-6 2-6-2-6 2zM9 3v16m6-14v16',
 radar:'M12 12l8-8m-2 1a9 9 0 1 0 3 6m-6-3a5 5 0 1 0 2 4M12 12h.1',
 reset:'M4 5v6h6m-6 0a8 8 0 1 1 2 7',
 play:'M7 4l13 8-13 8z',pause:'M6 5h4v14H6zM14 5h4v14h-4z',
 save:'M12 3v12m-5-5 5 5 5-5M4 16v5h16v-5',
 battery:'M2 6h17v12H2zM22 10v4M6 10v4m4-4v4m4-4v4',
 guard:'M12 2 3 5v6q0 7 9 11 9-4 9-11V5zM8 11l3 3 5-5',
 alert:'M12 3 2 21h20zM12 9v5m0 3v.1',
 radio:'M5 5a10 10 0 0 0 0 14M8 8a6 6 0 0 0 0 8m11-11a10 10 0 0 1 0 14m-3-11a6 6 0 0 1 0 8m-4-4v.1',
 driver:'M3 12a9 9 0 1 0 18 0 9 9 0 1 0-18 0M3 11h18M12 11v10m-4-10 4 5 4-5',
 music:'M10 17V5l10-2v12M10 17a3 3 0 1 1-3-3h3m10 1a3 3 0 1 1-3-3h3',
 temp:'M10 14V5a3 3 0 0 1 6 0v9a5 5 0 1 1-6 0M13 17v-6M4 6h2m-2 5h2',
 shield:'M12 2 3 5v6q0 7 9 11 9-4 9-11V5zM12 7v6m0 3v.1'
};
export const icon=name=>`<svg aria-hidden="true" class="ico" viewBox="0 0 24 24"><path d="${icons[name]}"/></svg>`;
const fmt=(n,u='',p=1)=>Number.isFinite(n)?n.toFixed(p)+u:'—';
const reading=(label,value,unit='',cls='')=>`<div><small>${label}</small><strong class="${cls}">${value} <small>${unit}</small></strong></div>`;
const row=(label,value,cls='')=>`<div class="metric"><span>${label}</span><b class="${cls}">${value}</b></div>`;
const panel=(i,title,content)=>`<article><h2>${icon(i)}${title}</h2>${content}</article>`;
const badge=(id,label,cls)=>{el(id).textContent=label;el(id).className='badge '+cls};
const color=f=>f.flags&(flags.battery|flags.stale|flags.obstacle)?'danger':f.flags?'warn':'good';
const music=f=>!f.music?'Off':f.muted?'Muted':'On';
const temps=(f,key)=>f.sensors[key]?.fresh?fmt(f.sensors[key].value,' °C'):f.sensors[key]?'Stale':'—';
const dots=(items)=>items.map(([label,c])=>`<span style="--paint:${c}">${label}</span>`).join('');
const point=(v,r)=>{
    const a=(140+260*v/120)*Math.PI/180;
    return [170+r*Math.cos(a),156+r*Math.sin(a)];
};
const arc=r=>`M${point(0,r)} A${r} ${r} 0 1 1 ${point(120,r)}`;

export function instruments(){
    let ticks='';
    for(let i=0;i<=120;i+=2){
        const major=i%20===0;
        ticks+=`<path d="M${point(i,122)} L${point(i,major?108:115)}" stroke="${i>80?'#c28551':major?'#aeddf7':'#516e8c'}" stroke-width="${major?2:1.4}"/>`;
        if(major) {
            const [x,y]=point(i,94);
            ticks+=`<text class="tick" x="${x}" y="${y+4}">${i}</text>`;
        }
    }
    el('dial').innerHTML=`<defs>
        <linearGradient id="blue"><stop stop-color="#3077ff"/><stop offset=".65" stop-color="#21d6ff"/><stop offset="1" stop-color="#64f6ff"/></linearGradient>
        </defs><path d="${arc(148)}" fill="none" stroke="#284256" stroke-width="1"/>
        <path d="${arc(134)}" fill="none" stroke="#253b50" stroke-width="11" stroke-linecap="round"/>
        <path id="arc" d="${arc(134)}" fill="none" stroke="url(#blue)" stroke-width="11" pathLength="120" stroke-linecap="round"/>
        ${ticks}<path id="targetMark" stroke="#f2f9ff" stroke-width="3" stroke-linecap="round"/>
        <text x="170" y="171" id="speed" class="num"></text>
        <text x="170" y="197" class="label">km/h</text>
        <text id="speedFlag" x="170" y="234" font-size="12" font-weight="650" letter-spacing="1.6"></text>`;
    el('map').innerHTML=`<defs>
      <pattern id="hatch" width="7" height="7" patternUnits="userSpaceOnUse" patternTransform="rotate(45)"><rect width="7" height="7" fill="#0a111a"/><path d="M0 0V7" stroke="#3b4c5b" stroke-width="2"/></pattern>
      </defs><g id="roads"></g><g id="route"></g>
      <g id="cursor"><circle r="24" fill="#29d4ff" opacity=".17"/><circle r="15" fill="#1679ef" stroke="#b8f6ff" stroke-width="2"/>
      <path d="M0 -9L8 8 0 4-8 8Z" fill="white"/></g>`;
    el('location').insertAdjacentHTML('beforebegin',`<div class="legend">${dots([['Route','#3addff'],['Visited','#697dff'],['Blocked','#516071'],['Closed','#ff6478']])}</div>`);
}

const xy=([r,c])=>[c*40+20,r*40+20];
function map(run,f) {
    const {frames,events}=run;
    const visited=frames.slice(0,f.t+1).map(x=>x.position);
    const closures=events.filter(e=>e.kind==='CLOSE'&&e.t<=f.t);
    const key=JSON.stringify([f.blocked,closures.map(e=>e.detail)]);
    if(el('roads').dataset.key!==key){
        el('roads').dataset.key=key;
        let cells='';
        for(let i=0;i<8;i++)
            cells+=`<g fill="#8296aa" font-size="12"><text x="${20+40*i}" y="-4">${i}</text><text x="-9" y="${25+40*i}">${i}</text></g>`;
        for(let r=0;r<8;r++) for(let c=0;c<8;c++){
            const p=[r,c], [x,y]=xy(p);
            const closed=closures.some(e=>e.detail==='cell=('+p+')');
            const kind=closed?'closed':f.blocked.some(b=>same(p,b))?'block':'road';
            cells+=`<rect class="${kind}" x="${x-18}" y="${y-18}" width="36" height="36" rx="5"><title>${r}, ${c} · ${kind}</title></rect>`;
            if(closed) cells+=`<path d="M${x-8} ${y-8}l16 16m0-16-16 16" stroke="#ff6a83" stroke-width="3"/>`;
        }
        el('roads').innerHTML=cells;
    }
    const line=(cells,c,d='')=>`<polyline points="${cells.map(xy).join(' ')}" fill="none" stroke="${c}" stroke-width="5" stroke-dasharray="${d||'none'}" stroke-linecap="round" stroke-linejoin="round"/>`;
    const [gx,gy]=xy(f.goal),[sx,sy]=xy(frames[0].position);
    const plan=[f.position,...f.path.slice(f.next)];
    el('route').innerHTML=line(visited,'#7482ff')+line(plan,'#3cdbff','8 6')+
      `<circle cx="${sx}" cy="${sy}" r="10" fill="#6b7dff"/><text x="${sx}" y="${sy+4}" font-size="12" fill="white">S</text>
      <g transform="translate(${gx},${gy})"><path d="M-7 11V-11h16v12H-7" stroke="#55e9b0" fill="#1a524d" stroke-width="2"/><path d="M-6-10h7v5h-7zm7 5h7v5h-7z" fill="#7bffbc"/></g>`;
    const [x,y]=xy(f.position);
    el('cursor').style.transition = Math.abs(Number(el('cursor').dataset.tick)-f.t)===1?'':'none';
    el('cursor').dataset.tick=f.t;
    el('cursor').style.transform=`translate(${x}px,${y}px)`;
    const here=same(f.goal,f.position);
    badge('mapStatus',!f.path.length?'No path':here?'Arrived':closures.length?'Rerouted':'A* route',!f.path.length?'danger':closures.length?'warn':'info');
    const pos= same(f.position,frames[0].position)?'Start':'Cell';
    el('location').innerHTML=`<div class="split">${pos} (${f.position}) → (${f.goal})<b>${f.path.length?plan.length-1+' steps left':'Unreachable'}</b></div>
        <div class="split"><span>GPS</span><b>${f.lat.toFixed(4)}° N &nbsp; ${f.lon.toFixed(4)}° E</b></div>`;
}

function priority(f){
    const order=[
        ['battery','Battery fault',16,'battery fault','danger'],
        ['radar','Obstacle',4,'obstacle TTC below 2 s','danger'],
        ['radio','V2V',8,'V2V cap 20','warn'],
        ['bolt','Low SOC',2,'low SOC cap 30','warn'],
        ['driver','Driver',0,'driver request','info']
    ];
    if(f.flags&32) order.splice(1,0,['alert','Watchdog',32,'stale input','danger']);
    const chain=order.map(([symbol,title,flag,reason,paint])=>{
        const winner=f.reason===reason||(!flag&&f.reason==='zero request');
        const active=flag?f.flags&flag:f.request>0;
        const status=winner?'Selected':active?'Active':'Inactive';
        return `<div class="${winner?'winner '+paint:active?'active '+(flag?paint:'info'):''}" title="${status}" aria-label="${title}: ${status}">${icon(symbol)}${title}${winner?' ✓':''}</div>`;
    }).join('<span>›</span>');
    el('priority').className=color(f)==='danger'?'urgent':'';
    el('priority').innerHTML=`<div class="why"><h2>${icon('guard')}Safety priority</h2><strong class="${color(f)}">${escapeText(f.reason)}</strong></div><div class="chain">${chain}</div>`;
}

export function cockpit(run,f) {
    const overspeed=f.flags&flags.speed, low=f.flags&flags.low, hot=f.flags&flags.battery;
    badge('state',f.state,color(f));
    el('speed').textContent=f.actual.toFixed(1);
    el('speed').style.fontSize=f.actual>=100?'54px':'65px';
    el('arc').setAttribute('stroke-dasharray',Math.min(120,f.actual)+' 121');
    el('arc').setAttribute('stroke',overspeed?'#ffb553':'url(#blue)');
    el('targetMark').setAttribute('d',`M${point(Math.min(120,f.target),126)}L${point(Math.min(120,f.target),146)}`);
    el('speedFlag').textContent=overspeed?'OVERSPEED':f.state==='BRAKE'?'BRAKING':f.state==='STOPPED'?'STOPPED':'ACTUAL SPEED';
    el('speedFlag').setAttribute('fill',overspeed?'#ffbb5a':color(f)==='danger'?'#ff6478':'#92aabd');
    el('speeds').innerHTML=reading('Requested',f.request,'km/h')+reading('Target',f.target,'km/h','info')+reading('PWM',fmt(f.pwm),'%');
    el('charge').innerHTML=`<div class="row">${icon('battery')} ${hot?'Battery shutdown':low?'Low battery':'Battery charge'}
        <strong class="${hot?'danger':low?'warn':'good'}">${fmt(f.soc)}%</strong></div>
        <div class="bar"><div class="${hot?'danger':low?'warn':'good'}" style="width:${f.soc}%"></div></div>
        <div class="split"><span>Initial ${run.frames[0].soc}%</span><span>Battery ${temps(f,'battery')}</span></div>`;
    const stale=!f.sensors.lidar?.fresh, obstacle=f.present&&!stale;
    const brake=f.state==='BRAKE';
    badge('detection',stale?'Range stale':obstacle?'Obstacle':'Path clear',stale?'warn':obstacle?'danger':'good');
    el('scene').className=obstacle?'alert':'';
    const warning=hot?'BATTERY SHUTDOWN':f.flags&32?'WATCHDOG STOP':brake?'EMERGENCY BRAKING':'';
    el('hazard').hidden=!obstacle&&!warning;
    el('hazard').textContent=[warning,obstacle?fmt(f.fused,' m',2):''].filter(Boolean).join(' · ');
    const range=k=>obstacle?fmt(f.sensors[k]?.value,'',2):'—';
    el('adas').innerHTML=`<div class="readings">${reading('LiDAR',range('lidar'),'m')+reading('Camera',range('camera'),'m')+
        reading('Fused',fmt(f.fused,'',2),'m')+reading('TTC',fmt(f.ttc,'',f.ttc!==null&&f.ttc<2&&f.ttc>1.99?4:2),'s',brake?'danger':'')}</div>
        <div class="split"><span class="row">${icon('radar')}Closing ${obstacle?fmt(f.sensors.closing?.value,' m/s'):'—'}</span>
        <span class="row ${brake?'danger':''}">${icon('alert')}Brake ${brake?'on':'off'}</span>
        <span class="row">${icon('music')}${music(f)}</span></div>`;
    priority(f);
    map(run,f);
}

const temperatureKeys=['coolant','battery'];
const canKeys=['unknown','length','checksum','flood','value'];
const stateNames=['STOPPED','SLOW','CRUISE','BRAKE'];
const stateColors=['#99aabe','#ffbf5c','#37d6ff','#ff687e'];
export function systems(run,f){
    const c=f.can, flags=f.flags;
    const past=run.events.filter(e=>e.t<=f.t);
    const history=kinds=>'<div class="history">'+(past.filter(e=>kinds.includes(e.kind)).reverse().map(e=>
        row(clock(e.t),escapeText(e.title+' · '+e.detail),e.type)).join('')||'<p>No events yet</p>')+'</div>';
    const watch=sensors.map(key=>{
        const s=f.sensors[key];
        return row(key[0].toUpperCase()+key.slice(1),!s?'Unavailable':!s.fresh?`Stale · ${f.t-s.tick} s`:s.tick===f.t?'Fresh':`Held · ${f.t-s.tick} s`,
            s?.fresh?(s.tick===f.t?'good':'warn'):'danger');
    }).join('');
    const obd=run.obd && run.obd.t<=f.t?run.obd:null;
    el('systems').innerHTML='<div class="grid">'+
      panel('battery','Battery management',
        row('Charge',fmt(f.soc,'%',2),flags&2?'warn':'good')+
        row('Initial SOC',run.frames[0].soc+'%')+row('Consumed',fmt(f.used,' pts',4))+
        row('Regenerated',fmt(f.recovered,' pts',4),'good')+
        row('Battery temperature',temps(f,'battery'))+
        row('Low charge flag',flags&2?'Active':'Off',flags&2?'warn':'')+
        row('Selected decision',escapeText(f.reason),color(f)))+
      panel('temp','Thermal management',
        row('Coolant',temps(f,'coolant'))+row('Battery',temps(f,'battery'))+
        row('Cooling fan',f.fan?'ON':'OFF',f.fan?'warn':'')+
        row('Battery shutdown',flags&16?'Latched':'Inactive',flags&16?'danger':'')+
        '<p>Fan on ≥90 °C · off ≤80 °C<br>Battery latch above 60 °C</p>'+history(['FAN']))+
      panel('guard','Sensor watchdog',row('Inhibit',flags&32?'STOPPED':'Inactive',flags&32?'danger':'good')+watch+
        '<small>Held = missing refresh. Stale at age 3 s.</small>')+
      panel('shield','CAN protection',row('Received',c.accepted+rejected(f))+row('Accepted',c.accepted,'good')+
        row('Rejected',rejected(f),rejected(f)?'warn':'')+
        canKeys.map((key,i)=>row(['Unknown ID','Bad length','Bad XOR','Flood','Invalid value'][i],c[key])).join('')+
        history(['REJECT']))+
      panel('radio','V2V · UDP loopback',
        row('Transport','Recorded batch completed')+row('BRAKE activation ticks',past.filter(e=>e.kind==='V2V').length)+
        row('V2V warning',flags&8?'Active':'Off',flags&8?'warn':'')+row('Exclusive expiry',f.until?f.until+' s':'—')+
        row('Winning decision',escapeText(f.reason))+row('Target',f.target+' km/h')+history(['V2V']))+
      panel('chip','Diagnostics & OBD',
        row('Active DTCs',escapeText(f.dtcs.join(', ')||'None'),f.dtcs.length?'danger':'good')+
        (f.dtcs.includes('P0A7E')?'<p class="danger">P0A7E · Battery overtemperature</p>':'')+
        row('Drive state',f.state)+history(['DTC','CLEAR'])+
        (obd?`<p>OBD · ${clock(obd.t)}</p>${obd.answers.map(a=>`<div>${escapeText(a)}</div>`).join('')}`:'<p>No OBD query yet</p>'))+
      '</div>';
}

const plots=[
 ['Speed · km/h',[['Actual',f=>f.actual],['Target',f=>f.target]]],
 ['State of charge · %',[['SOC',f=>f.soc]],100],
 ['Motor duty · %',[['PWM',f=>f.pwm]],100],
 ['Temperatures · °C',temperatureKeys.map(k=>[k==='coolant'?'Coolant':'Battery',f=>f.sensors[k]?.fresh?f.sensors[k].value:null])],
 ['Obstacle · m / s',[['Fused distance (m)',f=>f.fused],['TTC (s)',f=>f.ttc]]],
 ['CAN · cumulative frames',[['Accepted',f=>f.can.accepted],['Rejected',rejected]]],
 ['State transitions',[]]
];
const palette=['#41dafa','#ffbb5a'];
export function buildCharts(run,seek){
    el('analytics').innerHTML=plots.map(([title,series])=>`<article class="chart">
        <h2>${title}</h2><div class="legend">${dots(series.length?series.map(([name],i)=>[name,palette[i]]):stateNames.map((k,i)=>[k,stateColors[i]]))}</div>
        <canvas tabindex="0" aria-label="${title}. Hover to inspect, click to seek."></canvas><output hidden></output></article>`).join('');
    document.querySelectorAll('canvas').forEach((canvas,index)=>{
        const box=canvas.nextElementSibling;
        const getTick=e=>Math.max(0,Math.min(run.frames.length-1,Math.round((e.clientX-canvas.getBoundingClientRect().left-46)/(canvas.clientWidth-62)*(run.frames.length-1))));
        canvas.onfocus=()=>{
            const t=Number(el('seek').value);
            box.textContent=clock(t)+' '+(seriesText(run.frames[t]));
            box.hidden=false;
        };
        const seriesText=f=>plots[index][1].map(([label,get])=>label+' '+fmt(get(f),'',index===5?0:4)).join('\n')||f.state;
        canvas.onblur=()=>box.hidden=true;
        canvas.onkeydown=e=>{
            if(!['ArrowLeft','ArrowRight'].includes(e.key))return;
            e.preventDefault();e.stopPropagation();
            seek(Number(el('seek').value)+(e.key==='ArrowLeft'?-1:1));
            canvas.onfocus();
        };
        canvas.onpointermove=e=>{
            const t=getTick(e),f=run.frames[t],series=plots[index][1];
            box.textContent=clock(t)+'\n'+(series.length?series.map(([name,get])=>name+'   '+fmt(get(f),'',index===5?0:4)).join('\n'):f.state);
            box.hidden=false;
            box.style.left=Math.max(10,Math.min(canvas.parentElement.clientWidth-box.offsetWidth-10,e.offsetX+25))+'px';
        };
        canvas.onpointerleave=()=>box.hidden=true;
        canvas.onclick=e=>seek(getTick(e));
    });
}
export function charts({frames},f){
    document.querySelectorAll('canvas').forEach((canvas,index)=>{
        const [,series,limit]=plots[index], values=series.flatMap(([,get])=>frames.map(get)).filter(Number.isFinite);
        const min=series.length?Math.min(0,...values):0;
        const max=limit||(series.length?Math.max(1,Math.ceil(Math.max(...values)*1.07)):3);
        const dpr=window.devicePixelRatio||1,w=canvas.clientWidth,h=canvas.clientHeight;
        canvas.width=w*dpr; canvas.height=h*dpr;
        const ctx=canvas.getContext('2d');
        ctx.scale(dpr,dpr);
        const X=t=>46+(w-62)*t/f.end, Y=v=>h-26-(h-43)*(v-min)/(max-min);
        ctx.font='11px sans-serif'; ctx.textBaseline='middle';
        for(let i=0;i<=3;i++){
            const v=min+(max-min)*i/3;
            ctx.fillStyle='#233343';ctx.fillRect(46,Y(v),w-62,1);
            ctx.fillStyle='#9aaec4';
            ctx.fillText(series.length?String(+v.toFixed(1)):stateNames[i],1,Y(v));
        }
        for(let i=0;i<=f.end;i+=10) ctx.fillText(i+'s',X(i)-6,h-8);
        for(let phase=0;phase<2;phase++){
            ctx.globalAlpha=phase?1:.26;
            const points=phase?frames.slice(0,f.t+1):frames;
            series.forEach(([,get],j)=>{
                ctx.strokeStyle=ctx.fillStyle=palette[j]; ctx.lineWidth=2;
                ctx.beginPath();
                let gap=true;
                for(const point of points){
                    const v=get(point);
                    if(!Number.isFinite(v)){gap=true;continue;}
                    if(gap) ctx.moveTo(X(point.t),Y(v));
                    else ctx.lineTo(X(point.t),Y(v));
                    ctx.fillRect(X(point.t)-1.35,Y(v)-1.35,2.7,2.7);
                    gap=false;
                }
                ctx.stroke();
            });
            if(!series.length) for(const point of points){
                const i=stateNames.indexOf(point.state);
                ctx.fillStyle=stateColors[i];
                ctx.fillRect(X(point.t),Y(i)-5,point.t===f.end?3:X(1)-X(0)+.2,10);
            }
        }
        ctx.fillStyle='#dffaff';
        ctx.fillRect(X(f.t),9,1,h-30);
        if(!values.length&&series.length) ctx.fillText('No valid measurements',58,70);
    });
}

export function summary(run){
    const frames=run.frames,last=frames.at(-1);
    const intervals=frames.slice(1);
    const states=stateNames.map(s=>row(s,intervals.filter(f=>f.state===s).length+' s')).join('');
    const stats=row('Duration',last.t+' s')+row('Peak speed',fmt(Math.max(...frames.map(f=>f.actual)),' km/h',2))+
        row('Mean speed',fmt(intervals.reduce((s,f)=>s+f.actual,0)/intervals.length,' km/h',2))+
        row('Final SOC',fmt(last.soc,'%',2))+row('Used',fmt(last.used,' pts',4))+row('Recovered',fmt(last.recovered,' pts',4))+
        row('CAN accepted',last.can.accepted)+row('CAN rejected',rejected(last))+
        row('Replans',run.events.filter(e=>e.kind==='PLAN'&&e.t>0).length)+row('Final cell','('+last.position+')')+
        row('Travel',same(last.position,last.goal)?'Arrived':'Incomplete',same(last.position,last.goal)?'good':'warn');
    return `<article class="summary"><h2>${icon('chart')}Full recording · ${escapeText(run.name)}</h2>
        <div class="grid">${stats}${states}</div><small>State durations count elapsed intervals (ticks 1–${last.t}). Tick 0 is an initial observation. Energy changes are SOC percentage points.</small></article>`;
}

export function review(run,results,reference){
    el('review').innerHTML=summary(run)+`<article>
        <div class="split"><h2>${icon('list')}${reference?'Reference scenarios':'Current recording'} · evidence</h2>
        <button id="verify">${reference?'View current evidence':'Run reference checks'}</button></div>
        <p>${reference?'Default drive, low battery at 21%, and sensor failure.':'Only this recording is evaluated.'}
        PASS applies to the stated observations. These checks do not award marks.</p>
        ${results.map(([code,name,goal,ok,evidence])=>`<div class="check"><b class="cyan">${code}</b>
        <div><b>${name}</b><small>${goal}</small></div><small class="evidence">${escapeText(evidence)}</small>
        <b class="badge ${ok?'good':'muted'}">${ok?'PASS':'NOT VERIFIED'}</b></div>`).join('')}</article>`;
}
