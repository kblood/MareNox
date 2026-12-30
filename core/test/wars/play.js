// Plays a recorded war (a journal) with the core as WebAssembly, in node, and prints what play.c prints:
// "step S sum XXXX won W" every 10 steps. Usage: node play.js core.wasm JOURNAL
// The wasm is built by tools/war_file.py (core/test/wars/war.c and the core, with the same flags as war.c's native build).
"use strict";
const fs = require("fs");

const [wasmPath, journalPath] = process.argv.slice(2);
if (!wasmPath || !journalPath) {
    console.error("usage: node play.js core.wasm JOURNAL");
    process.exit(2);
}
const exp = new WebAssembly.Instance(new WebAssembly.Module(fs.readFileSync(wasmPath)), {}).exports;
const journal = fs.readFileSync(journalPath);
if (journal.length > 131072) {
    console.error("not a war this program can play: " + journalPath);
    process.exit(1);
}
new Uint8Array(exp.memory.buffer, exp.war_in_ptr(), journal.length).set(journal);
const count = exp.war_run(journal.length);
if (!count) {
    console.error("not a war this program can play: " + journalPath);
    process.exit(1);
}
const out = new Uint16Array(exp.memory.buffer, exp.war_out_ptr(), 3 * count);
const lines = [];
for (let i = 0; i < count; i++) {
    const sum = out[3 * i + 1].toString(16).padStart(4, "0");
    lines.push(`step ${out[3 * i]} sum ${sum} won ${out[3 * i + 2]}`);
}
process.stdout.write(lines.join("\n") + "\n");
