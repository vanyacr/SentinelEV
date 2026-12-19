// Optional data regression checks using only Node built-ins.
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const vm = require('node:vm');
const source = ['telemetry.js', 'model.js']
  .map(file => fs.readFileSync(path.join(__dirname,file),'utf8')).join('\n');
const {recordings, cases, decode, lessons} = vm.runInNewContext(
  source+'\n;({recordings,cases,decode,lessons})'
);
const drives = {};
for(const key of Object.keys(cases)){
  const data = recordings[key];
  const frames = drives[key] = decode(data);
  assert.equal(frames.length,71);
  const gps = data.filter(line => /^\d+,\d+,\d+,/.test(line));
  assert.equal(gps.length,15);
  for(const row of gps){
    const [tick,r,c] = row.split(',').map(Number);
    assert.equal(frames[tick].cell,r*8+c);
  }
  for(const f of frames){
    assert.ok(Number.isFinite(f.actual) && Number.isFinite(f.soc));
    assert.equal(f.grid.length,64);
    if(f.path.length){
      assert.equal(f.path[0],f.cell);
      assert.equal(f.path.at(-1),63);
      for(const cell of f.path) assert.equal(f.grid[cell],'.');
    }
    assert.ok(f.history.every(e=>e.t<=f.t));
  }
}
const d=drives.default;
assert.equal(d[17].rejects,6);
assert.equal(d[20].state,'BRAKE');
assert.equal(d[20].fusion[1],1.82);
assert.equal(d[25].path.length,19);
assert.equal(d[35].target,20);
assert.equal(d[40].target,90);
assert.equal(d[55].temp,65);
assert.ok(d[60].obd.includes('Faults: P0A7E'));
assert.equal(d[65].state,'CRUISE');
assert.equal(d[70].cell,17);
assert.equal(drives['low-battery'][3].target,30);
assert.equal(drives['sensor-failure'][12].flags & 32,32);
assert.equal(drives['combined-faults'][23].state,'STOPPED');
assert.equal(drives.priority[1].state,'BRAKE');
assert.equal(drives.thresholds[1].fusion[1],1.999);
assert.equal(drives['no-path'][5].path.length,0);
assert.equal(new Set(lessons.map(l=>l[1])).size,7);
console.log('PASS: 497 control observations, 105 GPS positions, routes and mission checkpoints');
