// The line to the relay (relay/server.js; on the web server it is wss://.../relay beside the game, see relayUrl). Whole messages
// go both ways; each one is one binary WebSocket message. This file knows nothing of the war: the page (web/together.mjs) says what
// to send when the line opens, and what to do when it is lost. A lost line is tried again after 1, 2, 4, 8, 8 ... seconds, for up
// to five minutes (RETRY_FOR_MS) from the first loss; nothing is tried after stop() (a refusal, a room that is over, leaving).

export const RETRY_FOR_MS = 5 * 60 * 1000;
// a try to open that has not opened in this time gives up (docs/MULTIPLAYER.md: whoever joins gives up after 8 seconds and says why)
export const CONNECT_MS = 8000;

// the seconds before try k (0, 1, ...): 1, 2, 4, then 8 for ever
export function retryDelayMs(k) {
  return 1000 * (k < 3 ? 1 << k : 8);
}

// The relay's address. On a page: wss on https, ws on http, the same host, and the path beside the game: from
// https://www.dionysus.dk/bevy/marenox/play/ it is wss://www.dionysus.dk/bevy/marenox/relay. The page's ?relay= is taken only
// when it names 127.0.0.1 or localhost (tests, a relay on this machine). null when the page is not on a server (file:).
export function relayUrl(loc, given = null) {
  if (given) {
    let u = null;
    try { u = new URL(given); } catch (e) { u = null; }
    if (u && (u.hostname === '127.0.0.1' || u.hostname === 'localhost')) return u.href;
  }
  if (!loc || (loc.protocol !== 'http:' && loc.protocol !== 'https:')) return null;
  const proto = loc.protocol === 'https:' ? 'wss:' : 'ws:';
  const dir = loc.pathname.endsWith('/') ? loc.pathname : loc.pathname.slice(0, loc.pathname.lastIndexOf('/') + 1);
  return proto + '//' + loc.host + dir.replace(/play\/$/, '') + 'relay';
}

export class Wire {
  // url: the relay's address. WebSocket: the class to use (the browser's, or node's in tests). timers, now: injected for tests.
  // onOpen(): the line is open (send the hello here). onMessage(bytes: Uint8Array). onLost(): the line closed; the next try is
  // already timed. onFailed(why): a try to open failed, 'refused' or 'timeout' (the next is timed as well). onGaveUp(): no line for
  // five minutes; nothing more is tried.
  // The default timers are wrappers: the browser's setTimeout throws "Illegal invocation" when it is called with the Wire as its this.
  constructor({ url, WebSocket = globalThis.WebSocket, setTimeout: st = (f, ms) => globalThis.setTimeout(f, ms), clearTimeout: ct = (h) => globalThis.clearTimeout(h),
    now = () => Date.now(), onOpen = () => {}, onMessage = () => {}, onLost = () => {}, onGaveUp = () => {}, onFailed = () => {} }) {
    Object.assign(this, { url, WebSocket, st, ct, now, onOpen, onMessage, onLost, onGaveUp, onFailed });
    this.ws = null;
    this.up = false;
    this.stopped = false;
    this.lostAt = null;                    // when the line was first lost in this outage; null: none
    this.tries = 0;
    this.timer = null;
    this.connectTimer = null;              // the give-up of a try to open that has not opened yet
  }

  // Opens the line now (the first time, or after stop() by the page). A line that is already open is left alone.
  open() {
    if (this.stopped || this.ws) return;
    if (!this.url) {                       // no relay on this page (a file, say): nothing is tried
      this.stopped = true;
      this.onGaveUp();
      return;
    }
    const ws = new this.WebSocket(this.url);
    ws.binaryType = 'arraybuffer';
    this.ws = ws;
    this.connectTimer = this.st(() => this.connectTimeout(ws), CONNECT_MS);
    ws.onopen = () => {
      if (this.ws !== ws) return;
      this.clearConnect();
      this.up = true;
      this.onOpen();
    };
    ws.onmessage = (ev) => {
      if (this.ws === ws) this.onMessage(new Uint8Array(ev.data));
    };
    ws.onerror = () => {};                 // a failed line is closed next: onclose says it
    ws.onclose = () => {
      if (this.ws !== ws) return;
      this.clearConnect();
      this.ws = null;
      const was = this.up;
      this.up = false;
      if (this.stopped) return;
      if (was) this.onLost();
      else this.onFailed('refused');     // a try to open that failed: the page may say so before the next one
      this.retry();
    };
  }

  // a try that has not opened in CONNECT_MS is given up: its handlers go, and the next try is timed as after a failed one
  connectTimeout(ws) {
    this.connectTimer = null;
    if (this.ws !== ws || this.up) return;
    this.ws = null;
    ws.onopen = null;
    ws.onmessage = null;
    ws.onclose = null;
    try { ws.close(); } catch (e) { /* a line that never opened */ }
    if (this.stopped) return;
    this.onFailed('timeout');
    this.retry();
  }

  clearConnect() {
    if (this.connectTimer !== null) this.ct(this.connectTimer);
    this.connectTimer = null;
  }

  // A try after a lost line, or after a line that failed to open. Gives up when five minutes have gone since the first loss.
  retry() {
    if (this.stopped) return;
    if (this.lostAt === null) this.lostAt = this.now();
    if (this.now() - this.lostAt >= RETRY_FOR_MS) {
      this.stopped = true;
      this.onGaveUp();
      return;
    }
    const delay = retryDelayMs(this.tries++);
    this.timer = this.st(() => {
      this.timer = null;
      this.open();
    }, delay);
  }

  // The page says the outage is over (the war has caught up): the next outage starts its five minutes again.
  settle() {
    this.lostAt = null;
    this.tries = 0;
  }

  // A line lost from outside (the page could not take a message): closes it, and it is tried again as if the wire had closed.
  drop() {
    const ws = this.ws;
    if (!ws) return;
    this.ws = null;
    const was = this.up;
    this.up = false;
    try { ws.close(); } catch (e) { /* closed already */ }
    if (was) this.onLost();
    this.retry();
  }

  // Sends one message (a Uint8Array). false when the line is not open.
  send(bytes) {
    if (!this.ws || !this.up || this.ws.readyState !== 1) return false;
    this.ws.send(bytes);
    return true;
  }

  // Stops for good: no more tries; the line is closed. A refusal, a room that is over or leaving says so with this.
  stop() {
    this.stopped = true;
    if (this.timer !== null) this.ct(this.timer);
    this.timer = null;
    this.clearConnect();
    const ws = this.ws;
    this.ws = null;
    this.up = false;
    if (ws) {
      ws.onclose = null;
      try { ws.close(); } catch (e) { /* closed already */ }
    }
  }
}
