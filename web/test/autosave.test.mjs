// The one autosave slot shared by the tabs (web/save.js mayAutosave), in node: node --test web/test/autosave.test.mjs
// A tab writes the slot when it holds its own war, nothing, a record it cannot read, or a record older than STALE_MS.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { mayAutosave, STALE_MS, AUTO_MS } from '../save.js';

const NOW = Date.parse('2026-12-29T12:00:00.000Z');
const ago = (ms) => new Date(NOW - ms).toISOString();
const record = (session, when) => JSON.stringify(session === undefined ? { v: 1, when } : { v: 1, session, when });

test('the stale time is two and a half autosave periods', () => {
  assert.equal(STALE_MS, AUTO_MS * 2.5);
});

test('an empty slot, or text that is no record, may be written', () => {
  assert.equal(mayAutosave(null, 'tab-a', NOW), true);
  assert.equal(mayAutosave('', 'tab-a', NOW), true);
  assert.equal(mayAutosave('not json', 'tab-a', NOW), true);
  assert.equal(mayAutosave('null', 'tab-a', NOW), true);
  assert.equal(mayAutosave('"text"', 'tab-a', NOW), true);
});

test('a tab writes its own war, even when it is fresh', () => {
  assert.equal(mayAutosave(record('tab-a', ago(1000)), 'tab-a', NOW), true);
});

test('another tab\'s fresh war is kept', () => {
  assert.equal(mayAutosave(record('tab-a', ago(1000)), 'tab-b', NOW), false);
  assert.equal(mayAutosave(record('tab-a', ago(STALE_MS - 1000)), 'tab-b', NOW), false);
});

test('another tab\'s war older than the stale time may be written over', () => {
  assert.equal(mayAutosave(record('tab-a', ago(STALE_MS + 1000)), 'tab-b', NOW), true);
});

test('an old record without a session (the page before this rule) is kept until it is stale', () => {
  assert.equal(mayAutosave(record(undefined, ago(1000)), 'tab-b', NOW), false);
  assert.equal(mayAutosave(record(undefined, ago(STALE_MS + 1000)), 'tab-b', NOW), true);
});

test('a record with no time, or a time that is not one, does not block the slot', () => {
  assert.equal(mayAutosave(JSON.stringify({ v: 1, session: 'tab-a' }), 'tab-b', NOW), true);
  assert.equal(mayAutosave(JSON.stringify({ v: 1, session: 'tab-a', when: 'soon' }), 'tab-b', NOW), true);
});

test('the rule is the same for every tab: two tabs never both hold the slot while fresh', () => {
  const a = record('tab-a', ago(0));
  assert.equal(mayAutosave(a, 'tab-b', NOW), false, 'b keeps a\'s war');
  assert.equal(mayAutosave(a, 'tab-a', NOW), true, 'a keeps writing its own');
});
