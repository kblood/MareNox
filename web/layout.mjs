// The layout rules of the web pages. The page is measured (probe: it reads sizes only, changes nothing) and the rules are judged
// here in node (judgeLayout: a plain function of the numbers, so the node test can break each rule with made-up numbers).
// web/shots.mjs runs measureLayout on every picture of the Web workflow.
//   measureLayout(page, kind, vw, vh) -> { problems, facts }: problems is the list of the rules that are broken (empty when all hold).
// kind: 'menu' (the title), 'cmp' (the sides), 'missions' (one side), 'story' (a briefing), 'war', 'end' (a war's end box).

export async function measureLayout(page, kind, vw, vh) {
  const raw = await page.evaluate(probe, { kind, vw, vh });
  return judgeLayout(kind, vw, vh, raw);
}

// runs in the page: keep it self-contained (no names from this file); returns numbers only
function probe({ kind, vw, vh }) {
  const app = document.getElementById('app');
  const shown = (e) => {
    const r = e.getBoundingClientRect();
    const cs = getComputedStyle(e);
    return r.width > 0 && r.height > 0 && cs.visibility !== 'hidden' && cs.display !== 'none';
  };
  const R = (e) => {
    const r = e.getBoundingClientRect();
    return { left: r.left, top: r.top, right: r.right, bottom: r.bottom, width: r.width, height: r.height };
  };
  const label = (e) => (e.textContent || '').trim().replace(/\s+/g, ' ').slice(0, 32);
  const all = [...app.querySelectorAll('*')].filter(shown);
  const m = { kind, vw, vh };

  // the words: the size of each piece of text
  m.texts = [];
  for (const e of all) {
    const own = [...e.childNodes].some((n) => n.nodeType === 3 && n.textContent.trim() !== '');
    if (own) m.texts.push({ fs: parseFloat(getComputedStyle(e).fontSize), label: label(e) });
  }
  m.docW = document.documentElement.scrollWidth;
  m.off = all.filter((e) => { const r = e.getBoundingClientRect(); return r.right > vw + 0.5 || r.left < -0.5; })
    .slice(0, 4).map((e) => ({ label: label(e), ...R(e) }));

  // the menus: how much they scroll, and every button
  const menu = app.querySelector('.menu');
  m.menu = menu && shown(menu) ? { scrollH: menu.scrollHeight, clientH: menu.clientHeight, scrollW: menu.scrollWidth, clientW: menu.clientWidth } : null;
  m.buttons = [...app.querySelectorAll('button')].filter(shown)
    .map((b) => ({ label: label(b), menu: !!b.closest('.menu, .story'), end: !!b.closest('.end'), ...R(b) }));
  const box = app.querySelector('.menu-box');
  m.box = box && shown(box) ? R(box) : null;
  m.parts = [...app.querySelectorAll('.menu-pic, .menu-box, .stage')].filter(shown).map(R);

  // the war: the top bar, the panel, the map and the build list
  const bar = app.querySelector('.game-bar');
  m.bar = bar && shown(bar) ? { rect: R(bar), kids: [...bar.children].filter((k) => shown(k) && !k.classList.contains('game-clock')).map(R) } : null;
  const panel = app.querySelector('.mn-panel');
  m.panel = panel && shown(panel) ? R(panel) : null;
  const root = app.querySelector('.mn-root');
  const canvas = app.querySelector('.mn-root > canvas:not(.mn-overlay)');
  m.root = root ? R(root) : null;
  m.canvas = canvas ? R(canvas) : null;
  const mini = app.querySelector('.mn-mini');
  m.mini = mini && shown(mini) ? R(mini).width : null;
  m.rows = [...app.querySelectorAll('.mn-build .mn-item')].filter(shown).map((row) => {
    const r = R(row);
    const cost = row.querySelector('.mn-cost'), why = row.querySelector('.mn-why'), name = row.querySelector('.mn-name');
    const pic = row.querySelector('.mn-pic'), txt = row.querySelector('.mn-txt');
    const cx = r.left + r.width / 2, cy = r.top + r.height / 2;
    const inWindow = cx >= 0 && cx <= vw && cy >= 0 && cy <= vh;
    const inPanel = !!m.panel && cx >= m.panel.left && cx <= m.panel.right && cy >= m.panel.top + 2 && cy <= m.panel.bottom - 2;
    const hit = inWindow ? document.elementFromPoint(cx, cy) : null;
    const whole = !!m.panel && r.left >= m.panel.left - 0.5 && r.right <= m.panel.right + 0.5
      && r.top >= m.panel.top - 0.5 && r.bottom <= m.panel.bottom + 0.5
      && r.left >= -0.5 && r.right <= vw + 0.5 && r.top >= -0.5 && r.bottom <= vh + 0.5;
    return {
      label: label(row), ...r,
      off: row.classList.contains('mn-off'),
      whole,
      visible: inPanel && inWindow,
      covered: inPanel && inWindow && !(hit && row.contains(hit)),
      priceOk: !!cost && /\d/.test(cost.textContent) && /\d\s*s\s*$/.test(cost.textContent.trim()),
      picOut: !!pic && R(pic).right > r.right + 0.5,
      cut: [row, name, cost, txt].filter(Boolean).some((x) => x.scrollWidth > x.clientWidth + 1 || x.scrollHeight > x.clientHeight + 1),
      dup: !!cost && !!why && cost.textContent.toLowerCase().includes(why.textContent.trim().toLowerCase()),
    };
  });

  // the victory box
  const end = app.querySelector('.end');
  m.endBox = end && shown(end) ? R(end) : null;
  return m;
}

// the rules, from the numbers the probe read (made-up numbers in web/test/layout.test.mjs)
export function judgeLayout(kind, vw, vh, m) {
  const portrait = vw <= 720;                               // a phone held up: the panel below the map
  const phone = portrait || vh <= 500;                      // a phone, or a phone on its side (the panel at the right)
  const minText = phone ? 13 : vw >= 1600 ? 16 : 14;        // the words: 13 px on a phone, 14 px at 1280, 16 px at 1920
  const menuKind = kind === 'menu' || kind === 'cmp' || kind === 'missions' || kind === 'story';
  const problems = [];
  const facts = { minText, vw, vh };
  const overlaps = (a, b) => a.left < b.right - 0.5 && a.right > b.left + 0.5 && a.top < b.bottom - 0.5 && a.bottom > b.top + 0.5;

  // 1. the words: none under the size of the place
  const texts = m.texts || [];
  if (texts.length) facts.minFontSeen = Math.min(...texts.map((t) => t.fs));
  for (const t of texts.filter((x) => x.fs < minText).slice(0, 6)) {
    problems.push('text ' + t.fs + ' px under ' + minText + ' px: "' + t.label + '"');
  }

  // 2. nothing wider than the window: no sideways scroll, no part of the page off the edge
  if (m.docW > vw) problems.push('sideways scroll: page ' + m.docW + ' px in a ' + vw + ' px window');
  for (const e of m.off || []) problems.push('off the window: "' + e.label + '" from ' + e.left.toFixed(0) + ' to ' + e.right.toFixed(0));

  // 3. the menus: every button wholly in the window, and the menu does not scroll
  if (menuKind) {
    for (const b of (m.buttons || []).filter((x) => x.menu && (x.left < -0.5 || x.right > vw + 0.5 || x.top < -0.5 || x.bottom > vh + 0.5)).slice(0, 4)) {
      problems.push('menu button not whole in the window: "' + b.label + '" from y ' + b.top.toFixed(0) + ' to ' + b.bottom.toFixed(0) + ' (window ' + vh + ' px)');
    }
    if (m.menu && m.menu.scrollH > m.menu.clientH + 1) {
      problems.push('the menu scrolls: ' + m.menu.scrollH + ' px of content in a ' + m.menu.clientH + ' px window');
    }
    if (m.menu && m.menu.scrollW > m.menu.clientW + 1) {
      problems.push('the menu scrolls sideways: ' + m.menu.scrollW + ' px in a ' + m.menu.clientW + ' px window');
    }
  }

  // 4. the 44 px rule: a phone's buttons (held up, or on their side: the title, the sides, the missions, the war and its end)
  if (phone && (portrait || ['menu', 'cmp', 'missions', 'war', 'end'].includes(kind))) {
    const small = (m.buttons || []).filter((b) => b.width < 44 || b.height < 44);
    if ((m.buttons || []).length) facts.smallestButton = Math.round(Math.min(...m.buttons.map((b) => b.height)));
    for (const b of small.slice(0, 4)) problems.push('button ' + b.width.toFixed(0) + ' x ' + b.height.toFixed(0) + ': "' + b.label + '"');
  }

  // 5. the menus and the briefing use the width of a desktop window (60 %, 50 % at 1920)
  if (!phone && menuKind) {
    if (m.parts && m.parts.length) {
      const left = Math.min(...m.parts.map((r) => r.left)), right = Math.max(...m.parts.map((r) => r.right));
      const share = (right - left) / vw;
      facts.widthShare = Math.round(share * 100);
      const need = vw >= 1600 ? 0.5 : 0.6;
      if (share < need) problems.push('uses ' + Math.round(share * 100) + ' % of the width (at least ' + Math.round(need * 100) + ' % here)');
    } else problems.push('no menu, side or briefing part to measure the width by');
  }

  // 6. a phone held up: the menu's buttons (the title, the sides, the missions) as wide as the title's, 360 px at most
  if (portrait && ['menu', 'cmp', 'missions'].includes(kind) && m.box) {
    const ref = Math.min(360, vw - 32);
    facts.boxWidth = Math.round(m.box.width);
    if (m.box.width < ref - 2) problems.push('the buttons are ' + Math.round(m.box.width) + ' px wide (as wide as the title\'s, ' + Math.round(ref) + ' px here)');
  }

  // 7. the war: the top line in one row; on a phone the bars above and below the map at most 45 % of the height
  if (kind === 'war' || kind === 'end') {
    if (!m.bar) { if (kind === 'war') problems.push('the war has no top bar to measure'); }
    else {
      const rs = m.bar.kids;
      if (rs.length) {
        const lowTop = Math.max(...rs.map((r) => r.top)), highBottom = Math.min(...rs.map((r) => r.bottom));
        if (lowTop > highBottom - 1) problems.push('the top line wraps: its parts are not in one row');
      }
      if (portrait && m.panel) {
        const pct = ((m.bar.rect.bottom + m.panel.height) / vh) * 100;
        facts.barsPct = Math.round(pct * 10) / 10;
        if (pct > 45) problems.push('bars above and below the map take ' + pct.toFixed(1) + ' % of the height (at most 45 %)');
      }
    }
  }
  if (kind === 'war') {
    if (!(m.panel && m.root && m.canvas)) problems.push('the war has no panel or no map to measure');
    else {
      const pr = m.panel, rr = m.root, cr = m.canvas;
      facts.panelPx = Math.round(portrait ? pr.height : pr.width);
      if (portrait) {
        if (Math.abs(cr.height + pr.height - rr.height) > 1.5) problems.push('the map does not fill what the panel leaves (height)');
      } else if (Math.abs(cr.width + pr.width - rr.width) > 1.5) problems.push('the map does not fill what the panel leaves (width)');
    }

    // the build list: a row is whole when it is inside the panel and the window; a phone needs whole rows without scrolling
    const rows = m.rows || [];
    facts.buildRowsShown = rows.length;
    if (rows.length === 0) problems.push('no build row shown in the war');
    const whole = rows.filter((r) => r.whole);
    const need = phone ? (portrait && vh >= 800 ? 2 : 1) : 0;
    facts.buildRowsWhole = whole.length;
    facts.buildRowsNeed = need;
    if (whole.length < need) problems.push(whole.length + ' whole build row(s) in the panel without scrolling (at least ' + need + ' here)');
    for (const r of rows.filter((x) => x.covered).slice(0, 3)) problems.push('the build list is covered at "' + r.label + '"');
    const noPrice = rows.find((r) => !r.priceOk);
    if (noPrice) problems.push('build row without its price and time: "' + noPrice.label + '"');
    const cut = rows.find((r) => r.cut);
    if (cut) problems.push('build row cut: "' + cut.label + '"');
    const picOut = rows.find((r) => r.picOut);
    if (picOut) problems.push('build picture out of its row: "' + picOut.label + '"');
    const twice = rows.find((r) => r.dup);
    if (twice) problems.push('build row says the same twice: "' + twice.label + '"');
    if (phone) {
      const firstOff = rows.findIndex((r) => r.off);
      const lastOn = rows.map((r) => !r.off).lastIndexOf(true);
      if (firstOff >= 0 && lastOn > firstOff) problems.push('on a phone a row that cannot be bought comes before one that can');
    }
    if (m.mini !== null) {
      facts.miniPx = Math.round(m.mini);
      if (portrait && m.mini < 120) problems.push('the small map is ' + m.mini.toFixed(0) + ' px wide (at least 120 px)');
      if (!portrait && vh <= 500 && m.mini < 100) problems.push('the small map is ' + m.mini.toFixed(0) + ' px on a phone on its side (at least 100 px)');
    }
  }

  // 8. the victory box: whole in the window, over the map only (not over the panel with the sand and the power, not over the top bar)
  if (kind === 'end') {
    const e = m.endBox;
    if (!e) problems.push('no end box on the page');
    else {
      facts.endPx = Math.round(e.height);
      if (e.left < 0 || e.right > vw || e.top < 0 || e.bottom > vh) problems.push('the end box is not whole in the window');
      for (const b of (m.buttons || []).filter((x) => x.end && (x.left < -0.5 || x.right > vw + 0.5 || x.top < -0.5 || x.bottom > vh + 0.5)).slice(0, 3)) {
        problems.push('end button not whole in the window: "' + b.label + '"');
      }
      if (m.panel && overlaps(e, m.panel)) problems.push('the end box covers the panel (its words for sand and power)');
      if (m.bar && overlaps(e, m.bar.rect)) problems.push('the end box covers the top bar');
    }
  }
  return { problems, facts };
}
