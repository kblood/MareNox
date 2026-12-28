// The saves and the progress in the browser, when they break: run by .github/workflows/web.yml after ends.mjs (never on the
// owner's PC):   node web/breaks.mjs web/built/mare-nox.html test-results/shots
// 1. Two tabs on one storage: each mark (a won mission) stays, a third page reads both.
// 2. A browser that refuses every write to its storage: Save says so in words, the war goes on, the progress still works.
// 3. A saved entry that is not a whole save (its war is cut): Continue refuses it in words and the title stays.
// Hooks: nox.progress, nox.mission, nox.advance, nox.core. Any error in a page, a console error or a MISS fails the run.
// The log goes to breaks-report.txt in the pictures' folder (no pictures here).
import { chromium } from 'playwright';
import { mkdirSync, writeFileSync } from 'node:fs';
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
const ok = (m) => step('ok   ' + m);
const miss = (m) => { errors.push('MISS ' + m); step('MISS ' + m); };
const url = pathToFileURL(bundle).href + '?test=1&lang=en';

const browser = await chromium.launch({
  headless: true,
  args: ['--mute-audio', '--autoplay-policy=no-user-gesture-required', '--no-sandbox', '--disable-gpu-sandbox'],
});

function watch(p, tag) {
  p.on('console', (m) => { if (m.type() === 'error') errors.push(`console error (${tag}): ${m.text()}`); });
  p.on('pageerror', (e) => errors.push(`page error (${tag}): ${e.message}`));
  p.on('requestfailed', (r) => errors.push(`request failed (${tag}): ${r.url()}`));
}
async function open(p) {
  await p.goto(url, { waitUntil: 'load' });
  await p.waitForFunction(() => document.title === 'ready', undefined, { timeout: 120000 });
}

// ---- 1. two tabs: both marks stay ----
{
  const context = await browser.newContext({ viewport: DESK, deviceScaleFactor: 1 });
  const a = await context.newPage();
  watch(a, 'tab a');
  const b = await context.newPage();
  watch(b, 'tab b');
  await open(a);
  await open(b);                                   // both read the storage before any mark
  await a.evaluate(() => nox.progress.markWon(0, 0));
  await b.evaluate(() => nox.progress.markWon(0, 1));
  const c = await context.newPage();
  watch(c, 'tab c');
  await open(c);
  const won = await c.evaluate(() => [nox.progress.won(0, 0), nox.progress.won(0, 1)]);
  if (won[0] && won[1]) ok('two tabs: both marks are kept ' + JSON.stringify(won));
  else miss('two tabs: a mark was lost ' + JSON.stringify(won));
  await context.close();
}

// ---- 2. a storage that refuses every write ----
{
  const context = await browser.newContext({ viewport: DESK, deviceScaleFactor: 1 });
  await context.addInitScript(() => {
    Storage.prototype.setItem = function refuse() { throw new DOMException('the storage is full', 'QuotaExceededError'); };
  });
  const p = await context.newPage();
  watch(p, 'full storage');
  await open(p);
  await p.evaluate(() => nox.mission(0, 0, 7));
  await p.waitForFunction(() => !!document.querySelector('.game-save') && !!window.nox.core, undefined, { timeout: 60000 });
  await p.waitForTimeout(400);
  await p.locator('.game-save').click();
  const note = await p.locator('.game-save-note').innerText({ timeout: 5000 }).catch(() => '');
  if (/could not be saved/i.test(note)) ok('a full storage: Save says so in words (' + note + ')');
  else miss('a full storage: Save says ' + JSON.stringify(note));
  const t0 = await p.evaluate(() => nox.core.ticks());
  await p.evaluate(() => nox.advance(100));
  const t1 = await p.evaluate(() => nox.core.ticks());
  if (t1 > t0) ok('a full storage: the war goes on (' + t0 + ' to ' + t1 + ' ticks)');
  else miss('a full storage: the war stopped at ' + t0 + ' ticks');
  const kept = await p.evaluate(() => { nox.progress.markWon(0, 0); return [nox.progress.won(0, 0), nox.progress.kept]; });
  if (kept[0] && !kept[1]) ok('a full storage: the progress lives for this visit');
  else miss('a full storage: progress ' + JSON.stringify(kept));
  await context.close();
}

// ---- 3. a saved entry that is not a whole save: Continue says so, the title stays ----
{
  const context = await browser.newContext({ viewport: DESK, deviceScaleFactor: 1 });
  const p = await context.newPage();
  watch(p, 'cut save');
  await open(p);
  // the head of a save and nothing more: the war is cut short
  await p.evaluate(() => window.localStorage.setItem('mare-nox.save.v1', JSON.stringify({
    v: 1, when: new Date().toISOString(), kind: 'free', a: 0, b: 1, map: 0, seed: 1, level: 0, war: 'TU9OWA==',
  })));
  await p.reload({ waitUntil: 'load' });
  await p.waitForFunction(() => document.title === 'ready', undefined, { timeout: 120000 });
  const cont = p.getByRole('button', { name: /^Continue/ }).first();
  if (await cont.count()) ok('the title offers Continue for the entry');
  else miss('the title does not offer Continue for the entry');
  await cont.click({ timeout: 5000 }).catch(() => miss('Continue could not be clicked'));
  await p.waitForTimeout(500);
  const text = await p.locator('body').innerText();
  if (/cut short/i.test(text)) ok('Continue refuses a cut save in words');
  else miss('Continue did not refuse the cut save in words');
  if (await p.getByRole('button', { name: /^Campaign/ }).count()) ok('the title stays after the refusal');
  else miss('the title did not stay after the refusal');
  await context.close();
}

await browser.close();

writeFileSync(path.join(out, 'breaks-report.txt'), log.join('\n') + '\n' + (errors.length ? errors.join('\n') + '\n' : 'no errors\n'));
if (errors.length) {
  console.error(errors.join('\n'));
  process.exit(1);
}
console.log('breaks check done');
