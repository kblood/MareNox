// The recorded tunes of the web game, played in the browser over http, run by .github/workflows/web.yml after ends.mjs
// (never on the owner's PC):   node web/music.mjs web/built/site test-results/shots
// The site folder (the page and music/full/ beside it) is served on 127.0.0.1. The page is opened without ?test=1, so the
// sound is on, but its music volume and effects volume are 0: nothing is heard. The checks read the page's own state:
//   - the title's file is fetched, decoded to the length of music.json, and is the tune playing in the menu;
//   - a trial battle plays quorum-calm, then quorum-battle once a shot is near: each is the decoded file, looped at S and S+L;
//   - the loop's jump: a made-up tune rendered by the page's own FullMusic.start in an OfflineAudioContext, from 0 to S+L
//     and then from S+L back to S (the sample values are compared);
//   - muted stops the recorded tune; sound back starts it again;
//   - opened from file://, with ?test=1: the menu comes, nothing is fetched and nothing is played, no errors.
// Errors on the page or in the console fail the run; so does a check that does not hold. Log: music-report.txt.
import { chromium } from 'playwright';
import { mkdirSync, writeFileSync, readFileSync, existsSync } from 'node:fs';
import http from 'node:http';
import path from 'node:path';
import { pathToFileURL } from 'node:url';

const [, , siteArg = 'web/built/site', outArg = 'test-results/shots'] = process.argv;
const site = path.resolve(siteArg);
const out = path.resolve(outArg);
mkdirSync(out, { recursive: true });
if (!existsSync(path.join(site, 'mare-nox.html'))) {
  console.error('no page in ' + site);
  process.exit(1);
}

const TYPES = { '.html': 'text/html; charset=utf-8', '.js': 'text/javascript', '.mp3': 'audio/mpeg', '.json': 'application/json', '.png': 'image/png' };
const server = http.createServer((req, res) => {
  const rel = decodeURIComponent(new URL(req.url, 'http://x').pathname).replace(/^\/+/, '');
  const file = path.join(site, rel);
  if (!file.startsWith(site) || !existsSync(file)) {
    res.writeHead(404);
    res.end();
    return;
  }
  res.writeHead(200, { 'content-type': TYPES[path.extname(file)] || 'application/octet-stream' });
  res.end(readFileSync(file));
});
await new Promise((r) => server.listen(0, '127.0.0.1', r));
const base = 'http://127.0.0.1:' + server.address().port;

const errors = [];
const log = [];
const step = (m) => { log.push(m); console.log(m); };
const miss = (m) => { errors.push('MISS ' + m); step('MISS ' + m); };
const ok = (m) => step('ok   ' + m);

const music = JSON.parse(readFileSync(path.join(site, 'music', 'full', 'music.json'), 'utf8'));
const TOL = 1e-3;

const browser = await chromium.launch({
  headless: true,
  args: ['--mute-audio', '--autoplay-policy=no-user-gesture-required', '--no-sandbox', '--disable-gpu-sandbox'],
});
const context = await browser.newContext({ viewport: { width: 1280, height: 720 }, deviceScaleFactor: 1, acceptDownloads: true });
const page = await context.newPage();
const watch = (p, tag) => {
  p.on('console', (m) => { if (m.type() === 'error') errors.push('console error (' + tag + '): ' + m.text()); });
  p.on('pageerror', (e) => errors.push('page error (' + tag + '): ' + e.message));
  p.on('requestfailed', (r) => errors.push('request failed (' + tag + '): ' + r.url()));
};
watch(page, 'music');

// the page's own state, read in the page
const state = () => page.evaluate(() => {
  const s = window.nox && nox.sound;
  if (!s) return null;
  const f = s.fullNow;
  const entryOf = (name) => {
    const e = s.full && s.full.cached(name);
    return e ? { duration: e.buffer.duration, start: e.start, loop: e.loop, seconds: e.seconds } : null;
  };
  return {
    cur: s.cur,
    muted: s.muted,
    fullNow: f ? {
      name: f.name,
      loop: f.src.loop, loopStart: f.src.loopStart, loopEnd: f.src.loopEnd,
      sameBuffer: !!(s.full && s.full.cached(f.name)) && f.src.buffer === s.full.cached(f.name).buffer,
      fadeTo: f.gain.gain.value,
    } : null,
    entry: s.cur ? entryOf(s.cur) : null,
    decodedNames: s.full ? [...s.full.done.keys()] : [],
    hasBuffer: s.full ? true : false,
  };
});
// the page's copy of an entry without its buffer (for the log)
const plain = (e) => (e ? { duration: +e.duration.toFixed(3), start: e.start, loop: e.loop, seconds: e.seconds } : null);

// ---- 1. the menu: the title's file ----
await page.goto(base + '/mare-nox.html?lang=en', { waitUntil: 'load' });
await page.waitForFunction(() => !!document.querySelector('.menu') && !!window.nox && !!nox.sound, undefined, { timeout: 120000 });
await page.evaluate(() => { nox.sound.volume = { music: 0, effects: 0 }; });   // on, but silent
await page.waitForFunction(() => nox.sound.full && nox.sound.full.cached('title') && nox.sound.fullNow && nox.sound.fullNow.name === 'title', undefined, { timeout: 60000 })
  .then(() => ok('the menu plays the title tune from its file'), () => miss('the title tune is not played from its file in the menu'));
{
  const s = await state();
  step('menu state: ' + JSON.stringify({ cur: s.cur, muted: s.muted, fullNow: s.fullNow && { name: s.fullNow.name, loop: s.fullNow.loop, loopStart: s.fullNow.loopStart, loopEnd: s.fullNow.loopEnd, sameBuffer: s.fullNow.sameBuffer } }));
  const want = music.title;
  if (s.entry && Math.abs(s.entry.duration - want.seconds) <= 0.25) ok('title decoded: ' + s.entry.duration.toFixed(2) + ' s, music.json says ' + want.seconds);
  else miss('title decoded length ' + (s.entry && s.entry.duration) + ' against music.json ' + want.seconds);
  if (s.fullNow && s.fullNow.sameBuffer) ok('the title that plays is the decoded file (the same buffer)'); else miss('the title that plays is not the decoded file');
  const loopOk = want.loop === 0 ? (s.fullNow && s.fullNow.loop === false) : (s.fullNow && s.fullNow.loop && Math.abs(s.fullNow.loopStart - want.start) < TOL && Math.abs(s.fullNow.loopEnd - (want.start + want.loop)) < TOL);
  if (loopOk) ok('the title loops from ' + want.start + ' to ' + (want.start + want.loop) + ' s'); else miss('the title loop is not from S to S+L');
}
await page.screenshot({ path: path.join(out, 'music-menu.png') });

// ---- 2. a trial battle: quorum-calm at the start, quorum-battle once a shot is near ----
await page.evaluate(() => nox.start({ a: 0, b: 1, map: 0, seed: 1 }));
await page.waitForFunction(() => !!document.querySelector('.game-speed') && !!window.nox.core, undefined, { timeout: 60000 });
await page.waitForFunction(() => nox.sound.fullNow && nox.sound.fullNow.name === 'quorum-calm' && nox.sound.full.cached('quorum-calm'), undefined, { timeout: 60000 })
  .then(() => ok('calm in the battle: quorum-calm from its file'), () => miss('quorum-calm is not the file playing in the battle'));
{
  const s = await state();
  const want = music['quorum-calm'];
  step('calm state: ' + JSON.stringify({ cur: s.cur, fullNow: s.fullNow && { name: s.fullNow.name, loopStart: s.fullNow.loopStart, loopEnd: s.fullNow.loopEnd, sameBuffer: s.fullNow.sameBuffer }, entry: plain(s.entry) }));
  if (s.fullNow && s.fullNow.sameBuffer && Math.abs(s.fullNow.loopStart - want.start) < TOL && Math.abs(s.fullNow.loopEnd - (want.start + want.loop)) < TOL) ok('calm loops at its S and S+L');
  else miss('calm: the loop or the buffer is not as music.json says');
}

// the battle: the game runs on in steps of 50 ticks until a shot is near (a bounded number of steps)
let battleOn = false;
for (let i = 0; i < 300 && !battleOn; i++) {
  battleOn = await page.evaluate(() => { nox.advance(50); const f = nox.sound.fullNow; return !!f && /-battle$/.test(f.name); });
  if (!battleOn) await page.waitForTimeout(50);
}
if (battleOn) {
  await page.waitForFunction(() => nox.sound.fullNow && /-battle$/.test(nox.sound.fullNow.name) && nox.sound.full.cached(nox.sound.fullNow.name), undefined, { timeout: 60000 })
    .then(() => ok('in battle: the battle tune is the file playing'), () => miss('the battle tune is not the file playing'));
  const s = await state();
  const want = music[s.fullNow ? s.fullNow.name : 'quorum-battle'];
  step('battle state: ' + JSON.stringify({ cur: s.cur, fullNow: s.fullNow && { name: s.fullNow.name, loopStart: s.fullNow.loopStart, loopEnd: s.fullNow.loopEnd, sameBuffer: s.fullNow.sameBuffer }, entry: plain(s.entry) }));
  if (s.fullNow && s.fullNow.sameBuffer && want && Math.abs(s.fullNow.loopStart - want.start) < TOL && Math.abs(s.fullNow.loopEnd - (want.start + want.loop)) < TOL) ok('battle loops at its S and S+L');
  else miss('battle: the loop or the buffer is not as music.json says');
  await page.screenshot({ path: path.join(out, 'music-battle.png') });
} else {
  miss('no shot came near in 15000 ticks: the battle tune was not reached');
}

// muted: the recorded tune stops; sound back: it starts again
await page.evaluate(() => { nox.sound.muted = true; });
await page.waitForTimeout(200);
const mutedState = await state();
if (mutedState.muted && mutedState.fullNow === null) ok('muted: the recorded tune is stopped');
else miss('muted: the recorded tune still plays ' + JSON.stringify(mutedState.fullNow));
await page.evaluate(() => { nox.sound.muted = false; });
await page.waitForFunction(() => nox.sound.fullNow && nox.sound.fullNow.name === nox.sound.cur, undefined, { timeout: 10000 })
  .then(() => ok('sound back: the tune starts again from its file'), () => miss('the tune did not start again after the mute'));

// ---- 3. the loop's jump, by the page's own FullMusic.start, in an OfflineAudioContext with a made-up tune ----
const jump = await page.evaluate(async () => {
  const FM = nox.sound.full.constructor;
  const sr = 8000;
  const S = 1, L = 2, SECONDS = 4.5;             // 0.5 s before S... S=1 >= 0.5; SECONDS = S+L+2.5 >= S+L+0.5
  const off = new OfflineAudioContext(1, sr * 8, sr);
  const buf = off.createBuffer(1, Math.round(sr * SECONDS), sr);
  const d = buf.getChannelData(0);
  for (let i = 0; i < d.length; i++) {
    const t = i / sr;
    d[i] = Math.sin(2 * Math.PI * (220 + 110 * Math.floor(t * 4)) * t);   // a new tone each quarter second: each place in time is told apart
  }
  const fm = new FM({ ctx: off, base: null });
  const entry = { name: 'made', buffer: buf, start: S, loop: L, seconds: SECONDS };
  const src = fm.start(entry, off.destination);
  const rendered = await off.startRendering();
  const out = rendered.getChannelData(0);
  const at = (t) => Math.round(t * sr);
  let before = 0, after = 0, nb = 0, na = 0;
  for (let i = 0; i < at(S + L) - 5; i++) { before = Math.max(before, Math.abs(out[i] - d[i])); nb++; }
  for (let i = at(S + L) + 5; i < at(S + 2 * L) - 5; i++) { after = Math.max(after, Math.abs(out[i] - d[i - at(L)])); na++; }
  return { loop: src.loop, loopStart: src.loopStart, loopEnd: src.loopEnd, before, after, nb, na };
});
step('made-up tune: ' + JSON.stringify(jump));
if (jump.loop && Math.abs(jump.loopStart - 1) < TOL && Math.abs(jump.loopEnd - 3) < TOL && jump.before < 1e-4 && jump.after < 1e-4 && jump.na > 1000)
  ok('the loop jumps from S+L back to S: the first 3 s are the tune, then the second 2 s are the tune again from S');
else miss('the loop does not jump from S+L to S: ' + JSON.stringify(jump));

await page.close();

// ---- 4. opened from a file: muted, nothing fetched, nothing played ----
const filePage = await context.newPage();
watch(filePage, 'file');
const fetched = [];
filePage.on('request', (r) => { if (/music\//.test(r.url())) fetched.push(r.url()); });
await filePage.goto(pathToFileURL(path.join(site, 'mare-nox.html')).href + '?test=1&lang=en', { waitUntil: 'load' });
await filePage.waitForFunction(() => !!document.querySelector('.menu') && !!window.nox && !!nox.sound, undefined, { timeout: 120000 });
const fileState = await filePage.evaluate(() => ({ muted: nox.sound.muted, full: !!nox.sound.full, fullNow: !!nox.sound.fullNow }));
if (fileState.muted && !fileState.full && !fileState.fullNow && fetched.length === 0) ok('from file://: the menu comes, muted, no recorded tune and nothing fetched');
else miss('from file://: ' + JSON.stringify(fileState) + ' fetched ' + fetched.length);
await filePage.screenshot({ path: path.join(out, 'music-file.png') });
await filePage.close();

await context.close();
await browser.close();
server.close();

writeFileSync(path.join(out, 'music-report.txt'), log.join('\n') + '\n' + (errors.length ? errors.join('\n') + '\n' : 'no errors\n'));
if (errors.length) {
  console.error(errors.join('\n'));
  process.exit(1);
}
console.log('music check done, pictures in ' + out);
