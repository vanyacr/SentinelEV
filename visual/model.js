'use strict';

// All decisions come from C. The CSV supplies the held sensor inputs between logs.
function decode(lines) {
  const events = Array.from({length:71}, () => []);
  let obd = [];
  for (const line of lines) {
    const match = /^(\d+)[ ,]([A-Z]+)[ ,](.*)$/.exec(line);
    if (match) events[+match[1]].push([match[2], match[3]]);
    if (/^(0x|Faults:)/.test(line)) obd.push(line);
  }
  let d = {cool:25, temp:25, cell:0, closures:[], rejects:0, range:[], history:[], obd};
  return events.map((batch, t) => {
    d = {...d, t, fusion:null, notices:[]};
    const note = (label, color='cyan') => d.notices.push({t,label,color});
    for (const [type, text] of batch) {
      const numbers = text.split(' ').map(Number);
      switch(type) {
        case 'TEMP': [d.cool,d.temp] = numbers; break;
        case 'RANGE': d.range = numbers; break;
        case 'DRIVER': note('Driver requests '+numbers[0]+' km/h'); break;
        case 'MAP':
          [d.grid] = text.split(' ');
          d.path = numbers.slice(1);
          break;
        case 'PLAN': note(text.includes('no-path') ? 'No route available' :
          t ? 'A* replanned the route' : 'A* route planned', 'blue'); break;
        case 'MOVE': case 'CLOSE': {
          if (!text.startsWith('cell=')) break;
          const [r,c] = text.match(/\d+/g).map(Number);
          if (type === 'MOVE') d.cell = r*8+c;
          else {
            d.closures = [...d.closures, r*8+c];
            note('Road closed at ('+r+', '+c+')', 'amber');
          }
          break;
        }
        case 'DECISION':
          for (const [,key,val] of text.matchAll(/(\w+)=(\S+)/g)) {
            d[key] = isNaN(Number(val)) ? val : Number(val);
          }
          d.reason = text.split('reason=')[1];
          break;
        case 'REJECT':
          ++d.rejects;
          note('CAN '+text.split(' ')[0].slice(3)+' · '+text.split('reason=')[1], 'amber');
          break;
        case 'STATE': note(text.replace(' -> ', ' → '), /-> (STOPPED|BRAKE)/.test(text) ? 'red':'cyan'); break;
        case 'FUSION': d.fusion = text.match(/[\d.]+/g).map(Number); break;
        case 'FAN': note('Cooling fan '+text,'blue'); break;
        case 'DTC': note(text, text.endsWith('latched') ? 'red':'green'); break;
        case 'V2V': note('V2V brake request','amber'); break;
        case 'CLEAR': if (text==='denied') note('Fault clear denied','red'); break;
      }
    }
    if (t===60) note('OBD diagnostics read','blue');
    if (t===70) note('Drive complete','green');
    if (d.path.includes(d.cell)) d.path=d.path.slice(d.path.indexOf(d.cell));
    d.history=[...d.notices.reverse(),...d.history];
    if (!d.state || !d.grid || !batch.some(([type])=>type==='DECISION')) throw Error('Missing tick '+t);
    return d;
  });
}

const cases = {
  default:['Standard drive', 'All seven missions in the original 70-second drive.',0],
  'low-battery':['Low battery','Start at 21%. Below 20%, the controller caps the target at 30 km/h.',3],
  'sensor-failure':['Sensor failure','Three missed speed updates trigger the watchdog. Fresh data restores motion.',12],
  'combined-faults':['Combined faults','Overheating, an obstacle and V2V compete. Stale data prevents a fault clear.',20],
  priority:['Safety priority','Follow the handoff from a battery stop to braking, V2V and low charge.',0],
  thresholds:['Threshold tests','Compare 2.000 s with 1.999 s and observe the thermal thresholds.',1],
  'no-path':['Blocked destination','Closing the goal leaves A* without a route. Watch the GPS cell hold.',5]
};

const lessons = [
  [0,1,'Start the drive','The sensor child sends CAN frames through a pipe. The controller accepts 40 km/h and starts the music. Tick zero sets the target before motion begins.'],
  [10,2,'Accelerate to highway speed','The driver requests 90 km/h. PID raises PWM to 100%. Each powered tick consumes 100 A for 10 equivalent seconds from a 50 Ah battery.'],
  [15,7,'Reject malformed frames','The receiver rejects unknown ID 0x666 and a speed frame with the wrong length before dispatch.'],
  [16,7,'Detect a flood','Eight speed frames arrive together. Only five per ID are allowed each tick, so the last three are rejected.'],
  [17,7,'Check the checksum','The XOR of the ID, length and payload does not match the supplied checksum. Six frames have now been rejected.'],
  [20,3,'Brake for the obstacle','LiDAR reads 18 m and the camera reads 19 m. Their 4:1 weighting gives 18.2 m. At 10 m/s, impact is 1.82 s away, below 2 s. Braking mutes music and recovers 0.02 SOC points per km/h lost.'],
  [25,4,'Replan from the current cell','CAN 0x160 closes (4, 7). A* finds an 18-step detour from (0, 4). The car stays in place while stationary.'],
  [30,3,'Resume driving','The obstacle clears. Music resumes and the original 90 km/h request is still available.'],
  [35,5,'Respond to another vehicle','The exact UDP message BRAKE limits the target to 20 km/h for ticks 35–39. Actual speed takes time to fall.'],
  [40,5,'Release the speed cap','The five-tick warning has expired. The controller can follow the driver request again.'],
  [45,6,'Cool the motor','Coolant reaches 95°C. The fan switches on at 90°C and stays on until the coolant falls to 80°C or below.'],
  [50,6,'Switch off the fan','Coolant is now 78°C. Separate on and off thresholds avoid repeated switching near the limit.'],
  [55,6,'Stop for battery heat','The battery is at 65°C, above 60°C. The controller stores P0A7E and overrides every driving request.'],
  [60,6,'Read diagnostics','The battery is still hot, so clearing the fault is denied.'],
  [65,6,'Clear the fault safely','A fresh 40°C battery reading allows the explicit clear request. The stored fault is removed and driving resumes.'],
  [70,4,'Check the final position','Eleven moves end at (2, 1). The detour and safety stops prevented arrival at (7, 7) within 70 seconds.']
];
