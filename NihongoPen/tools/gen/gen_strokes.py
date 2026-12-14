"""Builds assets/strokes.dat (gzipped text) from a KanjiVG checkout.

Usage: python3 gen_strokes.py <kanjivg-checkout> <kanji-data/kanji.json> app/src/main/assets/strokes.dat

One line per character:  <char> TAB <stroke> ; <stroke> ; ...
Each stroke is "x,y x,y ..." with coordinates in 0..1000 (the KanjiVG 109x109 box), in drawing order.
Covers all hiragana and katakana plus every kanji with a JLPT level (N5..N1).

KanjiVG (c) Ulrich Apel, CC BY-SA 3.0 - https://kanjivg.tagaini.net
"""
import gzip, json, math, os, re, sys

kvg, kanji_json, out = sys.argv[1], sys.argv[2], sys.argv[3]

def chars():
    cs = [chr(c) for c in range(0x3041, 0x3097)]          # hiragana (incl. small kana)
    cs += [chr(c) for c in range(0x30A1, 0x30FB)] + ['ー', '々']  # katakana (incl. small kana), long-vowel bar, repeat mark
    data = json.load(open(kanji_json, encoding='utf-8'))
    cs += [k for k, v in data.items() if v.get('jlpt_new') or v.get('jlpt_old')]
    # Plus any other kanji written in the built-in verses and songs (e.g. 塵)
    src = os.path.join(os.path.dirname(os.path.abspath(__file__)), '../../app/src/main/java/com/nihongopen/data')
    for name in ('Verses.kt', 'Songs.kt'):
        text = open(os.path.join(src, name), encoding='utf-8').read()
        cs += sorted({c for c in text if '\u4e00' <= c <= '\u9fff'} - set(cs))
    return cs

TOK = re.compile(r'[MmCcSsLlZzHhVv]|-?\d*\.?\d+(?:e-?\d+)?')

def cubic(p0, p1, p2, p3, n=10):
    pts = []
    for i in range(1, n + 1):
        t = i / n; u = 1 - t
        pts.append((u**3*p0[0] + 3*u*u*t*p1[0] + 3*u*t*t*p2[0] + t**3*p3[0],
                    u**3*p0[1] + 3*u*u*t*p1[1] + 3*u*t*t*p2[1] + t**3*p3[1]))
    return pts

def parse_path(d):
    toks = TOK.findall(d)
    i = 0; cmd = None; cur = (0.0, 0.0); start = cur; last_ctrl = None; pts = []
    def num():
        nonlocal i
        v = float(toks[i]); i += 1; return v
    while i < len(toks):
        if re.match(r'[A-Za-z]', toks[i]):
            cmd = toks[i]; i += 1
            if cmd in 'Zz':
                pts.append(start); cur = start; continue
        rel = cmd.islower(); c = cmd.upper()
        ox, oy = cur if rel else (0.0, 0.0)
        if c == 'M':
            cur = (ox + num(), oy + num()); start = cur; pts.append(cur); last_ctrl = None
            cmd = 'l' if rel else 'L'
        elif c == 'L':
            cur = (ox + num(), oy + num()); pts.append(cur); last_ctrl = None
        elif c == 'H':
            cur = ((cur[0] if rel else 0) + num(), cur[1]); pts.append(cur); last_ctrl = None
        elif c == 'V':
            cur = (cur[0], (cur[1] if rel else 0) + num()); pts.append(cur); last_ctrl = None
        elif c == 'C':
            p1 = (ox + num(), oy + num()); p2 = (ox + num(), oy + num()); p3 = (ox + num(), oy + num())
            pts += cubic(cur, p1, p2, p3); cur = p3; last_ctrl = p2
        elif c == 'S':
            p1 = (2*cur[0] - last_ctrl[0], 2*cur[1] - last_ctrl[1]) if last_ctrl else cur
            p2 = (ox + num(), oy + num()); p3 = (ox + num(), oy + num())
            pts += cubic(cur, p1, p2, p3); cur = p3; last_ctrl = p2
        else:
            raise ValueError(f'unsupported command {cmd} in {d}')
    return pts

def rdp(pts, eps):
    if len(pts) < 3: return pts
    a, b = pts[0], pts[-1]
    dx, dy = b[0]-a[0], b[1]-a[1]; L = math.hypot(dx, dy)
    def dist(p):
        if L == 0: return math.hypot(p[0]-a[0], p[1]-a[1])
        return abs(dy*p[0] - dx*p[1] + b[0]*a[1] - b[1]*a[0]) / L
    idx, dmax = 0, 0
    for k in range(1, len(pts)-1):
        dd = dist(pts[k])
        if dd > dmax: idx, dmax = k, dd
    if dmax <= eps: return [a, b]
    return rdp(pts[:idx+1], eps)[:-1] + rdp(pts[idx:], eps)

PATH = re.compile(r'<path[^>]*\sid="kvg:[0-9a-f]+-s(\d+)"[^>]*\sd="([^"]+)"')

lines, missing = [], []
for ch in chars():
    f = os.path.join(kvg, 'kanji', f'{ord(ch):05x}.svg')
    if not os.path.exists(f): missing.append(ch); continue
    svg = open(f, encoding='utf-8').read()
    paths = sorted(((int(n), d) for n, d in PATH.findall(svg)), key=lambda x: x[0])
    strokes = []
    for _, d in paths:
        pts = rdp(parse_path(d), 0.45)
        strokes.append(' '.join(f'{round(x/109*1000)},{round(y/109*1000)}' for x, y in pts))
    lines.append(ch + '\t' + ';'.join(strokes))

with gzip.open(out, 'wt', encoding='utf-8') as g:
    g.write('\n'.join(lines) + '\n')
print(len(lines), 'characters written; missing:', ''.join(missing))
