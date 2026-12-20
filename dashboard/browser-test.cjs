const {chromium}=require("playwright-core");
(async()=>{
const b=await chromium.launch({executablePath:process.env.CHROMIUM_PATH,args:['--disable-gpu']});
try{
const p=await b.newPage({viewport:{width:1366,height:768}});
const errors=[];
p.on('pageerror',e=>{console.error(e); errors.push(e)});
p.on('console',m=>{if(m.type()==='error')console.log(m.text())});
await p.goto('http://127.0.0.1:'+(process.env.PORT||8787));

const assert=require('node:assert/strict');
p.setDefaultTimeout(4500);
const read=s=>p.locator(s).innerText();
const seek=t=>p.locator('#seek').evaluate((e,n)=>{e.value=n;e.dispatchEvent(new Event('input'))},t);
const click=s=>p.locator(s).click();
const shoot=async name=>{if(process.env.SHOTS)await p.screenshot({path:'/tmp/'+name+'.png',fullPage:true})};
const run=async(selector='#run',expected=200)=>{
 const wait=p.waitForResponse(r=>r.url().endsWith('/run'));
 await click(selector);
 const response=await wait;
 assert.equal(response.status(),expected);
 await p.waitForFunction(()=>!document.querySelector('#run').disabled);
 if(expected===200){
  await seek(0);
  return (await response.text()).split('\n').slice(0,71).map(s=>JSON.parse(s));
 }
};
await p.waitForSelector('#speed');
assert.match(await read("#adas"),/—/);
for(const rate of [".5","1","2"]) await p.selectOption("#rate",rate);
await p.selectOption('#rate','5');
await click('#play');
await p.waitForFunction(()=>document.querySelector('#seek').value>0);
await click('#play');
assert.match(await read('#source'),/Paused/);
await click('#reset');
await seek(0);
const f=await run();
for(let i=0;i<=70;i++){
 await seek(i);
 assert.equal(await p.textContent('#speed'),f[i].actual.toFixed(1));
 assert.ok((await read('#charge')).includes(f[i].soc.toFixed(1)+'%'));
 assert.ok((await read('#location')).includes('('+f[i].position+')'));
}
await p.waitForSelector('#finished');
await click('#timeline');
await p.locator('#eventList [data-tick="25"]').first().click();
assert.equal(await p.inputValue('#seek'),'25');
assert.equal(await p.locator('#roads .closed').count(),1);
await seek(20);
assert.match(await read('#adas'),/1.82/);
await click('#present');await click('#full');
await p.waitForFunction(()=>!!document.fullscreenElement);
await shoot('present');
await click('#full');await click('#present');
await click('[data-page=analytics]');
assert.equal(await p.locator('canvas').count(),7);
for(const i of [0,1]){
 const c=p.locator('canvas').nth(i);
 const w=await c.evaluate(c=>c.clientWidth);
 const position={x:46+(w-62)/2,y:60};
 await c.hover({position});
 assert.ok((await p.locator('output').nth(i).innerText()).includes((i?f[35].soc:f[35].actual).toFixed(4)));
 await c.click({position});
 assert.equal(await p.inputValue('#seek'),'35');
}
await p.locator('canvas').first().focus();
await p.keyboard.press('ArrowRight');
assert.equal(await p.inputValue('#seek'),'36');
await click('[data-page=systems]');await seek(60);
assert.match(await read('#systems'),/P0A7E/);
assert.match(await read('#systems'),/Accepted\s+\d+/);
assert.match(await read('#systems'),/Rejected\s+6/);
await shoot('systems');
await click('[data-page=review]');await click('#verify');
await p.waitForSelector('#verify:has-text("View current")');
console.log(await p.locator('.check .badge').allTextContents());
assert.equal(await p.locator('.check .good').count(),9);
await click('[data-page=cockpit]');
for(const id of ['low-battery','sensor-failure','combined-faults','priority','thresholds','no-path','malformed']){
 await p.selectOption('#scenario',id);
 const frames=await run('#run',id==='malformed'?422:200);
 if(id==='low-battery')assert.equal(frames[0].soc,21);
 if(id==='sensor-failure'){await seek(12);assert.match(await read('#priority'),/stale input/)}
 if(id==='combined-faults'){await seek(20);assert.match(await read('#priority'),/battery fault/)}
 if(id==='malformed')console.log(await read('#error'));
 console.log(id,'OK');
}
await p.selectOption('#scenario','default');
await click('#edit');await click('#clear');
await p.fill('#when','0');await p.fill('#args','53');await click('#builder button');
await p.selectOption('#kind','UDP');await p.fill('#when','8');await click('#builder button');
const downloading=p.waitForEvent("download");await click("#download");
assert.equal((await downloading).suggestedFilename(),"sentinelev-custom.csv");
const custom=await run('#customRun');
assert.equal(custom[0].request,53);assert.equal(custom[8].until,13);
await p.fill('#initial','101');
assert.equal(await p.locator('#initial').evaluate(e=>e.checkValidity()),false);
await p.fill('#initial','52');
assert.equal((await run())[0].soc,52);
await p.selectOption('#scenario','default');
await p.selectOption('#scenario','custom');
assert.equal(await p.inputValue('#initial'),'52');
assert.match(await read('#source'),/Recorded playback · C telemetry/);
await p.selectOption('#scenario','default');await run();
await click('#learn');await p.waitForSelector('#terms');await p.keyboard.press('Escape');
await click('#guided');await p.locator('#steps button[data-tick="25"]').first().click();
assert.equal(await p.inputValue('#seek'),'25');
await click('#edit');await click('#rows [data-edit="1"]');
await p.fill('#args','55');await click('#add');
assert.match(await p.inputValue('#csv'),/0,DRIVER,55/);
await click('#rows [data-delete="1"]');await click('#restore');
assert.match(await p.inputValue('#csv'),/0,DRIVER,40/);
await p.fill('#csv','tick,event,args\n2,CLOSE,9 4');await click('#customRun');
await p.waitForSelector('#editError');
const predicates=[f=>f.flags&2,f=>f.state==='BRAKE',f=>f.flags&16,f=>f.flags&8,f=>f.flags&32,
 f=>f.blocked.some(([r,c])=>r===4&&c===7),f=>f.can.flood===3,f=>(f.flags&30)===30];
for(let i=0;i<8;i++){
 if(i)await click('#edit');
 await p.selectOption('#example',{index:i+1});
 const frames=await run('#customRun');
 assert.ok(frames.some(predicates[i]),'preset '+i);
 if(i===0){await click('#guided');assert.match(await read('#steps'),/Not observed/);await p.keyboard.press('Escape');}
}
await p.selectOption('#scenario','default');await run();
for(const [width,height] of [[1366,768],[1920,1080],[1280,720],[1024,768],[390,844]]){
 await p.setViewportSize({width,height});
 await seek(20);
 await click('#present');
 console.log('present',width,await p.locator('#player').evaluate(e=>e.getBoundingClientRect().bottom));
 assert.equal(await p.evaluate(()=>document.documentElement.scrollWidth),width);
 if(width>=1024)assert.ok(await p.locator('#player').evaluate(e=>e.getBoundingClientRect().bottom)<=height);
 await shoot('stage'+width);
 await click('#present');
 await shoot('layout'+width);
 for(const tab of ['systems','analytics','review','cockpit']){
    await click('[data-page='+tab+']');
    assert.equal(await p.evaluate(()=>document.documentElement.scrollWidth),width,tab+' at '+width);
 }
 console.log(width,await p.evaluate(()=>document.documentElement.scrollWidth));
 assert.equal(await p.evaluate(()=>document.documentElement.scrollWidth),width);
}
await p.route('**/run',r=>r.fulfill({body:'truncated'}));
await click('#run');await p.waitForSelector('#error:has-text("Incomplete")');
await p.unroute('**/run');
await p.route('**/run',r=>r.abort());
await click('#run');await p.waitForSelector('#error:has-text("Cannot connect")');
assert.deepEqual(errors,[]);
console.log('Browser checks passed');
}finally{await b.close()}
})();
