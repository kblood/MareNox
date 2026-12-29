#!/usr/bin/env python3
"""Checks the static pages of the Mare Nox site. Standard library only; runs in well under 10 seconds.

What it checks:
  - every local link, picture, script and style sheet exists (the game under play/ is built beside the site and is not checked);
  - every English element (lang="en") has its Danish partner (lang="da") right next to it, with the same tag, and back;
  - every picture has alt text in English and data-alt-da text in Danish;
  - the only outside addresses are github.com/kblood/MareNox and dionysus.dk;
  - no outside script, style sheet or picture;
  - no words from the forbidden list, no promised release date, no names of our machines or private places;
  - page weight: pages, pictures, and the pictures in all (1.5 MB at most).
Exit code 0 when everything passes, 1 otherwise.
"""
import os
import re
import shutil
import subprocess
import sys
import time
from html.parser import HTMLParser
from urllib.parse import unquote, urlsplit

START = time.time()
HERE = os.path.dirname(os.path.abspath(__file__))
PICTURES = os.path.join(HERE, 'pictures')
GAME_PREFIX = 'play'
OUTSIDE_OK = ('https://github.com/kblood/MareNox', 'http://github.com/kblood/MareNox')
OUTSIDE_HOSTS = ('dionysus.dk', 'www.dionysus.dk')
MAX_PAGE = 100 * 1024          # bytes per page
MAX_PICTURE = 60 * 1024        # bytes per picture, a warning only
MAX_ALL_PICTURES = 1536 * 1024  # 1.5 MB in all

FORBIDDEN = [
    # other games and other people's work
    r'\bDune\b', r'\bWestwood\b', r'\bStarCraft\b', r'\bWarcraft\b', r'Command (&|and) Conquer', r'\bRed Alert\b',
    r'\bHerzog\b', r'\bThe Settlers\b',
    # our machines, accounts, network and private places
    r'\bCaldor\b', r'\bLenovo\b', r'\bPi400\b', r'\bRETRODISK\b', r'\bForgejo\b', r'\bN09\b', r'Desk 09',
    r'192\.168\.', r'\blocalhost\b', r'[A-Za-z]:[/\\]', r'\b[\w.+-]+@[\w-]+\.\w+',
    # the AI tools and models are not named on the site (the text says: an AI picture tool, an AI sound generator)
    r'\bClaude\b', r'\bAnthropic\b', r'\bChatGPT\b', r'\bOpenAI\b', r'\bHaiku\b', r'\bOpus\b', r'\bSonnet\b',
    # no promised date
    r'coming soon', r'will be released', r'release date', r'\b(2027|2028|2029)\b',
    # no addresses in the text
    r'https?://', r'www\.',
]
FORBIDDEN_RE = [(p, re.compile(p, re.IGNORECASE if p.islower() else 0)) for p in FORBIDDEN]
BEVY_NOTE = re.compile(r'not made with Bevy|ikke lavet med Bevy', re.IGNORECASE)

VOID = {'area', 'base', 'br', 'col', 'embed', 'hr', 'img', 'input', 'link', 'meta', 'source', 'track', 'wbr'}
problems = []
warnings = []


def bad(msg):
    problems.append(msg)


class Node:
    def __init__(self, tag, attrs, parent):
        self.tag = tag
        self.attrs = dict(attrs)
        self.children = []
        self.parent = parent


class Page(HTMLParser):
    def __init__(self, rel):
        super().__init__(convert_charrefs=True)
        self.rel = rel
        self.root = Node('#root', [], None)
        self.cur = self.root
        self.ids = set()
        self.refs = []        # (kind, value): a, img, script, link
        self.texts = []
        self.attr_texts = []
        self.nodes = []

    def handle_starttag(self, tag, attrs):
        node = Node(tag, attrs, self.cur)
        self.cur.children.append(node)
        self.nodes.append(node)
        a = dict(attrs)
        if 'id' in a:
            self.ids.add(a['id'])
        for key in ('alt', 'title', 'content', 'data-alt-da', 'data-da', 'aria-label'):
            if a.get(key):
                self.attr_texts.append(a[key])
        if tag == 'a' and a.get('href'):
            self.refs.append(('a', a['href']))
        elif tag == 'img':
            self.refs.append(('img', a.get('src', '')))
        elif tag == 'script' and a.get('src'):
            self.refs.append(('script', a['src']))
        elif tag == 'link' and a.get('href'):
            self.refs.append(('link-' + a.get('rel', ''), a['href']))
        if tag not in VOID:
            self.cur = node

    def handle_startendtag(self, tag, attrs):
        node = Node(tag, attrs, self.cur)
        self.cur.children.append(node)
        self.nodes.append(node)
        a = dict(attrs)
        if 'id' in a:
            self.ids.add(a['id'])
        if tag == 'img':
            self.refs.append(('img', a.get('src', '')))
        if tag == 'link' and a.get('href'):
            self.refs.append(('link-' + a.get('rel', ''), a['href']))

    def handle_endtag(self, tag):
        node = self.cur
        while node is not None and node.tag != tag:
            node = node.parent
        if node is not None and node.parent is not None:
            self.cur = node.parent

    def handle_data(self, data):
        self.texts.append(data)
        self.cur.children.append(data)


def text_of(node):
    out = []
    stack = [node]
    while stack:
        n = stack.pop()
        if isinstance(n, str):
            out.append(n)
        else:
            stack.extend(n.children)
    return ' '.join(out)


def check_pairs(node, rel):
    kids = [c for c in node.children if isinstance(c, Node)]
    if 'lang' not in node.attrs and node.tag != '#root':
        i = 0
        while i < len(kids):
            c = kids[i]
            lang = c.attrs.get('lang')
            if c.tag == 'html' or lang is None:
                i += 1
                continue
            if lang not in ('en', 'da'):
                bad(f'{rel}: lang="{lang}" on <{c.tag}> is not en or da')
                i += 1
                continue
            other = 'da' if lang == 'en' else 'en'
            nxt = kids[i + 1] if i + 1 < len(kids) else None
            if nxt is None or nxt.tag != c.tag or nxt.attrs.get('lang') != other:
                bad(f'{rel}: <{c.tag} lang="{lang}"> has no <{c.tag} lang="{other}"> partner next to it')
                i += 1
                continue
            for part in (c, nxt):
                if not ''.join(text_of(part).split()) and not part.children:
                    bad(f'{rel}: empty <{part.tag} lang="{part.attrs.get("lang")}">')
            i += 2
    for c in kids:
        check_pairs(c, rel)


def local_target(page_dir, path):
    target = os.path.normpath(os.path.join(page_dir, path))
    return target


def main():
    pages = []
    for root, dirs, files in os.walk(HERE):
        dirs[:] = [d for d in dirs if d not in ('pictures', '__pycache__')]
        for f in files:
            if f.endswith('.html'):
                pages.append(os.path.join(root, f))
    pages.sort()
    if not pages:
        bad('no html pages found')

    parsed = {}
    for path in pages:
        rel = os.path.relpath(path, HERE).replace(os.sep, '/')
        with open(path, 'r', encoding='utf-8') as fh:
            src = fh.read()
        p = Page(rel)
        p.feed(src)
        p.close()
        parsed[path] = (p, src)

    link_count = 0
    picture_refs = set()
    for path in pages:
        p, src = parsed[path]
        rel = p.rel
        page_dir = os.path.dirname(path)
        html = [n for n in p.nodes if n.tag == 'html']
        if not html or html[0].attrs.get('lang') != 'en':
            bad(f'{rel}: <html lang="en"> is missing')
        if not re.search(r'<title[^>]*>.+?</title>', src, re.S):
            bad(f'{rel}: no title')
        if '<main' not in src and rel != 'moved.html':
            bad(f'{rel}: no <main>')
        check_pairs(p.root, rel)

        for n in p.nodes:
            if n.tag == 'img':
                if 'alt' not in n.attrs or not n.attrs.get('alt', '').strip():
                    bad(f'{rel}: picture {n.attrs.get("src")} has no alt text')
                if not n.attrs.get('data-alt-da', '').strip():
                    bad(f'{rel}: picture {n.attrs.get("src")} has no Danish alt text (data-alt-da)')
                if not n.attrs.get('width') or not n.attrs.get('height'):
                    warnings.append(f'{rel}: picture {n.attrs.get("src")} has no width and height')
            if n.tag == 'title' or n.tag == 'meta' and n.attrs.get('name') == 'description':
                pass

        for kind, href in p.refs:
            href = href.strip()
            if not href:
                bad(f'{rel}: empty {kind} address')
                continue
            if kind == 'a' or kind == 'link-canonical':
                pass
            parts = urlsplit(href)
            scheme = parts.scheme.lower()
            if scheme in ('http', 'https'):
                if kind in ('img', 'script', 'link-stylesheet', 'link-icon'):
                    bad(f'{rel}: outside {kind} {href}')
                elif href.startswith(OUTSIDE_OK) or parts.netloc.lower() in OUTSIDE_HOSTS:
                    link_count += 1
                else:
                    bad(f'{rel}: outside address not allowed: {href}')
                continue
            if scheme == 'data':
                if href != 'data:,' or kind != 'link-icon':
                    bad(f'{rel}: data address {href[:40]} not allowed here')
                continue
            if scheme or href.startswith('//'):
                bad(f'{rel}: address scheme not allowed: {href[:60]}')
                continue
            if href.startswith('/'):
                if href.startswith('/bevy/marenox/') or href.startswith('/bevy/marenox'):
                    continue
                bad(f'{rel}: absolute address outside the game: {href}')
                continue
            path_part = unquote(parts.path)
            frag = parts.fragment
            if path_part == '':
                target_file = path
            else:
                target = local_target(page_dir, path_part)
                rel_target = os.path.relpath(target, HERE).replace(os.sep, '/')
                if rel_target == GAME_PREFIX or rel_target.startswith(GAME_PREFIX + '/') or (rel_target == '.' and path_part.rstrip('/').endswith(GAME_PREFIX)):
                    link_count += 1
                    continue
                if rel_target.startswith('..'):
                    bad(f'{rel}: address leaves the site: {href}')
                    continue
                if path_part.endswith('/'):
                    target = os.path.join(target, 'index.html')
                if os.path.isdir(target):
                    target = os.path.join(target, 'index.html')
                if not os.path.isfile(target):
                    bad(f'{rel}: missing {kind} target {href}')
                    continue
                target_file = target
                link_count += 1
                if kind == 'img':
                    picture_refs.add(os.path.relpath(target, HERE).replace(os.sep, '/'))
                if kind == 'img' and not rel_target.startswith('pictures/'):
                    warnings.append(f'{rel}: picture outside pictures/: {href}')
            if frag and target_file.endswith('.html'):
                tgt_key = target_file
                tgt = parsed.get(tgt_key)
                if tgt is None:
                    if os.path.isfile(tgt_key):
                        with open(tgt_key, 'r', encoding='utf-8') as fh:
                            tp = Page('x')
                            tp.feed(fh.read())
                            tp.close()
                        ids = tp.ids
                    else:
                        ids = set()
                else:
                    ids = tgt[0].ids
                if frag not in ids:
                    bad(f'{rel}: no anchor #{frag} in {href}')

        # the language switch and the Danish title
        if rel != 'moved.html':
            buttons = {n.attrs.get('data-set') for n in p.nodes if n.tag == 'button'}
            if buttons != {'en', 'da'}:
                bad(f'{rel}: language switch buttons are {sorted(buttons)}, need en and da')
            titles = [n for n in p.nodes if n.tag == 'title']
            if not titles or not titles[0].attrs.get('data-da'):
                bad(f'{rel}: title has no Danish version (data-da)')
            descs = [n for n in p.nodes if n.tag == 'meta' and n.attrs.get('name') == 'description']
            if not descs or not descs[0].attrs.get('data-da'):
                bad(f'{rel}: description has no Danish version (data-da)')
            if not any(n.tag == 'link' and n.attrs.get('href', '').endswith('site.css') for n in p.nodes):
                bad(f'{rel}: site.css is not linked')
            scripts = [n for n in p.nodes if n.tag == 'script']
            if not any(n.attrs.get('src', '').endswith('site.js') for n in scripts):
                bad(f'{rel}: site.js is not linked')
            if any(n.tag == 'script' and not n.attrs.get('src') for n in p.nodes):
                bad(f'{rel}: inline script (not allowed)')
            if any(k in n.attrs for n in p.nodes for k in ('onclick', 'onload', 'onerror') for _ in [0]):
                bad(f'{rel}: inline event handler (not allowed)')

        # forbidden words, in visible text and in the attributes that read as text
        visible = ' '.join(p.texts) + ' ' + ' '.join(p.attr_texts)
        for pat, rx in FORBIDDEN_RE:
            m = rx.search(visible)
            if m:
                # the addresses of our own GitHub repository and of dionysus.dk are the only ones in the text
                if pat == r'https?://' and re.search(r'https?://(github\.com/kblood/MareNox|www\.dionysus\.dk|dionysus\.dk)', visible):
                    continue
                if pat == r'\bkblood\b':
                    continue
                bad(f'{rel}: forbidden text "{m.group(0)}" (rule {pat})')
        if re.search(r'\bBevy\b', visible) and not BEVY_NOTE.search(visible):
            bad(f'{rel}: names Bevy without saying the game is not made with Bevy')

        # pages mention the game and say whether they are in both languages
        if rel != 'moved.html' and not re.search(r'lang="da"', src):
            bad(f'{rel}: no Danish text at all')

        size = len(src.encode('utf-8'))
        if size > MAX_PAGE:
            bad(f'{rel}: page is {size} bytes, more than {MAX_PAGE}')

    # the outside links in the style sheet and the script
    css_path = os.path.join(HERE, 'site.css')
    js_path = os.path.join(HERE, 'site.js')
    for pth in (css_path, js_path):
        if not os.path.isfile(pth):
            bad('missing ' + os.path.basename(pth))
    if os.path.isfile(css_path):
        css = open(css_path, encoding='utf-8').read()
        if re.search(r'@import|url\(\s*[\'"]?(https?:)?//', css):
            bad('site.css loads something from outside')
        if re.search(r'https?://', css):
            bad('site.css names an outside address')
    if os.path.isfile(js_path):
        js = open(js_path, encoding='utf-8').read()
        if re.search(r'https?://', js):
            bad('site.js names an outside address')
        node = shutil.which('node')
        if node:
            r = subprocess.run([node, '--check', js_path], capture_output=True, text=True)
            if r.returncode != 0:
                bad('site.js does not parse: ' + r.stderr.strip()[:200])
        else:
            warnings.append('node not found: site.js was not parsed')

    # the front page: a big button to the game
    index = os.path.join(HERE, 'index.html')
    if os.path.isfile(index):
        src = open(index, encoding='utf-8').read()
        if not re.search(r'<a class="play" href="play/"', src):
            bad('index.html has no play button to play/')

    # pictures: the files, their weight, and the total
    total = 0
    pics = []
    for root, dirs, files in os.walk(PICTURES):
        for f in files:
            full = os.path.join(root, f)
            size = os.path.getsize(full)
            total += size
            rel = os.path.relpath(full, HERE).replace(os.sep, '/')
            pics.append((size, rel))
            if size > MAX_PICTURE:
                warnings.append(f'{rel} is {size} bytes (more than 60 kB)')
    if total > MAX_ALL_PICTURES:
        bad(f'pictures take {total} bytes, more than 1.5 MB')
    unused = [rel for size, rel in pics if rel not in picture_refs]
    for rel in unused:
        warnings.append(f'{rel} is not used by any page')

    elapsed = time.time() - START
    print(f'pages: {len(pages)}')
    print(f'links and pictures checked: {link_count}')
    print(f'pictures: {len(pics)} files, {total} bytes in all')
    for path in pages:
        p, src = parsed[path]
        print(f'  {len(src.encode("utf-8")):7d} bytes  {p.rel}')
    for w in warnings:
        print('warning: ' + w)
    for b in problems:
        print('problem: ' + b)
    print(f'time: {elapsed:.2f} s')
    if problems:
        print(f'FAILED: {len(problems)} problem(s)')
        return 1
    print('OK')
    return 0


if __name__ == '__main__':
    sys.exit(main())
