#!/usr/bin/env python3
"""Writes the numbers of site/docs/units.html from rules/roster.toml. Standard library only (Python 3.11 or later).

The page keeps its words. The blocks between the markers <!-- gen:NAME --> and <!-- /gen:NAME --> are written
here, from the roster:
  gen:versus        the table of which role beats which, from [versus]
  gen:side:quorum   the cards and the summary table of The Quorum (also :mandate and :remnant)

No number in a generated block is typed here: they come from the roster. The trick texts below may use {field}
for a roster value of the unit. A digit typed in a trick text must be a number the roster gives for that unit
(its own fields or its special text); otherwise this script stops, so a changed roster shows up as an error.

Usage: python site/make_tables.py           write the blocks into site/docs/units.html
       python site/make_tables.py --check   exit 1 when the page is not what the roster gives
"""
import html
import os
import re
import sys
import tomllib

HERE = os.path.dirname(os.path.abspath(__file__))
ROSTER = os.path.join(os.path.dirname(HERE), 'rules', 'roster.toml')
PAGE = os.path.join(HERE, 'docs', 'units.html')
SIDES = ['quorum', 'mandate', 'remnant']
SIDE_CLASS = {'quorum': 'q', 'mandate': 'm', 'remnant': 'r'}
VERSUS_ROWS = ['fast', 'heavy', 'long', 'support', 'building']
VERSUS_COLS = ['fast', 'heavy', 'long', 'support', 'collector', 'building']
ROLE_NAME = {
    'fast': ('Fast', 'Hurtig'),
    'heavy': ('Heavy', 'Tung'),
    'long': ('Long range', 'Langtrækkende'),
    'support': ('Support', 'Støtte'),
    'collector': ('Collector', 'Samler'),
    'building': ('Building', 'Bygning'),
}
ROW_NAME = dict(ROLE_NAME, building=('Building (turrets)', 'Bygning (tårne)'))
MOVES = {
    'hover': ('hovers', 'svæver'),
    'legs': ('legs', 'ben'),
    'wheels': ('wheels', 'hjul'),
    'hop': ('hops', 'springer'),
    'dig': ('digs under the ground', 'graver under jorden'),
}

# Each trick: (English, Danish). Placeholders {field} are roster values of the unit.
TRICKS = {
    'mote': (
        'A cloud drone of cold metal. It carries {carries} sand a trip from a field to the hive. It has no weapon, '
        'so it is the first thing that dies in a fight.',
        'En skydrone af koldt metal. Den bærer {carries} sand pr. tur fra et felt til bistaden. Den har intet våben, '
        'så den er det første, der dør i et slag.'),
    'spark': (
        'A light drone of wire and glass that flies ahead of the lines. It is quick and short-ranged: {damage} damage '
        'a shot at up to {range} tiles. Other Quorum fighters close by make it hit harder, up to a limit. Heavy units beat it.',
        'En let drone af tråd og glas, der flyver foran linjerne. Den er hurtig og har kort rækkevidde: {damage} skade '
        'pr. skud på op til {range} felter. Andre enheder fra Kvorum i nærheden gør den hårdere, op til en grænse. '
        'Tunge enheder slår den.'),
    'stilt': (
        'A tall walking gun on thin legs, the line that stands in front. It beats fast units. In a duel, the bulwark, '
        'the petrel, the ox and the thrower beat it.',
        'En høj gående kanon på tynde ben, den linje, der står forrest. Den slår hurtige enheder. I en duel slår '
        'Bolværk, Stormsvale, Okse og Kaster den.'),
    'lance': (
        'A long-barrelled gun on legs that hits from far away, up to {range} tiles, at whatever its side can see. It '
        'needs a watcher, a relay or another unit to see the target, and it cannot hit what stands right beside it.',
        'En langløbet kanon på ben, der rammer langt væk, op til {range} felter, på alt, hvad sidens øjne kan se. Den har brug '
        'for et Øje, et Relæ eller en anden enhed for at se målet, og den kan ikke ramme det, der står lige ved siden af '
        'den.'),
    'watcher': (
        'A slow eye on a hover frame. It has no weapon. Its sight of {sight} tiles is the side\'s eyes for the long-range '
        'units, and it sees units that hide, within 5 tiles.',
        'Et langsomt øje på en svævende ramme. Det har intet våben. Dets udsyn på {sight} felter er sidens øjne for de '
        'langtrækkende enheder, og det ser enheder, der holder sig skjult, inden for 5 felter.'),
    'relay': (
        'A tall mast on legs that carries the signal to where the cores and masts cannot reach. Its signal reaches 6 '
        'tiles around it.',
        'En høj mast på ben, der bærer signalet dertil, hvor Kernen og masterne ikke når. Dets signal rækker 6 felter rundt om '
        'den.'),
    'hauler': (
        'A slow truck that carries dark sand to the refinery, {carries} sand a load. It has no weapon, and it is the '
        'Mandate\'s most wanted target. A load of dark sand also brings helium.',
        'En langsom lastbil, der bærer mørkt sand til raffinaderiet, {carries} sand pr. læs. Den har intet våben, og den '
        'er Mandatets mest eftertragtede mål. Et læs mørkt sand giver også helium.'),
    'trooper': (
        'A man in a suit and a helmet, with a rifle. The only unit that is a person. Quick and cheap to make. It breaks '
        'boulders at double pace, and it can ride in a hopper.',
        'En soldat i dragt og hjelm med gevær. Den eneste enhed, der er et menneske. Hurtig og billig at lave. Den knuser '
        'klipper i dobbelt fart og kan flyve med i en hopper.'),
    'bulwark': (
        'A square armoured truck with a turret, the Mandate\'s line. It beats fast units. In a duel only the Remnant\'s '
        'ox beats it, and the haulers stay behind it.',
        'En firkantet panserbil med et tårn, Mandatets forreste linje. Den slår hurtige enheder. I en duel er det kun De '
        'Efterladtes okse, der slår den. Høsterne holder sig bag den.'),
    'petrel': (
        'A long gun on wheels that throws from far away, up to {range} tiles. It is blind without a spotter: another unit '
        'of its own side has to see the target. It cannot hit what stands right beside it.',
        'En langtrækkende kanon på hjul, der kaster langt, op til {range} felter. Den er blind uden en spejder: en '
        'anden enhed fra samme side skal kunne se målet. Den kan ikke ramme det, der står lige ved siden af den.'),
    'mender': (
        'A repair truck with a long arm and a lamp. It gives 4 health to a neighbour every 10 ticks. It mends units only, '
        'not buildings.',
        'En reparationsbil med en lang arm og en lampe. Den giver 4 liv til en nabo hvert 10. tik. Den lapper enheder, '
        'ikke bygninger.'),
    'hopper': (
        'A landing frame on rockets that carries two troopers in and out of a fight, over boulders and rims. It flies when it is sent, with no fuel limit. Then it '
        'stands for 8 s on the ground, less while its side holds a service pad.',
        'En landingsramme på raketter, der tager to astronauter med ind og ud af kampen, over klipper og kanter, når den sendes, uden brændstofgrænse. Så står den '
        '8 s på jorden, kortere mens dens side har et servicedæk.'),
    'borer': (
        'A drill on wheels that digs in under a field and sends the sand home through the ground. Dug in, it gives 1 sand '
        'every 8 ticks from the tiles within 2.',
        'En bor på hjul, der graver sig ned under et felt og sender sandet hjem gennem jorden. Når den er gravet ned, giver '
        'den 1 sand hvert 8. tik fra felterne inden for 2.'),
    'rider': (
        'A fast raider on a light frame. It leaves up to 2 mines behind it, and a mine does 30 damage to the first unit of '
        'another side that steps on it. Hovering units do not set them off.',
        'En hurtig rytter på en let ramme. Den efterlader op til 2 miner bag sig, og en mine gør 30 skade på den første '
        'enhed fra en anden side, der træder på den. Svævende enheder udløser dem ikke.'),
    'ox': (
        'A heavy frame on legs with a hammer arm. It stands its ground, fights at melee range, and breaks a boulder in one '
        'blow.',
        'En tung ramme på ben med en hammerarm. Den holder stand, kæmper på nært hold og knuser en klippe med ét slag.'),
    'thrower': (
        'A catapult on wheels that throws rocks in an arc, up to {range} tiles. It is long range: it needs another unit of '
        'its side to see the target, and a den must stand before it can be made.',
        'En katapult på hjul, der kaster sten i en bue, op til {range} felter. Den er langtrækkende, så den har brug for en '
        'anden enhed fra sin side til at se målet, og et Smughul skal stå, før den kan laves.'),
    'mole': (
        'A heavy digger that goes under everything and opens a hole for the others. It takes up to 2 units along when it '
        'digs. When it comes up, it does 20 damage to the units and buildings beside it.',
        'En tung graver, der går under alt og åbner et hul for de andre. Den tager op til 2 enheder med, når den graver. '
        'Når den dukker op, gør den 20 skade på enheder og bygninger ved siden af sig.'),
    'whisper': (
        'A thin walker with a ring of lamps that talks into machines until they turn. It takes over a machine below half '
        'its health in 4 s, and the machine keeps its health. Any load it carries is paid into the Remnant bank at once. It does not take over troopers.',
        'En tynd gående enhed med en ring af lamper, der taler ind i maskiner, indtil de skifter side. Den overtager en maskine under '
        'halvdelen af sit liv på 4 s, og maskinen beholder sit liv. Den last, maskinen bærer, betales straks ind i De Efterladtes kasse. Astronauter overtager den ikke.'),
}

PROSE_NOTE = 'Pictures: each unit is shown facing east, in its first move frame.'


def esc(text):
    return html.escape(str(text), quote=False)


def pair(en, da):
    """The English and the Danish copy of one piece of text, side by side."""
    return f'<span lang="en">{esc(en)}</span><span lang="da">{esc(da)}</span>'


def tiles(n, da):
    if da:
        return f"{n} felt" if n == 1 else f"{n} felter"
    return f"{n} tile" if n == 1 else f"{n} tiles"


def dec(x, da):
    s = f'{x:.1f}'
    return s.replace('.', ',') if da else s


def load():
    with open(ROSTER, 'rb') as fh:
        return tomllib.load(fh)


def trick_texts(uid, u):
    """The English and Danish trick, with roster numbers filled in and typed digits checked against the roster."""
    allowed = {str(v) for v in u.values() if isinstance(v, int) and not isinstance(v, bool)}
    allowed |= set(re.findall(r'\d+', str(u.get('special', ''))))
    out = []
    for text in TRICKS[uid]:
        typed = re.findall(r'\d+', text)
        stray = [d for d in typed if d not in allowed]
        if stray:
            sys.exit(f'units: trick of {uid} types {stray}, which the roster does not give for this unit')
        out.append(text.format(**{k: v for k, v in u.items() if isinstance(v, (int, str))}))
    return out


def price(u):
    text = f"{u['sand']} sand"
    if u.get('helium'):
        text += f" + {u['helium']} helium"
    if u.get('pack', 1) > 1:
        text += f" for {u['pack']}"
    return text


def build_time(u, da=False):
    text = f"{u['seconds']} s"
    if u.get('pack', 1) > 1:
        text += (f" pr. pakke på {u['pack']}" if da else f" per pack of {u['pack']}")
    return text


def speed(u, da=False):
    tps = dec(10 / u['pace'], da)
    if da:
        return f"{u['pace']} tik pr. felt, {tps} felter i sekundet"
    return f"{u['pace']} ticks a tile, {tps} tiles a second"


def card(uid, u, buildings):
    side = u['side']
    side_en, side_da = ROSTER_SIDES[side]
    role_en, role_da = ROLE_NAME[u['role']]
    moves_en, moves_da = MOVES[u['moves']]
    en_trick, da_trick = trick_texts(uid, u)
    rows = []

    def row(key_en, key_da, value_en, value_da=None):
        rows.append(f'<li>{pair(key_en, key_da)}<span>{pair(value_en, value_da or value_en)}</span></li>')

    row('Price', 'Pris', price(u))
    row('Build time', 'Byggetid', build_time(u), build_time(u, da=True))
    row('HP', 'Liv', str(u['hp']))
    row('Sight', 'Sigt', tiles(u['sight'], False), tiles(u['sight'], True))
    if u.get('range'):
        row('Reach', 'Rækkevidde', tiles(u['range'], False), tiles(u['range'], True))
    else:
        row('Reach', 'Rækkevidde', 'none', 'ingen')
    if u.get('damage'):
        row('Damage', 'Skade', f"{u['damage']} every {u['reload']} ticks",
            f"{u['damage']} hvert {u['reload']}. tik")
    else:
        row('Damage', 'Skade', 'none', 'ingen')
    row('Speed', 'Fart', speed(u), speed(u, da=True))
    if u.get('carries'):
        row('Carries', 'Bærer', f"{u['carries']} sand a trip", f"{u['carries']} sand pr. tur")
    made = buildings[u['made_at']]
    row('Made at', 'Bygget i', made['en'], made['da'])
    if u.get('needs'):
        need = buildings[u['needs']]
        row('Needs', 'Kræver', need['en'], need['da'])

    alt_en = f"{u['en']}, a unit of {side_en}, facing east."
    alt_da = f"{u['da']}, en enhed fra {side_da}, vendt mod øst."
    return (
        f'<article class="card {SIDE_CLASS[side]}" id="{uid}">\n'
        f'<figure><img src="../pictures/units/{uid}.png" alt="{esc(alt_en)}" data-alt-da="{esc(alt_da)}" class="px" '
        f'width="128" height="128" loading="lazy" decoding="async"></figure>\n'
        f'<h3>{pair(u["en"], u["da"])}</h3>\n'
        f'<p class="soft">{pair(f"{role_en}, {moves_en}", f"{role_da}, {moves_da}")}</p>\n'
        f'<ul class="facts">{"".join(rows)}</ul>\n'
        f'<p class="trick">{pair(en_trick, da_trick)}</p>\n'
        f'</article>'
    )


def summary_table(side_units, buildings):
    head = [('Unit', 'Enhed'), ('Role', 'Rolle'), ('Sand', 'Sand'), ('Helium', 'Helium'), ('Seconds', 'Sekunder'),
            ('HP', 'Liv'), ('Sight', 'Sigt'), ('Reach', 'Rækkevidde'), ('Damage', 'Skade'), ('Reload', 'Ladetid'),
            ('Pace', 'Tik pr. felt'), ('Made at', 'Bygget i'), ('Needs', 'Kræver')]
    out = ['<div class="table"><table>', '<thead><tr>']
    out += [f'<th scope="col">{pair(en, da)}</th>' for en, da in head]
    out += ['</tr></thead>', '<tbody>']
    for uid, u in side_units:
        role_en, role_da = ROLE_NAME[u['role']]
        made = buildings[u['made_at']]
        need = buildings[u['needs']] if u.get('needs') else None
        cells = [
            f'<th scope="row">{pair(u["en"], u["da"])}</th>',
            f'<td>{pair(role_en, role_da)}</td>',
            f'<td>{u["sand"]}</td>',
            f'<td>{u.get("helium") or "–"}</td>',
            f'<td>{u["seconds"]}</td>',
            f'<td>{u["hp"]}</td>',
            f'<td>{u["sight"]}</td>',
            f'<td>{u.get("range") or "–"}</td>',
            f'<td>{u.get("damage") or "–"}</td>',
            f'<td>{u.get("reload") or "–"}</td>',
            f'<td>{u["pace"]}</td>',
            f'<td>{pair(made["en"], made["da"])}</td>',
            f'<td>{pair(need["en"], need["da"]) if need else "–"}</td>',
        ]
        out.append('<tr>' + ''.join(cells) + '</tr>')
    out += ['</tbody>', '</table></div>']
    return '\n'.join(out)


def versus_table(versus):
    out = ['<div class="table"><table class="vs">',
           f'<caption>{pair("Damage that gets through, in percent of the attacker’s normal damage", "Skade der slår igennem, i procent af angriberens normale skade")}</caption>',
           '<thead><tr>', f'<th scope="col">{pair("Attacker", "Angriber")}</th>']
    out += [f'<th scope="col">{pair(*ROLE_NAME[c])}</th>' for c in VERSUS_COLS]
    out += ['</tr></thead>', '<tbody>']
    for r in VERSUS_ROWS:
        cells = [f'<th scope="row">{pair(*ROW_NAME[r])}</th>']
        for v in versus[r]:
            cls = ' class="good"' if v > 100 else (' class="weak"' if v < 100 else '')
            cells.append(f'<td{cls}>{v} %</td>')
        out.append('<tr>' + ''.join(cells) + '</tr>')
    out += ['</tbody>', '</table></div>']
    return '\n'.join(out)


ROSTER_SIDES = {}


def generated(data):
    global ROSTER_SIDES
    ROSTER_SIDES = {s: (data['sides'][s]['en'], data['sides'][s]['da']) for s in SIDES}
    blocks = {}
    versus = data['versus']
    for r in VERSUS_ROWS:
        if len(versus[r]) != len(VERSUS_COLS):
            sys.exit(f'units: [versus] {r} has {len(versus[r])} values, need {len(VERSUS_COLS)}')
    blocks['versus'] = versus_table(versus)
    buildings = data['buildings']
    for side in SIDES:
        side_units = [(k, u) for k, u in data['units'].items() if u['side'] == side]
        cards = '\n'.join(card(k, u, buildings) for k, u in side_units)
        blocks[f'side:{side}'] = (f'<div class="cards">\n{cards}\n</div>\n'
                                  + summary_table(side_units, buildings))
    return blocks


def main():
    check = '--check' in sys.argv[1:]
    data = load()
    blocks = generated(data)
    with open(PAGE, 'r', encoding='utf-8', newline='') as fh:
        page = fh.read()
    new = page
    for name, body in blocks.items():
        pattern = re.compile(rf'(<!-- gen:{re.escape(name)} -->)(.*?)(<!-- /gen:{re.escape(name)} -->)', re.S)
        if not pattern.search(new):
            sys.exit(f'units: no block gen:{name} in {PAGE}')
        new = pattern.sub(lambda m: f'{m.group(1)}\n{body}\n{m.group(3)}', new, count=1)
    if check:
        if new != page:
            print('units.html is not what the roster gives: run site/make_tables.py')
            return 1
        print('units.html matches rules/roster.toml')
        return 0
    if new != page:
        with open(PAGE, 'w', encoding='utf-8', newline='\n') as fh:
            fh.write(new)
        print(f'wrote {PAGE}')
    else:
        print('units.html was already up to date')
    return 0


if __name__ == '__main__':
    sys.exit(main())
