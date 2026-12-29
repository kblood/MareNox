// The driver: starts the relay and the clients as child processes, runs one scenario and prints its JSON.
//   node run.mjs delay | war | cut | long | fake | all
// delay: D = 2, 3, 4, 6 x relay delay 40 ms (jitter 20) and 120 ms (jitter 60), paced at ten ticks a second, 100 ticks each
//        (the baseline: no delay, D = 3, 200 ticks), three at a time
// war:   a 6000-tick war, nobody cut, as fast as possible (relay CPU and memory with 1 room)
// cut:   6000 ticks with a cut-off at tick 3000 (replay of about 3000) and at 5950 (replay of about 6000)
// long:  36000 ticks (60 minutes), cut-off at 35950, replay of about 36000 (not in 'all')
// fake:  relay with fake traffic: 1 room and 50 rooms, 3 seconds each
import { spawn } from 'node:child_process';
import { writeFileSync } from 'node:fs';
import http from 'node:http';
import { dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';

const HERE = dirname(fileURLToPath(import.meta.url));
const scenario = process.argv[2] || 'all';
const roomName = () => 'r' + Math.random().toString(36).slice(2, 9);

function runProc(script, args, limitMs = 240000) {
  return new Promise((resolve) => {
    const child = spawn(process.execPath, [join(HERE, script), ...args], { stdio: ['ignore', 'pipe', 'pipe'], windowsHide: true });
    let out = '', err = '';
    child.stdout.on('data', (d) => { out += d; });
    child.stderr.on('data', (d) => { err += d; });
    const killer = setTimeout(() => child.kill(), limitMs);
    child.on('exit', (code) => {
      clearTimeout(killer);
      const lines = out.split('\n').filter((l) => l.startsWith('{'));
      const parsed = lines.map((l) => JSON.parse(l));
      resolve({ code, lines: parsed, json: parsed[parsed.length - 1] || null, err: err.slice(-600) });
    });
  });
}

// a few tries: a connect can time out once when the PC is busy
async function getJson(port, path, tries = 4) {
  for (let i = 1; ; i++) {
    try {
      return await new Promise((resolve, reject) => {
        http.get({ host: '127.0.0.1', port, path }, (res) => {
          let b = '';
          res.on('data', (d) => { b += d; });
          res.on('end', () => resolve(JSON.parse(b || 'null')));
        }).on('error', reject);
      });
    } catch (e) {
      if (i >= tries) throw e;
      await new Promise((r) => setTimeout(r, 300));
    }
  }
}

// the relay as a child process; resolves with its port once it listens
function startRelay(extra) {
  return new Promise((resolve, reject) => {
    const child = spawn(process.execPath, [join(HERE, 'relay.mjs'), '--ttl', '400', ...extra], { stdio: ['ignore', 'pipe', 'inherit'], windowsHide: true });
    let buf = '';
    child.stdout.on('data', (d) => {
      buf += d;
      const m = buf.match(/"port":(\d+)/);
      if (m) resolve({ child, port: +m[1], stats: () => getJson(+m[1], '/stats'), quit: () => new Promise((res) => http.get({ host: '127.0.0.1', port: +m[1], path: '/quit' }, (r) => { r.resume(); r.on('end', res); }).on('error', res)) });
    });
    child.on('error', reject);
  });
}

function save(name, data) {
  writeFileSync(join(HERE, 'results-' + name + '.json'), JSON.stringify(data, null, 1) + '\n');
}

async function delayScenario() {
  const cfgs = [{ D: 3, delay: 0, jitter: 0, ticks: 200, label: 'baseline' }];
  for (const delay of [40, 120]) for (const D of [2, 3, 4, 6]) cfgs.push({ D, delay, jitter: delay / 2, ticks: 100, label: `D${D}-${delay}ms` });
  const results = [];
  let next = 0;
  const worker = async () => {
    while (next < cfgs.length) {
      const c = cfgs[next++];
      const relay = await startRelay(['--delay', String(c.delay), '--jitter', String(c.jitter)]);
      const room = roomName();
      const common = ['--port', String(relay.port), '--room', room, '--D', String(c.D), '--ticks', String(c.ticks), '--paced', '1'];
      const [a, b] = await Promise.all([
        runProc('client.mjs', [...common, '--slot', '0', '--pseed', '1']),
        runProc('client.mjs', [...common, '--slot', '1', '--pseed', '2']),
      ]);
      await relay.quit();
      results.push({ label: c.label, D: c.D, delayMs: c.delay, jitterMs: c.jitter, ticks: c.ticks, slot0: a.json, slot1: b.json, errs: [a.err, b.err].filter(Boolean) });
      console.error('done', c.label);
    }
  };
  await Promise.all([worker(), worker(), worker()]);
  results.sort((x, y) => cfgs.findIndex((c) => c.label === x.label) - cfgs.findIndex((c) => c.label === y.label));
  return results;
}

async function warScenario() {
  const relay = await startRelay([]);
  const room = roomName();
  const common = ['--port', String(relay.port), '--room', room, '--D', '3', '--ticks', '6000'];
  const s0 = await relay.stats();
  const [a, b] = await Promise.all([runProc('client.mjs', [...common, '--slot', '0', '--pseed', '1']), runProc('client.mjs', [...common, '--slot', '1', '--pseed', '2'])]);
  const s1 = await relay.stats();
  await relay.quit();
  return { ticks: 6000, slot0: a.json, slot1: b.json, relayBefore: s0, relayAfter: s1 };
}

async function cutScenario(N, K) {
  const relay = await startRelay([]);
  const room = roomName();
  const common = ['--port', String(relay.port), '--room', room, '--D', '3', '--ticks', String(N), '--peace', '1'];
  const A = runProc('client.mjs', [...common, '--slot', '0', '--pseed', '1']);
  const b1 = await runProc('client.mjs', [...common, '--slot', '1', '--pseed', '2', '--cut', String(K)]);
  const midStats = await relay.stats();
  const b2 = await runProc('client.mjs', [...common, '--slot', '1', '--pseed', '3']);
  const a = await A;
  const endStats = await relay.stats();
  await relay.quit();
  return { N, K, cutClient: b1.json, rejoinClient: b2.json, slot0: a.json, relayAtCut: midStats, relayEnd: endStats, errs: [a.err, b1.err, b2.err].filter(Boolean) };
}

async function fakeScenario(rooms) {
  const relay = await startRelay([]);
  const s0 = await relay.stats();
  const f = await runProc('fake.mjs', ['--port', String(relay.port), '--rooms', String(rooms), '--secs', '3']);
  const s1 = await relay.stats();
  await relay.quit();
  const cpuMs = s1.cpuMs - s0.cpuMs, wallMs = s1.wallMs - s0.wallMs;
  return { rooms, fake: f.json, relayCpuMs: cpuMs, relayWallMs: wallMs, relayCpuPercent: (100 * cpuMs / wallMs).toFixed(1), relayRssMB: s1.rssMB, relayHeapMB: s1.heapMB, journalEntries: s1.journalEntries, msgsIn: s1.msgsIn, msgsOut: s1.msgsOut };
}

const out = {};
const t0 = Date.now();
const want = (name) => scenario === name || (scenario === 'all' && name !== 'long');
if (want('delay')) { out.delay = await delayScenario(); save('delay', out.delay); }
if (want('war')) { out.war = await warScenario(); save('war', out.war); }
if (want('cut')) {
  out.cutMid = await cutScenario(6000, 3000); save('cut-mid', out.cutMid);
  out.cutLate = await cutScenario(6000, 5950); save('cut-late', out.cutLate);
}
if (want('long')) { out.cut60 = await cutScenario(36000, 35950); save('cut-60min', out.cut60); }
if (want('fake')) {
  out.fake1 = await fakeScenario(1);
  out.fake50 = await fakeScenario(50);
  save('fake', { fake1: out.fake1, fake50: out.fake50 });
}
out.driverWallS = (Date.now() - t0) / 1000;
console.log(JSON.stringify(out, null, 1));
