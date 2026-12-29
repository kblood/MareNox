// Builds the rules core to WebAssembly into trial/relaytrial/built/core.wasm. Same sources and flags as web/build.py,
// but the output goes here, and the table and map generators are not run (their outputs are already in core/).
//   node trial/relaytrial/build-core.mjs
import { execFileSync } from 'node:child_process';
import { existsSync, mkdirSync } from 'node:fs';
import { dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';

const HERE = dirname(fileURLToPath(import.meta.url));
const ROOT = join(HERE, '..', '..');
const OUT = join(HERE, 'built');
// the same compilers web/build.py takes: WASM_CLANG, else zig's cc (LLVM here has no wasm32 target), else clang
const ZIG = 'E:/Devstuff/GameDev/MareNox-tools/zig/ziglang/zig.exe';
const CC = process.env.WASM_CLANG ? [process.env.WASM_CLANG, '--target=wasm32']
  : existsSync(ZIG) ? [ZIG, 'cc', '--target=wasm32-freestanding']
  : ['clang', '--target=wasm32'];
const SRC = ['nox', 'see', 'way', 'move', 'fight', 'work', 'ai', 'tables', 'mission', 'save']
  .map((n) => join(ROOT, 'core', n + '.c'))
  .concat([join(ROOT, 'web', 'glue.c')]);
// the state and functions the measurement reads or calls (web/build.py exports more; these are enough here)
const EXPORTS = 'nox_start nox_tick nox_ticks nox_checksum nox_winner nox_put_unit nox_put_bld nox_order web_take_map web_size web_map u_kind u_x u_y u_hp g_front m_ground m_occ b_kind'.split(' ');

mkdirSync(OUT, { recursive: true });
const out = join(OUT, 'core.wasm');
execFileSync(CC[0], [
  ...CC.slice(1), '-O2', '-ffreestanding', '-nostdlib', '-fno-builtin', '-Wall', '-DNOX_MISSIONS', '-DNOX_SAVE',
  ...SRC, '-Wl,--no-entry', '-Wl,--strip-all', ...EXPORTS.map((n) => '-Wl,--export=' + n), '-o', out,
], { stdio: 'inherit' });
console.log(JSON.stringify({ built: out }));
