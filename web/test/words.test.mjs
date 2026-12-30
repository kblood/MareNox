// The player's words agree with each other: one name for one thing, across the title menu, the saves, the
// campaign, the goal line and the mission texts. A failing test names the key or the file.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import fs from 'node:fs';
import { TEXT } from '../texts.js';

const read = (rel) => fs.readFileSync(new URL('../../' + rel, import.meta.url), 'utf8');

test('the free war has one name: the title menu, the saves and the How to play text agree', () => {
  assert.equal(TEXT['menu.trial'].en, TEXT['save.free'].en, 'English name of the free war');
  assert.equal(TEXT['menu.trial'].da, TEXT['save.free'].da, 'Danish name of the free war');
  assert.match(TEXT['how.1'].da, /En fri krig slutter/, 'the How to play text uses the same Danish name');
});

test('the Mandate trooper is an astronaut in Danish, as in rules/roster.toml, and not a soldier', () => {
  for (const key of ['what.trooper', 'what.hopper', 'what.barracks', 'tip.fight.mandate']) {
    assert.doesNotMatch(TEXT[key].da, /soldat/i, key + ' still calls the trooper a soldier');
  }
  assert.match(TEXT['what.trooper'].da, /^Astronaut /, 'the trooper line names the astronaut');
});

test('the same clock has one label in the goal line and in the campaign bar', () => {
  assert.match(TEXT['game.goal_time'].en, /^Time left /, 'goal line');
  assert.match(TEXT['campaign.left'].en, /^Time left /, 'campaign bar');
});

test('the group message says the group is stored, not made', () => {
  assert.doesNotMatch(TEXT['ui.group_set'].en, /made/i);
  assert.match(TEXT['ui.group_set'].en, /stored/);
});

test('the How to play keys say Esc closes the page, which is what Esc does', () => {
  assert.equal(TEXT['howto.keys'].en, 'Left/Right: pages. Enter: next. Esc: close.');
  assert.match(TEXT['howto.keys'].da, /Esc: luk\./);
});

test('the mission word is Opgave in every Danish save label, and the win word is vundet', () => {
  assert.match(TEXT['save.mission'].da, /^Opgave nr\./);
  assert.equal(TEXT['campaign.done'].da, 'vundet');
});

test('the burrow line reads the same on the web as in pc/words.toml, with a lower-case scrapyards', () => {
  assert.equal(TEXT['what.burrow'].en, 'Makes riders; scrapyards need it.');
  assert.ok(read('pc/words.toml').includes('en = "Makes riders; scrapyards need it."'), 'pc/words.toml has the same line');
});

test('the mission and scene texts keep the Danish neuter for sand and the switch name', () => {
  for (const rel of ['missions/quorum-1.toml', 'scenes/mandate-1.scene', 'scenes/end-hidden.scene']) {
    assert.doesNotMatch(read(rel), /mørk sand/, rel + ': sand is neuter, the text says mørkt sand');
  }
  assert.doesNotMatch(read('scenes/mandate-1.scene'), /Kontakten skal/, 'the switch is Afbryderen');
  assert.doesNotMatch(read('scenes/end-hidden.scene'), /skiftet i hånden/, 'the switch is not skiftet');
});
