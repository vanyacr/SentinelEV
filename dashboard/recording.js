// The controller is the sole producer of state, limits, paths and decisions.
export const flags = {speed:1, low:2, obstacle:4, v2v:8, battery:16, stale:32};
export const reasons = ['unknown','length','checksum','flood','value'];
export const sensors = ['speed','lidar','camera','closing','coolant','battery'];
export const rejected = f => reasons.reduce((sum, key) => sum + f.can[key], 0);
export const clock = t => `${String(Math.floor(t/60)).padStart(2,'0')}:${String(t%60).padStart(2,'0')}`;
export const same = (a,b) => a[0]===b[0] && a[1]===b[1];
const isCell = p => Array.isArray(p) && p.length===2 && p.every(x=>Number.isInteger(x)&&x>=0&&x<8);
const validSample = (s,t) => s===null || (s && Number.isFinite(s.value) &&
    Number.isInteger(s.tick) && s.tick>=0 && s.tick<=t && typeof s.fresh==='boolean');

export function decode(text) {
    const [json, log, output, end] = text.split(/^--(?:EVENTS|OUTPUT|END)--\n/m);
    const invalid = () => { throw Error('Incomplete or invalid ECU recording. Run the scenario again.'); };
    if (!json || !log || !output || end!=='' || !output.includes('Drive summary |')) invalid();
    let frames;
    try { frames = json.trim().split('\n').map(line=>JSON.parse(line)); }
    catch { invalid(); }
    if (frames.length!==71 || frames.some((f,t)=> !f || f.t!==t || f.end!==70 ||
        !['STOPPED','CRUISE','BRAKE','SLOW'].includes(f.state) || typeof f.reason!=='string' ||
        !['actual','target','request','pwm','soc','used','recovered','flags','music','muted','fan',
          'until','clear','present','lat','lon','next'].every(k=>Number.isFinite(f[k])) ||
        ![f.fused,f.ttc].every(x=>x===null||Number.isFinite(x)) ||
        !isCell(f.position)||!isCell(f.goal)||![f.path,f.blocked].every(a=>Array.isArray(a)&&a.every(isCell)) ||
        f.next>f.path.length || !Array.isArray(f.dtcs) || !f.dtcs.every(x=>typeof x==='string') ||
        !sensors.every(k=>validSample(f.sensors?.[k],t)) ||
        !['accepted',...reasons].every(k=>Number.isInteger(f.can?.[k])))) invalid();

    const records = log.trim().split('\n').map(line=>{
        const m = /^(\d+) (\w+) (.+)$/.exec(line);
        if (!m || !frames[+m[1]]) invalid();
        return {t:+m[1],kind:m[2],detail:m[3]};
    });
    const decisions=records.filter(e=>e.kind==='DECISION');
    if(decisions.length!==frames.length || decisions.some((e,i)=>e.t!==i)) invalid();
    const match=/^OBD at (\d+) s\n([^\n]+\n[^\n]+\n[^\n]+\n[^\n]+)/m.exec(output);
    const obd=match ? {t:+match[1], answers:match[2].split('\n')} : null;
    const events=[];
    const byTick=frames.map(()=>[]);
    records.forEach(e=>byTick[e.t].push(e));
    let moving=false;
    for(const f of frames) {
        const prev=frames[f.t-1];
        const add=(title,detail='',type='info',kind='')=>events.push({t:f.t,title,detail,type,kind});
        if(!prev || f.request!==prev.request) add('Driver request',f.request+' km/h','info','DRIVER');
        if(!moving && f.actual>0) {add('First movement',f.actual.toFixed(2)+' km/h'); moving=true;}
        if(f.present!==prev?.present && (prev || f.present)) add(f.present?'Obstacle detected':'Obstacle cleared',
            f.fused===null?'':f.fused.toFixed(2)+' m',f.present?'danger':'good');
        for(const [bit,label] of [[flags.speed,'Overspeed'],[flags.low,'Low charge'],[flags.stale,'Watchdog']]) {
            if((f.flags&bit)!==((prev?.flags??0)&bit)) add(label+(f.flags&bit?' active':' cleared'),'',f.flags&bit?(bit===32?'danger':'warn'):'good');
        }
        if(prev?.flags&flags.v2v && !(f.flags&flags.v2v)) add('V2V expired','','good');
        const found=new Map();
        for (const e of byTick[f.t]) {
            if(e.kind==='REJECT') {
                found.set(e.detail,(found.get(e.detail)||0)+1);
            } else if(e.kind==='STATE') {
                const stopped=f.state==='STOPPED';
                add(stopped?'Vehicle stopped':f.state==='BRAKE'?'Emergency braking':
                    prev?.state==='STOPPED' || prev?.state==='BRAKE'?'Drive resumed':f.state,
                    e.detail+' · '+f.reason,stopped||f.state==='BRAKE'?'danger':'info','STATE');
            } else if(e.kind==='PLAN') add(!f.path.length?'No path':prev?'Route recalculated':'Route planned',
                e.detail,f.path.length?'info':'warn','PLAN');
            else if(e.kind==='CLOSE') add('Road closed',e.detail,'warn','CLOSE');
            else if(e.kind==='FAN') add('Cooling fan '+e.detail,'',f.fan?'warn':'good','FAN');
            else if(e.kind==='V2V') add('V2V BRAKE',e.detail,'warn','V2V');
            else if(e.kind==='DTC') add(e.detail,'Battery overtemperature',e.detail.includes('latched')?'danger':'good','DTC');
            else if(e.kind==='CLEAR') add('Clear '+e.detail,'Fault-clear request',e.detail==='denied'?'danger':'good','CLEAR');
        }
        for (const [detail,count] of found) add('CAN rejected ×'+count,detail,'warn','REJECT');
        if(obd?.t===f.t) add('OBD queries',obd.answers.join(' · '),'info','OBD');
        if(f.t===f.end) add('Recording ends','Cell '+f.position.join(', '));
    }
    return {frames,events,output,obd,log};
}

export async function requestRun(csv,soc) {
    if (!Number.isFinite(soc)||soc<0||soc>100) throw Error('Initial SOC must be between 0 and 100%.');
    const response=await fetch('/run',{method:'POST',headers:{'X-Initial-SOC':String(soc)},
        body:csv,signal:AbortSignal.timeout(15000)});
    const data=await response.text();
    if(!response.ok) throw Error(data || 'The ECU rejected this run.');
    return decode(data);
}

// These are retrospective evidence checks, never inputs to the controller.
export function checks(run,low,watch) {
    const f=run.frames, first=f[0], last=f.at(-1), c=last.can;
    const has=(kind,detail='')=>run.events.some(e=>e.kind===kind&&e.detail.includes(detail));
    const any=callback=>f.some(callback);
    const timing=run.output.match(/^SentinelEV  \|  t=\d+ s/gm)||[];
    const light=low?.frames??f, w=watch?.frames??f;
    const regen=any(x=>x.state==='BRAKE'&&x.muted&&x.ttc!==null&&Math.abs(x.ttc-1.82)<.001&&
        Math.abs(x.fused-18.2)<.001&&x.recovered>0);
    const limited=light[0].soc===21 && light.some(x=>x.soc<20&&x.request>30&&x.target===30&&x.state==='SLOW');
    const stale=w.find(x=>x.flags&flags.stale);
    const v2v=f.find(x=>x.flags&flags.v2v);
    const route=run.events.find(e=>e.kind==='CLOSE');
    const cell=route?.detail.match(/\((\d+),(\d+)\)/);
    const plan=route&&f[route.t];
    const latch=f.find(x=>x.dtcs.includes('P0A7E')&&x.state==='STOPPED');
    const reject=run.events.filter(e=>e.kind==='REJECT');
    return [
      ['M1','Startup & display','40 km/h request, music, cruise and 15 observations',
        first.request===40&&first.music&&first.state==='CRUISE'&&timing.length===15,
        `${first.request} km/h · ${first.state} · ${timing.length} screens`],
      ['M2','Speed & energy','PWM saturation, overspeed, consumption and a 21% charge cap',
        any(x=>x.pwm===100)&&any(x=>x.actual>80&&x.flags&1)&&last.used>0&&limited,
        `Peak ${Math.max(...f.map(x=>x.actual)).toFixed(2)} km/h · 21% cap ${limited?'observed':'not observed'}`],
      ['M3','Hazard response','18.2 m, 1.82 s, braking, mute, regeneration and release',
        regen&&any(x=>x.t>0&&f[x.t-1].state==='BRAKE'&&x.state==='CRUISE'&&!x.muted),
        `${f.filter(x=>x.state==='BRAKE').length} brake samples · +${last.recovered.toFixed(2)} pts`],
      ['M4','Navigation','Plan again from the current cell and avoid a closed road',
        cell&&first.path.length&&route.t>0&&run.events.some(e=>e.t===route.t&&e.kind==='PLAN')&&
        plan.path.length&&same(plan.path[0],f[route.t-1].position)&&
        plan.blocked.some(p=>same(p,[+cell[1],+cell[2]]))&&
        plan.path.every(p=>!plan.blocked.some(q=>same(p,q)))&&f.slice(route.t).every(x=>!same(x.position,[+cell[1],+cell[2]])),
        `${run.events.filter(e=>e.kind==='PLAN').length} plans · final (${last.position})`],
      ['M5','V2V','Five capped observations followed by expiry',
        v2v&&has('V2V')&&v2v.until===v2v.t+5&&f[v2v.until]&&!(f[v2v.until].flags&8)&&
        f.slice(v2v.t,v2v.until).every(x=>x.target===20&&x.flags&8),
        v2v?`Active from ${v2v.t} s · expiry ${v2v.until} s`:'No activation'],
      ['M6','Thermal & OBD','Fan cycle, fault latch, hot denial, OBD and recovery',
        any(x=>x.fan)&&any(x=>x.t&&f[x.t-1].fan&&!x.fan)&&latch&&
        run.obd?.answers.some(a=>a.includes('P0A7E'))&&run.events.some(e=>e.title==='Clear denied')&&
        run.events.some(e=>e.title==='Clear accepted')&&!last.dtcs.length&&last.actual>0,
        latch?`P0A7E at ${latch.t} s · ${last.dtcs.length} final codes`:'No P0A7E shutdown'],
      ['M7','CAN validation','Unknown ID, length, three flood rejections and XOR failure',
        c.unknown===1&&c.length===1&&c.flood===3&&c.checksum===1&&!c.value&&has('REJECT','0x666')&&
        reject.some(e=>e.detail.includes('flood')&&e.title.endsWith('×3')),
        `${c.accepted} accepted · ${rejected(last)} rejected`],
      ['B1','Scenario replay','Completed C replay from the submitted CSV',
        run.csv&&f.length===71&&run.log.includes('DECISION'),`${f.length} ordered observations`],
      ['B2','Terminal display','ANSI terminal and plain output verified together',
        false,'Browser sees plain output only · run make test-dashboard and ./run.sh --live'],
      ['B3','Watchdog','Stale input inhibits motion, followed by fresh recovery',
        stale&&stale.state==='STOPPED'&&stale.pwm===0&&w.some(x=>x.t>stale.t&&!(x.flags&32)&&x.actual>0),
        stale?`Inhibit at ${stale.t} s`:'No stale input observed']
    ];
}
