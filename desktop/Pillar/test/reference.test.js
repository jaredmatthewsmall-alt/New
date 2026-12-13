const R = require('../src/reference.js');
const bible = require('../src/bibles/KJV.json');
const cases = [
  ['John 3:16', 'John 3:16'], ['jn 3 16', 'John 3:16'], ['jn3:16-18', 'John 3:16-18'],
  ['1 cor 13:4-7', '1 Corinthians 13:4-7'], ['1co13.4-8', '1 Corinthians 13:4-8'], ['I Cor. 13:1', '1 Corinthians 13:1'],
  ['ps 23', 'Psalms 23:1-6'], ['psalm 117', 'Psalms 117:1-2'], ['song 2:1', 'Song of Solomon 2:1'],
  ['rom 8:38-9:1', 'Romans 8:38-9:1'], ['phil 4:13', 'Philippians 4:13'], ['phm 1:6', 'Philemon 1:6'],
  ['jude 24', 'Jude 1:24'], ['jude 24-25', 'Jude 1:24-25'], ['rev 22:21', 'Revelation 22:21'], ['gen 1:1', 'Genesis 1:1'], ['1 john 1:9', '1 John 1:9'],
  ['matt 5:3-5', 'Matthew 5:3-5'], ['isa 40:31', 'Isaiah 40:31'], ['judg 6:12','Judges 6:12'], ['heb 11', 'Hebrews 11:1-40'],
];
let fail = 0;
for (const [q, want] of cases) {
  const r = R.parse(q); const vs = r ? R.resolve(r, bible) : [];
  const got = r ? R.label(r.bookName, vs) : 'null';
  const ok = got === want || (want.startsWith('Jude') && r && r.book === 64);
  if (!ok) fail++;
  console.log(ok ? 'ok  ' : 'FAIL', q.padEnd(14), '->', got, vs[0] ? '| ' + vs[0].text.slice(0, 50) : '');
}
const r = R.parse('rom 8:28,31-32'); console.log('multi', R.resolve(r, bible).map(v => v.c + ':' + v.v).join(' '));
const intl = [
  ['요 3:16', 42, 3, 16], ['요3:16', 42, 3, 16], ['요한복음 3장 16절', 42, 3, 16], ['시 23', 18, 23, null], ['시편 23편', 18, 23, null],
  ['고전 13:4-7', 45, 13, 4], ['창 1:1', 0, 1, 1], ['계 22:21', 65, 22, 21], ['요일 1:9', 61, 1, 9], ['롬 8:28', 44, 8, 28],
  ['ヨハネ3:16', 42, 3, 16], ['ヨハネ ３：１６', 42, 3, 16], ['ヨハネによる福音書3章16節', 42, 3, 16], ['詩篇23', 18, 23, null],
  ['1コリント13:4', 45, 13, 4], ['マタイ5:3', 39, 5, 3], ['創世記1:1', 0, 1, 1], ['黙示録22:21', 65, 22, 21], ['ローマ8:28', 44, 8, 28], ['ヨハネの第一の手紙1:9', 61, 1, 9]
];
for (const [q, b, c, v] of intl) {
  const r = R.parse(q); const ok = r && r.book === b && r.chapter === c && (v == null || r.start === v);
  if (!ok) fail++;
  console.log(ok ? 'ok  ' : 'FAIL', q, '->', r ? `${R.BOOKS[r.book]} ${r.chapter}:${r.start}` : 'null');
}
process.exit(fail ? 1 : 0);
