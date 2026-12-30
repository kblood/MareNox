// The browser check of the web game, run by .github/workflows/web.yml (never on the owner's PC):
//   node web/shots.mjs web/built/mare-nox.html test-results/shots
// Opens the one-file bundle from file:// muted, takes the pictures (menu, battle at 0, 60, 180, 400 s of game time
// for each of the three sides on 1280 x 720, one on a phone, a scene), then plays with the mouse: starts a trial battle,
// places a building, makes a unit, drags a box, gives an attack order, and checks each through window.nox.
// Then three whole battles against the computer (battle-shots.mjs): a picture every 30 s of game time.
// Any error in the console or on the page, or a failed check, makes the run fail.
import { chromium } from 'playwright';
import { mkdirSync, writeFileSync } from 'node:fs';
import path from 'node:path';
import { pathToFileURL } from 'node:url';
import { runBattles } from './battle-shots.mjs';
import { measureLayout } from './layout.mjs';

const [, , bundleArg = 'web/built/mare-nox.html', outArg = 'test-results/shots'] = process.argv;
const bundle = path.resolve(bundleArg);
const out = path.resolve(outArg);
mkdirSync(out, { recursive: true });

const LAP = [0, 600, 1800, 4000];          // ticks: 0, 60, 180, 400 s of game time at 10 ticks a second
const DESK = { width: 1280, height: 720 };
const PHONE = { width: 390, height: 844 };
const errors = [];
const log = [];
const step = (msg) => { log.push(msg); console.log(msg); };

const browser = await chromium.launch({
  headless: true,
  args: ['--mute-audio', '--autoplay-policy=no-user-gesture-required', '--no-sandbox', '--disable-gpu-sandbox'],
});

async function openPage(viewport, query, mobile = false, init = null, live = false) {
  const context = await browser.newContext({ viewport, deviceScaleFactor: 1, isMobile: mobile, hasTouch: mobile });
  if (init) await context.addInitScript(init);          // e.g. the campaign's progress, before the page's first script
  const page = await context.newPage();
  page.on('console', (m) => { if (m.type() === 'error') errors.push(`console error (${query}): ${m.text()}`); });
  page.on('pageerror', (e) => errors.push(`page error (${query}): ${e.message}`));
  page.on('requestfailed', (r) => errors.push(`request failed (${query}): ${r.url()}`));
  await page.goto(pathToFileURL(bundle).href + '?' + query, { waitUntil: 'load' });
  // a picture (ticks) says 'ready' when it is drawn; a live war (no ticks) is ready when its battle exists
  if (live) await page.waitForFunction(() => !!(window.nox && window.nox.battle), undefined, { timeout: 120000 });
  else await page.waitForFunction(() => document.title === 'ready', undefined, { timeout: 120000 });
  return { context, page };
}

// the briefing's words: a line is on the screen and fully written (not while a line is being typed), after 10 s of the scene
async function wordsDone(page) {
  await page.waitForFunction(() => {
    const s = window.nox && window.nox.story && window.nox.story();
    const st = s && s.state;
    return !!st && st.shown && !st.typing && st.T > 10;
  }, undefined, { timeout: 90000 });
}

async function shot(page, name) {
  const file = path.join(out, name);
  await page.screenshot({ path: file });
  step('picture ' + name);
}

function check(cond, what) {
  if (!cond) throw new Error('check failed: ' + what);
  step('ok   ' + what);
}

// ---- the layout: six screens at each size (a phone at 390 x 844 and 360 x 640, a phone on its side 844 x 390, the desktops
// 1280 x 720 and 1920 x 1080); both languages at 390 x 844 and 1280 x 720. Each picture is measured in the page (layout.mjs):
// a broken rule is an error, so the run fails. The numbers go to layout.txt beside the pictures. ----
const SIZES = [[390, 844], [360, 640], [844, 390], [1280, 720], [1920, 1080]];
const layoutLog = [];
async function layoutPictures() {
  for (const [vw, vh] of SIZES) {
    const viewport = { width: vw, height: vh };
    const mobile = vw <= 900 && vh <= 900;                // a phone or a phone on its side: touch
    const langs = (vw === 390 && vh === 844) || vw === 1280 ? ['en', 'da'] : ['en'];
    for (const lang of langs) {
      const tag = `${vw}x${vh}-${lang}`;
      const measure = async (page, kind, screen) => {
        const r = await measureLayout(page, kind, vw, vh);
        const line = `${screen} ${tag}: ${JSON.stringify(r.facts)} ${r.problems.length ? 'BROKEN' : 'ok'}`;
        layoutLog.push(line);
        console.log(line);
        for (const p of r.problems) errors.push(`layout ${screen} ${tag}: ${p}`);
        await shot(page, `layout-${screen}-${tag}.png`);
      };
      try {
        // the title
        {
          const { context, page } = await openPage(viewport, `test=1&lang=${lang}`, mobile);
          await page.waitForTimeout(300);
          await measure(page, 'menu', 'title');
          await context.close();
        }
        // the sides of the campaign
        {
          const { context, page } = await openPage(viewport, `test=1&lang=${lang}`, mobile);
          await page.getByRole('button', { name: lang === 'da' ? 'Kampagne' : 'Campaign', exact: true }).click();
          await page.waitForTimeout(300);
          await measure(page, 'cmp', 'sides');
          if (lang === 'en') {       // the six missions of the first side (the Quorum)
            await page.getByRole('button', { name: 'The Quorum', exact: false }).click();
            await page.waitForTimeout(300);
            await measure(page, 'missions', 'missions');
          }
          await context.close();
        }
        // a briefing (the scene of the first mission of the Quorum)
        {
          const { context, page } = await openPage(viewport, `test=1&story=quorum-1&lang=${lang}`, mobile);
          await wordsDone(page);
          await measure(page, 'story', 'briefing');
          await context.close();
        }
        // a war with a chosen building: its list is on the panel
        {
          const { context, page } = await openPage(viewport, `test=1&a=0&b=1&map=0&seed=1&ticks=600&lang=${lang}`, mobile);
          // the main building is chosen as a click on it would choose it (the hand's own choice), then one picture of the panel
          const chosen = await page.evaluate(() => {
            const { core, ui } = window.nox;
            for (let b = 0; b < core.BPS; b++) if (core.b_kind[b] !== 255) { ui.building = b; window.nox.advance(0); return b; }
            return null;
          });
          check(chosen !== null, `${tag}: our main building is chosen`);
          await page.waitForTimeout(200);
          await measure(page, 'war', 'war-chosen');
          await context.close();
        }
        // a war at night: the shadow over our main building (the sun's band moves on the core's clock)
        {
          const { context, page } = await openPage(viewport, `test=1&a=0&b=1&map=0&seed=1&ticks=0&lang=${lang}`, mobile);
          const dark = await page.evaluate(() => {
            const { core } = window.nox;
            let y0 = 0;
            for (let b = 0; b < core.BPS; b++) if (core.b_kind[b] !== 255) { y0 = core.b_y[b]; break; }
            for (let i = 0; i < 600 && !core.dark(y0); i++) window.nox.advance(40);
            return core.dark(y0);
          });
          check(dark, `${tag}: the night is over our main building`);
          await page.waitForTimeout(200);
          await measure(page, 'war', 'war-night');
          await context.close();
        }
        // a victory: the end box of a won mission
        {
          const { context, page } = await openPage(viewport, `test=1&mission=quorum-1&seed=1&ticks=600&lang=${lang}`, mobile, PROGRESS_INTRO_SEEN);
          await page.evaluate(() => window.nox.end(true));
          await page.waitForFunction(() => document.querySelector('.end') !== null, undefined, { timeout: 10000 });
          await page.waitForTimeout(300);
          await measure(page, 'end', 'victory');
          await context.close();
        }
      } catch (e) {
        errors.push(`layout pictures ${tag}: ` + (e && e.message ? e.message.split('\n')[0] : e));
        step('FAILED layout pictures ' + tag + ': ' + (e && e.message ? e.message.split('\n')[0] : e));
      }
    }
  }
  writeFileSync(path.join(out, 'layout.txt'), layoutLog.join('\n') + '\n');
}
// the progress with the introduction seen (the briefings then play at once in the pictures)
const PROGRESS_INTRO_SEEN = "localStorage.setItem('mare-nox.campaign.v1', JSON.stringify({won: {}, intro: true, openAll: false}));";
await layoutPictures();

// ---- the pictures ----
{
  const { context, page } = await openPage(DESK, 'test=1&lang=en');
  await shot(page, 'menu-en-1280x720.png');
  await context.close();
}
{
  const { context, page } = await openPage(DESK, 'test=1&lang=da');
  await shot(page, 'menu-da-1280x720.png');
  await context.close();
}
for (const lang of ['en', 'da']) {                 // the campaign's sides, each with its line under the name
  const { context, page } = await openPage(DESK, `test=1&lang=${lang}`);
  await page.getByRole('button', { name: lang === 'da' ? 'Kampagne' : 'Campaign', exact: true }).click();
  await page.waitForTimeout(200);
  await shot(page, `campaign-sides-${lang}-1280x720.png`);
  await context.close();
}
for (let a = 0; a < 3; a++) {
  const b = (a + 1) % 3;
  for (const ticks of LAP) {
    const { context, page } = await openPage(DESK, `test=1&a=${a}&b=${b}&map=0&seed=1&ticks=${ticks}`);
    await shot(page, `battle-side${a}-t${String(ticks).padStart(4, '0')}-1280x720.png`);
    await context.close();
  }
}
{
  const { context, page } = await openPage(PHONE, 'test=1&a=0&b=1&map=0&seed=1&ticks=600', true);
  await shot(page, 'battle-phone-390x844.png');
  await context.close();
}
// a mission on the phone: the goal line and the task box under the bar, then the end box (a lost mission), both languages
for (const lang of ['en', 'da']) {
  const { context, page } = await openPage(PHONE, `test=1&lang=${lang}`, true);
  await page.evaluate(() => window.nox.mission(0, 0, 1));
  await page.waitForFunction(() => !!document.querySelector('.game-speed') && !!window.nox.core, undefined, { timeout: 60000 });
  await page.waitForTimeout(400);
  await page.locator('.game-task').tap();
  await page.waitForTimeout(200);
  await shot(page, `mission-phone-${lang}-390x844.png`);
  const boxes = await page.evaluate(() => ['.game-bar', '.cmp-goal', '.cmp-task'].map((s) => {
    const e = document.querySelector(s);
    const b = e ? e.getBoundingClientRect() : null;
    return { s, ok: !!b && b.left >= 0 && b.right <= 390 && b.bottom <= 844 };
  }));
  for (const b of boxes) check(b.ok, `${lang} phone: ${b.s} is inside 390 x 844`);
  await page.evaluate(() => window.nox.end(false));
  await page.waitForFunction(() => !!document.querySelector('.end'), undefined, { timeout: 30000 });
  await page.waitForTimeout(200);
  const end = await page.evaluate(() => {
    const b = document.querySelector('.end').getBoundingClientRect();
    const btns = [...document.querySelectorAll('.end-go .mn-btn')].map((x) => x.getBoundingClientRect());
    return { ok: b.left >= 0 && b.right <= 390 && b.bottom <= 844 && btns.every((r) => r.left >= 0 && r.right <= 390 + 0.5) };
  });
  check(end.ok, `${lang} phone: the end box and its buttons are inside 390 x 844`);
  await shot(page, `mission-phone-end-${lang}-390x844.png`);
  await context.close();
}
{
  const { context, page } = await openPage(DESK, 'test=1&story=intro&lang=en');
  await page.waitForTimeout(12000);     // a little into the scene: the pictures and the first words
  await shot(page, 'scene-intro-1280x720.png');
  await context.close();
}

// ---- the mouse: a real game from the menu ----
async function playWithMouse() {
  const { context, page } = await openPage(DESK, 'test=1&lang=en');
  try {
    await page.getByRole('button', { name: 'Free war', exact: true }).click();
    await page.waitForTimeout(300);
    await shot(page, 'setup-en-1280x720.png');
    await page.getByRole('button', { name: 'Start', exact: true }).click();
    await page.waitForFunction(() => window.nox && window.nox.ui && window.nox.core && window.nox.core.ticks() > 0, undefined, { timeout: 60000 });
    step('battle started from the menu with the mouse');
    await page.waitForTimeout(800);
    await shot(page, 'play-00-start.png');

    // the main building of slot 0 (the first one), and where it stands
    const main = await page.evaluate(() => {
      const { core } = window.nox;
      for (let b = 0; b < core.BPS; b++) if (core.b_kind[b] !== 255) return { b, x: core.b_x[b], y: core.b_y[b], kind: core.b_kind[b] };
      return null;
    });
    check(main !== null, 'our main building stands');

    // 1. place a building: pick one from the build list, then a green square
    const before = await page.evaluate(() => window.nox.core.g_nb[0]);
    await page.locator('.mn-build .mn-item:not(.mn-off)', { hasText: 'Hive' }).first().click();
    await page.waitForFunction(() => window.nox.ui.placing !== null, undefined, { timeout: 10000 });
    const spot = await page.evaluate(() => {
      const { core, ui } = window.nox;
      for (let r = 2; r < 14; r++) {
        for (let y = 0; y < core.W; y++) {
          for (let x = 0; x < core.W; x++) {
            if (Math.max(Math.abs(x - 4), Math.abs(y - 4)) === r && core.canBuild(ui.placing, x, y)) return { x, y };
          }
        }
      }
      return null;
    });
    check(spot !== null, 'a free square near the base to build on');
    await page.evaluate(({ x, y }) => window.nox.centre(x, y), spot);
    const at = await page.evaluate(({ x, y }) => window.nox.pageAt(x, y), spot);
    // the lead held at 8 steps for this one order, so the house stands pale for a moment: the shot shows it
    await page.evaluate(() => window.nox.core.netSetLead(8));
    await page.mouse.click(at.x, at.y);
    await page.waitForTimeout(150);
    await shot(page, 'play-01-pale-house.png');
    await page.waitForFunction((n) => window.nox.core.g_nb[0] > n, before, { timeout: 10000 });
    await page.evaluate(() => window.nox.core.netSetLead(0));
    check(true, 'a building is placed by a click (count ' + before + ' to more)');

    // the hive takes 18 s to stand; it makes the motes (the core makes none)
    await page.waitForFunction(() => {
      const { core } = window.nox;
      const hive = core.roster.buildings.findIndex((b) => b.id === 'hive');
      for (let b = 0; b < core.BPS; b++) if (core.b_kind[b] === hive && core.b_left[b] === 0) return true;
      return false;
    }, undefined, { timeout: 90000 });
    const hiveAt = await page.evaluate(() => {
      const { core } = window.nox;
      const hive = core.roster.buildings.findIndex((b) => b.id === 'hive');
      for (let b = 0; b < core.BPS; b++) if (core.b_kind[b] === hive) return { b, x: core.b_x[b], y: core.b_y[b] };
      return null;
    });
    check(hiveAt !== null, 'a hive stands, finished (building ' + (hiveAt && hiveAt.b) + ')');

    // 2. choose the hive and make a mote from its list
    await page.evaluate(({ x, y }) => window.nox.centre(x, y), { x: hiveAt.x, y: hiveAt.y });
    const mainAt = await page.evaluate(({ x, y }) => window.nox.pageAt(x, y), { x: hiveAt.x + 1, y: hiveAt.y + 1 });
    await page.mouse.click(mainAt.x, mainAt.y);
    await page.waitForFunction(() => window.nox.ui.building !== null, undefined, { timeout: 10000 });
    const alive = () => page.evaluate(() => {
      const { core } = window.nox;
      let n = 0;
      for (let u = 0; u < core.UPS; u++) if (core.u_kind[u] !== 255) n++;
      return n;
    });
    const aliveBefore = await alive();
    await page.locator('.mn-cmd .mn-item:not(.mn-off)').first().click();
    await page.waitForFunction((n) => {
      let k = 0;
      for (let u = 0; u < window.nox.core.UPS; u++) if (window.nox.core.u_kind[u] !== 255) k++;
      return k > n;
    }, aliveBefore, { timeout: 120000 });
    check(true, 'a unit is made from the hive list (alive ' + aliveBefore + ' to more)');
    await page.waitForTimeout(500);

    // 3. drag a box round our first unit
    const first = await page.evaluate(() => {
      const { core } = window.nox;
      for (let u = 0; u < core.UPS; u++) if (core.u_kind[u] !== 255) return { u, x: core.u_x[u], y: core.u_y[u] };
      return null;
    });
    check(first !== null, 'a unit of ours stands on the map');
    await page.evaluate(({ x, y }) => window.nox.centre(x, y), first);
    const a = await page.evaluate(({ x, y }) => window.nox.pageAt(x, y), { x: first.x - 2, y: first.y - 2 });
    const z = await page.evaluate(({ x, y }) => window.nox.pageAt(x, y), { x: first.x + 2, y: first.y + 2 });
    await page.mouse.move(a.x, a.y);
    await page.mouse.down();
    await page.mouse.move(z.x, z.y, { steps: 8 });
    await page.mouse.up();
    await page.waitForFunction(() => window.nox.ui.selected.size > 0, undefined, { timeout: 10000 });
    const sel = await page.evaluate(() => [...window.nox.ui.selected]);
    check(sel.length > 0, 'a box selects ' + sel.length + ' unit(s)');
    await shot(page, 'play-01-selected.png');

    // 4. an order: motes are never ordered one by one (the hive gives them a field, as the Quorum does).
    // Choose the hive again, then click the ground: the panel says the field is set.
    await page.evaluate(({ x, y }) => window.nox.centre(x, y), { x: hiveAt.x, y: hiveAt.y });
    const hiveClick = await page.evaluate(({ x, y }) => window.nox.pageAt(x, y), { x: hiveAt.x + 1, y: hiveAt.y + 1 });
    await page.mouse.click(hiveClick.x, hiveClick.y);
    await page.waitForFunction(() => window.nox.ui.building !== null, undefined, { timeout: 10000 });
    const goal = await page.evaluate(({ x, y }) => window.nox.pageAt(x, y), { x: first.x + 3, y: first.y + 3 });
    await page.mouse.click(goal.x, goal.y);
    await page.waitForFunction(() => /Field set|Felt sat/.test(document.querySelector('.mn-msgs') ? document.querySelector('.mn-msgs').textContent : ''), undefined, { timeout: 10000 });
    check(true, 'the hive is given a field by a click on the ground (message: field set)');
    await page.waitForTimeout(600);
    await shot(page, 'play-02-ordered.png');
  } catch (e) {
    // what the page looked like and what the core says, for the next run to show
    const state = await page.evaluate(() => {
      const nx = window.nox || {};
      const c = nx.core, u = nx.ui;
      if (!c) return { noCore: true };
      const items = [...document.querySelectorAll('.mn-item')].map((x) => x.className + ' | ' + x.textContent.slice(0, 60));
      return { ticks: c.ticks(), sand: c.g_sand[0], helium: c.g_he4[0], nb: c.g_nb[0],
        buildings: [...Array(c.BPS).keys()].map((b) => [c.b_kind[b], c.b_x[b], c.b_y[b], c.b_left[b]]).filter((q) => q[0] !== 255),
        placing: u ? u.placing : null, building: u ? u.building : null, selected: u ? [...u.selected] : null, items };
    }).catch((err) => ({ evaluateFailed: String(err) }));
    writeFileSync(path.join(out, 'play-error-state.json'), JSON.stringify(state, null, 1));
    await page.screenshot({ path: path.join(out, 'play-error.png') }).catch(() => {});
    errors.push('mouse play: ' + (e && e.message ? e.message.split('\n')[0] : e));
    step('FAILED mouse play: ' + (e && e.message ? e.message.split('\n')[0] : e));
  } finally {
    await context.close();
  }
}
await playWithMouse();

// ---- the campaign: the menu, the six missions of a side, the briefing, the first missions at the start and after 60 s,
// and the two ends (window.nox.end: a won and a lost war) ----
async function campaignPictures() {
  {
    const { context, page } = await openPage(DESK, 'test=1&lang=en', false, PROGRESS_INTRO_SEEN);
    try {
      await page.getByRole('button', { name: 'Campaign', exact: true }).click();
      await page.waitForTimeout(300);
      await shot(page, 'campaign-menu-1280x720.png');
      await page.getByRole('button', { name: 'The Quorum', exact: false }).click();
      await page.waitForTimeout(300);
      await shot(page, 'campaign-missions-quorum-1280x720.png');
      check(await page.getByRole('button', { name: '2. The dark sand' }).isDisabled(), 'mission 2 is locked before mission 1 is won');
      // the briefing of mission 1 (the intro is seen already: the progress says so)
      await page.getByRole('button', { name: '1. The core lands' }).click();
      await wordsDone(page);
      await shot(page, 'campaign-briefing-quorum-1-1280x720.png');
    } catch (e) {
      errors.push('campaign menu: ' + (e && e.message ? e.message.split('\n')[0] : e));
      step('FAILED campaign menu: ' + (e && e.message ? e.message.split('\n')[0] : e));
    } finally {
      await context.close();
    }
  }
  for (const name of ['quorum-1', 'mandate-1', 'remnant-1']) {
    const { context, page } = await openPage(DESK, `test=1&mission=${name}&seed=1&ticks=0`, false, PROGRESS_INTRO_SEEN);
    try {
      await page.waitForFunction(() => window.nox && window.nox.core && window.nox.core.g_mission[0] === 1, undefined, { timeout: 60000 });
      check(true, name + ' is on the page as a campaign war (the core says so)');
      await shot(page, `mission-${name}-start-1280x720.png`);
    } finally {
      await context.close();
    }
    const again = await openPage(DESK, `test=1&mission=${name}&seed=1&ticks=600`, false, PROGRESS_INTRO_SEEN);
    try {
      await shot(again.page, `mission-${name}-60s-1280x720.png`);
    } finally {
      await again.context.close();
    }
  }
  // a hold-out mission in Danish (its clock says "Hold ud"), the last minute of a clock (red), and the red frame of a lost place
  // (quorum-5: the freight at the south edge; the frame blinks, so the picture is taken in its on-time, a multiple of 16 ticks)
  for (const [q, file] of [
    ['mission=quorum-3&seed=1&ticks=0&lang=da', 'mission-quorum-3-hold-da-1280x720.png'],
    ['mission=quorum-1&seed=1&ticks=7450&lang=en', 'mission-quorum-1-lastminute-1280x720.png'],
    ['mission=quorum-5&seed=1&ticks=1008&lang=da', 'mission-quorum-5-lose-da-1280x720.png'],
  ]) {
    const { context, page } = await openPage(DESK, `test=1&${q}`, false, PROGRESS_INTRO_SEEN);
    try {
      await page.waitForFunction(() => window.nox && window.nox.core && window.nox.core.g_mission[0] === 1, undefined, { timeout: 60000 });
      await page.waitForTimeout(300);
      await shot(page, file);
    } catch (e) {
      errors.push(`mission picture (${file}): ` + (e && e.message ? e.message.split('\n')[0] : e));
    } finally {
      await context.close();
    }
  }
  for (const [won, name] of [[true, 'won'], [false, 'lost']]) {
    const { context, page } = await openPage(DESK, 'test=1&mission=quorum-1&seed=1&ticks=600', false, PROGRESS_INTRO_SEEN);   // a minute first: the box has numbers
    try {
      await page.evaluate((w) => window.nox.end(w), won);
      await page.waitForFunction(() => document.querySelector('.end') !== null, undefined, { timeout: 10000 });
      await page.waitForTimeout(300);
      // the war is over: no hint or line of the panel stays under the end box
      const left = await page.evaluate(() => ['.mn-hint', '.mn-what', '.mn-cmd', '.mn-build', '.mn-sel'].filter((q) => {
        const e = document.querySelector(q); return e && e.textContent.trim() !== '';
      }));
      check(left.length === 0, `the war is over (${name}): no panel line stays (${left.join(' ') || 'none'})`);
      await shot(page, `mission-quorum-1-${name}-1280x720.png`);
    } catch (e) {
      errors.push(`mission end (${name}): ` + (e && e.message ? e.message.split('\n')[0] : e));
    } finally {
      await context.close();
    }
  }
}
await campaignPictures();

// ---- the tips of the free war, the signal's red line, How to play, and the advice switch: 390 x 844 and 1280 x 720, both
// languages; each picture is named for what it shows, and the check before it reads the words on the page ----
const TIP_WORDS = {
  en: { goal: 'Goal: destroy', collect: 'the hive makes motes', signal: 'No signal here: too far from the core or a mast.', howto: 'How to play' },
  da: { goal: 'Mål: ødelæg', collect: 'bistaden laver fnug', signal: 'Intet signal her: for langt fra kernen eller en mast.', howto: 'Sådan spiller du' },
};
async function tipPictures() {
  const msgsOf = (page) => page.evaluate(() => [...document.querySelectorAll('.mn-msg')].map((e) => e.textContent).join(' | '));
  for (const [vw, vh] of [[390, 844], [1280, 720]]) {
    const viewport = { width: vw, height: vh };
    const mobile = vw === 390;
    for (const lang of ['en', 'da']) {
      const w = TIP_WORDS[lang];
      const tag = `${vw}x${vh}-${lang}`;
      try {
        // the goal at 5 s (tick 70: shown); the collector tip at 25 s (tick 260: no collector out yet, shown)
        for (const [ticks, word, name] of [[70, w.goal, 'tip-goal'], [260, w.collect, 'tip-collect']]) {
          const { context, page } = await openPage(viewport, `test=1&lang=${lang}&a=0&b=1&map=0&seed=1&ticks=${ticks}`, mobile);
          const said = await msgsOf(page);
          check(said.includes(word), `${name} ${tag}: the line says "${word}" (${said})`);
          // the line is on the screen (the panel scrolls: a line under the build list is out of sight)
          const where = await page.evaluate((w) => {
            const m = [...document.querySelectorAll('.mn-msg')].find((e) => e.textContent.includes(w));
            const r = m ? m.getBoundingClientRect() : null;
            const panel = m && m.closest('.mn-panel');
            return {
              found: !!m, top: r && Math.round(r.top), bottom: r && Math.round(r.bottom), left: r && Math.round(r.left),
              right: r && Math.round(r.right), h: window.innerHeight, w: window.innerWidth,
              scrollTop: panel ? panel.scrollTop : null, lines: [...document.querySelectorAll('.mn-msg')].map((e) => e.textContent),
            };
          }, word);
          await shot(page, `${name}-${tag}.png`);
          const on = where.found && where.top >= 0 && where.left >= 0 && where.bottom <= where.h && where.right <= where.w;
          // not a stop: the picture and the other checks go on; the numbers say where the line is
          if (!on) errors.push(`${name} ${tag}: the line is not on the screen: ${JSON.stringify(where)}`);
          await context.close();
        }
        // the signal's red line: a building placed on ground with no signal, the hint in red with its reason
        {
          const { context, page } = await openPage(viewport, `test=1&lang=${lang}&a=0&b=1&map=0&seed=1&ticks=0`, mobile);
          await page.locator('.mn-build .mn-item:not(.mn-off)', { hasText: lang === 'da' ? 'Bistade' : 'Hive' }).first().click();
          await page.waitForFunction(() => window.nox.ui.placing !== null, undefined, { timeout: 10000 });
          const far = await page.evaluate(() => {
            const { core } = window.nox;
            for (let y = 1; y < core.W - 2; y++) {
              for (let x = 1; x < core.W - 2; x++) {
                let ok = core.s_sig[core.cell(x, y)] === 0;
                for (let j = 0; j < 2 && ok; j++) {
                  for (let i = 0; i < 2 && ok; i++) {
                    const t = (y + j) * core.W + x + i;
                    const g = core.m_ground[t];
                    ok = (g & 7) === 0 && !(g & 0xf8) && !core.m_occ[t];   // dust, no mine, no blow, nothing on it
                  }
                }
                if (ok) return { x, y };
              }
            }
            return null;
          });
          check(far !== null, `a place with no signal ${tag}`);
          // a picture-only war (ticks) draws no frames: the hint is made by the frame, as the war's own loop would make it
          await page.evaluate((p) => { window.nox.ui.hover = { x: p.x, y: p.y }; window.nox.ui.frame(); }, far);
          await page.waitForTimeout(200);
          const hint = await page.evaluate(() => {
            const h = document.querySelector('.mn-hint');
            return { text: h.textContent, red: h.classList.contains('mn-red') };
          });
          check(hint.text === w.signal && hint.red, `signal line ${tag}: "${hint.text}" in red`);
          await shot(page, `signal-line-${tag}.png`);
          await context.close();
        }
        // How to play from the title: page 1, then page 6 (the tips), by the buttons and by the keys
        {
          const { context, page } = await openPage(viewport, `test=1&lang=${lang}`, mobile);
          await page.getByRole('button', { name: w.howto, exact: true }).click();
          await page.waitForTimeout(200);
          const first = await page.evaluate(() => document.querySelector('.howto-title').textContent);
          check(first.length > 0, `how to play ${tag}: page 1 "${first}"`);
          await shot(page, `howto-1-${tag}.png`);
          for (let i = 0; i < 5; i++) await page.keyboard.press('ArrowRight');
          await page.waitForTimeout(200);
          const at = await page.evaluate(() => document.querySelector('.howto-count').textContent);
          check(/6/.test(at), `how to play ${tag}: page 6 "${at}"`);
          await shot(page, `howto-6-${tag}.png`);
          const r = await measureLayout(page, 'howto', vw, vh);
          for (const p of r.problems) errors.push(`layout howto ${tag}: ${p}`);
          layoutLog.push(`howto ${tag}: ${JSON.stringify(r.facts)} ${r.problems.length ? 'BROKEN' : 'ok'}`);
          await context.close();
        }
      } catch (e) {
        errors.push(`tips ${tag}: ${e && e.message ? e.message.split('\n')[0] : e}`);
      }
    }
  }
  // English on the desktop: the war stands still while How to play is open, the advice switch is kept
  try {
    // a mission without ticks: the war runs in real time (a trial with ticks stands still, a picture only)
    const { context, page } = await openPage(DESK, 'test=1&lang=en&mission=quorum-1&seed=1', false, PROGRESS_INTRO_SEEN, true);
    await page.getByRole('button', { name: 'How to play', exact: true }).click();
    await page.waitForFunction(() => !!document.querySelector('.howto-over'), undefined, { timeout: 10000 });
    const before = await page.evaluate(() => window.nox.core.ticks());
    await page.waitForTimeout(700);
    const during = await page.evaluate(() => window.nox.core.ticks());
    check(during === before, `the war stands still while How to play is open (${before} -> ${during})`);
    await page.keyboard.press('Escape');
    await page.waitForFunction(() => !document.querySelector('.howto-over'), undefined, { timeout: 10000 });
    await page.waitForTimeout(700);
    const after = await page.evaluate(() => window.nox.core.ticks());
    check(after > during, `the war goes on after Esc (${during} -> ${after})`);
    await page.locator('.mn-pow').click();
    await page.waitForTimeout(150);
    const said = await msgsOf(page);
    check(said.includes('Made:'), `a tap on the power words says what made and used are (${said})`);
    await context.close();
  } catch (e) {
    errors.push('in-war how to play: ' + (e && e.message ? e.message.split('\n')[0] : e));
  }
  try {
    const { context, page } = await openPage(DESK, 'test=1&lang=en');
    await page.getByRole('button', { name: 'Advice: on', exact: true }).click();
    await page.waitForTimeout(150);
    const stored = await page.evaluate(() => localStorage.getItem('mare-nox.advice.v1'));
    check(stored === '0' && (await page.getByRole('button', { name: 'Advice: off', exact: true }).count()) === 1, 'Advice: off is kept');
    await context.close();
  } catch (e) {
    errors.push('advice switch: ' + (e && e.message ? e.message.split('\n')[0] : e));
  }
}
await tipPictures();

// three whole battles, one per side against the computer, a picture every 30 s of game time (battle-shots.mjs)
try {
  await runBattles({ openPage, shot, check, step });
} catch (e) {
  errors.push('scripted battles: ' + (e && e.message ? e.message.split('\n')[0] : e));
}

await browser.close();
writeFileSync(path.join(out, 'report.txt'), log.join('\n') + '\n' + (errors.length ? errors.join('\n') + '\n' : 'no errors\n'));
if (errors.length) {
  console.error(errors.join('\n'));
  process.exit(1);
}
console.log('all checks passed, pictures in ' + out);
