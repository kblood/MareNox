// The rules core in WebAssembly, a free war set up the same way on every client, and a scripted person per slot.
// Setup: nox_start on the first map, the two main buildings (as web_trial places them, but no computer player),
// and 12 units near each base. Orders come only from the scripted people.
import { readFileSync } from 'node:fs';
import { dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';

const HERE = dirname(fileURLToPath(import.meta.url));
export const WASM_PATH = join(HERE, 'built', 'core.wasm');
export const NONE = 255;
export const ORDER_MOVE = 1, ORDER_ATTACK = 2;
// A unit's side is its kind's side (nox_put_unit gives the slot of that side). Which kinds are side 0's and which side 1's
// is found on a throwaway copy of the core: place one unit of each kind and see which slot's range it lands in.
async function kindSides(seed) {
  const { instance } = await WebAssembly.instantiate(readFileSync(WASM_PATH), {});
  const e = instance.exports;
  const UPS = new Uint16Array(e.memory.buffer, e.web_size.value, 13)[1];
  e.web_take_map(0);
  e.nox_start(e.web_map.value, 0, 1, 0, seed);
  const sides = [[], []];
  for (let k = 0; k < 18; k++) {
    let done = false;
    for (let y = 2; y < 30 && !done; y++) {
      for (let x = 2; x < 30 && !done; x++) {
        const u = e.nox_put_unit(k, x, y);
        if (u !== NONE) { sides[u < UPS ? 0 : 1].push(k); done = true; }
      }
    }
  }
  return sides;
}

export async function openWar(seed) {
  const sides = await kindSides(seed);
  const { instance } = await WebAssembly.instantiate(readFileSync(WASM_PATH), {});
  const e = instance.exports;
  const u8 = (name, n) => new Uint8Array(e.memory.buffer, e[name].value, n);
  const [W, UPS, BPS] = new Uint16Array(e.memory.buffer, e.web_size.value, 13);
  const w = { e, W, UPS, BPS, kind: u8('u_kind', 2 * UPS), x: u8('u_x', 2 * UPS), y: u8('u_y', 2 * UPS), hp: u8('u_hp', 2 * UPS), sides };

  e.web_take_map(0);
  const code = e.nox_start(e.web_map.value, 0, 1, 0, seed);
  if (code) throw new Error('nox_start refused: ' + code);
  e.nox_put_bld(0, 3, 3);       // side 0's main building (CORE)
  e.nox_put_bld(8, 26, 27);     // side 1's main building (LANDING)
  // side 0's units in the top-left area, side 1's in the bottom-right; 12 each, the kinds cycled over that side's kinds
  const placeAt = (bx, by, kinds, n) => {
    let k = 0;
    for (let y = by; y < by + 16 && k < n; y++) {
      for (let x = bx; x < bx + 16 && k < n; x++) {
        if (e.nox_put_unit(kinds[k % kinds.length], x, y) !== NONE) k++;
      }
    }
    return k;
  };
  w.placed = [placeAt(1, 1, sides[0], 12), placeAt(15, 15, sides[1], 12)];
  w.ownCount = (slot) => { let n = 0; for (let u = slot * UPS; u < slot * UPS + UPS; u++) if (w.kind[u] !== NONE) n++; return n; };

  w.applyOrders = (batch) => { for (const [u, o, x, y] of batch) e.nox_order(u, o, x, y); };
  w.tick = () => e.nox_tick();
  w.ticks = () => e.nox_ticks();
  w.checksum = () => e.nox_checksum();
  w.winner = () => e.nox_winner();
  return w;
}

// The scripted person of one slot: every 10 ticks (1 s), each of its living units either attacks the enemy's main
// building (about 2 tiles around it) or walks to a random tile, or does nothing. Reads only the state, so two copies agree.
// peace: no attack orders, and walks only inside the person's own quadrant, so the war does not end and the core
// ticks on through the whole run (the core stops counting ticks once a side has won).
export function person(w, slot, seed, peace = false) {
  let s = (seed * 2654435761) >>> 0 || 1;
  const rnd = () => { s ^= s << 13; s >>>= 0; s ^= s >>> 17; s ^= s << 5; s >>>= 0; return s; };
  const lo = slot * w.UPS, hi = lo + w.UPS;
  const enemy = slot === 0 ? [26, 27] : [3, 3];
  const quad = slot === 0 ? 2 : 17;   // own quadrant: tiles 2..15 or 17..30
  return function orders() {
    const out = [];
    for (let u = lo; u < hi; u++) {
      if (w.kind[u] === NONE) continue;
      // one unit in 40 attacks, one in 40 walks, the rest stand: a war that lasts minutes, not seconds
      const r = rnd() % 40;
      if (r === 0 && !peace) out.push([u, ORDER_ATTACK, enemy[0] - 2 + (rnd() % 5), enemy[1] - 2 + (rnd() % 5)]);
      else if (r === 1) {
        out.push(peace ? [u, ORDER_MOVE, quad + (rnd() % 14), quad + (rnd() % 14)] : [u, ORDER_MOVE, 4 + (rnd() % 24), 4 + (rnd() % 24)]);
      }
    }
    return out;
  };
}
