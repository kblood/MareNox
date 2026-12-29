#!/usr/bin/env python3
"""Make site/docs/buildings.html from rules/roster.toml.

Every number on the page (sand, helium, seconds, health, power, range, damage,
reload, the big weapons' times and damage) is read from the roster; the words
are in this file, in English and Danish. Run it again and the page comes out
the same. Standard library only; Python 3.11 or later (tomllib).
"""
import html
import os
import re
import struct
import sys

try:
    import tomllib
except ImportError:  # Python before 3.11
    sys.exit("make_buildings.py needs Python 3.11 or later (tomllib)")

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
ROSTER = os.path.join(ROOT, "rules", "roster.toml")
PICS = os.path.join(HERE, "pictures", "buildings")
OUT = os.path.join(HERE, "docs", "buildings.html")
GITHUB = "https://github.com/kblood/MareNox/blob/main/"

SIDE_CLASS = {"quorum": "q", "mandate": "m", "remnant": "r"}
SIDE_ORDER = ["quorum", "mandate", "remnant"]

# English and Danish words for the building steps, in picture order.
STEPS = [
    ("Foundation", "Fundament"),
    ("Frame", "Stel"),
    ("Walls and crane", "Vægge og kran"),
    ("Nearly done", "Næsten færdig"),
    ("Done", "Færdig"),
    ("Done, with a light and a turning part", "Færdig, med et lys og en drejende del"),
    ("Damaged, with smoke", "Beskadiget, med røg"),
    ("Rubble", "Ruin"),
]

# Alt text for each picture: (English, Danish).
ALT = {
    "core": ("Core: a dark flower of metal petals with a cyan light in its middle.",
             "Kernen: en mørk blomst af metalblade med et cyanfarvet lys i midten."),
    "mast": ("Mast: a thin tower with cyan lights.",
             "Masten: et tyndt tårn med cyanfarvede lys."),
    "petals": ("Petals: a flat, star-shaped solar building in cyan and dark grey, with a purple light in the middle.",
               "Solblade: en flad, stjerneformet solbygning i cyan og mørkegrå, med et lilla lys i midten."),
    "hive": ("Hive: four round pods around a purple light.",
             "Bistaden: fire runde kapsler om et lilla lys."),
    "foundry": ("Foundry: a long, sharp-edged building with cyan blades and a purple light.",
                "Støberiet: en lang, skarpkantet bygning med cyanfarvede blade og et lilla lys."),
    "lattice": ("Lattice: eight cyan diamonds around a purple light.",
                "Gitteret: otte cyanfarvede ruder om et lilla lys."),
    "thorn": ("Thorn: a small turret, cyan and purple, with a long spike.",
              "Tornen: et lille tårn i cyan og lilla med en lang spids."),
    "glass": ("Burning Glass: a round cyan lens with a purple rim.",
              "Brændglasset: en rund cyanfarvet linse med lilla kant."),
    "landing": ("Landing: a grey building with landing lamps at the corners.",
                "Landingen: en grå bygning med landingslamper i hjørnerne."),
    "panels": ("Panels: a grid of cyan solar panels on a grey frame.",
               "Solpanelerne: et net af cyanfarvede solpaneler på en grå ramme."),
    "refinery": ("Refinery: two grey tanks with purple bands, and a striped tower on the ground.",
                 "Raffinaderiet: to grå tanke med lilla bånd og et stribet tårn på jorden."),
    "barracks": ("Barracks: a round grey building with a purple window and a hazard stripe.",
                 "Kasernen: en rund grå bygning med et lilla vindue og en advarselsstribe."),
    "bay": ("Vehicle Bay: a long grey hall with a purple roof bar and a hazard stripe.",
            "Værkstedet: en lang grå hal med en lilla tagliste og en advarselsstribe."),
    "pad": ("Service Pad: a round grey pad with a large white H.",
            "Servicedækket: et rundt gråt dæk med et stort hvidt H."),
    "gatekeeper": ("Gatekeeper: a small turret with two grey barrels.",
                   "Portvagten: et lille tårn med to grå løb."),
    "driver": ("Mass Driver: a grey rail with yellow and orange stripes and a purple block.",
               "Stenkasteren: en grå skinne med gule og orange striber og en lilla blok."),
    "minehead": ("Minehead: a big round wheel on a brown frame, with a purple lamp.",
                 "Minen: et stort rundt hjul på en brun ramme med en lilla lampe."),
    "shaft": ("Shaft: a small brown hut with a purple roof.",
              "Skakten: en lille brun hytte med et lilla tag."),
    "kettle": ("Kettle: a round brown tank with a purple band and copper pipes.",
               "Kedlen: en rund brun tank med et lilla bånd og kobberrør."),
    "burrow": ("Burrow: a brown dome with a dark opening and a purple roof.",
               "Hulen: en brun kuppel med en mørk indgang og et lilla tag."),
    "yard": ("Scrapyard: a brown lot of round scrap pieces around a purple block.",
             "Skrotpladsen: en brun plads med runde skrotdele om en lilla blok."),
    "den": ("Den: a brown box with a purple lid and a radar dish on a pole.",
            "Smughullet: en brun kasse med et lilla låg og en radarskål på en stang."),
    "nailer": ("Nailer: a small brown gun on a base, with a purple light.",
               "Sømmeren: en lille brun kanon på en fod, med et lilla lys."),
    "hammer": ("Deep Hammer: a brown frame with a grey weight hanging inside it.",
               "Dybhammeren: en brun ramme med en grå vægt, der hænger inde i den."),
}

# Short notes on what the numbers do not show: (English, Danish).
NOTES = {
    "core": ("The main building. Quorum units outside every signal move and shoot at two thirds of their pace. "
             "It scrapes together 1 sand every 3.2 seconds, so nobody is ever quite out of the game.",
             "Hovedbygningen. Kvorums enheder uden for alle signaler bevæger sig og skyder i to tredjedele af deres normale tempo. "
             "Den skraber 1 sand sammen hvert 3,2 sekund, så ingen er helt ude af spillet."),
    "mast": ("A mast carries the signal. Other Quorum buildings may be placed inside its signal. "
             "Whoever breaks a mast breaks a piece of the army.",
             "En mast bærer signalet. Andre bygninger fra Kvorum kan sættes inden for signalet. "
             "Den, der bryder en mast, bryder et stykke af hæren."),
    "petals": ("Solar. It gives power in the day, and none in the shadow band.",
               "Solbygning. Den laver strøm om dagen og ingen i bæltet af nat."),
    "hive": ("It comes with two motes and keeps up to four. Motes fly and carry the sand; "
             "you do not order them one by one, you give the hive a field.",
             "Det kommer med to støvfnug og holder højst fire. Støvfnugene flyver og bærer sandet; "
             "man giver ikke ordre til dem enkeltvis, men giver bistaden et felt."),
    "foundry": ("Its lances and relays wait for a lattice to stand.",
                "Dets lanser og relæer venter på, at et gitter står."),
    "lattice": ("Lances and relays need it, and so does the Burning Glass.",
                "Lanser og relæer kræver det, og det gør Brændglasset også."),
    "thorn": ("A turret. It fires at enemies in its range.",
              "Et tårn. Det skyder på fjender inden for sin rækkevidde."),
    "glass": ("One of the big weapons. The sun must lie on both the glass and its target for it to fire.",
              "Et af de store våben. Solen skal skinne på både glasset og målet, før det kan skyde."),
    "landing": ("The Mandate's main building. Mandate buildings may be placed within 6 tiles of any building of their own. It scrapes together 1 sand every 3.2 seconds, like the core. Crews of lost vehicles brought to it give back half of the vehicle's sand.",
                "Mandatets hovedbygning. Mandatets bygninger kan sættes inden for 6 felter fra en af deres egne bygninger. Den skraber 1 sand sammen hvert 3,2 sekund, ligesom Kernen. Besætninger fra tabte køretøjer, der bringes hertil, giver halvdelen af køretøjets sand tilbage."),
    "panels": ("Solar. It gives power in the day, and none in the shadow band.",
               "Solbygning. Den laver strøm om dagen og ingen i bæltet af nat."),
    "refinery": ("Haulers unload here, and one hauler comes with it.",
                 "Høstere losser her, og en høster følger med."),
    "barracks": ("Troopers are made here.",
                 "Astronauter laves her."),
    "bay": ("Vehicles are made here. Crews of lost vehicles brought to a bay or a landing give back half of the vehicle's sand.",
            "Køretøjerne laves her. Besætninger fra tabte køretøjer, der bringes til et værksted eller en landing, giver halvdelen af køretøjets sand tilbage."),
    "pad": ("It heals a hurt unit on it or right beside it, for sand, and a hopper rests faster here.",
            "Det helbreder en skadet enhed, der står på det eller lige ved siden af, mod sand, og en hopper hviler hurtigere her."),
    "gatekeeper": ("A turret. It fires at enemies in its range.",
                   "Et tårn. Det skyder på fjender inden for sin rækkevidde."),
    "driver": ("One of the big weapons. Every throw costs 100 sand that cannot go into building, and it can land anywhere on the map.",
               "Et af de store våben. Hvert kast koster 100 sand, som ikke kan bruges til at bygge, og det kan lande hvor som helst på kortet."),
    "minehead": ("The Remnant's main building. It is also a shaft, so units in the tunnels can come up here. It scrapes together 1 sand every 3.2 seconds, like the core.",
                 "De Efterladtes hovedbygning. Den er også en skakt, så enheder i tunnelerne kan komme op her. Den skraber 1 sand sammen hvert 3,2 sekund, ligesom Kernen."),
    "shaft": ("A tunnel mouth. All shafts are joined: a unit that goes into one comes out at any other, "
              "and a far shaft takes longer than a near one.",
              "En tunnelmunding. Alle skakter er forbundet: en enhed, der går ind i én, kommer ud ved en hvilken som helst anden, "
              "og en fjern skakt tager længere tid end en nær."),
    "kettle": ("It gives power in the dark as well as in the day.",
               "Den laver strøm både i mørke og i dagslys."),
    "burrow": ("Riders are made here.",
               "Ryttere laves her."),
    "yard": ("Oxen and throwers are made here.",
             "Okser og kastere laves her."),
    "den": ("Moles and whispers are made here. A mole digs its own way under the ground.",
            "Muldvarpe og hviskere laves her. En muldvarp graver sin egen vej under jorden."),
    "nailer": ("A turret. It fires at enemies in its range.",
               "Et tårn. Det skyder på fjender inden for sin rækkevidde."),
    "hammer": ("One of the big weapons. It hits each enemy building on its line once. Units are not hit.",
               "Et af de store våben. Det rammer hver fjendtlig bygning på sin linje én gang. Enheder rammes ikke."),
}

# The big weapons: the roster's special text carries their numbers.
BIG = {
    "glass": (r"every (\d+) s: (\d+) damage over (\d+) s on (\d+) x (\d+) tiles",
              "Burning Glass", "Brændglas", "Quorum", "Kvorum"),
    "driver": (r"every (\d+) s for (\d+) sand: (\d+) damage on (\d+) x (\d+) tiles",
               "Mass Driver", "Stenkaster", "Mandate", "Mandatet"),
    "hammer": (r"every (\d+) s: (\d+) damage to buildings on a line of (\d+) tiles",
               "Deep Hammer", "Dybhammer", "Remnant", "De Efterladte"),
}


def esc(text):
    return html.escape(text, quote=False)


def pair(en, da, tag="span"):
    """One English and one Danish copy, side by side."""
    return f'<{tag} lang="en">{esc(en)}</{tag}><{tag} lang="da">{esc(da)}</{tag}>'


def para(en, da):
    return pair(en, da, "p")


def picture_size(path):
    with open(path, "rb") as fh:
        head = fh.read(24)
    if head[:8] != b"\x89PNG\r\n\x1a\n":
        sys.exit(f"not a PNG: {path}")
    return struct.unpack(">II", head[16:24])


def need(text, pattern):
    m = re.search(pattern, text)
    if not m:
        sys.exit(f"roster special does not match {pattern!r}: {text!r}")
    return m.groups()


def load():
    with open(ROSTER, "rb") as fh:
        return tomllib.load(fh)


def img(key, en_name):
    path = os.path.join(PICS, key + ".png")
    if not os.path.isfile(path):
        sys.exit(f"missing picture {path}")
    w, h = picture_size(path)
    alt_en, alt_da = ALT[key]
    return (f'<img src="../pictures/buildings/{key}.png" alt="{esc(alt_en)}" '
            f'data-alt-da="{esc(alt_da)}" class="px" width="{w}" height="{h}" '
            f'loading="lazy" decoding="async">')


def names_of(keys, data):
    """English and Danish name lists for a list of roster keys (units or buildings)."""
    en = ", ".join(data[k]["en"] for k in keys) if keys else "nothing"
    da = ", ".join(data[k]["da"] for k in keys) if keys else "intet"
    return en, da


def power_text(b):
    p = b["power"]
    if p == 0:
        return ("none", "ingen")
    if b.get("solar"):
        return (f"made {p} in the day, none in the shadow band", f"lavet {p} om dagen, ingen i bæltet af nat")
    if p > 0:
        return (f"made {p}", f"lavet {p}")
    return (f"used {-p}", f"brugt {-p}")


def li(label_en, label_da, value_en, value_da):
    return f"<li>{pair(label_en, label_da)}: {pair(value_en, value_da)}</li>"


def card(key, b, units, buildings):
    side = b["side"]
    en_name, da_name = b["en"], b["da"]
    cls = f"card {SIDE_CLASS[side]}"
    facts = []
    facts.append(f"<li>Sand: {b['sand']}</li>")
    facts.append(f"<li>Helium: {b['helium']}</li>")
    facts.append(f"<li>{pair('Build time', 'Byggetid')}: {pair(str(b['seconds']) + ' s', str(b['seconds']) + ' s')}</li>")
    pe, pd = power_text(b)
    facts.append(f"<li>{pair('Power', 'Strøm')}: {pair(pe, pd)}</li>")
    facts.append(f"<li>{pair('Health', 'Liv')}: {b['hp']}</li>")
    if "needs" in b:
        ne, nd = names_of([b["needs"]], buildings)
        facts.append(f"<li>{pair('Needs', 'Kræver')}: {pair(ne, nd)}</li>")
    else:
        facts.append(f"<li>{pair('Needs', 'Kræver')}: {pair('nothing', 'intet')}</li>")
    # what this building is needed for (buildings and units that name it)
    need_b = [k for k, v in buildings.items() if v.get("needs") == key]
    need_u = [k for k, v in units.items() if v.get("needs") == key]
    users = need_b + need_u
    if users:
        ue = ", ".join(
            (buildings[k]["en"] if k in buildings else units[k]["en"]) for k in users)
        ud = ", ".join(
            (buildings[k]["da"] if k in buildings else units[k]["da"]) for k in users)
        facts.append(f"<li>{pair('Needed by', 'Bruges til')}: {pair(ue, ud)}</li>")
    # what it makes (units whose made_at is this building)
    made = [k for k, v in units.items() if v["made_at"] == key]
    if made:
        ens = []
        das = []
        for k in made:
            u = units[k]
            if "needs" in u:
                ens.append(u["en"] + " (needs " + buildings[u["needs"]]["en"] + ")")
                das.append(u["da"] + " (kræver " + buildings[u["needs"]]["da"] + ")")
            else:
                ens.append(u["en"])
                das.append(u["da"])
        facts.append(f"<li>{pair('Makes', 'Laver')}: {pair(', '.join(ens), ', '.join(das))}</li>")
    if "range" in b:
        shot_en = "range %d, damage %d, every %d ticks" % (b["range"], b["damage"], b["reload"])
        shot_da = "rækkevidde %d, skade %d, hvert %d. tik" % (b["range"], b["damage"], b["reload"])
        facts.append(f"<li>{pair('Shot', 'Skud')}: {pair(shot_en, shot_da)}</li>")
    note_en, note_da = NOTES[key]
    return (
        f'<article class="{cls}" id="{key}">'
        f'<figure>{img(key, en_name)}</figure>'
        f'<h3>{pair(en_name, da_name)}</h3>'
        f'<ul class="facts">{"".join(facts)}</ul>'
        f'{para(note_en, note_da)}'
        f'</article>'
    )


def big_table(buildings):
    rows = []
    for key in ("glass", "driver", "hammer"):
        pattern, en_name, da_name, side_en, side_da = BIG[key]
        b = buildings[key]
        text = b["special"]
        g = need(text, pattern)
        build_en = f"{b['sand']} sand and {b['helium']} helium to build"
        build_da = f"{b['sand']} sand og {b['helium']} helium at bygge"
        if key == "glass":
            every, dmg, dur, w, h = g
            area_en = f"{w} x {h} tiles, sun to sun"
            area_da = f"{w} x {h} felter, sol til sol"
            cost_en, cost_da = build_en, build_da
            dmg_en = f"{dmg} over {dur} s"
            dmg_da = f"{dmg} over {dur} s"
        elif key == "driver":
            every, per, dmg, w, h = g
            area_en = f"{w} x {h} tiles, anywhere"
            area_da = f"{w} x {h} felter, hvor som helst"
            cost_en = build_en + f"; {per} sand a throw"
            cost_da = build_da + f"; {per} sand pr. kast"
            dmg_en = dmg_da = dmg
        else:
            every, dmg, length = g
            area_en = f"a line of {length} tiles from any shaft"
            area_da = f"en linje på {length} felter fra en hvilken som helst skakt"
            cost_en, cost_da = build_en, build_da
            dmg_en = dmg_da = dmg
        rows.append(
            "<tr>"
            f"<td>{pair(en_name, da_name)}</td>"
            f"<td>{pair(side_en, side_da)}</td>"
            f"<td>{every} s</td>"
            f"<td>{pair(dmg_en, dmg_da)}</td>"
            f"<td>{pair(area_en, area_da)}</td>"
            f"<td>{pair(cost_en, cost_da)}</td>"
            "</tr>"
        )
    return ('<div class="table"><table><thead><tr>'
            f"<th>{pair('Big weapon', 'Stort våben')}</th>"
            f"<th>{pair('Side', 'Side')}</th>"
            f"<th>{pair('Every', 'Interval')}</th>"
            f"<th>{pair('Damage', 'Skade')}</th>"
            f"<th>{pair('Area', 'Område')}</th>"
            f"<th>{pair('Price', 'Pris')}</th>"
            "</tr></thead><tbody>" + "".join(rows) + "</tbody></table></div>")


def all_table(buildings, sides):
    rows = []
    for key, b in buildings.items():
        sn = sides[b["side"]]
        pw = b["power"]
        ptxt = f"+{pw}" if pw > 0 else str(pw)
        rows.append(
            "<tr>"
            f"<td>{pair(b['en'], b['da'])}</td>"
            f"<td>{pair(sn['en'], sn['da'])}</td>"
            f"<td>{b['sand']}</td>"
            f"<td>{b['helium']}</td>"
            f"<td>{b['seconds']}</td>"
            f"<td>{ptxt}</td>"
            f"<td>{b['hp']}</td>"
            "</tr>")
    return ('<div class="table"><table><thead><tr>'
            f"<th>{pair('Building', 'Bygning')}</th>"
            f"<th>{pair('Side', 'Side')}</th>"
            "<th>Sand</th><th>Helium</th>"
            f"<th>{pair('Seconds', 'Sekunder')}</th>"
            f"<th>{pair('Power', 'Strøm')}</th>"
            f"<th>{pair('Health', 'Liv')}</th>"
            "</tr></thead><tbody>" + "".join(rows) + "</tbody></table></div>")


HEAD = """<!DOCTYPE html>
<html lang="en" data-l="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title data-da="Bygninger i Mare Nox, og hvordan de bygges">Buildings of Mare Nox, and how they are built</title>
<meta name="description" content="Every building by side, and how a building grows in eight pictures." data-da="Hver bygning, side for side, og hvordan en bygning vokser frem i otte billeder.">
<link rel="icon" href="data:,">
<link rel="stylesheet" href="../site.css">
<script src="../site.js" defer></script>
</head>
<body>
<a class="skip" href="#main"><span lang="en">Skip to content</span><span lang="da">Spring til indholdet</span></a>
<header class="top">
<a class="home" href="../">Mare Nox</a>
<nav class="main" aria-label="Main"><a href="../play/"><span lang="en">Play</span><span lang="da">Spil</span></a><a href="../story/"><span lang="en">Story</span><span lang="da">Historie</span></a><a href="../docs/" aria-current="page"><span lang="en">Docs</span><span lang="da">Dokumentation</span></a><a href="https://github.com/kblood/MareNox"><span lang="en">GitHub</span><span lang="da">GitHub</span></a></nav>
<div class="lang" role="group" aria-label="Language / Sprog"><button type="button" data-set="en" aria-pressed="true">English</button><button type="button" data-set="da" aria-pressed="false">Dansk</button></div>
</header>
<div class="rule" aria-hidden="true"></div>
<main id="main">
<nav class="docnav" aria-label="Docs pages"><a href="index.html"><span lang="en">Overview</span><span lang="da">Oversigt</span></a><a href="play.html"><span lang="en">How to play</span><span lang="da">Sådan spiller du</span></a><a href="factions.html"><span lang="en">The sides</span><span lang="da">Siderne</span></a><a href="units.html"><span lang="en">Units</span><span lang="da">Enheder</span></a><a href="buildings.html" aria-current="page"><span lang="en">Buildings</span><span lang="da">Bygninger</span></a><a href="campaign.html"><span lang="en">Campaign</span><span lang="da">Kampagnen</span></a><a href="c64.html"><span lang="en">Commodore 64</span><span lang="da">Commodore 64</span></a><a href="amiga.html"><span lang="en">Amiga</span><span lang="da">Amiga</span></a><a href="dos.html"><span lang="en">DOS</span><span lang="da">DOS</span></a><a href="pc-web.html"><span lang="en">PC and web</span><span lang="da">PC og web</span></a><a href="core.html"><span lang="en">Rules core</span><span lang="da">Regelkernen</span></a><a href="music.html"><span lang="en">Music</span><span lang="da">Musik</span></a><a href="art.html"><span lang="en">Pictures</span><span lang="da">Billeder</span></a><a href="changes.html"><span lang="en">Changes</span><span lang="da">Ændringer</span></a></nav>
"""

FOOT = """</main>
<footer>
<p lang="en">Mare Nox is a working title. Names, numbers and rules are our own.</p><p lang="da">Mare Nox er en arbejdstitel. Navne, tal og regler er vores egne.</p>
<p lang="en">Code, texts and pictures are on GitHub, under MIT or Apache-2.0, as you like.</p><p lang="da">Kode, tekster og billeder ligger på GitHub, under MIT eller Apache-2.0, efter dit valg.</p>
<p><a href="https://github.com/kblood/MareNox">GitHub</a></p>
</footer>
</body>
</html>
"""


def build():
    data = load()
    sides = data["sides"]
    units = data["units"]
    buildings = data["buildings"]
    # the page's order: side by side, as the roster lists them
    order = {side: [k for k, v in buildings.items() if v["side"] == side] for side in SIDE_ORDER}

    out = [HEAD]
    out.append(
        "<h1 lang=\"en\">Buildings</h1><h1 lang=\"da\">Bygninger</h1>\n"
        + para(
            "Every side has eight buildings. This page gives each one with its picture, its price in sand "
            "and helium, its build time in seconds, its power, what it needs and what it gives. The game is "
            "written in C, and the numbers of its units and buildings come from one file, rules/roster.toml. The page "
            "is made from that file, so the numbers here are the game's numbers. The game is not out as a download yet.",
            "Hver side har otte bygninger. Her får du hver enkelt med billede, pris i sand og helium, byggetid i "
            "sekunder, strøm, hvad den kræver, og hvad den giver. Spillet er skrevet i C, og tallene for enheder og "
            "bygninger kommer fra én fil, rules/roster.toml. Siden er lavet ud fra den fil, så tallene her er spillets tal. "
            "Spillet er ikke udgivet som download endnu."))

    out.append("<h2 lang=\"en\">How to read the numbers</h2><h2 lang=\"da\">Sådan læser du tallene</h2>")
    out.append(
        '<ul>'
        f"<li>{pair('Sand and helium: the price. It is paid in full when the building is placed.', 'Sand og helium: prisen. Den betales fuldt ud, når bygningen sættes.')}</li>"
        f"<li>{pair('Build time: the seconds the building takes to finish. While it is unfinished it does no work.', 'Byggetid: de sekunder, bygningen tager at blive færdig. Mens den er ufærdig, arbejder den ikke.')}</li>"
        f"<li>{pair('Power: made (+) or used (-). Solar buildings make power in the day only.', 'Strøm: lavet (+) eller brugt (-). Solbygninger laver kun strøm om dagen.')}</li>"
        f"<li>{pair('Ticks: the rules count ticks, ten a second. Reload is the number of ticks between two shots.', 'Tik: reglerne tæller tik, ti i sekundet. Ladetid er antallet af tik mellem to skud.')}</li>"
        '</ul>')

    out.append("<h2 lang=\"en\">How a building is built</h2><h2 lang=\"da\">Sådan bygges en bygning</h2>")
    out.append(para(
        "How a building is built is part of the picture. The Quorum's unfold and grow from one point, like ice. "
        "The Mandate's are bolted together from crates by a crane. The Remnant's are pushed up from below, out of a hole. "
        "Every building is seen in eight pictures, in this order:",
        "Opbygningen af en bygning er en del af billedet. Kvorums bygninger folder sig ud og vokser fra ét punkt som is. "
        "Mandatets bygninger skrues sammen af kasser med en kran. De Efterladtes bygninger skubbes op nedefra, ud af et hul. "
        "Hver bygning ses i otte billeder, i denne rækkefølge:"))
    steps_path = os.path.join(PICS, "..", "steps.png")
    sw, sh = picture_size(steps_path)
    out.append(
        '<figure><img src="../pictures/steps.png" '
        'alt="Three rows of eight pictures: the Core, the Vehicle Bay and the Minehead, each built step by step from the foundation to the rubble." '
        'data-alt-da="Tre rækker med otte billeder: Kernen, Værkstedet og Minen, hver bygget trin for trin fra fundamentet til ruinen." '
        f'class="px" width="{sw}" height="{sh}" loading="lazy" decoding="async">'
        f'<figcaption>{pair("Three rows, one for each side: the Quorum’s Core, the Mandate’s Vehicle Bay and the Remnant’s Minehead, each in its eight steps.", "Tre rækker, en for hver side: Kernen for Kvorum, Værkstedet for Mandatet og Minen for De Efterladte, hver i sine otte trin.")}</figcaption>'
        '</figure>')
    out.append('<ol>' + "".join(f"<li>{pair(en, da)}</li>" for en, da in STEPS) + '</ol>')
    out.append(para(
        "A building takes its build time from the roster. While it is unfinished it makes nothing and uses no power. "
        "Quorum buildings other than the core stand inside a signal. Mandate and Remnant buildings are placed "
        "within 6 tiles of their own buildings, shafts too. The roster gives a shaft 5 tiles, but the game code uses 6 for it as well.",
        "En bygning bruger sin byggetid fra tabellen. Mens den er ufærdig, laver den intet og bruger ingen strøm. "
        "Kvorums bygninger, undtagen Kernen, står inde i et signal. Mandatets og De Efterladtes bygninger sættes "
        "inden for 6 felter fra deres egne bygninger, også skakter. Tabellen giver en skakt 5 felter, men spillets kode bruger 6 for den også."))

    out.append("<h2 lang=\"en\">Power</h2><h2 lang=\"da\">Strøm</h2>")
    out.append(para(
        "Power is made and used from second to second. When a side uses more power than it makes, its unit "
        "production goes at half pace and its turrets reload at half pace. Construction is not slowed. "
        "While the shortage lasts, the service pads heal, the main building, the landing and the minehead scrape "
        "sand together, and the Burning Glass, the Mass Driver and the Deep Hammer charge, all at half pace too.",
        "Strøm bliver lavet og brugt sekund for sekund. Når en side bruger mere strøm, end den laver, går dens "
        "enhedsproduktion i halvt tempo, og dens tårne lader om i halvt tempo. Byggeriet bliver ikke langsommere. "
        "Mens manglen varer, helbreder servicedækkene, Kernen, landingen og minen skraber sand sammen, og "
        "Brændglasset, Stenkasteren og Dybhammeren lader op, alt sammen i halvt tempo."))

    sections = [
        ("quorum", "The Quorum", "Kvorum",
         "The Quorum builds inside its signal, apart from the core. A core reaches 10 tiles, a mast 8 and a relay 6. Its buildings grow "
         "from one point, like ice, and the masts are its weak spot.",
         "Kvorum bygger inden for sit signal, undtagen Kernen. Kernen rækker 10 felter, masten 8 og relæet 6. Dets bygninger "
         "vokser ud fra ét punkt som is, og masterne er dets svage punkt."),
        ("mandate", "The Mandate", "Mandatet",
         "The Mandate builds close to its own buildings, bolted together from crates by a crane. Its vehicles are few "
         "and worth keeping, so every loss is dear.",
         "Mandatet bygger tæt på sine egne bygninger, skruet sammen af kasser med en kran. Dets køretøjer er få og "
         "værd at beholde, så hvert tab er dyrt."),
        ("remnant", "The Remnant", "De Efterladte",
         "The Remnant builds near its shafts. Its buildings are pushed up from below, out of a hole, and its units "
         "move from shaft to shaft under the ground.",
         "De Efterladte bygger ved sine skakter. Bygningerne skubbes op nedefra, ud af et hul, og enhederne "
         "bevæger sig fra skakt til skakt under jorden."),
    ]
    for side, en_title, da_title, en_intro, da_intro in sections:
        out.append(f'<h2 id="{side}" lang="en">{esc(en_title)}</h2><h2 lang="da">{esc(da_title)}</h2>')
        out.append(para(en_intro, da_intro))
        out.append('<div class="cards">')
        for key in order[side]:
            out.append(card(key, buildings[key], units, buildings))
        out.append('</div>')

    out.append("<h2 lang=\"en\">The big weapons</h2><h2 lang=\"da\">De store våben</h2>")
    out.append(para(
        "Each side has one big weapon. It is dear, and the enemy sees it when it is ready. A big weapon wounds a base; "
        "it does not end the game.",
        "Hver side har ét stort våben. Det er dyrt, og fjenden ser det, når det er klar. Et stort våben sårer en base; "
        "det afgør ikke spillet."))
    out.append(big_table(buildings))

    out.append("<h2 lang=\"en\">All the buildings</h2><h2 lang=\"da\">Alle bygningerne</h2>")
    out.append(para(
        "The same numbers in one table. Power is made (+) or used (-). Health is the building's hit points.",
        "De samme tal i én tabel. Strøm er lavet (+) eller brugt (-). Liv er, hvor meget skade bygningen tåler."))
    out.append(all_table(buildings, sides))

    out.append("<h2 lang=\"en\">Where the numbers come from</h2><h2 lang=\"da\">Hvor tallene kommer fra</h2>")
    out.append(para(
        "The numbers are in rules/roster.toml on GitHub. The page is made from that file by site/make_buildings.py, "
        "and the words are in that script too. The page follows the roster. Where the roster and the game code differ, the page says what the code does; that is the case for a shaft's placing distance above. "
        "The rules are in the game design notes, and the units are on the units page.",
        "Tallene står i rules/roster.toml på GitHub. Scriptet site/make_buildings.py laver siden ud fra filen, og "
        "ordene står også i scriptet. Hvor tabellen og spillets kode er uenige, siger siden, hvad koden gør; det gælder afstanden for skakten ovenfor. Reglerne står i "
        "designnoterne, og enhederne står på enhedssiden."))
    out.append(
        f'<p>{pair("Read more:", "Læs mere:")} '
        f'<a href="units.html">{pair("Units", "Enheder")}</a>, '
        f'<a href="{GITHUB}rules/roster.toml">rules/roster.toml</a>, '
        f'<a href="{GITHUB}docs/GAME.md">{pair("the game notes", "spillenoterne")}</a>.</p>')
    out.append(para(
        "AI agents wrote the code and the texts. The building pictures are drawn by small programs, pixel for pixel. The large story pictures were made with an AI image generator, then cut and checked by us.",
        "AI-agenter har skrevet koden og teksterne. Bygningsbillederne er tegnet af små programmer, pixel for pixel. De store historiebilleder er lavet med en AI-billedgenerator, derefter klippet til og kontrolleret af os."))
    out.append(FOOT)
    text = "".join(out)
    os.makedirs(os.path.dirname(OUT), exist_ok=True)
    with open(OUT, "w", encoding="utf-8", newline="\n") as fh:
        fh.write(text)
    print(f"wrote {os.path.relpath(OUT, ROOT)} ({len(text.encode('utf-8'))} bytes)")


if __name__ == "__main__":
    build()
