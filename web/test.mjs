// The browser's core gives the same games as the PC's: node web/test.mjs (after web/build.py and core/test/run.py)
import { execFileSync } from 'node:child_process';
import { loadCore } from './core.js';
const pc = process.env.NOX_GAME || new URL('../core/built/game.exe', import.meta.url).pathname.replace(/^\/(\w:)/, '$1');
const c = await loadCore();
let bad = 0;
for (const [a, b, m, s] of [[0, 1, 0, 1], [1, 2, 1, 2], [2, 0, 0, 3], [0, 2, 1, 4]]) {
  c.trial({ a, b, map: m, front: (s * 7) % c.SUN_LOOP, seed: s * 7919 + 1, watch: true });
  let i = 0;
  for (; i < 20000 && c.winner() === null; i++) c.tick();
  const mine = `at ${i} sum ${c.checksum().toString(16).padStart(4, '0')}`;
  const theirs = execFileSync(pc, [a, b, m, s, 20000].map(String)).toString().match(/at \d+ sum \w+/)[0];
  const ok = mine === theirs;
  if (!ok) bad++;
  console.log(ok ? 'ok  ' : 'FAIL', `${a}-${b} map ${m} seed ${s}: ${mine}`, ok ? '' : `PC: ${theirs}`);
}
process.exit(bad ? 1 : 0);
