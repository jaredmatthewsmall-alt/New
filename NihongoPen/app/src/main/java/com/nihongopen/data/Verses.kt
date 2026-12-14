package com.nihongopen.data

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
        Verse("ヨハネによる福音書 3:16", "John 3:16", "愛", "Love",
            "神はそのひとり子を賜わったほどに、この世を愛して下さった。それは御子を信じる者がひとりも滅びないで、永遠の命を得るためである。",
            "For God so loved the world, that he gave his only begotten Son, that whosoever believeth in him should not perish, but have everlasting life.",
            listOf("神" to "God — かみ kami", "世" to "the world — よ yo", "愛して" to "loving (愛する あいする, to love)", "ひとり子" to "only son — ひとりご", "信じる" to "to believe — しんじる", "永遠の命" to "eternal life — えいえんのいのち")),
        Verse("ヨハネの第一の手紙 4:8", "1 John 4:8", "愛", "Love",
            "愛さない者は、神を知らない。神は愛である。",
            "He that loveth not knoweth not God; for God is love.",
            listOf("愛" to "love — あい ai", "神" to "God — かみ", "知らない" to "doesn't know (知る しる, to know)")),
        Verse("ヨハネの第一の手紙 4:19", "1 John 4:19", "愛", "Love",
            "わたしたちが愛し合うのは、神がまずわたしたちを愛して下さったからである。",
            "We love him, because he first loved us.",
            listOf("わたしたち" to "we, us", "愛し合う" to "to love one another — あいしあう", "まず" to "first")),
        Verse("コリント人への第一の手紙 13:4", "1 Corinthians 13:4", "愛", "Love",
            "愛は寛容であり、愛は情深い。また、ねたむことをしない。愛は高ぶらない、誇らない、",
            "Charity suffereth long, and is kind; charity envieth not; charity vaunteth not itself, is not puffed up,",
            listOf("寛容" to "patient — かんよう", "情深い" to "kind — なさけぶかい", "ねたむ" to "to envy", "高ぶらない" to "is not proud (高ぶる たかぶる)", "誇らない" to "does not boast (誇る ほこる)")),
        Verse("コリント人への第一の手紙 13:13", "1 Corinthians 13:13", "愛", "Love",
            "このように、いつまでも存続するものは、信仰と希望と愛と、この三つである。このうちで最も大いなるものは、愛である。",
            "And now abideth faith, hope, charity, these three; but the greatest of these is charity.",
            listOf("信仰" to "faith — しんこう", "希望" to "hope — きぼう", "愛" to "love — あい", "三つ" to "three — みっつ")),
        Verse("ローマ人への手紙 5:8", "Romans 5:8", "愛", "Love",
            "しかし、まだ罪人であった時、わたしたちのためにキリストが死んで下さったことによって、神はわたしたちに対する愛を示されたのである。",
            "But God commendeth his love toward us, in that, while we were yet sinners, Christ died for us.",
            listOf("罪人" to "sinner — つみびと", "キリスト" to "Christ", "死んで" to "died (死ぬ しぬ, to die)", "示された" to "showed (示す しめす)")),
        Verse("ヘブル人への手紙 11:1", "Hebrews 11:1", "信仰と希望", "Faith & Hope",
            "さて、信仰とは、望んでいる事がらを確信し、まだ見ていない事実を確認することである。",
            "Now faith is the substance of things hoped for, the evidence of things not seen.",
            listOf("信仰" to "faith — しんこう", "望んで" to "hoping (望む のぞむ)", "確信" to "conviction — かくしん", "事実" to "fact, reality — じじつ")),
        Verse("箴言 3:5", "Proverbs 3:5", "信仰と希望", "Faith & Hope",
            "心をつくして主に信頼せよ、自分の知識にたよってはならない。",
            "Trust in the LORD with all thine heart; and lean not unto thine own understanding.",
            listOf("心" to "heart — こころ", "主" to "the LORD — しゅ", "信頼" to "trust — しんらい", "知識" to "knowledge — ちしき")),
        Verse("箴言 3:6", "Proverbs 3:6", "信仰と希望", "Faith & Hope",
            "すべての道で主を認めよ、そうすれば、主はあなたの道をまっすぐにされる。",
            "In all thy ways acknowledge him, and he shall direct thy paths.",
            listOf("道" to "way, path — みち", "認めよ" to "acknowledge (認める みとめる)", "まっすぐ" to "straight")),
        Verse("エレミヤ書 29:11", "Jeremiah 29:11", "信仰と希望", "Faith & Hope",
            "主は言われる、わたしがあなたがたに対していだいている計画はわたしが知っている。それは災を与えようというのではなく、平安を与えようとするものであり、あなたがたに将来を与え、希望を与えようとするものである。",
            "For I know the thoughts that I think toward you, saith the LORD, thoughts of peace, and not of evil, to give you an expected end.",
            listOf("計画" to "plan — けいかく", "災" to "disaster — わざわい", "平安" to "peace — へいあん", "将来" to "the future — しょうらい", "希望" to "hope — きぼう")),
        Verse("ローマ人への手紙 8:28", "Romans 8:28", "信仰と希望", "Faith & Hope",
            "神は、神を愛する者たち、すなわち、ご計画に従って召された者たちと共に働いて、万事を益となるようにして下さることを、わたしたちは知っている。",
            "And we know that all things work together for good to them that love God, to them who are the called according to his purpose.",
            listOf("計画" to "plan — けいかく", "共に働いて" to "working together (共に働く ともにはたらく)", "万事" to "all things — ばんじ", "益" to "good, benefit — えき")),
        Verse("ピリピ人への手紙 4:13", "Philippians 4:13", "信仰と希望", "Faith & Hope",
            "わたしを強くして下さるかたによって、何事でもすることができる。",
            "I can do all things through Christ which strengtheneth me.",
            listOf("強くして" to "making strong (強くする つよくする)", "何事" to "anything — なにごと", "できる" to "can, be able to")),
        Verse("マタイによる福音書 6:33", "Matthew 6:33", "信仰と希望", "Faith & Hope",
            "まず神の国と神の義とを求めなさい。そうすれば、これらのものは、すべて添えて与えられるであろう。",
            "But seek ye first the kingdom of God, and his righteousness; and all these things shall be added unto you.",
            listOf("まず" to "first", "神の国" to "the kingdom of God — かみのくに", "義" to "righteousness — ぎ", "求めなさい" to "seek (求める もとめる)")),
        Verse("詩篇 23:1", "Psalm 23:1", "慰めと勇気", "Comfort & Courage",
            "主はわたしの牧者であって、わたしには乏しいことがない。",
            "The LORD is my shepherd; I shall not want.",
            listOf("主" to "the LORD — しゅ", "牧者" to "shepherd — ぼくしゃ", "乏しい" to "lacking — とぼしい")),
        Verse("イザヤ書 41:10", "Isaiah 41:10", "慰めと勇気", "Comfort & Courage",
            "恐れてはならない、わたしはあなたと共にいる。驚いてはならない、わたしはあなたの神である。わたしはあなたを強くし、あなたを助け、わが勝利の右の手をもって、あなたをささえる。",
            "Fear thou not; for I am with thee: be not dismayed; for I am thy God: I will strengthen thee; yea, I will help thee; yea, I will uphold thee with the right hand of my righteousness.",
            listOf("恐れて" to "fearing (恐れる おそれる)", "共に" to "together, with — ともに", "助け" to "help (助ける たすける)", "右の手" to "right hand — みぎのて")),
        Verse("ヨシュア記 1:9", "Joshua 1:9", "慰めと勇気", "Comfort & Courage",
            "わたしはあなたに命じたではないか。強く、また雄々しくあれ。あなたがどこへ行くにも、あなたの神、主が共におられるゆえ、恐れてはならない、おののいてはならない」。",
            "Have not I commanded thee? Be strong and of a good courage; be not afraid, neither be thou dismayed: for the LORD thy God is with thee whithersoever thou goest.",
            listOf("強く" to "strong (強い つよい)", "雄々しく" to "courageous (雄々しい おおしい)", "恐れて" to "fearing (恐れる おそれる)", "共に" to "together, with — ともに")),
        Verse("マタイによる福音書 11:28", "Matthew 11:28", "慰めと勇気", "Comfort & Courage",
            "すべて重荷を負うて苦労している者は、わたしのもとにきなさい。あなたがたを休ませてあげよう。",
            "Come unto me, all ye that labour and are heavy laden, and I will give you rest.",
            listOf("重荷" to "heavy burden — おもに", "苦労" to "toil, hardship — くろう", "休ませて" to "give rest (休む やすむ, to rest)")),
        Verse("詩篇 46:1", "Psalm 46:1", "慰めと勇気", "Comfort & Courage",
            "神はわれらの避け所また力である。悩める時のいと近き助けである。",
            "God is our refuge and strength, a very present help in trouble.",
            listOf("避け所" to "refuge — さけどころ", "力" to "strength — ちから", "助け" to "help — たすけ")),
        Verse("ピリピ人への手紙 4:6", "Philippians 4:6", "慰めと勇気", "Comfort & Courage",
            "何事も思い煩ってはならない。ただ、事ごとに、感謝をもって祈と願いとをささげ、あなたがたの求めるところを神に申し上げるがよい。",
            "Be careful for nothing; but in every thing by prayer and supplication with thanksgiving let your requests be made known unto God.",
            listOf("思い煩って" to "worrying (思い煩う おもいわずらう)", "感謝" to "thanks — かんしゃ", "祈" to "prayer — いのり", "願い" to "request — ねがい")),
        Verse("創世記 1:1", "Genesis 1:1", "み言葉と真理", "Word & Truth",
            "はじめに神は天と地とを創造された。",
            "In the beginning God created the heaven and the earth.",
            listOf("はじめに" to "in the beginning", "神" to "God — かみ", "天と地" to "heaven and earth — てんとち", "創造" to "creation — そうぞう")),
        Verse("ヨハネによる福音書 1:1", "John 1:1", "み言葉と真理", "Word & Truth",
            "初めに言があった。言は神と共にあった。言は神であった。",
            "In the beginning was the Word, and the Word was with God, and the Word was God.",
            listOf("初めに" to "in the beginning — はじめに", "言" to "the Word — ことば", "共に" to "together, with — ともに")),
        Verse("ヨハネによる福音書 14:6", "John 14:6", "み言葉と真理", "Word & Truth",
            "イエスは彼に言われた、「わたしは道であり、真理であり、命である。だれでもわたしによらないでは、父のみもとに行くことはできない。",
            "Jesus saith unto him, I am the way, the truth, and the life: no man cometh unto the Father, but by me.",
            listOf("道" to "way — みち", "真理" to "truth — しんり", "命" to "life — いのち", "父" to "father — ちち")),
        Verse("詩篇 119:105", "Psalm 119:105", "み言葉と真理", "Word & Truth",
            "あなたのみ言葉はわが足のともしび、わが道の光です。",
            "Thy word is a lamp unto my feet, and a light unto my path.",
            listOf("み言葉" to "your word — みことば", "足" to "foot — あし", "ともしび" to "lamp", "光" to "light — ひかり")),
        Verse("ヨハネによる福音書 11:35", "John 11:35", "み言葉と真理", "Word & Truth",
            "イエスは涙を流された。",
            "Jesus wept.",
            listOf("イエス" to "Jesus", "涙" to "tears — なみだ", "流された" to "shed (流す ながす)")),
        Verse("申命記 6:4", "Deuteronomy 6:4", "み言葉と真理", "Word & Truth",
            "イスラエルよ聞け。われわれの神、主は唯一の主である。",
            "Hear, O Israel: The LORD our God is one LORD:",
            listOf("イスラエル" to "Israel", "聞け" to "hear! (聞く きく)", "主" to "the LORD — しゅ", "唯一" to "the only one — ゆいいつ")),
        Verse("使徒行伝 2:38", "Acts 2:38", "み言葉と真理", "Word & Truth",
            "すると、ペテロが答えた、「悔い改めなさい。そして、あなたがたひとりびとりが罪のゆるしを得るために、イエス・キリストの名によって、バプテスマを受けなさい。そうすれば、あなたがたは聖霊の賜物を受けるであろう。",
            "Then Peter said unto them, Repent, and be baptized every one of you in the name of Jesus Christ for the remission of sins, and ye shall receive the gift of the Holy Ghost.",
            listOf("ペテロ" to "Peter", "悔い改めなさい" to "repent (悔い改める くいあらためる)", "罪のゆるし" to "forgiveness of sins — つみのゆるし", "名" to "name — な", "バプテスマ" to "baptism", "聖霊" to "the Holy Spirit — せいれい", "賜物" to "gift — たまもの")),
        Verse("テサロニケ人への第一の手紙 5:16", "1 Thessalonians 5:16", "祈りと喜び", "Prayer & Joy",
            "いつも喜んでいなさい。",
            "Rejoice evermore.",
            listOf("いつも" to "always", "喜んで" to "rejoicing (喜ぶ よろこぶ)")),
        Verse("テサロニケ人への第一の手紙 5:17", "1 Thessalonians 5:17", "祈りと喜び", "Prayer & Joy",
            "絶えず祈りなさい。",
            "Pray without ceasing.",
            listOf("絶えず" to "without ceasing — たえず", "祈りなさい" to "pray (祈る いのる)")),
        Verse("テサロニケ人への第一の手紙 5:18", "1 Thessalonians 5:18", "祈りと喜び", "Prayer & Joy",
            "すべての事について、感謝しなさい。これが、キリスト・イエスにあって、神があなたがたに求めておられることである。",
            "In every thing give thanks: for this is the will of God in Christ Jesus concerning you.",
            listOf("すべての事" to "all things — すべてのこと", "感謝" to "thanks — かんしゃ", "求めて" to "desiring (求める もとめる)")),
        Verse("詩篇 118:24", "Psalm 118:24", "祈りと喜び", "Prayer & Joy",
            "これは主が設けられた日であって、われらはこの日に喜び楽しむであろう。",
            "This is the day which the LORD hath made; we will rejoice and be glad in it.",
            listOf("主" to "the LORD — しゅ", "日" to "day — ひ", "喜び楽しむ" to "rejoice and be glad — よろこびたのしむ")),
        Verse("マタイによる福音書 7:7", "Matthew 7:7", "祈りと喜び", "Prayer & Joy",
            "求めよ、そうすれば、与えられるであろう。捜せ、そうすれば、見いだすであろう。門をたたけ、そうすれば、あけてもらえるであろう。",
            "Ask, and it shall be given you; seek, and ye shall find; knock, and it shall be opened unto you:",
            listOf("求めよ" to "ask (求める もとめる)", "捜せ" to "seek (捜す さがす)", "門" to "gate, door — もん", "たたけ" to "knock (たたく)")),
        Verse("エペソ人への手紙 2:8", "Ephesians 2:8", "恵み", "Grace",
            "あなたがたの救われたのは、実に、恵みにより、信仰によるのである。それは、あなたがた自身から出たものではなく、神の賜物である。",
            "For by grace are ye saved through faith; and that not of yourselves: it is the gift of God:",
            listOf("救われた" to "were saved (救う すくう)", "恵み" to "grace — めぐみ", "信仰" to "faith — しんこう", "賜物" to "gift — たまもの")),
        Verse("ローマ人への手紙 3:23", "Romans 3:23", "恵み", "Grace",
            "すなわち、すべての人は罪を犯したため、神の栄光を受けられなくなっており、",
            "For all have sinned, and come short of the glory of God;",
            listOf("すべての人" to "everyone — すべてのひと", "罪" to "sin — つみ", "栄光" to "glory — えいこう")),
        Verse("ローマ人への手紙 6:23", "Romans 6:23", "恵み", "Grace",
            "罪の支払う報酬は死である。しかし神の賜物は、わたしたちの主キリスト・イエスにおける永遠のいのちである。",
            "For the wages of sin is death; but the gift of God is eternal life through Jesus Christ our Lord.",
            listOf("報酬" to "wages — ほうしゅう", "死" to "death — し", "賜物" to "gift — たまもの", "永遠のいのち" to "eternal life — えいえんのいのち")),
    )

    val themes: List<Pair<String, String>> = all.map { it.themeJa to it.themeEn }.distinct()

    fun byTheme(themeJa: String) = all.filter { it.themeJa == themeJa }
}
