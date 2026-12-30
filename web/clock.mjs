// The beat of a war with two people: a function called every ms milliseconds. In the page it comes from a Worker made from a Blob
// inside the page, because a hidden page's own timers are slowed down and the steps must go on (docs/MULTIPLAYER.md). Where there
// is no Worker or no Blob the page's own timer does it. A lone war does not use this: it runs by its frames (web/main.js).
export function blobBeat(ms, onTick) {
  const every = Math.max(1, ms | 0);
  if (typeof Worker === 'undefined' || typeof Blob === 'undefined' || !globalThis.URL || !URL.createObjectURL) {
    const h = setInterval(onTick, every);
    return { stop() { clearInterval(h); } };
  }
  const url = URL.createObjectURL(new Blob([`setInterval(() => postMessage(0), ${every});`], { type: 'text/javascript' }));
  const w = new Worker(url);
  w.onmessage = () => onTick();
  return {
    stop() {
      w.terminate();
      URL.revokeObjectURL(url);
    },
  };
}
