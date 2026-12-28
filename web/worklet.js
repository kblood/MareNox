// The AudioWorklet that plays the tunes live. The page is one file, so the worklet is a Blob made here from the model's
// own code (sidMachine, web/sid.js) and the processor below. Messages in: {t: 'play', d: bytes} starts a tune,
// {t: 'change', d: bytes} switches at the end of the next pattern, {t: 'stop'} silences.
import { sidMachine } from './sid.js';

export const WORKLET_NAME = 'mare-sid';

const PROCESSOR = `
class MareSid extends AudioWorkletProcessor {
  constructor() {
    super();
    this.player = new M.Player();
    this.chip = new M.Chip(sampleRate);
    this.buf = new Float32Array(this.chip.per);
    this.pos = this.buf.length;
    this.on = false;
    this.port.onmessage = (e) => {
      const m = e.data;
      if (m.t === 'play') { this.player.start(m.d); this.on = true; this.pos = this.buf.length; }
      else if (m.t === 'change') { if (this.on) this.player.change(m.d); }
      else if (m.t === 'stop') { this.on = false; }
    };
  }
  process(inputs, outputs) {
    const out = outputs[0][0];
    if (!out) return true;
    if (!this.on) { out.fill(0); return true; }
    for (let i = 0; i < out.length; i++) {
      if (this.pos >= this.buf.length) {
        this.chip.frame(this.player.frame(), this.buf);
        this.pos = 0;
      }
      out[i] = 0.85 * Math.tanh(this.buf[this.pos++]);
    }
    return true;
  }
}
registerProcessor('${WORKLET_NAME}', MareSid);
`;

// The whole source of the worklet module: the model's text, then the processor.
export function workletSource() {
  return `const M = (${sidMachine.toString()})();\n` + PROCESSOR;
}
