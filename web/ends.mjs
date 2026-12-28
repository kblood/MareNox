// The ends of the web game, played in the browser with fast time, run by .github/workflows/web.yml after play.mjs
// (never on the owner's PC):   node web/ends.mjs web/built/mare-nox.html test-results/shots
// A mission won and one lost (their end boxes, with pictures), the sixth mission's end scenes (Quorum), the hidden
// ending in Danish (all three sixth missions won), Save in a war, a reload of the page, Continue, a saved file
// (File, then Load a saved game file) loaded again. Hooks: nox.mission and nox.end start and end a war; nox.progress
// marks a mission won; nox.saveNow and nox.core read the state. No click is made by a hook.
// Pictures go to the same folder as shots.mjs, named ends-*.png, the log to ends-report.txt. Any error fails the run.
import { chromium } from 'playwright';
import { mkdirSync, writeFileSync, readFileSync } from 'node:fs';
import path from 'node:path';
import { pathToFileURL } from 'node:url';

const [, , bundleArg = 'web/built/mare-nox.html', outArg = 'test-results/shots'] = process.argv;
const bundle = path.resolve(bundleArg);
const out = path.resolve(outArg);
mkdirSync(out, { recursive: true });

const DESK = { width: 1280, height: 720 };
const errors = [];
const log = [];
const step = (m) => { log.push(m); console.log(m); };
const miss = (m) => { errors.push('MISS ' + m); step('MISS ' + m); };
const ok = (m) => step('ok   ' + m);

const browser = await chromium.launch({
  headless: true,
  args: ['--mute-audio', '--autoplay-policy=no-user-gesture-required', '--no-sandbox', '--disable-gpu-sandbox'],
});
// one context: the progress and the saves are the browser's storage, and they carry from one page load to the next
const context = await browser.newContext({ viewport: DESK, deviceScaleFactor: 1, acceptDownloads: true });
let page = await context.newPage();
const watchPage = (p) => {
  p.on('console', (m) => { if (m.type() === 'error') errors.push('console error (ends): ' + m.text()); });
  p.on('pageerror', (e) => errors.push('page error (ends): ' + e.message));
  p.on('requestfailed', (r) => errors.push('request failed (ends): ' + r.url()));
};
watchPage(page);

const url = (lang) => pathToFileURL(bundle).href + '?test=1&lang=' + lang;
async function open(lang) {
  await page.goto(url(lang), { waitUntil: 'load' });
  await page.waitForFunction(() => document.title === 'ready', undefined, { timeout: 120000 });
}
async function shot(name) {
  await page.screenshot({ path: path.join(out, 'ends-' + name + '.png') });
  step('picture ends-' + name + '.png');
}
// the story: a click goes on; a few pictures on the way; stops when a condition holds (or after maxMs)
async function throughStory(maxMs, tag, done) {
  const until = Date.now() + maxMs;
  let n = 0;
  while (Date.now() < until) {
    if (await done()) return true;
    if (await page.locator('canvas.stage').count()) {
      await page.waitForTimeout(2500);
      n++;
      if (n <= 6) await shot('story-' + tag + '-' + String(n).padStart(2, '0'));
      await page.locator('canvas.stage').click({ timeout: 1000 }).catch(() => {});
      await page.keyboard.press('1');            // at a choice the answer is 1 (a key goes on too)
    }
    await page.waitForTimeout(300);
  }
  return done();
}
const inMenuList = () => page.locator('.cmp-row').count().then((n) => n > 0);
const inWar = () => page.locator('.game-speed').count().then((n) => n > 0);
// the end box of the war: the title and the buttons
async function endTitle() {
  await page.locator('.end').waitFor({ timeout: 15000 });
  await page.waitForTimeout(500);
  return (await page.locator('.end-title').innerText()).trim();
}
const goBtn = (re) => page.locator('.end-go button').filter({ hasText: re }).first();

// ---- 1. a mission won (Quorum 1) and one lost (Quorum 2): their end boxes ----
await open('en');
const SEED = 7;
await page.evaluate((seed) => nox.mission(0, 0, seed), SEED);
await page.waitForFunction(() => !!window.nox.core && !!document.querySelector('.game-speed'), undefined, { timeout: 60000 });
await page.waitForTimeout(500);
await page.evaluate(() => nox.advance(600)); // a minute of game time: the end box has numbers
await page.evaluate(() => nox.end(true));
const wonTitle = await endTitle();
if (/Victory|Sejr/i.test(wonTitle)) ok('mission 1 won, the end says: ' + wonTitle); else miss('mission 1 end is not a victory: ' + wonTitle);
await shot('won-quorum-1');
const wonWords = await page.locator('.cmp-end-words').innerText().catch(() => '');
if (wonWords.trim()) ok('the win has its words: ' + wonWords.replace(/\s+/g, ' ').slice(0, 100)); else miss('no words in the win end box');
await goBtn(/^To missions$|^Til opgaver$/).click();
await page.waitForTimeout(500);
if (await inMenuList()) ok('after a win the list of missions shows'); else miss('no list after the win');

await page.evaluate((seed) => nox.mission(0, 1, seed), SEED);
await page.waitForFunction(() => !!document.querySelector('.game-speed'), undefined, { timeout: 60000 });
await page.waitForTimeout(500);
await page.evaluate(() => nox.advance(600)); // a minute of game time: the end box has numbers
await page.evaluate(() => nox.end(false));
const lostTitle = await endTitle();
if (/Defeat|Nederlag/i.test(lostTitle)) ok('mission 2 lost, the end says: ' + lostTitle); else miss('mission 2 end is not a defeat: ' + lostTitle);
await shot('lost-quorum-2');
await goBtn(/^Try again$|^Prøv igen$/).click();              // the same mission again, with a new seed
await page.waitForFunction(() => !!document.querySelector('.game-speed') && !document.querySelector('.end'), undefined, { timeout: 30000 })
  .then(() => ok('Try again plays the lost mission again'), () => miss('Try again did not start a new war'));
await page.evaluate(() => nox.advance(600)); // a minute of game time: the end box has numbers
await page.evaluate(() => nox.end(false));
await endTitle();
await goBtn(/^To missions$|^Til opgaver$/).click();
await throughStory(60000, 'defeat', inMenuList);          // a lost mission plays the defeat scene, then the list
await page.waitForTimeout(300);

// ---- 2. the sixth mission of Quorum: its win scene and the side's end scenes ----
for (let k = 0; k < 5; k++) await page.evaluate((k) => nox.progress.markWon(0, k), k);   // missions 1 to 5 of the Quorum
await page.evaluate((seed) => nox.mission(0, 5, seed), SEED);
await page.waitForFunction(() => !!document.querySelector('.game-speed'), undefined, { timeout: 60000 });
await page.waitForTimeout(500);
await page.evaluate(() => nox.advance(600)); // a minute of game time: the end box has numbers
await page.evaluate(() => nox.end(true));
const sixthTitle = await endTitle();
if (/Victory|Sejr/i.test(sixthTitle)) ok('mission 6 of the Quorum won: ' + sixthTitle); else miss('mission 6 end is not a victory');
await shot('won-quorum-6');
await goBtn(/^Next$|^Næste$/).click();
const sixthDone = await throughStory(120000, 'quorum-6', inMenuList);
await shot('quorum-6-after-scenes');
if (sixthDone) ok('the sixth mission: its win and the end scenes of the Quorum were played, then the list'); else miss('the scenes of the Quorum sixth mission did not end');

// ---- 3. the hidden ending in Danish: the sixth missions of all three sides won ----
// the Quorum's sixth is won (above); the Mandate's sixth is marked here; the Remnant's is won by the war below
for (const s of [1, 2]) for (let k = 0; k < 5; k++) await page.evaluate(({ s, k }) => nox.progress.markWon(s, k), { s, k });
await page.evaluate(() => nox.progress.markWon(1, 5));
await open('da');
await page.evaluate((seed) => nox.mission(2, 5, seed), SEED);
await page.waitForFunction(() => !!document.querySelector('.game-speed'), undefined, { timeout: 60000 });
await page.waitForTimeout(500);
await page.evaluate(() => nox.advance(600)); // a minute of game time: the end box has numbers
await page.evaluate(() => nox.end(true));
const daTitle = await endTitle();
if (/Sejr/i.test(daTitle)) ok('in Danish the end says: ' + daTitle); else miss('the Danish end does not say Sejr: ' + daTitle);
await shot('won-remnant-6-da');
await goBtn(/^Næste$/).click();
const hidden = await throughStory(120000, 'hidden', inMenuList);
await shot('hidden-ending-after');
if (hidden) ok('the hidden ending played and the list came back'); else miss('the hidden ending did not end');

// ---- 4. Save in a war, a reload of the page, Continue (in English: the labels are asked for in English) ----
await open('en');
await page.evaluate(() => nox.start({ a: 0, b: 1, map: 0, seed: 3 }));
await page.waitForFunction(() => !!document.querySelector('.game-speed'), undefined, { timeout: 60000 });
await page.waitForTimeout(1200);
await page.keyboard.press('p');                       // paused: the tick is still
await page.waitForTimeout(300);
const ticksSaved = await page.evaluate(() => nox.core.ticks());
await page.getByRole('button', { name: 'Save', exact: true }).first().click();
const saveNote = await page.locator('.game-save-note').first().innerText().catch(() => '');
if (/Saved|Gemt/.test(saveNote)) ok('Save: the note says ' + saveNote); else miss('Save gave no note');
await shot('save-battle');
const stored = await page.evaluate(() => { const s = window.localStorage; let n = 0; for (let i = 0; i < s.length; i++) if (/manual|save/i.test(s.key(i))) n++; return n; });
if (stored > 0) ok('the save is in the browser storage'); else miss('no save key in the browser storage');

await page.reload({ waitUntil: 'load' });
await page.waitForFunction(() => document.title === 'ready', undefined, { timeout: 120000 });
const cont = page.getByRole('button', { name: /^Continue|^Fortsæt/ }).first();
if (await cont.count()) ok('after the reload the title has Continue'); else miss('no Continue after the reload');
await shot('title-after-reload');
await cont.click();
await page.waitForFunction(() => !!document.querySelector('.game-speed') && !!window.nox.core, undefined, { timeout: 60000 });
await page.waitForTimeout(400);
const ticksBack = await page.evaluate(() => nox.core.ticks());
if (Math.abs(ticksBack - ticksSaved) <= 20) ok('Continue: the war is at the saved time (' + ticksBack + ' ticks, saved at ' + ticksSaved + ')');
else miss('Continue is at ' + ticksBack + ' ticks, saved at ' + ticksSaved);
await shot('continued');

// ---- 5. a saved file: File downloads it; the title loads it again ----
const [download] = await Promise.all([
  page.waitForEvent('download', { timeout: 20000 }),
  page.getByRole('button', { name: 'File', exact: true }).first().click(),
]);
const file = path.join(out, 'ends-saved-game.json');
await download.saveAs(file);
const text = readFileSync(file, 'utf8');
if (text.length > 100) ok('File: a saved game file of ' + text.length + ' bytes'); else miss('the file is empty');

await page.locator('.game-menu').first().click();   // back to the title
await page.waitForTimeout(500);
await page.reload({ waitUntil: 'load' });
await page.waitForFunction(() => document.title === 'ready', undefined, { timeout: 120000 });
// clear the browser's copies of the war first, so that the file is the only way back
await page.evaluate(() => { for (const k of Object.keys(window.localStorage)) if (k.startsWith('mare-nox.save')) window.localStorage.removeItem(k); });
await page.reload({ waitUntil: 'load' });
await page.waitForFunction(() => document.title === 'ready', undefined, { timeout: 120000 });
const [chooser] = await Promise.all([
  page.waitForEvent('filechooser', { timeout: 20000 }),
  page.getByRole('button', { name: /^Load a saved game file|^Hent et gemt/ }).first().click(),
]);
await chooser.setFiles(file);
await page.waitForFunction(() => !!document.querySelector('.game-speed') && !!window.nox.core, undefined, { timeout: 60000 });
await page.waitForTimeout(400);
const ticksFile = await page.evaluate(() => nox.core.ticks());
if (Math.abs(ticksFile - ticksSaved) <= 20) ok('the saved file loads again: ' + ticksFile + ' ticks'); else miss('the file loads at ' + ticksFile + ' ticks, saved at ' + ticksSaved);
await shot('loaded-from-file');

await page.close();
await context.close();
await browser.close();

writeFileSync(path.join(out, 'ends-report.txt'), log.join('\n') + '\n' + (errors.length ? errors.join('\n') + '\n' : 'no errors\n'));
if (errors.length) {
  console.error(errors.join('\n'));
  process.exit(1);
}
console.log('ends check done, pictures in ' + out);
