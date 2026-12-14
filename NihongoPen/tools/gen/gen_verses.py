import re, sys
base = sys.argv[1] + '/resources/bbltexts'
out = sys.argv[2]

books = {1:("創世記","Genesis"),5:("申命記","Deuteronomy"),44:("使徒行伝","Acts"),6:("ヨシュア記","Joshua"),19:("詩篇","Psalm"),20:("箴言","Proverbs"),
 23:("イザヤ書","Isaiah"),24:("エレミヤ書","Jeremiah"),40:("マタイによる福音書","Matthew"),43:("ヨハネによる福音書","John"),
 45:("ローマ人への手紙","Romans"),46:("コリント人への第一の手紙","1 Corinthians"),49:("エペソ人への手紙","Ephesians"),
 50:("ピリピ人への手紙","Philippians"),52:("テサロニケ人への第一の手紙","1 Thessalonians"),58:("ヘブル人への手紙","Hebrews"),62:("ヨハネの第一の手紙","1 John")}

# Key words: (word as it appears in the verse, "meaning — reading")
themes = [
 ("愛","Love",[
  ((43,3,16),[("神","God — かみ kami"),("世","the world — よ yo"),("愛して","loving (愛する あいする, to love)"),("ひとり子","only son — ひとりご"),("信じる","to believe — しんじる"),("永遠の命","eternal life — えいえんのいのち")]),
  ((62,4,8),[("愛","love — あい ai"),("神","God — かみ"),("知らない","doesn't know (知る しる, to know)")]),
  ((62,4,19),[("わたしたち","we, us"),("愛し合う","to love one another — あいしあう"),("まず","first")]),
  ((46,13,4),[("寛容","patient — かんよう"),("情深い","kind — なさけぶかい"),("ねたむ","to envy"),("高ぶらない","is not proud (高ぶる たかぶる)"),("誇らない","does not boast (誇る ほこる)")]),
  ((46,13,13),[("信仰","faith — しんこう"),("希望","hope — きぼう"),("愛","love — あい"),("三つ","three — みっつ")]),
  ((45,5,8),[("罪人","sinner — つみびと"),("キリスト","Christ"),("死んで","died (死ぬ しぬ, to die)"),("示された","showed (示す しめす)")]),
 ]),
 ("信仰と希望","Faith & Hope",[
  ((58,11,1),[("信仰","faith — しんこう"),("望んで","hoping (望む のぞむ)"),("確信","conviction — かくしん"),("事実","fact, reality — じじつ")]),
  ((20,3,5),[("心","heart — こころ"),("主","the LORD — しゅ"),("信頼","trust — しんらい"),("知識","knowledge — ちしき")]),
  ((20,3,6),[("道","way, path — みち"),("認めよ","acknowledge (認める みとめる)"),("まっすぐ","straight")]),
  ((24,29,11),[("計画","plan — けいかく"),("災","disaster — わざわい"),("平安","peace — へいあん"),("将来","the future — しょうらい"),("希望","hope — きぼう")]),
  ((45,8,28),[("計画","plan — けいかく"),("共に働いて","working together (共に働く ともにはたらく)"),("万事","all things — ばんじ"),("益","good, benefit — えき")]),
  ((50,4,13),[("強くして","making strong (強くする つよくする)"),("何事","anything — なにごと"),("できる","can, be able to")]),
  ((40,6,33),[("まず","first"),("神の国","the kingdom of God — かみのくに"),("義","righteousness — ぎ"),("求めなさい","seek (求める もとめる)")]),
 ]),
 ("慰めと勇気","Comfort & Courage",[
  ((19,23,1),[("主","the LORD — しゅ"),("牧者","shepherd — ぼくしゃ"),("乏しい","lacking — とぼしい")]),
  ((23,41,10),[("恐れて","fearing (恐れる おそれる)"),("共に","together, with — ともに"),("助け","help (助ける たすける)"),("右の手","right hand — みぎのて")]),
  ((6,1,9),[("強く","strong (強い つよい)"),("雄々しく","courageous (雄々しい おおしい)"),("恐れて","fearing (恐れる おそれる)"),("共に","together, with — ともに")]),
  ((40,11,28),[("重荷","heavy burden — おもに"),("苦労","toil, hardship — くろう"),("休ませて","give rest (休む やすむ, to rest)")]),
  ((19,46,1),[("避け所","refuge — さけどころ"),("力","strength — ちから"),("助け","help — たすけ")]),
  ((50,4,6),[("思い煩って","worrying (思い煩う おもいわずらう)"),("感謝","thanks — かんしゃ"),("祈","prayer — いのり"),("願い","request — ねがい")]),
 ]),
 ("み言葉と真理","Word & Truth",[
  ((1,1,1),[("はじめに","in the beginning"),("神","God — かみ"),("天と地","heaven and earth — てんとち"),("創造","creation — そうぞう")]),
  ((43,1,1),[("初めに","in the beginning — はじめに"),("言","the Word — ことば"),("共に","together, with — ともに")]),
  ((43,14,6),[("道","way — みち"),("真理","truth — しんり"),("命","life — いのち"),("父","father — ちち")]),
  ((19,119,105),[("み言葉","your word — みことば"),("足","foot — あし"),("ともしび","lamp"),("光","light — ひかり")]),
  ((43,11,35),[("イエス","Jesus"),("涙","tears — なみだ"),("流された","shed (流す ながす)")]),
  ((5,6,4),[("イスラエル","Israel"),("聞け","hear! (聞く きく)"),("主","the LORD — しゅ"),("唯一","the only one — ゆいいつ")]),
  ((44,2,38),[("ペテロ","Peter"),("悔い改めなさい","repent (悔い改める くいあらためる)"),("罪のゆるし","forgiveness of sins — つみのゆるし"),("名","name — な"),("バプテスマ","baptism"),("聖霊","the Holy Spirit — せいれい"),("賜物","gift — たまもの")]),
 ]),
 ("祈りと喜び","Prayer & Joy",[
  ((52,5,16),[("いつも","always"),("喜んで","rejoicing (喜ぶ よろこぶ)")]),
  ((52,5,17),[("絶えず","without ceasing — たえず"),("祈りなさい","pray (祈る いのる)")]),
  ((52,5,18),[("すべての事","all things — すべてのこと"),("感謝","thanks — かんしゃ"),("求めて","desiring (求める もとめる)")]),
  ((19,118,24),[("主","the LORD — しゅ"),("日","day — ひ"),("喜び楽しむ","rejoice and be glad — よろこびたのしむ")]),
  ((40,7,7),[("求めよ","ask (求める もとめる)"),("捜せ","seek (捜す さがす)"),("門","gate, door — もん"),("たたけ","knock (たたく)")]),
 ]),
 ("恵み","Grace",[
  ((49,2,8),[("救われた","were saved (救う すくう)"),("恵み","grace — めぐみ"),("信仰","faith — しんこう"),("賜物","gift — たまもの")]),
  ((45,3,23),[("すべての人","everyone — すべてのひと"),("罪","sin — つみ"),("栄光","glory — えいこう")]),
  ((45,6,23),[("報酬","wages — ほうしゅう"),("死","death — し"),("賜物","gift — たまもの"),("永遠のいのち","eternal life — えいえんのいのち")]),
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
for tja, ten, vs in themes:
    for (b, c, n), keys in vs:
        ja = verse('jc', b, c, n).replace('-', '―'); en = clean_kjv(verse('kjv', b, c, n))
        for k, _ in keys:
            if k not in ja: raise SystemExit(f'key word {k!r} not in {b}.{c}.{n}: {ja}')
        kb, eb = books[b]
        kw = ', '.join(f'"{esc(k)}" to "{esc(m)}"' for k, m in keys)
        lines.append(f'        Verse("{kb} {c}:{n}", "{eb} {c}:{n}", "{tja}", "{ten}",\n'
                     f'            "{esc(ja)}",\n            "{esc(en)}",\n            listOf({kw})),')

open(out, 'w', encoding='utf-8').write('''package com.nihongopen.data

/**
 * Bible verses for reading, listening and handwriting practice.
 *
 * Japanese: 口語訳 (Japanese Colloquial Bible, 1955), public domain.
 * English: King James Version, public domain.
 * Generated from the public-domain texts; do not edit verse wording by hand.
 * These are the built-in starter verses; any other passage can be added from the Bible browser.
 */
data class Verse(
    val refJa: String,
    val refEn: String,
    val themeJa: String,
    val themeEn: String,
    val japanese: String,
    val english: String,
    val keyWords: List<Pair<String, String>>,
    /** True for passages the learner added from the Bible browser. */
    val userAdded: Boolean = false,
    /** Set for verses that aren't Bible references (song sections); otherwise the id is [refEn]. */
    val customId: String? = null,
    /** Words read aloud differently from usual (a song's 聖霊 sung いぶき). */
    val sayAs: List<Pair<String, String>> = emptyList(),
) {
    /** [text] (from this verse) as it should be spoken. */
    fun spoken(text: String): String = sayAs.fold(text) { t, (w, r) -> t.replace(w, r) }

    val id: String get() = customId ?: refEn

    /** The verse split into short writable phrases (Japanese has no spaces; see [JaText]). */
    val words: List<String>
        get() = JaText.phrases(japanese)

    /** Meaning for a word of this verse, if it contains one of the key words. */
    fun glossFor(word: String): Pair<String, String>? =
        keyWords.filter { (k, _) -> word.contains(k) || (word.length >= 2 && k.contains(word)) }.maxByOrNull { it.first.length }
}

object Verses {
    val all: List<Verse> = listOf(
''' + '\n'.join(lines) + '''
    )

    val themes: List<Pair<String, String>> = all.map { it.themeJa to it.themeEn }.distinct()

    fun byTheme(themeJa: String) = all.filter { it.themeJa == themeJa }
}
''')
print(len(lines), 'verses written')
