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
    el('run').innerHTML=icon('bolt')+(busy?'Running…':'Run ECU');
}
const speed=()=>Number(el('rate').value);
function playback(active){
    clearTimeout(timer);
    playing=active;
    el('play').innerHTML=icon(active?'pause':'play');
    el('play').setAttribute('aria-label',active?'Pause replay':'Play replay');
    if(!run)return;
    el('source').textContent=`Recorded playback · ${run.name} · ${active?'Playing':t===run.frames.length-1?'Ended':'Paused'}`;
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
async function start(id,autoplay,csv){
    if(busy)return;
    if(!el('initial').reportValidity()) return;
    playback(false);
    el('error').hidden=el('editError').hidden=true;
    const soc=el('initial').valueAsNumber;
    setBusy(true);
    try {
        const next=await record(id,soc,csv);
        if(id==='custom'){
            custom=csv;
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

function hint(){
    const [value,text]=examples[el('kind').value];
    el('args').value=value;
    el('syntax').textContent=text;
}
async function edit(){
    if(busy)return;
    playback(false);
    el('editError').hidden=true;
    el('error').hidden=true;
    try{
        el('csv').value=await getCsv(el('scenario').value);
        hint();
        el('editor').showModal();
    }catch(e){showError(e);}
}
el('builder').onsubmit=e=>{
    e.preventDefault();
    const tick=el('when').valueAsNumber;
    const args=el('args').value;
    if(/[",\r\n]/.test(args))return showError(Error('Use spaces between arguments. Quotes and commas are unsupported.'),el('editError'));
    const lines=el('csv').value.replace(/\n+$/,'').split('\n').filter(Boolean);
    const index=lines.findIndex(line=>Number(line.split(',')[0])>tick);
    lines.splice(index===-1?lines.length:index,0,[tick,el('kind').value,args].join(','));
    el('csv').value=lines.join('\n')+'\n';
    el('editError').hidden=true;
};
el('clear').onclick=()=>{el('csv').value='tick,event,args\n';el('editError').hidden=true;};
el('kind').innerHTML=Object.keys(examples).map(k=>'<option>'+k+'</option>').join('');
el('kind').onchange=hint;
el('download').onclick=()=>{
    const a=document.createElement('a');
    a.href=URL.createObjectURL(new Blob([el('csv').value],{type:'text/csv'}));
    a.download='sentinelev-custom.csv';a.click();
    setTimeout(()=>URL.revokeObjectURL(a.href),1000);
};
el('customRun').onclick=()=>{
    const csv=el('csv').value;
    if(!csv.trim())return showError(Error('Enter CSV events or an explicit header.'),el('editError'));
    if(!el('initial').checkValidity())return showError(Error('Close the editor and correct Initial SOC first.'),el('editError'));
    start('custom',true,csv);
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
        el('events').close();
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
start('default',false);
