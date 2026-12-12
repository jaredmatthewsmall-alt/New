"""Builds assets/bible.dat (gzipped TSV): book<TAB>chapter<TAB>verse<TAB>korean(개역한글)<TAB>english(KJV)."""
import glob, gzip, os, re, sys
base, out = sys.argv[1] + '/resources/bbltexts', sys.argv[2]

def load(tr):
    d = {}
    for f in glob.glob(f'{base}/{tr}/{tr}.*.*.txt'):
        _, b, c, _ = os.path.basename(f).split('.')
        for line in open(f, encoding='utf-8'):
            n, _, t = line.rstrip('\n').partition(' ')
            d[(int(b), int(c), int(n))] = t.strip()
    return d

def clean_kjv(key, t):
    t = re.sub(r'<[^>]*>\s*', '', t)                      # psalm superscriptions
    if key[0] == 19 and key[1] == 119:
        t = re.sub(r'^[A-Z]+\.\s+', '', t)                # Psalm 119 acrostic headers (ALEPH. …)
    return t.replace('[', '').replace(']', '').strip()   # KJV italics markers

ko, en = load('krv'), load('kjv')
keys = sorted(set(ko) | set(en))
with gzip.open(out, 'wt', encoding='utf-8', compresslevel=9) as f:
    for k in keys:
        a = ko.get(k, '').replace('\t', ' '); b = clean_kjv(k, en.get(k, '')).replace('\t', ' ')
        f.write(f'{k[0]}\t{k[1]}\t{k[2]}\t{a}\t{b}\n')
print(len(keys), 'verses ->', out, os.path.getsize(out) // 1024, 'KB')
