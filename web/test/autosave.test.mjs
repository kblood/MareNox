// The one autosave slot shared by the tabs (web/save.js mayAutosave), in node: node --test web/test/autosave.test.mjs
// A tab writes the slot when it holds its own war, nothing, a record it cannot read, or a record older than STALE_MS.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { mayAutosave, pageTabId, dropOwnAutosave, releaseAutosave, KEY_AUTO, STALE_MS, AUTO_MS } from '../save.js';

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

// ---- the tab's id: a duplicated tab (the browser copies sessionStorage) must not share the id ----
const fakeStore = (start = null) => {
  const m = new Map(start ? [['mare-nox.tab.v1', start]] : []);
  return { getItem: (k) => (m.has(k) ? m.get(k) : null), setItem: (k, v) => { m.set(k, String(v)); } };
};
let minted = 0;
const mint = () => 'id-' + (++minted);

test('a reload or a back step keeps the tab\'s id', () => {
  const store = fakeStore('tab-a');
  assert.equal(pageTabId(store, 'reload', mint), 'tab-a');
  assert.equal(pageTabId(store, 'back_forward', mint), 'tab-a');
  assert.equal(minted, 0, 'nothing new is made');
});

test('a page opened by navigation (a duplicated or new tab) gets a new id', () => {
  const store = fakeStore('tab-a');
  const id = pageTabId(store, 'navigate', mint);
  assert.notEqual(id, 'tab-a', 'the duplicate does not keep the copied id');
  assert.equal(pageTabId(store, 'reload', mint), id, 'and a reload of that tab keeps the new id');
});

test('with no storage, or no id yet, the page makes one', () => {
  assert.equal(pageTabId(null, 'navigate', mint), 'id-' + minted);
  const store = fakeStore();
  const id = pageTabId(store, 'reload', mint);
  assert.equal(pageTabId(store, 'reload', mint), id);
});

// ---- a finished war drops its own autosave; another tab's war stays ----
test('a tab whose war has ended clears its own autosave, and keeps another tab\'s', () => {
  const m = new Map([[KEY_AUTO, record('tab-a', ago(1000))]]);
  const store = { getItem: (k) => (m.has(k) ? m.get(k) : null), setItem: (k, v) => m.set(k, String(v)), removeItem: (k) => m.delete(k) };
  assert.equal(dropOwnAutosave(store, KEY_AUTO, 'tab-b'), false, 'another tab\'s war is not dropped');
  assert.ok(m.has(KEY_AUTO));
  assert.equal(dropOwnAutosave(store, KEY_AUTO, 'tab-a'), true, 'its own war is dropped');
  assert.ok(!m.has(KEY_AUTO));
  assert.equal(dropOwnAutosave(store, KEY_AUTO, 'tab-a'), false, 'an empty slot is left alone');
  assert.equal(dropOwnAutosave(null, KEY_AUTO, 'tab-a'), false, 'no storage');
});

test('a page that is left lets go of the slot and keeps its war; it does not let go of another tab\'s', () => {
  const m = new Map([[KEY_AUTO, record('tab-a', ago(1000))]]);
  const store = { getItem: (k) => (m.has(k) ? m.get(k) : null), setItem: (k, v) => m.set(k, String(v)), removeItem: (k) => m.delete(k) };
  assert.equal(releaseAutosave(store, KEY_AUTO, 'tab-b'), false);
  assert.equal(mayAutosave(m.get(KEY_AUTO), 'tab-b', NOW), false, 'tab a is still open');
  assert.equal(releaseAutosave(store, KEY_AUTO, 'tab-a'), true);
  assert.equal(mayAutosave(m.get(KEY_AUTO), 'tab-b', NOW), true, 'the next page of the tab may save');
  const kept = JSON.parse(m.get(KEY_AUTO));
  delete kept.left;
  assert.equal(JSON.stringify(kept), record('tab-a', ago(1000)), 'the war itself is untouched');
});
