// Bible reference parser. Works in the browser (window.BibleRef) and Node (module.exports).
(function (root) {
  const BOOKS = ['Genesis','Exodus','Leviticus','Numbers','Deuteronomy','Joshua','Judges','Ruth','1 Samuel','2 Samuel','1 Kings','2 Kings','1 Chronicles','2 Chronicles','Ezra','Nehemiah','Esther','Job','Psalms','Proverbs','Ecclesiastes','Song of Solomon','Isaiah','Jeremiah','Lamentations','Ezekiel','Daniel','Hosea','Joel','Amos','Obadiah','Jonah','Micah','Nahum','Habakkuk','Zephaniah','Haggai','Zechariah','Malachi','Matthew','Mark','Luke','John','Acts','Romans','1 Corinthians','2 Corinthians','Galatians','Ephesians','Philippians','Colossians','1 Thessalonians','2 Thessalonians','1 Timothy','2 Timothy','Titus','Philemon','Hebrews','James','1 Peter','2 Peter','1 John','2 John','3 John','Jude','Revelation'];

  // Common abbreviations (lowercase, spaces removed) -> book index
  const ALIAS = {
    gen:0,ge:0,gn:0, exo:1,ex:1,exod:1, lev:2,le:2,lv:2, num:3,nu:3,nm:3,nb:3, deut:4,deu:4,dt:4,de:4,
    josh:5,jos:5,jsh:5, judg:6,jdg:6,jg:6,jdgs:6, rut:7,ru:7,rth:7,
    '1sam':8,'1sa':8,'1sm':8,'1s':8, '2sam':9,'2sa':9,'2sm':9,'2s':9,
    '1kgs':10,'1ki':10,'1kg':10,'1k':10, '2kgs':11,'2ki':11,'2kg':11,'2k':11,
    '1chr':12,'1ch':12,'1chron':12, '2chr':13,'2ch':13,'2chron':13,
    ezr:14, neh:15,ne:15, est:16,esth:16,es:16, jb:17,
    ps:18,psa:18,psalm:18,pss:18,psm:18, prov:19,pro:19,prv:19,pr:19,
    eccl:20,ecc:20,eccles:20,qoh:20, song:21,sos:21,sng:21,songofsongs:21,canticles:21,cant:21,ss:21,
    isa:22,is:22, jer:23,je:23,jr:23, lam:24,la:24, ezek:25,eze:25,ezk:25, dan:26,da:26,dn:26,
    hos:27,ho:27, joe:28,jl:28, amo:29, obad:30,oba:30,ob:30, jon:31,jnh:31, mic:32,mc:32,
    nah:33,na:33, hab:34,hb:34, zeph:35,zep:35,zp:35, hag:36,hg:36, zech:37,zec:37,zc:37, mal:38,ml:38,
    matt:39,mat:39,mt:39, mrk:40,mk:40,mr:40, luk:41,lk:41, jn:42,jhn:42,joh:42,
    act:43,ac:43, rom:44,ro:44,rm:44,
    '1cor':45,'1co':45, '2cor':46,'2co':46, gal:47,ga:47, eph:48,ephes:48, phil:49,php:49,pp:49,
    col:50,co:50, '1thess':51,'1th':51,'1thes':51, '2thess':52,'2th':52,'2thes':52,
    '1tim':53,'1ti':53,'1tm':53, '2tim':54,'2ti':54,'2tm':54, tit:55,ti:55,
    philem:56,phm:56,pm:56, heb:57, jas:58,jm:58,jam:58,
    '1pet':59,'1pe':59,'1pt':59,'1p':59, '2pet':60,'2pe':60,'2pt':60,'2p':60,
    '1jn':61,'1jo':61,'1jhn':61,'1j':61, '2jn':62,'2jo':62,'2jhn':62,'2j':62, '3jn':63,'3jo':63,'3jhn':63,'3j':63,
    jud:64,jde:64, rev:65,re:65,rv:65,revelations:65,apocalypse:65
  };

  // Korean (개역한글) and Japanese (口語訳) book names, plus common abbreviations
  const KO = ['창세기','출애굽기','레위기','민수기','신명기','여호수아','사사기','룻기','사무엘상','사무엘하','열왕기상','열왕기하','역대상','역대하','에스라','느헤미야','에스더','욥기','시편','잠언','전도서','아가','이사야','예레미야','예레미야애가','에스겔','다니엘','호세아','요엘','아모스','오바댜','요나','미가','나훔','하박국','스바냐','학개','스가랴','말라기','마태복음','마가복음','누가복음','요한복음','사도행전','로마서','고린도전서','고린도후서','갈라디아서','에베소서','빌립보서','골로새서','데살로니가전서','데살로니가후서','디모데전서','디모데후서','디도서','빌레몬서','히브리서','야고보서','베드로전서','베드로후서','요한일서','요한이서','요한삼서','유다서','요한계시록'];
  const KO_ABBR = ['창','출','레','민','신','수','삿','룻','삼상','삼하','왕상','왕하','대상','대하','스','느','에','욥','시','잠','전','아','사','렘','애','겔','단','호','욜','암','옵','욘','미','나','합','습','학','슥','말','마','막','눅','요','행','롬','고전','고후','갈','엡','빌','골','살전','살후','딤전','딤후','딛','몬','히','약','벧전','벧후','요일','요이','요삼','유','계'];
  const JA = ['創世記','出エジプト記','レビ記','民数記','申命記','ヨシュア記','士師記','ルツ記','サムエル記上','サムエル記下','列王紀上','列王紀下','歴代志上','歴代志下','エズラ記','ネヘミヤ記','エステル記','ヨブ記','詩篇','箴言','伝道の書','雅歌','イザヤ書','エレミヤ書','哀歌','エゼキエル書','ダニエル書','ホセア書','ヨエル書','アモス書','オバデヤ書','ヨナ書','ミカ書','ナホム書','ハバクク書','ゼパニヤ書','ハガイ書','ゼカリヤ書','マラキ書','マタイによる福音書','マルコによる福音書','ルカによる福音書','ヨハネによる福音書','使徒行伝','ローマ人への手紙','コリント人への第一の手紙','コリント人への第二の手紙','ガラテヤ人への手紙','エペソ人への手紙','ピリピ人への手紙','コロサイ人への手紙','テサロニケ人への第一の手紙','テサロニケ人への第二の手紙','テモテへの第一の手紙','テモテへの第二の手紙','テトスへの手紙','ピレモンへの手紙','ヘブル人への手紙','ヤコブの手紙','ペテロの第一の手紙','ペテロの第二の手紙','ヨハネの第一の手紙','ヨハネの第二の手紙','ヨハネの第三の手紙','ユダの手紙','ヨハネの黙示録'];
  const JA_ABBR = {
    '創':0,'創世':0,'出':1,'出エジプト':1,'レビ':2,'民':3,'民数':3,'申':4,'申命':4,'ヨシュア':5,'士':6,'士師':6,'ルツ':7,
    'サム上':8,'サムエル上':8,'1サムエル':8,'サム下':9,'サムエル下':9,'2サムエル':9,'列上':10,'列王上':10,'列下':11,'列王下':11,
    '歴上':12,'歴代上':12,'歴下':13,'歴代下':13,'エズラ':14,'ネヘミヤ':15,'エステル':16,'ヨブ':17,'詩':18,'詩編':18,'箴':19,
    '伝':20,'伝道':20,'コヘレト':20,'雅':21,'イザヤ':22,'エレミヤ':23,'哀':24,'エゼキエル':25,'ダニエル':26,'ホセア':27,'ヨエル':28,
    'アモス':29,'オバデヤ':30,'ヨナ':31,'ミカ':32,'ナホム':33,'ハバクク':34,'ゼパニヤ':35,'ハガイ':36,'ゼカリヤ':37,'マラキ':38,
    'マタイ':39,'マタイ福音書':39,'マルコ':40,'ルカ':41,'ヨハネ':42,'ヨハネ福音書':42,'使徒':43,'使':43,'使徒言行録':43,'ローマ':44,'ロマ':44,
    '1コリント':45,'コリント1':45,'コリント第一':45,'第一コリント':45,'2コリント':46,'コリント2':46,'コリント第二':46,'第二コリント':46,
    'ガラテヤ':47,'エペソ':48,'エフェソ':48,'ピリピ':49,'フィリピ':49,'コロサイ':50,'1テサロニケ':51,'テサロニケ第一':51,'2テサロニケ':52,'テサロニケ第二':52,
    '1テモテ':53,'テモテ第一':53,'2テモテ':54,'テモテ第二':54,'テトス':55,'ピレモン':56,'フィレモン':56,'ヘブル':57,'ヘブライ':57,'ヤコブ':58,
    '1ペテロ':59,'ペテロ第一':59,'1ペトロ':59,'2ペテロ':60,'ペテロ第二':60,'2ペトロ':60,'1ヨハネ':61,'ヨハネ第一':61,'2ヨハネ':62,'ヨハネ第二':62,
    '3ヨハネ':63,'ヨハネ第三':63,'ユダ':64,'黙示録':65,'黙':65,'ヨハネ黙示録':65
  };

  function norm(s) {
    return s.toLowerCase()
      .replace(/^(first|1st|iii?|i)\s+/, m => ({ first: '1', '1st': '1', i: '1', ii: '2', iii: '3' })[m.trim()] || m)
      .replace(/^(second|2nd)\s+/, '2').replace(/^(third|3rd)\s+/, '3')
      .replace(/[^\p{L}\p{N}]/gu, '');
  }
  const SINGLE = new Set([30, 56, 62, 63, 64]);
  const FULL = BOOKS.map(b => norm(b));
  // Every name and abbreviation, normalised -> book index
  KO.forEach((n, i) => { ALIAS[norm(n)] = i; ALIAS[norm(KO_ABBR[i])] = ALIAS[norm(KO_ABBR[i])] ?? i; });
  ALIAS[norm('요')] = 42; ALIAS[norm('시편')] = 18; ALIAS[norm('아가서')] = 21; ALIAS[norm('예레미야애가')] = 24;
  JA.forEach((n, i) => { ALIAS[norm(n)] = i; });
  Object.entries(JA_ABBR).forEach(([k, i]) => { ALIAS[norm(k)] = i; });
  const FULL_INTL = [...KO.map((n, i) => [norm(n), i]), ...JA.map((n, i) => [norm(n), i])];

  function findBook(text) {
    const n = norm(text);
    if (!n) return -1;
    if (ALIAS[n] != null) return ALIAS[n];
    let i = FULL.indexOf(n);
    if (i >= 0) return i;
    // unique prefix match on full names
    const hits = FULL.map((f, idx) => (f.startsWith(n) ? idx : -1)).filter(x => x >= 0);
    if (hits.length >= 1) return hits[0];
    const intl = FULL_INTL.find(([f]) => f.startsWith(n));
    if (intl) return intl[1];
    return -1;
  }

  // Returns { book, chapter, start, end, endChapter, extra: [[c,v1,v2],...] } (1-based) or null
  function parse(input) {
    if (!input) return null;
    // NFKC turns full-width digits/colons (３：１６) into ASCII; 장/章 = chapter, 절/節/편/篇 = verse/psalm markers
    let s = input.normalize('NFKC').trim().replace(/\s+/g, ' ').replace(/[–—~〜]/g, '-')
      .replace(/(\d)\s*(장|章)\s*/g, '$1:').replace(/(\d)\s*(절|節|편|篇)/g, '$1')
      .replace(/([a-z])\./gi, '$1').replace(/\./g, ':');
    // book = leading optional digit + letters (may include spaces), then numbers
    const m = s.match(/^((?:[1-3]|i{1,3}|first|second|third|1st|2nd|3rd)?\s*\p{L}[\p{L}\s]*?)\s*(\d.*)?$/iu);
    if (!m) return null;
    const book = findBook(m[1]);
    if (book < 0) return null;
    const rest = (m[2] || '').replace(/\s*([:,-])\s*/g, '$1').trim();
    const res = { book, bookName: BOOKS[book], chapter: 1, start: null, end: null, endChapter: null, extra: [] };
    if (!rest) return res;
    const parts = rest.split(',');
    // first segment
    const first = parts.shift();
    let fm = first.match(/^(\d+)(?:[: ](\d+))?(?:-(\d+)(?:[: ](\d+))?)?$/);
    if (!fm) return res.chapter ? res : null;
    res.chapter = +fm[1];
    // Single-chapter books: "Jude 24" means verse 24
    if (SINGLE.has(book) && !/:| \d/.test(first)) {
      fm = [null, '1', fm[1], fm[3]]; res.chapter = 1;
    }
    if (fm[2]) {
      res.start = +fm[2];
      if (fm[3] && fm[4]) { res.endChapter = +fm[3]; res.end = +fm[4]; }
      else if (fm[3]) res.end = +fm[3];
      else res.end = res.start;
    }
    // additional segments: ",20" ",22-24" or ",5:1-3"
    let curC = res.endChapter || res.chapter;
    for (const p of parts) {
      const em = p.match(/^(?:(\d+):)?(\d+)(?:-(\d+))?$/);
      if (!em) continue;
      if (em[1]) curC = +em[1];
      res.extra.push([curC, +em[2], em[3] ? +em[3] : +em[2]]);
    }
    return res;
  }

  // Expand a parsed ref against a bible into a list of {c, v, text}
  function resolve(ref, bible) {
    const b = bible.books[ref.book];
    if (!b) return [];
    const out = [];
    const push = (c, v1, v2) => {
      const ch = b.chapters[c - 1];
      if (!ch) return;
      const lo = Math.max(1, v1 || 1), hi = Math.min(ch.length, v2 || ch.length);
      for (let v = lo; v <= hi; v++) out.push({ c, v, text: ch[v - 1] });
    };
    if (ref.endChapter) {
      push(ref.chapter, ref.start, null);
      for (let c = ref.chapter + 1; c < ref.endChapter; c++) push(c, 1, null);
      push(ref.endChapter, 1, ref.end);
    } else push(ref.chapter, ref.start, ref.end);
    for (const [c, a, z] of ref.extra) push(c, a, z);
    return out;
  }

  // Human label for a run of verses, e.g. "John 3:16-18" or "Romans 8:38–9:1"
  function label(bookName, verses) {
    if (!verses.length) return bookName;
    const f = verses[0], l = verses[verses.length - 1];
    if (f.c === l.c) return `${bookName} ${f.c}:${f.v}${l.v !== f.v ? '-' + l.v : ''}`;
    return `${bookName} ${f.c}:${f.v}-${l.c}:${l.v}`;
  }

  const api = { BOOKS, KO, JA, parse, resolve, label, findBook };
  if (typeof module !== 'undefined' && module.exports) module.exports = api;
  else root.BibleRef = api;
})(typeof window !== 'undefined' ? window : globalThis);
