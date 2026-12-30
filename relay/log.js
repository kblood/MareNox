'use strict';
// The log: one line per event, with plain fields. Never an address, a name, a room code or a message's bytes.
// Only numbers and short words go in: a field value outside [A-Za-z0-9 ._-] is cut, and a field name must be
// a short lower-case word.

function makeLog(sink, now) {
  return function log(event, fields) {
    let line = new Date(now()).toISOString() + ' ' + String(event).replace(/[^A-Za-z0-9 ._-]/g, '').slice(0, 60);
    for (const key of Object.keys(fields || {})) {
      if (!/^[a-z]{1,20}$/.test(key)) continue;
      const v = fields[key];
      const text = typeof v === 'number' || typeof v === 'boolean' ? String(v) : String(v).replace(/[^A-Za-z0-9 ._-]/g, '').slice(0, 40);
      line += ' ' + key + '=' + text;
    }
    sink(line + '\n');
  };
}

module.exports = { makeLog };
