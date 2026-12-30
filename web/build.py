#!/usr/bin/env python3
"""Builds web/built/core.wasm and web/built/data.js (names, prices and sizes from the roster) from the rules core.

  python web/build.py          then: node web/test.mjs
"""
import base64
import json
import os
import subprocess
import sys
import tomllib

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
CORE = os.path.join(ROOT, "core")
OUT = os.path.join(HERE, "built")
ZIG = "E:/Devstuff/GameDev/MareNox-tools/zig/ziglang/zig.exe"     # pip install --target <folder> ziglang
if os.environ.get("WASM_CLANG"):
    CLANG = [os.environ["WASM_CLANG"], "--target=wasm32"]
elif os.path.exists(ZIG):
    CLANG = [ZIG, "cc", "--target=wasm32-freestanding"]
else:
    CLANG = ["clang", "--target=wasm32"]        # Linux: clang and lld
# the engine of a war (net/) and the orders (core/link.c) are in the page too: a war alone goes through them (docs/MULTIPLAYER.md)
SRC = [os.path.join(CORE, n + ".c") for n in "nox see way move fight work ai tables mission save link".split()] + [
    os.path.join(ROOT, "net", "net.c"), os.path.join(ROOT, "net", "report.c"), os.path.join(HERE, "glue.c")]
FUNCS = """nox_start nox_tick nox_ticks nox_checksum nox_winner nox_put_unit nox_put_bld nox_order nox_hit nox_can_build nox_build
nox_make nox_field nox_fire nox_computer web_maps web_take_map web_trial web_trial_as web_msn_count web_msn_made web_mission web_word web_hidden
nox_may_build nox_may_make nox_level web_save web_save_mission web_load web_goal web_progress web_win_places web_win_get web_lose_places web_lose_get web_hold
web_net_alone web_net_order web_net_step web_net_paused web_net_speed web_net_steps web_net_lead
web_net_meet web_net_message web_net_line_lost web_net_ready web_net_begin web_net_room web_net_leave web_net_idle web_net_close
web_net_me web_net_slot web_net_behind_now web_net_waited web_net_lead_now web_fingerprint nox_checksum32 web_net_war_get web_map_letter web_report web_film_begin web_film_step web_film_bad""".split()
STATE = """web_map web_size u_kind u_x u_y u_dir u_hp u_mode u_wake u_tgt u_kills u_load u_cell u_job b_kind b_x b_y b_hp b_left b_qn b_qk b_ql
b_chg b_fx b_fy m_ground m_occ m_amt s_fog s_sig g_sand g_he4 g_made g_used g_side g_front g_nev g_ev g_nb
g_mission g_limit g_tag g_won u_dark web_io web_io_len web_prog_a web_prog_b web_ord web_ev web_ev_head web_ev_tail web_ev_lost
web_in web_out web_out_used web_out_full web_code web_secret web_room web_rep web_chosen""".split()


def main():
    os.makedirs(OUT, exist_ok=True)
    subprocess.run([sys.executable, os.path.join(CORE, "tables.py")], check=True, stdout=subprocess.DEVNULL)
    subprocess.run([sys.executable, os.path.join(CORE, "maps", "mapgen.py")], check=True, stdout=subprocess.DEVNULL)
    # the rules' fingerprint, the same on every machine that has the same rules (glue.c includes it; the relay refuses other rules)
    subprocess.run([sys.executable, os.path.join(ROOT, "tools", "rules_print.py"), "--header", os.path.join(OUT, "rules.h")],
                   check=True, stdout=subprocess.DEVNULL)
    wasm = os.path.join(OUT, "core.wasm")
    subprocess.run([*CLANG, "-O2", "-ffreestanding", "-nostdlib", "-fno-builtin", "-Wall", *SRC, "-Wl,--no-entry", "-Wl,--strip-all", "-DNOX_MISSIONS", "-DNOX_SAVE", "-DNOX_LINK",
                    *["-Wl,--export=" + n for n in FUNCS + STATE], "-o", wasm], check=True)
    with open(os.path.join(ROOT, "rules", "roster.toml"), "rb") as f:
        r = tomllib.load(f)
    ids = {"units": list(r["units"]), "buildings": list(r["buildings"])}
    data = {"sides": [{"id": k, **v} for k, v in r["sides"].items()],
            "units": [{"id": k, **v} for k, v in r["units"].items()],
            "buildings": [{"id": k, **v} for k, v in r["buildings"].items()]}
    for u in data["units"]:
        u["made_at_index"] = ids["buildings"].index(u["made_at"])
    for u in data["units"] + data["buildings"]:
        u["needs_index"] = ids["buildings"].index(u["needs"]) if u.get("needs") else -1
        u["side_index"] = list(r["sides"]).index(u["side"])
    with open(os.path.join(OUT, "data.js"), "w", encoding="utf-8", newline="\n") as f:
        f.write("// made by web/build.py from rules/roster.toml\nexport const ROSTER = " + json.dumps(data, ensure_ascii=False) + ";\n")
        f.write('export const WASM = "' + base64.b64encode(open(wasm, "rb").read()).decode() + '";\n')
    print("core.wasm: %d bytes" % os.path.getsize(wasm))


if __name__ == "__main__":
    main()
