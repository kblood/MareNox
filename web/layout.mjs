// The layout rules of the web pages, measured in the page (web/shots.mjs runs them on every picture of the Web workflow).
// measureLayout(page, kind, vw, vh) returns { problems, facts }: problems is a list of the rules that are broken
// (empty when all hold); facts are the numbers the rules were measured with, for the report.
// kind: 'menu' (the title), 'cmp' (the sides), 'missions' (one side), 'story' (a briefing), 'war', 'end' (a war's end box).
// Nothing is changed in the page: the probe only reads sizes and asks which element is under a point.

export function measureLayout(page, kind, vw, vh) {
  return page.evaluate(probe, { kind, vw, vh });
}

// runs in the page: keep it self-contained (no names from this file)
function probe({ kind, vw, vh }) {
  const portrait = vw <= 720;                               // a phone held up: the panel below the map
  const phone = portrait || vh <= 500;                      // a phone, or a phone on its side (the panel at the right)
  const minText = phone ? 13 : vw >= 1600 ? 16 : 14;        // the words: 13 px on a phone, 14 px at 1280, 16 px at 1920
  const problems = [];
  const facts = { minText, vw, vh };
  const app = document.getElementById('app');
  const rect = (e) => e.getBoundingClientRect();
  const shown = (e) => {
    const r = e.getBoundingClientRect();
    const cs = getComputedStyle(e);
    return r.width > 0 && r.height > 0 && cs.visibility !== 'hidden' && cs.display !== 'none';
  };
  const label = (e) => (e.textContent || '').trim().replace(/\s+/g, ' ').slice(0, 32);
  const all = [...app.querySelectorAll('*')].filter(shown);

  // 1. the words: none under the size of the place
  let small = 0;
  for (const e of all) {
    const own = [...e.childNodes].some((n) => n.nodeType === 3 && n.textContent.trim() !== '');
    if (!own) continue;
    const fs = parseFloat(getComputedStyle(e).fontSize);
    facts.minFontSeen = Math.min(facts.minFontSeen === undefined ? 99 : facts.minFontSeen, fs);
    if (fs < minText) {
      if (small < 6) problems.push('text ' + fs + ' px under ' + minText + ' px: "' + label(e) + '" (' + (e.className || e.tagName) + ')');
      small++;
    }
  }

  // 2. nothing wider than the window: no sideways scroll, no part of the page off the edge
  const dw = document.documentElement.scrollWidth;
  if (dw > vw) problems.push('sideways scroll: page ' + dw + ' px in a ' + vw + ' px window');
  let off = 0;
  for (const e of all) {
    const r = rect(e);
    if (r.right > vw + 0.5 || r.left < -0.5) {
      if (off < 4) problems.push('off the window: "' + label(e) + '" from ' + r.left.toFixed(0) + ' to ' + r.right.toFixed(0));
      off++;
    }
  }

  // 3. a phone: every button at least 44 x 44 css px (the war, and the menus)
  if (phone && (portrait || kind === 'war' || kind === 'end')) {
    facts.smallestButton = null;
    for (const b of all.filter((e) => e.tagName === 'BUTTON')) {
      const r = rect(b);
      if (facts.smallestButton === null || r.height < facts.smallestButton) facts.smallestButton = Math.round(r.height);
      if (r.width < 44 || r.height < 44) problems.push('button ' + r.width.toFixed(0) + ' x ' + r.height.toFixed(0) + ': "' + label(b) + '"');
    }
  }

  // 4. the menus and the briefing use the width of a desktop window
  if (!phone && (kind === 'menu' || kind === 'cmp' || kind === 'missions' || kind === 'story')) {
    const parts = [...app.querySelectorAll('.menu-pic, .menu-box, .stage')].filter(shown).map(rect);
    if (parts.length) {
      const left = Math.min(...parts.map((r) => r.left)), right = Math.max(...parts.map((r) => r.right));
      const share = (right - left) / vw;
      facts.widthShare = Math.round(share * 100);
      const need = vw >= 1600 ? 0.5 : 0.6;
      if (share < need) problems.push('uses ' + Math.round(share * 100) + ' % of the width (at least ' + Math.round(need * 100) + ' % here)');
    } else problems.push('no menu, side or briefing part to measure the width by');
  }

  // 5. the war: the top line in one row; on a phone the bars above and below the map at most 45 % of the height
  if (kind === 'war' || kind === 'end') {
    const bar = app.querySelector('.game-bar');
    if (!bar && kind === 'war') problems.push('the war has no top bar to measure');
    if (bar) {
      const kids = [...bar.children].filter((k) => shown(k) && !k.classList.contains('game-clock'));   // the clock on a phone sits under the bar
      // one row: every part of the bar reaches the same line (the lowest top is above the highest bottom)
      const rs = kids.map(rect);
      const lowTop = Math.max(...rs.map((r) => r.top)), highBottom = Math.min(...rs.map((r) => r.bottom));
      if (rs.length && lowTop > highBottom - 1) problems.push('the top line wraps: its parts are not in one row');
      if (portrait) {
        const panel = app.querySelector('.mn-panel');
        if (panel) {
          const above = rect(bar).bottom, below = rect(panel).height;
          const pct = ((above + below) / vh) * 100;
          facts.barsPct = Math.round(pct * 10) / 10;
          if (pct > 45) problems.push('bars above and below the map take ' + pct.toFixed(1) + ' % of the height (at most 45 %)');
        }
      }
    }
  }
  if (kind === 'war') {
    const panel = app.querySelector('.mn-panel');
    const root = app.querySelector('.mn-root');
    const canvas = app.querySelector('.mn-root > canvas:not(.mn-overlay)');
    if (!(panel && root && canvas)) problems.push('the war has no panel or no map to measure');
    if (panel && root && canvas) {
      const pr = rect(panel), rr = rect(root), cr = rect(canvas);
      facts.panelPx = Math.round(portrait ? pr.height : pr.width);
      if (portrait) {
        if (Math.abs(cr.height + pr.height - rr.height) > 1.5) problems.push('the map does not fill what the panel leaves (height)');
      } else if (Math.abs(cr.width + pr.width - rr.width) > 1.5) problems.push('the map does not fill what the panel leaves (width)');
      // the build list: each row that shows in the panel is the thing under its middle (nothing covers it)
      let covered = 0, rows = 0;
      for (const row of app.querySelectorAll('.mn-build .mn-item')) {
        if (!shown(row)) continue;
        const r = rect(row);
        const cx = r.left + r.width / 2, cy = r.top + r.height / 2;
        if (cy < pr.top + 2 || cy > pr.bottom - 2 || cx < pr.left || cx > pr.right) continue;
        rows++;
        const hit = document.elementFromPoint(cx, cy);
        if (!hit || !row.contains(hit)) {
          covered++;
          if (covered <= 3) problems.push('the build list is covered at "' + label(row) + '" by ' + (hit ? hit.className || hit.tagName : 'nothing'));
        }
      }
      facts.buildRowsShown = rows;
      // each row: its picture, name and price whole, the time with the price
      for (const row of app.querySelectorAll('.mn-build .mn-item')) {
        if (!shown(row)) continue;
        const cost = row.querySelector('.mn-cost');
        const name = row.querySelector('.mn-name');
        const pic = row.querySelector('.mn-pic');
        if (!name || !cost || !/\d/.test(cost.textContent) || !/\d\s*s\s*$/.test(cost.textContent.trim())) {
          problems.push('build row without its price and time: "' + label(row) + '"');
          break;
        }
        const rr = rect(row);
        if (pic && rect(pic).right > rr.right + 0.5) { problems.push('build picture out of its row: "' + label(row) + '"'); break; }
        const cut = [row, name, cost, row.querySelector('.mn-txt')].filter(Boolean)
          .find((x) => x.scrollWidth > x.clientWidth + 1 || x.scrollHeight > x.clientHeight + 1);
        if (cut) { problems.push('build row cut: "' + label(cut) + '"'); break; }
      }
      const mini = app.querySelector('.mn-mini');
      if (mini) {
        facts.miniPx = Math.round(rect(mini).width);
        if (portrait && rect(mini).width < 120) problems.push('the small map is ' + rect(mini).width.toFixed(0) + ' px wide (at least 120 px)');
      }
    }
  }

  // 6. the end box of a war: whole in the window
  if (kind === 'end') {
    const end = app.querySelector('.end');
    if (!end) problems.push('no end box on the page');
    else {
      const r = rect(end);
      if (r.left < 0 || r.right > vw || r.top < 0 || r.bottom > vh) problems.push('the end box is not whole in the window');
    }
  }
  return { problems, facts };
}
