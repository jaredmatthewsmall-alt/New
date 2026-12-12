import re, sys
base = sys.argv[1] + '/resources/bbltexts'
out = sys.argv[2]

books = {1:("창세기","Genesis"),5:("신명기","Deuteronomy"),44:("사도행전","Acts"),6:("여호수아","Joshua"),19:("시편","Psalm"),20:("잠언","Proverbs"),
 23:("이사야","Isaiah"),24:("예레미야","Jeremiah"),40:("마태복음","Matthew"),43:("요한복음","John"),
 45:("로마서","Romans"),46:("고린도전서","1 Corinthians"),49:("에베소서","Ephesians"),
 50:("빌립보서","Philippians"),52:("데살로니가전서","1 Thessalonians"),58:("히브리서","Hebrews"),62:("요한일서","1 John")}

themes = [
 ("사랑","Love",[
  ((43,3,16),[("하나님","God"),("세상","world"),("사랑하사","loved (사랑하다, to love)"),("독생자","only begotten Son"),("믿는","believing (믿다)"),("영생","eternal life")]),
  ((62,4,8),[("사랑","love"),("하나님","God"),("알지","know (알다)")]),
  ((62,4,19),[("우리","we, us"),("먼저","first"),("사랑","love")]),
  ((46,13,4),[("오래","long"),("참고","enduring (참다, to endure)"),("온유하며","gentle (온유하다)"),("자랑","boasting"),("교만","pride")]),
  ((46,13,13),[("믿음","faith"),("소망","hope"),("사랑","love"),("제일","the greatest, the first")]),
  ((45,5,8),[("죄인","sinner"),("그리스도","Christ"),("죽으심","dying, death"),("확증","proof, confirmation")]),
 ]),
 ("믿음과 소망","Faith & Hope",[
  ((58,11,1),[("믿음","faith"),("바라는","hoping (바라다)"),("실상","substance, reality"),("증거","evidence")]),
  ((20,3,5),[("마음","heart"),("여호와","the LORD"),("의뢰","trust, reliance"),("명철","understanding")]),
  ((20,3,6),[("범사","all things"),("인정","acknowledgment"),("길","way, path"),("지도","guidance")]),
  ((24,29,11),[("생각","thought"),("재앙","disaster, evil"),("평안","peace"),("장래","the future"),("소망","hope")]),
  ((45,8,28),[("뜻","will, purpose"),("모든 것","all things"),("합력","working together"),("선","good")]),
  ((50,4,13),[("능력","strength, power"),("안에서","in"),("모든 것","all things")]),
  ((40,6,33),[("먼저","first"),("나라","kingdom, country"),("구하라","seek (구하다)")]),
 ]),
 ("위로와 용기","Comfort & Courage",[
  ((19,23,1),[("여호와","the LORD"),("목자","shepherd"),("부족함","lack, want")]),
  ((23,41,10),[("두려워","afraid (두렵다)"),("함께","together, with"),("도와","help (돕다)"),("오른손","right hand")]),
  ((6,1,9),[("마음","heart"),("강하게","strong (강하다)"),("담대히","boldly, with courage"),("어디로","where to")]),
  ((40,11,28),[("수고하고","laboring (수고하다)"),("무거운","heavy"),("짐","burden, load"),("쉬게","rest (쉬다)")]),
  ((19,46,1),[("피난처","refuge"),("힘","strength"),("환난","trouble, tribulation"),("도움","help")]),
  ((50,4,6),[("염려","worry"),("기도","prayer"),("간구","supplication"),("감사","thanks")]),
 ]),
 ("말씀과 진리","Word & Truth",[
  ((1,1,1),[("태초","the beginning"),("하나님","God"),("천지","heaven and earth"),("창조","creation")]),
  ((43,1,1),[("태초","the beginning"),("말씀","word"),("함께","together, with")]),
  ((43,14,6),[("길","way"),("진리","truth"),("생명","life"),("아버지","father")]),
  ((19,119,105),[("말씀","word"),("발","foot"),("등","lamp"),("빛","light")]),
  ((43,11,35),[("예수","Jesus"),("눈물","tears"),("흘리시더라","shed (흘리다)")]),
  ((5,6,4),[("이스라엘","Israel"),("들으라","hear (듣다)"),("여호와","the LORD"),("오직","only"),("하나인","one (하나)")]),
  ((44,2,38),[("베드로","Peter"),("회개하여","repenting (회개하다, to repent)"),("이름","name"),("세례","baptism"),("죄 사함","forgiveness of sins"),("성령","the Holy Spirit"),("선물","gift")]),
 ]),
 ("기도와 기쁨","Prayer & Joy",[
  ((52,5,16),[("항상","always"),("기뻐하라","rejoice (기뻐하다)")]),
  ((52,5,17),[("쉬지","resting (쉬다)"),("기도하라","pray (기도하다)")]),
  ((52,5,18),[("범사","all things"),("감사하라","give thanks (감사하다)"),("뜻","will")]),
  ((19,118,24),[("날","day"),("즐거워하고","being glad (즐거워하다)"),("기뻐하리로다","will rejoice (기뻐하다)")]),
  ((40,7,7),[("구하라","ask (구하다)"),("찾으라","seek (찾다)"),("문","door"),("두드리라","knock (두드리다)")]),
 ]),
 ("은혜","Grace",[
  ((49,2,8),[("은혜","grace"),("믿음","faith"),("구원","salvation"),("선물","gift")]),
  ((45,3,23),[("모든 사람","everyone"),("죄","sin"),("영광","glory")]),
  ((45,6,23),[("삯","wages"),("사망","death"),("은사","gift"),("영생","eternal life")]),
 ]),
]

def verse(tr, b, c, n):
    for line in open(f'{base}/{tr}/{tr}.{b}.{c}.txt', encoding='utf-8'):
        k, _, t = line.strip().partition(' ')
        if k == str(n): return t
    raise SystemExit(f'missing {tr} {b}.{c}.{n}')

def clean_kjv(t):
    t = re.sub(r'<[^>]*>\s*', '', t)          # psalm superscriptions
    t = re.sub(r'^[A-Z]+\.\s+', '', t)        # acrostic headers like "NUN."
    t = t.replace('[', '').replace(']', '')   # KJV italics markers
    return t.strip()

def esc(s): return s.replace('\\', '\\\\').replace('"', '\\"').replace('$', '\\$')

lines = []
for tko, ten, vs in themes:
    for (b, c, n), keys in vs:
        ko = verse('krv', b, c, n); en = clean_kjv(verse('kjv', b, c, n))
        for k, _ in keys:
            if k not in ko: raise SystemExit(f'key word {k!r} not in {b}.{c}.{n}: {ko}')
        kb, eb = books[b]
        kw = ', '.join(f'"{esc(k)}" to "{esc(m)}"' for k, m in keys)
        lines.append(f'        Verse("{kb} {c}:{n}", "{eb} {c}:{n}", "{tko}", "{ten}",\n'
                     f'            "{esc(ko)}",\n            "{esc(en)}",\n            listOf({kw})),')

open(out, 'w', encoding='utf-8').write('''package com.hangulpen.data

/**
 * Bible verses for reading, listening and handwriting practice.
 *
 * Korean: 개역한글 (Korean Revised Version, 1961), public domain.
 * English: King James Version, public domain.
 * Generated from the public-domain texts; do not edit verse wording by hand.
 * These are the built-in starter verses; any other passage can be added from the Bible browser.
 */
data class Verse(
    val refKo: String,
    val refEn: String,
    val themeKo: String,
    val themeEn: String,
    val korean: String,
    val english: String,
    val keyWords: List<Pair<String, String>>,
    /** True for passages the learner added from the Bible browser. */
    val userAdded: Boolean = false,
) {
    val id: String get() = refEn

    /** The verse split into writable words: Hangul syllables only (drops punctuation, brackets, digits). */
    val words: List<String>
        get() = korean.split(' ').map { w -> w.filter { it.code in 0xAC00..0xD7A3 } }.filter { it.isNotEmpty() }

    /** Meaning for a word of this verse, if it contains one of the key words. */
    fun glossFor(word: String): Pair<String, String>? =
        keyWords.filter { (k, _) -> ' ' !in k && word.contains(k) }.maxByOrNull { it.first.length }
}

object Verses {
    val all: List<Verse> = listOf(
''' + '\n'.join(lines) + '''
    )

    val themes: List<Pair<String, String>> = all.map { it.themeKo to it.themeEn }.distinct()

    fun byTheme(themeKo: String) = all.filter { it.themeKo == themeKo }
}
''')
print(len(lines), 'verses written')
