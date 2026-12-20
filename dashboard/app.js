import {requestRun,checks,clock} from './recording.js';
import {el,icon,escapeText,instruments,cockpit,systems,charts,buildCharts,review,summary} from './views.js';

const pages=['cockpit','systems','analytics','review'];
let run, page='cockpit', t=0, playing=false, timer, busy=false, reference=false;
const examples={
    DRIVER:['40 1','Requested km/h · music 0/1'],
    RANGE:['1 18 19 10','Present 0/1 · LiDAR m · camera m · closing m/s'],
    TEMP:['95 25','Coolant °C · battery °C'],
    CLOSE:['4 7','Row 0–7 · column 0–7'],
    UDP:['BRAKE','Literal text · only exact BRAKE activates the warning'],
    CLEAR:['1','Request fault clearance with 1'],
    DROP:['SPEED','SPEED, RANGE or TEMP · one tick per line'],
    ATTACK:['FLOOD','UNKNOWN, LENGTH, FLOOD or XOR']
};
const defaults={'low-battery':21,'combined-faults':19,priority:19,thresholds:20};
const standard=[...el('scenario').options].map(o=>o.value).filter(v=>v!=='custom');
let custom='';
function showError(err,box=el('error')){
    box.textContent=err instanceof TypeError && /fetch/i.test(err.message)
        ?'Cannot connect to the ECU. Check bash dashboard.sh and reload the local URL.'
        :err?.name==='TimeoutError'?'The ECU did not respond in time. Check the local server.':err?.message||String(err);
    box.hidden=false;
}

async function getCsv(id){
    if(id==='custom') return custom;
    if(!standard.includes(id)) throw Error('Unknown scenario.');
    const response=await fetch('/scenarios/'+id+'.csv',{signal:AbortSignal.timeout(5000)});
    if(!response.ok) throw Error('Scenario unavailable: '+id);
    return response.text();
}

function setBusy(value){
    busy=value;
    for(const id of ['run','scenario','edit','initial','play','reset','customRun','verify']) if(el(id))el(id).disabled=value;
    el('customRun').textContent=busy?'Running ECU…':'Run ECU';
    el('run').innerHTML=icon('bolt')+(busy?'Running…':'Run ECU');
}
const speed=()=>Number(el('rate').value);
function playback(active){
    clearTimeout(timer);
    playing=active;
    el('play').innerHTML=icon(active?'pause':'play');
    el('play').setAttribute('aria-label',active?'Pause replay':'Play replay');
    if(!run)return;
    el('source').textContent=`Recorded playback · C telemetry · ${run.name} · ${active?'Playing':t===run.frames.length-1?'Ended':'Paused'}`;
    if(active) timer=setTimeout(()=>{
        t++;
        render();
        playback(t<run.frames.length-1);
    },1000/speed());
}
function toggle(){
    if(!run||busy)return;
    if(t===run.frames.length-1) {t=0;render();}
    playback(!playing);
}
function seek(tick){
    if(!run||busy)return;
    t=Math.max(0,Math.min(run.frames.length-1,Math.round(tick)));
    playback(false);
    render();
}

function render(){
    const f=run.frames[t];
    if(page==='cockpit')cockpit(run,f);
    else if(page==='systems')systems(run,f);
    else if(page==='analytics')charts(run,f);
    el('seek').value=t;
    el('seek').style.setProperty('--pct',(100*t/f.end)+'%');
    el('time').textContent=clock(t);
    const strip=el('eventStrip');
    for(const b of document.querySelectorAll('[data-tick]'))b.classList.toggle('now',Number(b.dataset.tick)===t);
    const now=strip.querySelector('.now');
    if(now)strip.scrollLeft=now.offsetLeft-strip.offsetLeft-14;
    el('finished').hidden=page==='review'||t!==f.end;
    el('finished').innerHTML=t===f.end?summary(run):'';
}

function changePage(id){
    page=id;
    pages.forEach(name=>el(name).hidden=name!==id);
    document.querySelectorAll('nav button').forEach(b=>{
        b.classList.toggle('selected',b.dataset.page===page);
        b.setAttribute('aria-current',b.dataset.page===page?'page':'false');
    });
    if(run) {
        if(page==='review'){playback(false);currentChecks();}
        render();
    }
}
function timeline(){
    const duration=run.frames.length-1;
    el('duration').textContent='/ '+clock(duration);
    el('seek').max=duration;
    el('ticks').innerHTML=Array.from({length:8},(_,i)=>`<span>${i*10}s</span>`).join('');
    const groups=new Map();
    for(const e of run.events){
        if(!groups.has(e.t))groups.set(e.t,[]);
        groups.get(e.t).push(e);
    }
    el('marks').innerHTML=[...groups].map(([tick,events])=>{
        const title=clock(tick)+' · '+events.map(e=>e.title).join(' / ');
        const level=['danger','warn','good','info'].find(c=>events.some(e=>e.type===c));
        return `<button data-tick="${tick}" class="${level}" style="left:${100*tick/duration}%" title="${escapeText(title)}" aria-label="${escapeText(title)}"></button>`;
    }).join('');
    for(const id of ['eventStrip','eventList']){
        el(id).innerHTML=run.events.map(e=>`<button data-tick="${e.t}" title="${escapeText(e.detail)}"><b class="${e.type}">${clock(e.t)}</b>${escapeText(e.title)}${id==='eventList'?'<small>'+escapeText(e.detail)+'</small>':''}</button>`).join('');
    }
}

async function record(id,soc,csv){
    const source=csv??await getCsv(id);
    const result=await requestRun(source,soc);
    result.name=[...el('scenario').options].find(o=>o.value===id).textContent+' · '+soc+'%';
    result.csv=source;
    return result;
}
async function start(id,autoplay,csv,input=el('initial')){
    if(busy)return;
    if(!input.reportValidity()) return;
    playback(false);
    el('error').hidden=el('editError').hidden=true;
    const soc=input.valueAsNumber;
    setBusy(true);
    try {
        const next=await record(id,soc,csv);
        if(id==='custom'){
            custom=csv;
            defaults.custom=soc;
            el('initial').value=soc;
            el('scenario').querySelector('[value="custom"]').hidden=false;
            el('scenario').value='custom';
            el('editor').close();
        }
        run=next;
        t=0;
        timeline();
        buildCharts(run,seek);
        el('workspace').hidden=false;
        changePage('cockpit');
        playback(autoplay);
    }catch(err){
        showError(err,el('editor').open?el('editError'):el('error'));
        if(!run)el('source').textContent='No recording loaded';
        else if(!el('editor').open) el('error').textContent+=' Previous recording retained: '+run.name+'.';
    }finally{setBusy(false);}
}
function currentChecks(){
    reference=false;
    review(run,checks(run),false);
}
async function verify(){
    if(reference){currentChecks();return;}
    if(busy)return;
    playback(false);
    setBusy(true);
    el('error').hidden=true;
    try{
        const base=await record('default',80);
        const low=await record('low-battery',21);
        const watch=await record('sensor-failure',80);
        reference=true;
        review(run,checks(base,low,watch),true);
    }catch(err){showError(err);}
    finally{setBusy(false);}
}

const specs={
 DRIVER:[['Speed km/h',0,655.35,.01],['Music 0 off / 1 on',0,1,1]],
 RANGE:[['Present 0/1',0,1,1],['LiDAR m',0,655.35,.01],['Camera m',0,655.35,.01],['Closing m/s',-327.68,327.67,.01]],
 TEMP:[['Coolant °C',-3276.8,3276.7,.1],['Battery °C',-3276.8,3276.7,.1]],
 CLOSE:[['Row',0,7,1],['Column',0,7,1]],
 CLEAR:[['Clear request',['1']]], UDP:[['Message']],
 DROP:[['Skip heartbeat',['SPEED','RANGE','TEMP']]],
 ATTACK:[['Test frame',['UNKNOWN','LENGTH','FLOOD','XOR']]]
};
const presets={
 'Low battery':[21,'0,DRIVER,90 1'],
 'Emergency braking':[80,'0,DRIVER,50 1','9,RANGE,1 18 19 10','15,RANGE,0 0 0 0'],
 'Battery overheating':[80,'0,DRIVER,40 1','8,TEMP,95 65','15,TEMP,78 40','15,CLEAR,1'],
 'V2V emergency':[80,'0,DRIVER,60 1','7,UDP,BRAKE'],
 'Sensor failure':[80,'0,DRIVER,40 1','5,DROP,SPEED','6,DROP,SPEED','7,DROP,SPEED'],
 'Road closure':[80,'0,DRIVER,40 1','12,CLOSE,4 7'],
 'CAN attack':[80,'0,DRIVER,40 1','5,ATTACK,UNKNOWN','6,ATTACK,LENGTH','7,ATTACK,FLOOD','8,ATTACK,XOR'],
 'Simultaneous hazards':[19,'0,DRIVER,60 1','9,RANGE,1 18 19 10','9,UDP,BRAKE','9,TEMP,95 65']
};
let original,initialSOC,editing=-1;
const header='tick,event,args';
const lines=()=>el('csv').value.replace(/\n$/,'').split('\n');
function hint(values){
    const k=el('kind').value;
    el('fields').replaceChildren();
    specs[k].forEach(([name,min,max,step],i)=>{
        const label=document.createElement('label');
        label.textContent=name;
        const input=document.createElement(Array.isArray(min)?'select':'input');
        if(Array.isArray(min)) min.forEach(v=>input.add(new Option(v,v)));
        else if(step) Object.assign(input,{type:'number',min,max,step});
        else input.maxLength=65507;
        input.required=true;
        input.id=i?'parameter'+i:'args';
        input.value=values?.[i]??examples[k][0].split(' ')[i];
        label.append(input);
        el('fields').append(label);
    });
    el('syntax').textContent=examples[k][1];
}
function refresh(){
    editing=-1;
    el('add').textContent='Add event';
    el('editError').hidden=true;
    el('rows').innerHTML=lines().map((line,i)=>!line||line===header?'':
        `<div><code>${escapeText(line)}</code><button data-edit="${i}">Edit</button><button data-delete="${i}">Delete</button></div>`).join('');
}
function loadDraft(csv,soc){
    el('csv').value=csv;
    el('chargeInput').value=soc;
    el('kind').value='DRIVER';
    el('when').value=0;
    hint();refresh();
}
async function edit(){
    if(busy)return;
    playback(false);
    el('error').hidden=true;
    try{
        original=await getCsv(el('scenario').value);
        initialSOC=el('initial').value;
        el('restore').click();
        el('editor').showModal();
    }catch(e){showError(e);}
}
el('example').add(new Option('Choose example',''));
Object.keys(presets).forEach(k=>el('example').add(new Option(k,k)));
el('example').onchange=e=>{
    if(!e.target.value)return;
    const [soc,...events]=presets[e.target.value];
    loadDraft([header,...events].join('\n')+'\n',soc);
};
el('restore').onclick=()=>{el('example').value='';loadDraft(original,initialSOC);};
el('clear').onclick=()=>{el('example').value='';loadDraft(header+'\n',el('chargeInput').value);};
el('csv').oninput=refresh;
el('kind').innerHTML=Object.keys(specs).map(k=>'<option>'+k+'</option>').join('');
el('kind').onchange=()=>hint();
el('rows').onclick=e=>{
    const b=e.target.closest('button');
    if(!b)return;
    const rows=lines();
    if(b.dataset.delete!==undefined){
        rows.splice(+b.dataset.delete,1);
        el('csv').value=rows.join('\n')+'\n';refresh();return;
    }
    const [t,k,a]=rows[b.dataset.edit].split(',');
    if(!Object.hasOwn(specs,k)||!a)return showError(Error('Correct this line in the CSV preview.'),el('editError'));
    editing=+b.dataset.edit;
    el('when').value=t;
    el('kind').value=k;
    hint(k==='UDP'?[a]:a.trim().split(/ +/));
    el('add').textContent='Save event';
    el('when').focus();
};
el('builder').onsubmit=e=>{
    e.preventDefault();
    const tick=el('when').valueAsNumber;
    if(!el('csv').value.trim())el('csv').value=header+'\n';
    const args=[...el('fields').querySelectorAll('input,select')].map(i=>i.type==='number'?String(i.valueAsNumber):i.value).join(' ');
    if(/[",]|[^\x20-\x7e]/.test(args))return showError(Error('Use printable ASCII without commas or quotes.'),el('editError'));
    const rows=lines(), line=[tick,el('kind').value,args].join(',');
    if(editing>=0&&Number(rows[editing].split(',')[0])===tick)rows[editing]=line;
    else{
        if(editing>=0)rows.splice(editing,1);
        const i=rows.findIndex(row=>Number(row.split(',')[0])>tick);
        rows.splice(i<0?rows.length:i,0,line);
    }
    el('csv').value=rows.join('\n')+'\n';
    refresh();
};
function validateDraft(){
    if(!el('chargeInput').reportValidity())return false;
    if(editing>=0){showError(Error('Save the event before continuing.'),el('editError'));return false;}
    let last=0;
    for(const [i,line] of lines().entries()){
        if(!i&&line===header)continue;
        const [t,k,a,...extra]=line.split(',');
        const vals=k==='UDP'?[a]:a?.trim().split(/ +/);
        if(!/^\d+$/.test(t)||+t<last||+t>70||!Object.hasOwn(specs,k)||extra.length||!a||
           /["]|[^\x20-\x7e]/.test(line)||vals.length!==specs[k].length||
           specs[k].some(([,min,max,step],j)=>{
              const v=vals[j];
              if(Array.isArray(min))return !min.includes(v);
              if(!step)return v.length>65507;
              const digits=step===1?0:step===.1?1:2;
              const fraction=(v.split('.')[1]||'').replace(/0+$/,'');
              return !/^[+-]?\d+(\.\d+)?$/.test(v)||v.startsWith('-')&&min>=0||
                  +v<min||+v>max||fraction.length>digits;
           })){
            showError(Error('Line '+(i+1)+': check ascending ticks 0–70, event name, fields and numeric limits.'),el('editError'));return false;
        }
        last=+t;
    }
    return true;
}
el('download').onclick=()=>{
    if(!validateDraft())return;
    const a=document.createElement('a');
    a.href=URL.createObjectURL(new Blob([el('csv').value],{type:'text/csv'}));
    a.download='sentinelev-custom.csv';a.click();
    setTimeout(()=>URL.revokeObjectURL(a.href),1000);
};
el('customRun').onclick=()=>{
    const csv=el('csv').value;
    if(!csv.trim())return showError(Error('Enter CSV events or an explicit header.'),el('editError'));
    if(!validateDraft())return;
    start('custom',true,csv,el('chargeInput'));
};
el('edit').onclick=edit;
el('scenario').onchange=e=>{
    playback(false);
    el('initial').value=defaults[e.target.value]??80;
    el('error').hidden=true;
};
el('runner').onsubmit=e=>{e.preventDefault();start(el('scenario').value,true,el('scenario').value==='custom'?custom:undefined);};
el('play').onclick=toggle;
el('reset').onclick=()=>{seek(0);playback(true);};
el('rate').onchange=()=>playback(playing);
el('seek').oninput=e=>seek(Number(e.target.value));
el('timeline').onclick=()=>{playback(false);el('events').showModal();};
el('present').onclick=()=>{
    if(!run||busy)return;
    const enabled=document.body.classList.toggle('present');
    el('present').setAttribute('aria-pressed',String(enabled));
    el('present').querySelector('span').textContent=enabled?'Exit presentation':'Present';
    if(enabled){changePage('cockpit');window.scrollTo(0,0);}
};
el('full').onclick=async()=>{
    try{if(document.fullscreenElement)await document.exitFullscreen();else await document.documentElement.requestFullscreen();}
    catch{showError(Error('Fullscreen unavailable. Try F11 in your browser.'));}
};
document.addEventListener('click',e=>{
    const b=e.target.closest('button');
    if(!b)return;
    if(b.hasAttribute('data-dismiss'))b.closest('dialog').close();
    if(b.dataset.page && !busy)changePage(b.dataset.page);
    if(b.id==='verify')verify();
    if(b.dataset.tick){
        el('events').close();if(el('guide').open){el('guide').close();changePage('cockpit');}
        if(page==='review')changePage('cockpit');
        seek(Number(b.dataset.tick));
    }
});
document.addEventListener('keydown',e=>{
    if(!run||busy||e.ctrlKey||e.metaKey||e.altKey||document.querySelector('dialog[open]')||
        e.target.matches('input,textarea,select'))return;
    if(e.key===' '&&!e.target.closest('button')){e.preventDefault();toggle();}
    if(e.key==='ArrowRight')seek(t+1);
    if(e.key==='ArrowLeft')seek(t-1);
    if(e.key.toLowerCase()==='f')el('full').click();
    if(e.key.toLowerCase()==='p')el('present').click();
});
window.addEventListener('resize',()=>{if(run&&page==='analytics')charts(run,run.frames[t]);});
document.querySelectorAll('i[data-i]').forEach(i=>i.innerHTML=icon(i.dataset.i));
instruments();
el('learn').onclick=()=>{playback(false);el('help').showModal();};
el('guided').onclick=()=>{
    if(!run||busy)return;
    playback(false);
    const groups=[
        ['Startup',e=>e.kind==='DRIVER'&&e.t===0],
        ['Speed and charge',e=>e.kind==='DRIVER'&&e.t>0||/Overspeed active|Low charge active/.test(e.title)],
        ['Obstacle response',e=>/Obstacle detected|Emergency braking|Obstacle cleared/.test(e.title)],
        ['Route change',e=>e.kind==='CLOSE'||e.kind==='PLAN'&&e.t>0],
        ['V2V',e=>e.kind==='V2V'||e.title==='V2V expired'],
        ['Thermal and diagnostics',e=>['FAN','DTC','CLEAR'].includes(e.kind)],
        ['CAN protection',e=>e.kind==='REJECT']
    ];
    el('steps').innerHTML=groups.map(([label,match],i)=>{
        const found=run.events.filter(match);
        if(i===5&&found.length&&run.obd)found.push({title:'OBD',t:run.obd.t});
        return `<h2>M${i+1} · ${label}</h2>`+(found.sort((a,b)=>a.t-b.t).map(e=>
            `<button data-tick="${e.t}">${clock(e.t)} · ${escapeText(e.title)}</button>`).join('')||'Not observed in this recording');
    }).join('');
    el('guide').showModal();
};
const terms={
 ECU:'Electronic control unit. The parent program makes vehicle decisions.',
 CAN:'Controller Area Network. We send CAN-style records through Linux pipes.',
 PWM:'Pulse-width modulation. Duty percentage represents the motor command.',
 PID:'Proportional, integral and derivative feedback corrects speed error.',
 SOC:'State of charge. Estimated battery percentage remaining.',
 ADAS:'Advanced driver assistance systems. Here they detect collision risk.',
 LiDAR:'Laser ranging sensor. The scenario provides its distance in metres.',
 TTC:'Time to collision at the current positive closing speed.',
 V2V:'Vehicle-to-vehicle warning sent over local UDP.',
 GPS:'Global Positioning System. Here coordinates come from the grid.',
 'A*':'Route search using steps taken plus estimated steps remaining.',
 DTC:'Diagnostic trouble code stored when a fault occurs.',
 OBD:'On-board diagnostics. Queries read vehicle data and faults.',
 Watchdog:'Checks the age of required sensor samples and inhibits motion if stale.',
 'Regenerative braking':'The model recovers charge as braking reduces speed.',
 'Safety arbitration':'Selects the controlling response when several conditions apply.'
};
el('terms').innerHTML='<dl>'+Object.entries(terms).map(([k,v])=>`<dt tabindex="0" title="${v}">${k}</dt><dd>${v}</dd>`).join('')+'</dl>';
for(const [id,key] of Object.entries({run:'ECU',initial:'SOC',speeds:'PWM',adas:'TTC',priority:'Safety arbitration',location:'GPS',charge:'SOC',mapStatus:'A*',detection:'ADAS'}))
    el(id).title=terms[key];

start('default',false);
