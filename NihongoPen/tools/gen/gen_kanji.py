"""Builds assets/kanji.dat (gzipped TSV) - every JLPT kanji (N5..N1) with meanings, readings and example words.

Usage: python3 gen_kanji.py <kanji-data/kanji.json> <jmdict-eng-common.json> app/src/main/assets/kanji.dat

Columns: kanji, jlpt (5..1), school grade (0 = secondary), strokes, meanings (;), on'yomi (、), kun'yomi (、),
         examples ("word|reading|meaning" joined by ;)

Sources (only the KANJIDIC-derived fields of kanji-data are used):
  KANJIDIC2 and JMdict (c) Electronic Dictionary Research and Development Group, CC BY-SA 4.0
  https://www.edrdg.org/edrdg/licence.html  (via davidluzgouveia/kanji-data and scriptin/jmdict-simplified)
"""
import gzip, json, re, sys

kanji = json.load(open(sys.argv[1], encoding='utf-8'))
jm = json.load(open(sys.argv[2], encoding='utf-8'))['words']
out = sys.argv[3]

# A few kanji (分, 的, 無…) only carry the pre-2010 level; map it onto the N5–N1 scale.
OLD_TO_NEW = {4: 5, 3: 4, 2: 3, 1: 1}
level = {k: v['jlpt_new'] or OLD_TO_NEW[v['jlpt_old']] for k, v in kanji.items() if v.get('jlpt_new') or v.get('jlpt_old')}
is_kanji = lambda c: '一' <= c <= '鿿' or c == '々'

def clean_gloss(g):
    g = re.sub(r'\s*\([^)]*\)', '', g).strip()
    return g.replace(';', ',').replace('|', '/').replace('\t', ' ')

# Common JMdict words: (written, reading, meaning)
words = []
for w in jm:
    ks = [k['text'] for k in w['kanji'] if k['common']]
    if not ks: continue
    written = ks[0]
    kana = [k['text'] for k in w['kana'] if k['common'] and ('*' in k['appliesToKanji'] or written in k['appliesToKanji'])]
    if not kana: continue
    sense = w['sense'][0]
    if any(m in sense['misc'] for m in ('arch', 'obs', 'vulg', 'derog', 'X')): continue
    gl = [clean_gloss(g['text']) for g in sense['gloss']][:2]
    gl = [g for g in gl if g]
    if not gl: continue
    words.append((written, kana[0], ', '.join(gl)))

by_char = {}
for i, (wr, rd, mn) in enumerate(words):
    if len(wr) > 4: continue
    if not all(is_kanji(x) or '\u3041' <= x <= '\u3096' for x in wr): continue   # kanji + hiragana only
    for c in set(wr):
        if c in level: by_char.setdefault(c, []).append(i)

def examples(c):
    lv = level[c]
    def ok(i):
        wr = words[i][0]
        # every kanji in the word should be at the same JLPT level or easier
        return all((not is_kanji(x)) or x == '々' or level.get(x, 0) >= lv for x in wr)
    cands = [i for i in by_char.get(c, []) if ok(i)] or by_char.get(c, [])
    def key(i):
        wr, _, mn = words[i]
        # the kanji on its own first, then short words made of the most frequent kanji
        rarity = sum((kanji.get(x, {}).get('freq') or 2500) for x in wr if is_kanji(x) and x != c)
        return (0 if wr == c and not mn.startswith('-') else 1, abs(len(wr) - 2), rarity, i)
    picked, seen = [], set()
    for i in sorted(cands, key=key):
        if words[i][0] in seen or words[i][2].startswith('-'): continue
        seen.add(words[i][0]); picked.append(words[i])
        if len(picked) == 3: break
    return picked

def kun(r):
    r = r.strip('-')
    return re.sub(r'\.(.+)$', r'(\1)', r)

lines = []
order = sorted(level, key=lambda k: (-level[k], kanji[k].get('freq') or 9999, k))
for c in order:
    v = kanji[c]
    means = [m for m in v['meanings'] if 'Radical' not in m][:4] or v['meanings'][:1]
    ons = v['readings_on'][:4]
    kuns = []
    for r in v['readings_kun']:
        k = kun(r)
        if k not in kuns: kuns.append(k)
    ex = ';'.join(f'{w}|{r}|{m}' for w, r, m in examples(c))
    grade = v.get('grade') or 0
    if grade > 6: grade = 0
    lines.append('\t'.join([c, str(level[c]), str(grade), str(v['strokes']),
                            ';'.join(m.replace(';', ',') for m in means), '、'.join(ons), '、'.join(kuns[:5]), ex]))

with gzip.open(out, 'wt', encoding='utf-8') as g:
    g.write('\n'.join(lines) + '\n')
print(len(lines), 'kanji written')
