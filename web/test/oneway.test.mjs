// Every order of the player goes one way out (docs/MULTIPLAYER.md, "What changes in the game" 1): the page's views and
// main loop call net/ through core.netOrder, never the core's order calls. The test scripts drive the core directly and may stay.
import test from 'node:test';
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { fileURLToPath } from 'node:url';
import path from 'node:path';

const HERE = path.dirname(fileURLToPath(import.meta.url));
const PAGE = ['ui.js', 'main.js', 'view.js', 'save.js', 'campaign.js', 'howto.js'];
const FORBIDDEN = /\bcore\.(order|hit|build|make|field|fire)\s*\(|\bnox_(order|hit|build|make|field|fire)\s*\(/;

test('no page file calls the core\'s order functions: the orders go through core.netOrder', () => {
  for (const f of PAGE) {
    const src = readFileSync(path.join(HERE, '..', f), 'utf8');
    src.split('\n').forEach((line, i) => {
      assert.ok(!FORBIDDEN.test(line), `${f}:${i + 1} calls an order function of the core: ${line.trim()}`);
    });
  }
});

test('the page sends its orders with core.netOrder', () => {
  const src = readFileSync(path.join(HERE, '..', 'ui.js'), 'utf8');
  assert.ok(src.includes('core.netOrder('), 'ui.js gives its orders through netOrder');
});
