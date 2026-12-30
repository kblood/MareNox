// The war's clock on the page: how many rule ticks one frame runs. Pure: no DOM, no timers (web/main.js calls it each frame).
//
// A war runs TICKS_A_SECOND ticks a second at speed 1 (main.js: SPEEDS). The time of a frame is clamped to MAX_FRAME_S:
//  - a hidden tab draws no frames, so the war stands still while it is hidden (a pause);
//  - the first frame back counts at most MAX_FRAME_S, so the war does not jump forward after the pause.
// The ticks a frame is owed but may not run (more than MAX_FRAME_TICKS in one frame) wait for the next frame, so none is
// lost. Only a page that cannot keep up for long (owed more than BACKLOG_TICKS) drops the extra: it then runs slower.
export const TICKS_A_SECOND = 10;
export const MAX_FRAME_S = 0.25;
export const MAX_FRAME_TICKS = 40;
export const BACKLOG_TICKS = 80;

// state: {acc: ticks owed, last: the time of the last frame (ms), now: this frame (ms), speed, paused}
// returns {ticks: the ticks to run now, acc: the ticks still owed, alpha: how far into the next tick the picture is (0 to 1), last}
export function paceFrame({ acc, last, now, speed, paused }) {
  if (paused) return { ticks: 0, acc, alpha: clampAlpha(acc), last: now };
  const dt = Math.min(MAX_FRAME_S, Math.max(0, (now - last) / 1000));
  let owed = acc + dt * TICKS_A_SECOND * speed;
  const ticks = Math.min(Math.floor(owed), MAX_FRAME_TICKS);
  owed -= ticks;
  if (owed > BACKLOG_TICKS) owed = BACKLOG_TICKS;
  return { ticks, acc: owed, alpha: clampAlpha(owed), last: now };
}

function clampAlpha(a) {
  return Math.min(1, Math.max(0, a));
}

// ---- together (docs/MULTIPLAYER.md, "The lead"): a step is due by time, not by picture ----
// Step n of a war is due at start + n * stepMs. At speed 2 (double speed, offered only when both machines promise it) the steps are
// half as far apart. A step that waits for the other's bundle stays due: nothing is forgotten; the engine says waiting.
export const STEP_MS = 100;
export const CATCH_UP_SLICE = 40;          // steps run in one call after coming back, so the page stays alive; the rest go on the next beat

export function stepMsAt(speed) {
  return speed >= 2 ? STEP_MS / 2 : STEP_MS;
}

// how many steps (0, 1, ...) are due after elapsedMs since the war began at its speed: step 0 is due at once
export function stepsDue(elapsedMs, speed) {
  if (!(elapsedMs >= 0)) return 0;
  return Math.floor(elapsedMs / stepMsAt(speed)) + 1;
}
