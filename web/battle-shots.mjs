// The scripted battles of the web check, called by web/shots.mjs (never on the owner's PC).
// For each side: one trial battle against the computer. The script plays as a person does with the mouse:
// a power building, two more buildings, the collectors, the hive's field, ten fighters, then the attack.
// Time runs by nox.advance (10 ticks a step), and a picture is taken every 300 ticks (30 s of game time),
// named by that tick. A step a person could not manage in time is logged as MISS and the battle goes on;
// an error on the page or in the console fails the run (shots.mjs does that).

const SIDE_NAMES = ['The Quorum', 'The Mandate', 'The Remnant'];
// the English names from rules/roster.toml; the ids are the lower-case names
const PLAN = [
  { main: 'Core', power: 'Petals', build: ['Hive', 'Foundry'], collect: ['Mote'], fight: 'Foundry', field: 'Hive' },
  { main: 'Landing', power: 'Panels', build: ['Refinery', 'Barracks'], collect: ['Hauler'], fight: 'Barracks' },
  { main: 'Minehead', power: 'Kettle', build: ['Burrow', 'Scrapyard'], collect: ['Borer'], fight: 'Scrapyard' },
];
const DESK = { width: 1280, height: 720 };
const PICTURE_EVERY = 300;     // ticks: 30 s of game time
const FIGHTERS = 10;
const FIGHT_BY = 4500;         // ticks (7.5 min): the fighters are made by then, or the attack goes on with what there is
const COLLECT_FOR = 1200;      // ticks (2 min) to get the collectors; a side that cannot get them goes on without
const BATTLE_TICKS = 7200;     // ticks (12 min): the battle is stopped there

// Page-side probes: each is a plain function of one argument (or none), sent to the page as its source text.
const probes = {
  itemOffered: ({ panel, name }) => [...document.querySelectorAll(panel + ' .mn-item:not(.mn-off)')]
    .some((e) => [...e.querySelectorAll('.mn-name')].some((n) => n.textContent === name)),
  builtOf: ({ id }) => {
    const c = nox.core, k = c.roster.buildings.findIndex((b) => b.id === id);
    for (let b = 0; b < c.BPS; b++) if (c.b_kind[b] === k && c.b_left[b] === 0) return true;
    return false;
  },
  placedCount: ({ n }) => nox.core.g_nb[0] > n,
  // a click on the first enabled row of a panel that has this name (the row's own click handler runs)
  clickItem: ({ panel, name }) => {
    for (const e of document.querySelectorAll(panel + ' .mn-item:not(.mn-off)')) {
      if ([...e.querySelectorAll('.mn-name')].some((n) => n.textContent === name)) { e.click(); return true; }
    }
    return false;
  },
  ownUnits: ({ skip }) => {
    const c = nox.core;
    let fighters = 0, all = 0;
    for (let u = 0; u < c.UPS; u++) {
      if (c.u_kind[u] === 255) continue;
      all++;
      if (!skip.includes(c.roster.units[c.u_kind[u]].id)) fighters++;
    }
    return { all, fighters };
  },
  buildingAt: ({ id }) => {
    const c = nox.core, k = c.roster.buildings.findIndex((b) => b.id === id);
    for (let b = 0; b < c.BPS; b++) {
      if (c.b_kind[b] === k && c.b_left[b] === 0) {
        const [w, h] = c.roster.buildings[k].size;
        return { x: c.b_x[b] + Math.floor(w / 2), y: c.b_y[b] + Math.floor(h / 2) };
      }
    }
    return null;
  },
  // a free square near our first building, for the one that is being placed
  spot: () => {
    const c = nox.core;
    let mx = -1, my = -1;
    for (let b = 0; b < c.BPS && mx < 0; b++) if (c.b_kind[b] !== 255) { mx = c.b_x[b] + 1; my = c.b_y[b] + 1; }
    if (mx < 0) return null;
    for (let r = 2; r < 10; r++) {
      for (let y = my - r; y <= my + r; y++) {
        for (let x = mx - r; x <= mx + r; x++) {
          if (x < 0 || y < 0 || x >= c.W || y >= c.W) continue;
          if (Math.max(Math.abs(x - mx), Math.abs(y - my)) !== r) continue;
          if (c.canBuild(nox.ui.placing, x, y)) return { x, y };
        }
      }
    }
    return null;
  },
  // the first enabled order in the list of a building that is one of the names
  orderOffered: ({ names }) => {
    for (const e of document.querySelectorAll('.mn-cmd .mn-item:not(.mn-off)')) {
      const n = [...e.querySelectorAll('.mn-name')].map((x) => x.textContent);
      const hit = names.find((x) => n.includes(x));
      if (hit) return hit;
    }
    return null;
  },
  // the ground three tiles from our first building, for the field of the hive
  groundNear: () => {
    const c = nox.core;
    for (let b = 0; b < c.BPS; b++) {
      if (c.b_kind[b] !== 255) return { x: Math.min(c.W - 1, c.b_x[b] + 4), y: Math.min(c.W - 1, c.b_y[b] + 4) };
    }
    return null;
  },
  // the box that holds all our units (a person drags over them)
  armyBox: () => {
    const c = nox.core;
    let x0 = 1e9, y0 = 1e9, x1 = -1, y1 = -1;
    for (let u = 0; u < c.UPS; u++) {
      if (c.u_kind[u] === 255) continue;
      x0 = Math.min(x0, c.u_x[u]); y0 = Math.min(y0, c.u_y[u]);
      x1 = Math.max(x1, c.u_x[u]); y1 = Math.max(y1, c.u_y[u]);
    }
    return x1 < 0 ? null : { x0: Math.max(0, x0 - 1), y0: Math.max(0, y0 - 1), x1: x1 + 2, y1: y1 + 2 };
  },
  // the first enemy building that stands (its tile), or null
  enemyAt: () => {
    const c = nox.core;
    for (let b = c.BPS; b < c.B; b++) if (c.b_kind[b] !== 255) return { x: c.b_x[b] + 1, y: c.b_y[b] + 1 };
    return null;
  },
  over: () => !!(nox.battle && nox.battle.over),
};
const pageSource = (fn, arg) => `(${fn.toString()})(${JSON.stringify(arg === undefined ? null : arg)})`;

export async function runBattles({ openPage, shot, check, step, sides = [0, 1, 2] }) {
  const log = { placed: 0, built: 0, made: 0 };
  for (const a of sides) {
    step(`battle side ${a} (${SIDE_NAMES[a]} against ${SIDE_NAMES[(a + 1) % 3]})`);
    await playSide({ openPage, shot, check, step, a, log });
  }
  step(`battles: ${log.placed} placed, ${log.built} finished, ${log.made} units made`);
}

async function playSide({ openPage, shot, check, step, a, log }) {
  const plan = PLAN[a];
  const { context, page } = await openPage(DESK, 'test=1&lang=en');
  const T = (fn, arg) => page.evaluate(pageSource(fn, arg));
  const soft = (ok, what) => step((ok ? 'ok   ' : 'MISS ') + what);
  const st = { next: 0, over: false };
  const picture = async (label) => {
    await shot(page, `game-s${a}-t${label}-1280x720.png`);
  };
  // advance the game (10 ticks a step) until the probe is true; a picture at each 300 ticks on the way
  async function run(probe, arg, maxTicks) {
    for (let used = 0; ; used += 10) {
      if (probe && (await T(probe, arg))) return true;
      if (used >= maxTicks) return false;
      if (await T(probes.over)) { st.over = true; return false; }
      const t = await T(() => { nox.advance(10); return nox.core.ticks(); });
      while (t >= st.next) {
        await picture(String(st.next).padStart(5, '0'));
        st.next += PICTURE_EVERY;
      }
    }
  }
  const esc = () => page.keyboard.press('Escape');

  // the camera and the mouse on one of our buildings: true when it is chosen
  async function chooseKind(id) {
    await esc();
    const at = await T(probes.buildingAt, { id });
    if (!at) return false;
    await T(({ x, y }) => nox.centre(x, y), at);
    const p = await T(({ x, y }) => nox.pageAt(x, y), at);
    await page.mouse.click(p.x, p.y);
    return T(() => nox.ui.building !== null);
  }

  try {
    // ---- the menu: a trial battle, us on side a, the computer on the next side ----
    await page.getByRole('button', { name: 'Trial battle', exact: true }).click();
    await page.locator('.setup-row').nth(0).getByRole('button', { name: SIDE_NAMES[a], exact: true }).click();
    await page.locator('.setup-row').nth(1).getByRole('button', { name: SIDE_NAMES[(a + 1) % 3], exact: true }).click();
    await page.getByRole('button', { name: 'Start', exact: true }).click();
    await page.waitForFunction(() => window.nox && window.nox.battle && window.nox.core, undefined, { timeout: 60000 });
    await picture('00000');
    st.next = PICTURE_EVERY;

    // ---- one building: the power, then the two others, each when the panel offers it ----
    const buildOne = async (name) => {
      const id = name.toLowerCase();
      if (!(await run(probes.itemOffered, { panel: '.mn-build', name }, 900))) { soft(false, name + ' offered in the build list'); return false; }
      await T(probes.clickItem, { panel: '.mn-build', name });
      if (!(await T(() => nox.ui.placing !== null))) { await T(probes.clickItem, { panel: '.mn-build', name }); }
      const spot = await T(probes.spot);
      if (!spot) { soft(false, 'room for ' + name); await esc(); return false; }
      const before = await T(() => nox.core.g_nb[0]);
      await T(({ x, y }) => nox.centre(x, y), spot);
      const p = await T(({ x, y }) => nox.pageAt(x, y), spot);
      await page.mouse.click(p.x, p.y);
      const placed = await run(probes.placedCount, { n: before }, 60);
      soft(placed, name + ' placed on the map at ' + spot.x + ',' + spot.y);
      if (placed) log.placed++;
      if (!placed) return false;
      const built = await run(probes.builtOf, { id }, 1500);
      soft(built, name + ' finished');
      if (built) log.built++;
      return built;
    };
    await buildOne(plan.power);
    for (const name of plan.build) await buildOne(name);

    // ---- collectors, from the first building that offers them ----
    const collectIds = plan.collect.map((n) => n.toLowerCase());
    const ownIds = [plan.main.toLowerCase(), ...collectIds, ...plan.build.map((n) => n.toLowerCase()), plan.fight.toLowerCase()];
    let collected = 0;
    const collectBy = (await T(() => nox.core.ticks())) + COLLECT_FOR;
    for (;;) {
      if (collected >= 2 || st.over || (await T(() => nox.core.ticks())) >= collectBy) break;
      let did = false;
      for (const id of ownIds) {
        if (!(await chooseKind(id))) continue;
        const names = plan.collect;
        const offered = await T(probes.orderOffered, { names });
        if (offered) {
          await T(probes.clickItem, { panel: '.mn-cmd', name: offered });
          collected++; did = true; log.made++;
          break;
        }
      }
      if (!did) await run(null, null, 50);
      else await run(null, null, 20);
    }
    soft(collected >= 1, 'collectors made (' + plan.collect.join(', ') + '): ' + collected);

    // ---- the hive's field: a click on the ground (it gathers there) ----
    if (plan.field && (await chooseKind(plan.field.toLowerCase()))) {
      const f = await T(probes.groundNear);
      if (f) {
        const p = await T(({ x, y }) => nox.pageAt(x, y), f);
        await page.mouse.click(p.x, p.y);
        await run(null, null, 10);
        soft(await T(() => /Field set|Felt sat/.test(document.querySelector('.mn-msgs') ? document.querySelector('.mn-msgs').textContent : '')), 'the field is set on the hive');
      }
    }

    // ---- ten fighters from the fighting building ----
    let fighters = 0;
    const skip = collectIds;
    while (!st.over && fighters < FIGHTERS && st.next < FIGHT_BY) {
      const have = await T(probes.ownUnits, { skip });
      fighters = have.fighters;
      if (fighters >= FIGHTERS) break;
      let queued = false;
      if (await chooseKind(plan.fight.toLowerCase())) {
        // the fighting building's list, without the collectors: the first one that can be paid for
        const names = await page.evaluate(() => [...document.querySelectorAll('.mn-cmd .mn-item')].map((e) => e.querySelector('.mn-name').textContent));
        const fight = names.filter((n) => !plan.collect.includes(n));
        const got = fight.length ? await T(probes.orderOffered, { names: fight }) : null;
        if (got) {
          await T(probes.clickItem, { panel: '.mn-cmd', name: got });
          queued = true;
          log.made++;
        }
      }
      await run(null, null, queued ? 120 : 60);
    }
    const have = await T(probes.ownUnits, { skip });
    soft(have.fighters >= FIGHTERS, 'ten fighters (made ' + have.fighters + ')');

    // ---- the attack: all our units in a box, the attack button, then the ground at the enemy ----
    if (!st.over) {
      await esc();
      const box = await T(probes.armyBox);
      if (box) {
        await T(({ x, y }) => nox.centre(x, y), { x: box.x0, y: box.y0 });
        const a0 = await T(({ x, y }) => nox.pageAt(x, y), { x: box.x0, y: box.y0 });
        const a1 = await T(({ x, y }) => nox.pageAt(x, y), { x: box.x1 - 1, y: box.y1 - 1 });
        await page.mouse.move(a0.x, a0.y);
        await page.mouse.down();
        await page.mouse.move(a1.x, a1.y, { steps: 8 });
        await page.mouse.up();
        const chosen = await T(() => nox.ui.selected.size);
        soft(chosen > 0, 'a box chooses ' + chosen + ' units');
        if (chosen > 0) {
          await T(() => document.querySelector('.mn-attack').click());
          const enemy = await T(probes.enemyAt);
          if (enemy) {
            await T(({ x, y }) => nox.centre(x, y), enemy);
            const e = await T(({ x, y }) => nox.pageAt(x, y), enemy);
            await page.mouse.click(e.x, e.y);
            soft(true, 'attack ordered on the ground at the enemy');
          }
        }
      } else {
        soft(false, 'units to send');
      }
    }

    // ---- the rest of the battle, a picture every 30 s, until the end or 10 minutes ----
    await run(null, null, Math.max(0, BATTLE_TICKS - (await T(() => nox.core.ticks()))));
    if (st.over || (await T(probes.over))) {
      await picture('end');
      step('the battle ends (a side has won)');
    }
    step(`side ${a} done at tick ${await T(() => nox.core.ticks())}`);
  } catch (e) {
    step('FAILED battle side ' + a + ': ' + String(e && e.message ? e.message : e).split('\n').slice(0, 6).join(' | '));
    throw e;
  } finally {
    await context.close();
  }
  check(true, 'battle side ' + a + ' played');
}
