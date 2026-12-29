// The play check of the web game, run by .github/workflows/web.yml after shots.mjs (never on the owner's PC):
//   node web/play.mjs web/built/mare-nox.html test-results/shots
// It plays the way a person does, with the mouse and the keys: the campaign (the introduction and the briefing of
// quorum-1, the hive, the motes, the field and the petals, then the war to its end: a win, then the list with mission 2
// open), mandate-1 and remnant-1 with orders, and a trial war as the Remnant: a second shaft, the units sent through
// the tunnel, a mine laid by the mouse and by the M key.
// The only things a hook does: nox.centre moves the camera to a tile (a person scrolls), nox.pageAt tells where a tile is
// on the screen, and the core's state is read (to know what stands and where). No click is made by a hook.
// A step that does not work is logged as MISS and the run goes on. An error on the page or in the console fails the run.
// Pictures go to the same folder as shots.mjs, named play-*.png, and the log to play-report.txt.
import { chromium } from 'playwright';
import { mkdirSync, writeFileSync } from 'node:fs';
import path from 'node:path';
import { pathToFileURL } from 'node:url';

const [, , bundleArg = 'web/built/mare-nox.html', outArg = 'test-results/shots'] = process.argv;
const bundle = path.resolve(bundleArg);
const out = path.resolve(outArg);
mkdirSync(out, { recursive: true });

const DESK = { width: 1280, height: 720 };
const SIDE_NAMES = ['The Quorum', 'The Mandate', 'The Remnant'];
const errors = [];
const log = [];
const step = (m) => { log.push(m); console.log(m); };
const miss = (m) => step('MISS ' + m);
const ok = (m) => step('ok   ' + m);

const browser = await chromium.launch({
  headless: true,
  args: ['--mute-audio', '--autoplay-policy=no-user-gesture-required', '--no-sandbox', '--disable-gpu-sandbox'],
});
// one context for the whole run: the campaign's progress (the browser's storage) carries from one part to the next
const context = await browser.newContext({ viewport: DESK, deviceScaleFactor: 1 });
const page = await context.newPage();
page.on('console', (m) => { if (m.type() === 'error') errors.push('console error (play): ' + m.text()); });
page.on('pageerror', (e) => errors.push('page error (play): ' + e.message));
page.on('requestfailed', (r) => errors.push('request failed (play): ' + r.url()));

await page.goto(pathToFileURL(bundle).href + '?test=1&lang=en', { waitUntil: 'load' });
await page.waitForFunction(() => document.title === 'ready', undefined, { timeout: 120000 });

async function shot(name) {
  await page.screenshot({ path: path.join(out, 'play-' + name + '.png') });
  step('picture play-' + name + '.png');
}

// a person's click on a button by its visible name
async function press(role, name, opts = {}) {
  await page.getByRole(role, { name, exact: true, ...opts }).first().click();
  await page.waitForTimeout(400);
}

// the story (the introduction and the briefings): a click on the picture goes on; a person reads a while first
async function throughStory(maxMs, tag) {
  const until = Date.now() + maxMs;
  let n = 0;
  while (Date.now() < until) {
    if (await page.locator('.game-speed').count()) return true;
    if (await page.locator('canvas.stage').count()) {
      n++;
      await page.waitForTimeout(4000);
      if (n <= 6) await shot('story-' + tag + '-' + String(n).padStart(2, '0'));
      if (await page.locator('.game-speed').count()) return true;
      await page.locator('canvas.stage').click({ timeout: 1000 }).catch(() => {});
      await page.waitForTimeout(400);
    } else {
      await page.waitForTimeout(500);
    }
  }
  return (await page.locator('.game-speed').count()) > 0;
}

// the war has started and the core runs: wait for its top bar
const warStarted = (ms) => page.waitForFunction(() => !!document.querySelector('.game-speed') && !!window.nox.core, undefined, { timeout: ms });

// the speed: x4 (the person's choice to save time; the game is the same at every speed)
async function fast() {
  await page.getByRole('button', { name: 'x4', exact: true }).click().catch(() => {});
}

// ---- helpers that read the core and put the mouse where a tile is ----
// the first building of ours (slot 0) of a kind; its tile
const ownBuilding = (id) => page.evaluate((id) => {
  const c = nox.core;
  const k = c.roster.buildings.findIndex((b) => b.id === id);
  for (let b = 0; b < c.BPS; b++) if (c.b_kind[b] === k) return { b, x: c.b_x[b], y: c.b_y[b], left: c.b_left[b] };
  return null;
}, id);
// the first building of ours that stands (not building any more)
const ownBuilt = (id) => page.evaluate((id) => {
  const c = nox.core;
  const k = c.roster.buildings.findIndex((b) => b.id === id);
  for (let b = 0; b < c.BPS; b++) if (c.b_kind[b] === k && c.b_left[b] === 0) return true;
  return false;
}, id);
const ownUnitsOf = (id) => page.evaluate((id) => {
  const c = nox.core;
  const k = c.roster.units.findIndex((u) => u.id === id);
  const out = [];
  for (let u = 0; u < c.UPS; u++) if (c.u_kind[u] === k) out.push({ u, x: c.u_x[u], y: c.u_y[u] });
  return out;
}, id);
// a free square for a building, the nearest to (x0, y0) by rings
const freeSquares = (id, x0, y0, n) => page.evaluate(({ id, x0, y0, n }) => {
  const c = nox.core;
  const k = c.roster.buildings.findIndex((b) => b.id === id);
  const out = [];
  for (let r = 0; r < 14 && out.length < n; r++) {
    for (let y = y0 - r; y <= y0 + r; y++) {
      for (let x = x0 - r; x <= x0 + r; x++) {
        if (Math.max(Math.abs(x - x0), Math.abs(y - y0)) !== r) continue;
        if (x < 0 || y < 0 || x >= c.W || y >= c.W) continue;
        if (c.canBuild(k, x, y)) out.push({ x, y });
      }
    }
  }
  return out.slice(0, n);
}, { id, x0, y0, n });
// the screen place of a tile (after the camera is brought there: a person scrolls the map)
async function clickTile(x, y, button = 'left') {
  await page.evaluate(({ x, y }) => nox.centre(x, y), { x, y });
  const at = await page.evaluate(({ x, y }) => nox.pageAt(x, y), { x, y });
  await page.mouse.move(at.x, at.y);
  await page.waitForTimeout(120);
  await page.mouse.click(at.x, at.y, { button });
  await page.waitForTimeout(250);
}
// a free tile of open ground near (x0, y0), for a move (no unit, no building, no rock or boulder)
const openTileNear = (x0, y0) => page.evaluate(({ x0, y0 }) => {
  const c = nox.core;
  for (let r = 3; r < 10; r++) {
    for (let y = y0 - r; y <= y0 + r; y++) {
      for (let x = x0 - r; x <= x0 + r; x++) {
        if (Math.max(Math.abs(x - x0), Math.abs(y - y0)) !== r) continue;
        if (x < 2 || y < 2 || x >= c.W - 2 || y >= c.W - 2) continue;
        const tt = y * c.W + x, g = c.m_ground[tt];
        if (!c.m_occ[tt] && !(g & 0x80)) return { x, y };
      }
    }
  }
  return { x: x0, y: y0 };
}, { x0, y0 });
// a person picks an item of a list: the first enabled row with that name
async function pickItem(panel, name) {
  const row = page.locator(panel + ' .mn-item:not(.mn-off)', { hasText: name }).first();
  if ((await row.count()) === 0) return false;
  await row.click();
  await page.waitForTimeout(250);
  return true;
}
// a building from the build list, then a green square near (x0, y0): the next one is tried when a click does not place
async function build(id, label, x0, y0) {
  if (!(await pickItem('.mn-build', label))) return miss('no ' + label + ' in the build list');
  await page.waitForFunction(() => nox.ui.placing !== null, undefined, { timeout: 10000 }).catch(() => {});
  const cands = await freeSquares(id, x0, y0, 4);
  if (!cands.length) { await page.keyboard.press('Escape'); return miss('no free square for ' + label + ' near ' + x0 + ',' + y0); }
  for (const s of cands) {
    const before = await page.evaluate(() => nox.core.g_nb[0]);
    await clickTile(s.x, s.y);
    const why = await page.locator('.mn-msgs').innerText().catch(() => '');
    const placed = await page.waitForFunction((n) => nox.core.g_nb[0] > n, before, { timeout: 3000 }).then(() => true, () => false);
    if (placed) { ok(label + ' placed at ' + s.x + ',' + s.y); return true; }
    const placing = await page.evaluate(() => nox.ui.placing);
    step('try ' + label + ' at ' + s.x + ',' + s.y + ' did not place (still placing: ' + placing + '); the panel says: ' + why.replace(/\s+/g, ' ').slice(0, 140));
  }
  await page.keyboard.press('Escape');
  miss(label + ' not placed near ' + x0 + ',' + y0);
  return false;
}
// the first thing of the list of a selected building: makes one unit, and waits until it is out
async function makeUnit(label, id, waitMs) {
  const before = (await ownUnitsOf(id)).length;
  if (!(await pickItem('.mn-cmd', label))) return miss('no ' + label + ' in the list');
  await page.waitForFunction(({ id, before }) => {
    const c = nox.core;
    const k = c.roster.units.findIndex((u) => u.id === id);
    let n = 0;
    for (let u = 0; u < c.UPS; u++) if (c.u_kind[u] === k) n++;
    return n > before;
  }, { id, before }, { timeout: waitMs }).then(() => ok(label + ' is made'), () => miss(label + ' not made in time'));
}

// ---- 1. the campaign: quorum-1 from the first briefing to the end of the war ----
await press('button', 'Campaign');
await shot('01-campaign-menu');
await page.getByRole('button', { name: 'The Quorum' }).first().click();
await page.waitForTimeout(400);
await shot('02-quorum-missions');
await page.locator('.cmp-row').nth(0).click();
// the introduction once (this browser has not seen it), then the briefing, then the war
const quorumIn = await throughStory(240000, 'quorum');
if (!quorumIn) miss('the war of quorum-1 did not start');
await warStarted(60000);
step('quorum war: ticks at the first look ' + (await page.evaluate(() => nox.core.ticks())));
await shot('03-quorum-war-start');
const taskText = await page.locator('.cmp-task').innerText().catch(() => '');
const topText = await page.evaluate(() => document.querySelector('.game-speed').parentElement.innerText);
ok('task box: ' + taskText.replace(/\s+/g, ' ').slice(0, 120) + ' | top bar: ' + topText.replace(/\s+/g, ' '));
await fast();

// the hive at 10,20 as the mission says (a green square; the nearest free one if that is taken)
const hiveOk = await build('hive', 'Hive', 10, 20);
if (hiveOk) {
  await page.waitForFunction(() => {
    const c = nox.core;
    const k = c.roster.buildings.findIndex((b) => b.id === 'hive');
    for (let b = 0; b < c.BPS; b++) if (c.b_kind[b] === k && c.b_left[b] === 0) return true;
    return false;
  }, undefined, { timeout: 120000 }).then(() => ok('the hive stands'), () => miss('the hive is not finished in 2 min'));
  const hive = await ownBuilding('hive');
  if (hive) {
    // select the hive (click on it), make three motes from its list, then give it the field by a click on the ground
    await clickTile(hive.x + 1, hive.y + 1);
    await makeUnit('Mote', 'mote', 60000);
    await makeUnit('Mote', 'mote', 60000);
    await makeUnit('Mote', 'mote', 60000);
    await clickTile(hive.x + 1, hive.y + 1);
    await clickTile(18, 16);
    const field = await page.waitForFunction(() => /Field set|Felt sat/.test(document.querySelector('.mn-msgs') ? document.querySelector('.mn-msgs').textContent : ''), undefined, { timeout: 8000 }).then(() => true, () => false);
    if (field) ok('the field is set (the message says so)'); else miss('no message that the field is set');
  }
}
await shot('04-quorum-hive-motes');
// petals for power, at 4,22 (the second line of the mission's play)
await build('petals', 'Petals', 4, 22);

// the war to its end: a picture each minute of the game, then the end box (a win or a loss)
let endBox = false;
for (let i = 0; i < 9 && !endBox; i++) {
  endBox = await page.locator('.end').waitFor({ timeout: 60000 }).then(() => true, () => false);
  if (!endBox) await shot('05-quorum-mid-' + i);
}
if (!endBox) miss('the war of quorum-1 did not end in 9 minutes');
if (endBox) {
  await page.waitForTimeout(700);
  const title = await page.locator('.end-title').innerText();
  ok('the end says: ' + title);
  await shot('06-quorum-end');
  if (/Victory|Sejr/i.test(title)) {
    await page.locator('.end-go button').filter({ hasText: /^(To missions|Til opgaver)$/ }).first().click();
    await page.waitForTimeout(500);
    await shot('07-quorum-list-after-win');
    const rows = await page.locator('.cmp-row').allInnerTexts();
    const ticked = rows.length > 0 && /✓/.test(rows[0]);
    const second = await page.locator('.cmp-row').nth(1).isDisabled();
    if (ticked) ok('mission 1 is ticked: ' + rows[0].replace(/\s+/g, ' ')); else miss('mission 1 is not ticked');
    if (!second) ok('mission 2 is open: ' + rows[1].replace(/\s+/g, ' ')); else miss('mission 2 is still locked');
  } else {
    miss('quorum-1 was lost (the clock or the helium)');
    await page.locator('.end-go button').filter({ hasText: /^(To missions|Til opgaver)$/ }).first().click();
    await throughStory(20000);
  }
}

// ---- 2. mandate-1 and remnant-1: their briefings, then orders in the war ----
// a unit of ours that the mission gives at the start is chosen with a click and moved on the ground
async function orders(sideIndex, unitId) {
  const units = await ownUnitsOf(unitId);
  if (!units.length) return miss('no ' + unitId + ' of ours to move');
  const u = units[0];
  await clickTile(u.x, u.y);
  const sel = await page.evaluate(() => nox.ui.selected.size);
  const to = await openTileNear(u.x + 4, u.y - 3);
  step('move ' + unitId + ' from ' + u.x + ',' + u.y + ' to ' + to.x + ',' + to.y);
  await clickTile(to.x, to.y);
  await page.waitForTimeout(3000);
  const now = (await ownUnitsOf(unitId))[0];
  const msgs = await page.locator('.mn-msgs').innerText().catch(() => '');
  const core_ = await page.evaluate(({ unitId }) => {
    const c = nox.core;
    const k = c.roster.units.findIndex((x) => x.id === unitId);
    const out = [];
    for (let i = 0; i < c.UPS; i++) if (c.u_kind[i] === k) out.push({ u: i, x: c.u_x[i], y: c.u_y[i], mode: c.u_mode[i], tgt: c.u_tgt[i], hp: c.u_hp[i], cell: c.m_ground[c.u_y[i] * c.W + c.u_x[i]] });
    return out;
  }, { unitId });
  step('core state of the ' + unitId + 's after the order: ' + JSON.stringify(core_));
  if (now && (now.x !== u.x || now.y !== u.y)) ok(unitId + ' moved on the ground from ' + u.x + ',' + u.y + ' to ' + now.x + ',' + now.y);
  else miss(unitId + ' did not move from ' + u.x + ',' + u.y + ' (' + units.length + ' of them, ' + sel + ' selected; the panel says: ' + msgs.replace(/\s+/g, ' ').slice(0, 120) + ')');
  await shot('10-' + SIDE_NAMES[sideIndex].replace(/\W+/g, '').toLowerCase() + '-orders');
}
async function leaveWar() {
  await page.locator('.game-menu').first().click().catch(() => {});
  await page.waitForTimeout(500);
}

await page.getByRole('button', { name: 'Back', exact: true }).first().click();   // the list to the campaign
await page.getByRole('button', { name: 'The Mandate' }).first().click();
await page.waitForTimeout(400);
await page.locator('.cmp-row').nth(0).click();
if (await throughStory(120000, 'mandate')) {
  await warStarted(60000);
  await fast();
  await page.waitForTimeout(600);
  await shot('08-mandate-war-start');
  step('mandate start: landing ' + JSON.stringify(await ownBuilding('landing')) + ' haulers ' + JSON.stringify(await ownUnitsOf('hauler')) + ' ticks ' + (await page.evaluate(() => nox.core.ticks())));
  await build('refinery', 'Refinery', 6, 22);
  await orders(1, 'trooper');       // haulers drive by themselves: they take no order
  await leaveWar();
} else {
  miss('the war of mandate-1 did not start');
}

await page.getByRole('button', { name: 'Back', exact: true }).first().click();    // the list to the campaign
await page.getByRole('button', { name: 'The Remnant' }).first().click();
await page.waitForTimeout(400);
await page.locator('.cmp-row').nth(0).click();
if (await throughStory(120000, 'remnant')) {
  await warStarted(60000);
  await fast();
  await page.waitForTimeout(600);
  await shot('09-remnant-war-start');
  await orders(2, 'rider');
  await leaveWar();
} else {
  miss('the war of remnant-1 did not start');
}

// ---- 3. a trial war as the Remnant against the Mandate: a second shaft, the tunnel, a mine ----
await page.getByRole('button', { name: 'Back', exact: true }).first().click();    // the list to the campaign
await page.getByRole('button', { name: 'Back', exact: true }).first().click();    // the campaign to the menu
await page.waitForTimeout(300);
await page.getByRole('button', { name: 'Trial battle', exact: true }).click();
await page.locator('.setup-row').nth(0).getByRole('button', { name: SIDE_NAMES[2], exact: true }).click();
await page.locator('.setup-row').nth(1).getByRole('button', { name: SIDE_NAMES[1], exact: true }).click();
await page.getByRole('button', { name: 'Start', exact: true }).click();
await warStarted(60000);
await fast();
await page.waitForTimeout(500);
await shot('11-trial-remnant-start');

// a second shaft beside the minehead, built from the build list
const mh = await ownBuilding('minehead');
if (mh) await build('shaft', 'Shaft', mh.x + 4, mh.y);
else miss('no minehead of ours');
const shaftUp = await page.waitForFunction(() => {
  const c = nox.core;
  const k = c.roster.buildings.findIndex((b) => b.id === 'shaft');
  let n = 0;
  for (let b = 0; b < c.BPS; b++) if (c.b_kind[b] === k && c.b_left[b] === 0) n++;
  return n > 0;
}, undefined, { timeout: 120000 }).then(() => true, () => false);
if (shaftUp) ok('a second shaft stands'); else miss('the shaft is not finished in 2 min');
await shot('12-trial-shaft');

// a burrow makes the riders: built from the list, then two riders from its own list
if (mh) await build('burrow', 'Burrow', mh.x - 4, mh.y);
const burrowUp = await page.waitForFunction(() => {
  const c = nox.core;
  const k = c.roster.buildings.findIndex((b) => b.id === 'burrow');
  for (let b = 0; b < c.BPS; b++) if (c.b_kind[b] === k && c.b_left[b] === 0) return true;
  return false;
}, undefined, { timeout: 120000 }).then(() => true, () => false);
if (burrowUp) {
  const bu = await ownBuilding('burrow');
  await clickTile(bu.x + 1, bu.y + 1);
  await makeUnit('Rider', 'rider', 120000);
  await makeUnit('Rider', 'rider', 120000);
  await shot('13-trial-riders');
} else {
  miss('the burrow is not finished in 2 min: no riders');
}

// send one rider through the tunnel: choose it, then click our shaft (the tunnel goes by itself)
const riders = await ownUnitsOf('rider');
const shafts = await page.evaluate(() => {
  const c = nox.core;
  const out = [];
  for (let b = 0; b < c.BPS; b++) {
    const k = c.roster.buildings.findIndex((x) => x.id === 'shaft');
    const m = c.roster.buildings.findIndex((x) => x.id === 'minehead');
    if ((c.b_kind[b] === k || c.b_kind[b] === m) && c.b_left[b] === 0) out.push({ b, x: c.b_x[b], y: c.b_y[b], kind: c.b_kind[b] });
  }
  return out;
});
if (riders.length && shafts.length >= 2) {
  const r = riders[0];
  await clickTile(r.x, r.y);
  const before = await ownUnitsOf('rider');
  const s = shafts[1];   // the second shaft (the first is the minehead, or the other way round: any two)
  await clickTile(s.x + 1, s.y + 1);
  // the way the rider goes, a tile each second (it must walk: no jump), and a picture each second
  const path = [];
  for (let i = 0; i < 40; i++) {
    await page.waitForTimeout(150);
    const at = (await ownUnitsOf('rider'))[0];
    const key = at ? at.x + ',' + at.y : '-';
    if (path[path.length - 1] !== key) path.push(key);
    if (i === 3 || i === 9 || i === 15) await shot('14-trial-tunnel-' + String(i).padStart(2, '0'));
  }
  const after = await ownUnitsOf('rider');
  const moved = before[0] && after[0] && (before[0].x !== after[0].x || before[0].y !== after[0].y);
  step('tunnel path (each tile it was on, sampled every 150 ms over 6 s): ' + [before[0] ? before[0].x + ',' + before[0].y : '?'].concat(path).join(' > '));
  if (moved) ok('a rider goes through the tunnel (from ' + before[0].x + ',' + before[0].y + ' to ' + after[0].x + ',' + after[0].y + ')');
  else miss('no rider moved after the click on the shaft');
} else {
  miss('no rider or no two shafts for the tunnel (riders ' + riders.length + ', shafts ' + shafts.length + ')');
}

// a mine: choose a rider and lay one from the list; then one more with the M key
const again = await ownUnitsOf('rider');
if (again[0]) {
  await clickTile(again[0].x, again[0].y);
  if (await pickItem('.mn-cmd', 'Lay mine')) {
    const laid = await page.waitForFunction(() => /Mine laid|Mine lagt/.test(document.querySelector('.mn-msgs') ? document.querySelector('.mn-msgs').textContent : ''), undefined, { timeout: 8000 }).then(() => true, () => false);
    if (laid) ok('a mine is laid from the list (the message says so)'); else miss('no message after Lay mine');
  } else {
    miss('no Lay mine in the list');
  }
}
if (again[1]) {
  await clickTile(again[1].x, again[1].y);
  await page.keyboard.press('m');
  await page.waitForTimeout(400);
  const laid2 = await page.waitForFunction(() => /Mine laid|Mine lagt/.test(document.querySelector('.mn-msgs') ? document.querySelector('.mn-msgs').textContent : ''), undefined, { timeout: 8000 }).then(() => true, () => false);
  if (laid2) ok('a second mine is laid by the M key'); else miss('no message after the M key');
}
await shot('15-trial-mine');
await page.waitForTimeout(1500);
await shot('16-trial-after-mine');

// ---- 4. the same war with a touch screen: taps, a hold, a box and a second finger, the Cancel button; then a phone's sizes ----
// Chrome's touch emulation (CDP) sends real touch events to the page: a tap is touchStart and touchEnd, a hold waits between them.
const touch = await context.newCDPSession(page);
await touch.send('Emulation.setTouchEmulationEnabled', { enabled: true, maxTouchPoints: 5 });
const coarse = await page.evaluate(() => matchMedia('(any-pointer: coarse)').matches);
if (coarse) ok('touch: the page sees a touch screen (pointer coarse)'); else miss('touch: the page does not see a touch screen');
const tTouch = (type, points) => touch.send('Input.dispatchTouchEvent', { type, touchPoints: points });
async function tapXY(x, y) {
  await tTouch('touchStart', [{ x, y }]);
  await tTouch('touchEnd', []);
  await page.waitForTimeout(250);
}
async function holdXY(x, y, ms) {
  await tTouch('touchStart', [{ x, y }]);
  await page.waitForTimeout(ms);
  await tTouch('touchEnd', []);
  await page.waitForTimeout(250);
}
async function tapEl(loc) {
  const b = await loc.boundingBox();
  if (!b) return false;
  await tapXY(b.x + b.width / 2, b.y + b.height / 2);
  return true;
}
// a tile's place on the screen, the camera brought there first (no tap)
async function tapXYOf(x, y) {
  await page.evaluate(({ x, y }) => nox.centre(x, y), { x, y });
  return page.evaluate(({ x, y }) => nox.pageAt(x, y), { x, y });
}
// a tile's place on the screen (the camera is brought there first), then a tap on it
async function tapTile(x, y) {
  await page.evaluate(({ x, y }) => nox.centre(x, y), { x, y });
  const at = await page.evaluate(({ x, y }) => nox.pageAt(x, y), { x, y });
  await tapXY(at.x, at.y);
  return at;
}
const uiState = () => page.evaluate(() => ({ sel: [...nox.ui.selected], box: !!nox.ui.box, placing: nox.ui.placing, aim: nox.ui.aim, aimTap: nox.ui.aimTap }));
const rowShown = () => page.locator('.mn-orders').evaluate((e) => getComputedStyle(e).display !== 'none');

// a rider of ours: a tap chooses it, and the row Attack, Stop, Clear shows
const touchRider = (await ownUnitsOf('rider'))[0];
if (!touchRider) {
  miss('touch: no rider of ours to tap');
} else {
  await tapTile(touchRider.x, touchRider.y);
  const st = await uiState();
  if (st.sel.length === 1 && (await rowShown())) ok('touch: a tap chooses a unit; the row Attack, Stop, Clear shows');
  else miss('touch: a tap did not choose the rider or the row did not show (' + JSON.stringify(st) + ')');
  await shot('17-touch-rider-chosen');
  // Stop by a tap: the unit's order is ORDER.STOP (0)
  if (await tapEl(page.locator('.mn-order-stop'))) {
    const mode = await page.evaluate((u) => nox.core.u_mode[u], st.sel[0]);
    if (mode === 0) ok('touch: Stop by a tap sets the unit to stop');
    else miss('touch: Stop by a tap left the unit in mode ' + mode);
  }
  // a hold of group 2 stores the chosen rider; Clear empties the choice; a tap on group 2 calls it back
  const g2 = page.locator('.mn-group').nth(1);
  if (await g2.isVisible()) {
    const gb = await g2.boundingBox();
    await holdXY(gb.x + gb.width / 2, gb.y + gb.height / 2, 700);
    await tapEl(page.locator('.mn-order-clear'));
    const cleared = (await uiState()).sel.length === 0;
    await tapEl(g2);
    const called = (await uiState()).sel.length;
    if (cleared && called === 1) ok('touch: a hold stored group 2; Clear emptied the choice; a tap called the group back');
    else miss('touch: groups: cleared ' + cleared + ', called back ' + called + ' units');
    await shot('18-touch-group-called');
  } else {
    miss('touch: the group buttons are not shown on a touch screen with room');
  }
  // a box by one finger, then a second finger: the box goes (the picture shows the box before the second finger)
  await tapEl(page.locator('.mn-order-clear'));
  const a = await tapXYOf(touchRider.x - 2, touchRider.y - 2), b = await tapXYOf(touchRider.x + 2, touchRider.y + 2);
  await tTouch('touchStart', [{ x: a.x, y: a.y }]);
  for (let i = 1; i <= 6; i++) {
    await tTouch('touchMove', [{ x: a.x + ((b.x - a.x) * i) / 6, y: a.y + ((b.y - a.y) * i) / 6 }]);
    await page.waitForTimeout(40);
  }
  const boxed = (await uiState()).box;
  await shot('19-touch-box-one-finger');
  await tTouch('touchStart', [{ x: b.x, y: b.y }, { x: a.x, y: a.y }]);
  await page.waitForTimeout(200);
  const after = await uiState();
  await tTouch('touchEnd', []);
  await page.waitForTimeout(250);
  if (boxed && !after.box) ok('touch: a second finger takes the box away'); else miss('touch: box ' + boxed + ' before the second finger, ' + after.box + ' after');
  await shot('20-touch-box-gone');
}

// Cancel: a building placed by a tap on the list is let go by the Cancel button over the map
await tapEl(page.locator('.mn-build .mn-item:not(.mn-off)').first());
const placingNow = (await uiState()).placing;
const hintText = await page.locator('.mn-hint').innerText().catch(() => '');
if (placingNow != null && /green square/.test(hintText)) ok('touch: a tap on a building chooses it to place; the line says to tap a green square');
else miss('touch: placing did not start (placing ' + placingNow + ', line: ' + hintText + ')');
await page.waitForTimeout(300);
await shot('21-touch-placing-cancel');
if (await tapEl(page.locator('.mn-cancel'))) {
  await page.waitForTimeout(200);
  const left = (await uiState()).placing;
  if (left == null) ok('touch: Cancel lets go of the building to place'); else miss('touch: Cancel did not let go (placing ' + left + ')');
}

// the groups 1 2 3 on a touch screen, lying (844 x 390) and upright (390 x 844): 40 px or more, over the map only, clear of the
// panel, the top bar, the clock and Cancel, and not over the middle of the map; shown when a group has units
async function groupsClear(label) {
  const res = await page.evaluate(() => {
    const vis = (e) => { const cs = getComputedStyle(e), r = e.getBoundingClientRect(); return cs.display !== 'none' && cs.visibility !== 'hidden' && r.width > 0 && r.height > 0; };
    const box = (e) => { const r = e.getBoundingClientRect(); return { l: r.left, t: r.top, r: r.right, b: r.bottom, w: r.width, h: r.height }; };
    const btns = [...document.querySelectorAll('.mn-group')].filter(vis).map(box);
    const keep = ['.mn-panel', '.game-bar', '.game-clock', '.mn-cancel', '.cmp-goal', '.cmp-task'].flatMap((s) => [...document.querySelectorAll(s)]).filter(vis).map(box);
    const m = box(document.querySelector('.mn-root > canvas:not(.mn-overlay)'));
    const mid = { l: m.l + m.w * 0.2, t: m.t + m.h * 0.2, r: m.r - m.w * 0.2, b: m.b - m.h * 0.2 };
    const hit = (a, c) => a.l < c.r && a.r > c.l && a.t < c.b && a.b > c.t;
    const bad = [];
    for (const b of btns) {
      if (b.w < 40 || b.h < 40) bad.push('under 40 px');
      if (b.l < 0 || b.t < 0 || b.r > innerWidth || b.b > innerHeight) bad.push('off the window');
      if (hit(b, mid)) bad.push('over the middle of the map');
      for (const k of keep) if (hit(b, k)) bad.push('over the panel or a bar');
    }
    return { shown: btns.length, bad: [...new Set(bad)] };
  });
  if (res.shown === 3 && res.bad.length === 0) ok('touch: the groups 1 2 3 show at ' + label + ', 40 px or more, over the map only');
  else miss('touch: groups at ' + label + ': shown ' + res.shown + ', ' + res.bad.join(', '));
}
await page.setViewportSize({ width: 844, height: 390 });
await page.waitForTimeout(500);
await groupsClear('844 x 390');
await shot('22-touch-side-844x390');
await page.setViewportSize({ width: 390, height: 844 });
await page.waitForTimeout(500);
await groupsClear('390 x 844');
await shot('23-touch-phone-390x844');

await page.close();
await context.close();
await browser.close();

writeFileSync(path.join(out, 'play-report.txt'), log.join('\n') + '\n' + (errors.length ? errors.join('\n') + '\n' : 'no errors\n'));
if (errors.length) {
  console.error(errors.join('\n'));
  process.exit(1);
}
console.log('play check done, pictures in ' + out);
