// The fine pictures, imported so that esbuild's dataurl loader puts them in the bundle. In node the test loads the same files.
// Sheets: docs/GROUND.md, docs/ART.md. This file only lists them.

import g_dust from '../art/ground/fine/dust.png';
import g_sand from '../art/ground/fine/sand.png';
import g_dark from '../art/ground/fine/dark.png';
import g_rock from '../art/ground/fine/rock.png';
import g_boulder from '../art/ground/fine/boulder.png';
import g_rim from '../art/ground/fine/rim.png';
import g_ice from '../art/ground/fine/ice.png';
import g_scorch from '../art/ground/fine/scorch.png';
import g_wall from '../art/ground/fine/wall.png';
import e_boom from '../art/effects/fine/boom.png';
import e_bigboom from '../art/effects/fine/bigboom.png';
import e_shot from '../art/effects/fine/shot.png';
import e_smoke from '../art/effects/fine/smoke.png';
import e_puff from '../art/effects/fine/puff.png';
import e_spark from '../art/effects/fine/spark.png';
import e_beam from '../art/effects/fine/beam.png';
import e_cursor from '../art/effects/fine/cursor.png';
import u_mote from '../art/quorum/fine/units/mote.png';
import u_spark from '../art/quorum/fine/units/spark.png';
import u_stilt from '../art/quorum/fine/units/stilt.png';
import u_lance from '../art/quorum/fine/units/lance.png';
import u_watcher from '../art/quorum/fine/units/watcher.png';
import u_relay from '../art/quorum/fine/units/relay.png';
import u_hauler from '../art/mandate/fine/units/hauler.png';
import u_trooper from '../art/mandate/fine/units/trooper.png';
import u_bulwark from '../art/mandate/fine/units/bulwark.png';
import u_petrel from '../art/mandate/fine/units/petrel.png';
import u_mender from '../art/mandate/fine/units/mender.png';
import u_hopper from '../art/mandate/fine/units/hopper.png';
import u_borer from '../art/remnant/fine/units/borer.png';
import u_rider from '../art/remnant/fine/units/rider.png';
import u_ox from '../art/remnant/fine/units/ox.png';
import u_thrower from '../art/remnant/fine/units/thrower.png';
import u_mole from '../art/remnant/fine/units/mole.png';
import u_whisper from '../art/remnant/fine/units/whisper.png';
import b_core from '../art/quorum/fine/buildings/core.png';
import b_mast from '../art/quorum/fine/buildings/mast.png';
import b_petals from '../art/quorum/fine/buildings/petals.png';
import b_hive from '../art/quorum/fine/buildings/hive.png';
import b_foundry from '../art/quorum/fine/buildings/foundry.png';
import b_lattice from '../art/quorum/fine/buildings/lattice.png';
import b_thorn from '../art/quorum/fine/buildings/thorn.png';
import b_glass from '../art/quorum/fine/buildings/glass.png';
import b_landing from '../art/mandate/fine/buildings/landing.png';
import b_panels from '../art/mandate/fine/buildings/panels.png';
import b_refinery from '../art/mandate/fine/buildings/refinery.png';
import b_barracks from '../art/mandate/fine/buildings/barracks.png';
import b_bay from '../art/mandate/fine/buildings/bay.png';
import b_pad from '../art/mandate/fine/buildings/pad.png';
import b_gatekeeper from '../art/mandate/fine/buildings/gatekeeper.png';
import b_driver from '../art/mandate/fine/buildings/driver.png';
import b_minehead from '../art/remnant/fine/buildings/minehead.png';
import b_shaft from '../art/remnant/fine/buildings/shaft.png';
import b_kettle from '../art/remnant/fine/buildings/kettle.png';
import b_burrow from '../art/remnant/fine/buildings/burrow.png';
import b_yard from '../art/remnant/fine/buildings/yard.png';
import b_den from '../art/remnant/fine/buildings/den.png';
import b_nailer from '../art/remnant/fine/buildings/nailer.png';
import b_hammer from '../art/remnant/fine/buildings/hammer.png';

// the same names as the sheets: ground and effects by file name, units and buildings by id in rules/roster.toml
const FILES = {
  ground: {dust: g_dust, sand: g_sand, dark: g_dark, rock: g_rock, boulder: g_boulder, rim: g_rim, ice: g_ice, scorch: g_scorch, wall: g_wall},
  effects: {boom: e_boom, bigboom: e_bigboom, shot: e_shot, smoke: e_smoke, puff: e_puff, spark: e_spark, beam: e_beam, cursor: e_cursor},
  units: {mote: u_mote, spark: u_spark, stilt: u_stilt, lance: u_lance, watcher: u_watcher, relay: u_relay, hauler: u_hauler, trooper: u_trooper, bulwark: u_bulwark, petrel: u_petrel, mender: u_mender, hopper: u_hopper, borer: u_borer, rider: u_rider, ox: u_ox, thrower: u_thrower, mole: u_mole, whisper: u_whisper},
  buildings: {core: b_core, mast: b_mast, petals: b_petals, hive: b_hive, foundry: b_foundry, lattice: b_lattice, thorn: b_thorn, glass: b_glass, landing: b_landing, panels: b_panels, refinery: b_refinery, barracks: b_barracks, bay: b_bay, pad: b_pad, gatekeeper: b_gatekeeper, driver: b_driver, minehead: b_minehead, shaft: b_shaft, kettle: b_kettle, burrow: b_burrow, yard: b_yard, den: b_den, nailer: b_nailer, hammer: b_hammer},
};

// Image elements (or any drawable with width and height) by group and name. Rejects when a picture is missing.
export function loadImages() {
  const out = { ground: {}, effects: {}, units: {}, buildings: {} };
  const jobs = [];
  for (const group of Object.keys(FILES)) {
    for (const [name, src] of Object.entries(FILES[group])) {
      jobs.push(load(src).then((img) => { out[group][name] = img; }));
    }
  }
  return Promise.all(jobs).then(() => out);
}

function load(src) {
  return new Promise((ok, bad) => {
    const img = new Image();
    img.onload = () => ok(img);
    img.onerror = () => bad(new Error('picture not loaded'));
    img.src = src;
  });
}
