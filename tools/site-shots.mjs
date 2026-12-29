// Pictures of every page of site/, run by .github/workflows/site.yml (never on the owner's PC):
//   node tools/site-shots.mjs site OUT
// English and Danish, 1280 and 360 wide. Fails on an error of the page, a missing file, a page wider than its
// window, or when the language button does not hide the other language.
import { createRequire } from 'node:module';
import { mkdirSync, readdirSync, readFileSync, existsSync, statSync } from 'node:fs';
import http from 'node:http';
import path from 'node:path';

const { chromium } = createRequire(path.resolve('x.js'))('playwright');
const [, , root = 'site', out = 'site-shots'] = process.argv;
mkdirSync(out, { recursive: true });
const TYPES = { '.html': 'text/html; charset=utf-8', '.css': 'text/css', '.js': 'text/javascript', '.png': 'image/png' };
const server = http.createServer((q, a) => {
  let f = path.join(root, decodeURIComponent(q.url.split('?')[0]));
  if (existsSync(f) && statSync(f).isDirectory()) f = path.join(f, 'index.html');
  if (!existsSync(f)) { a.writeHead(404); a.end(); return; }
  a.writeHead(200, { 'content-type': TYPES[path.extname(f)] || 'application/octet-stream' });
  a.end(readFileSync(f));
}).listen(0, '127.0.0.1');
await new Promise((r) => server.once('listening', r));
const base = `http://127.0.0.1:${server.address().port}/`;
const pages = readdirSync(root, { recursive: true }).map((p) => String(p).replaceAll('\\', '/'))
  .filter((p) => p.endsWith('.html') && p !== 'moved.html').sort();
const faults = [];
const browser = await chromium.launch({ args: ['--mute-audio'] });
await Promise.all([[1280, 'desk'], [360, 'phone']].map(async ([width, name]) => {
  for (const p of pages) for (const lang of ['en', 'da']) {
    const context = await browser.newContext({ viewport: { width, height: 800 }, locale: 'en-GB' });
    const page = await context.newPage();
    const tell = (what) => faults.push(`${p} ${lang} ${name}: ${what}`);
    page.on('pageerror', (e) => tell(String(e)));
    page.on('response', (r) => { if (r.status() >= 400) tell(`${r.status()} ${r.url().slice(base.length)}`); });
    await page.goto(base + p);
    await page.click(`button[data-set="${lang}"]`);
    // every lazy picture must have come before the picture is taken
    await page.evaluate(async () => {
      for (const i of document.images) i.loading = 'eager';
      await Promise.all([...document.images].map((i) => i.decode().catch(() => {})));
    });
    const seen = await page.evaluate((l) => ({
      wide: document.documentElement.scrollWidth - innerWidth,
      other: [...document.querySelectorAll('main [lang]')].filter((e) => e.lang !== l && e.offsetParent).length,
      broken: [...document.images].filter((i) => !i.naturalWidth).map((i) => i.getAttribute('src')),
    }), lang);
    if (seen.wide > 0) tell(`${seen.wide} dots wider than the window`);
    if (seen.other) tell(`${seen.other} pieces of the other language are shown`);
    if (seen.broken.length) tell(`broken pictures ${seen.broken}`);
    await page.screenshot({ path: path.join(out, `${name}-${lang}-${p.replaceAll('/', '_').replace('.html', '')}.png`), fullPage: true });
    await context.close();
  }
}));
await browser.close();
server.close();
console.log(`${pages.length} pages`);
for (const f of faults) console.log('FAULT', f);
process.exitCode = faults.length ? 1 : 0;
