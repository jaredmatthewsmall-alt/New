package com.nihongopen.data

enum class KanaScript(val title: String, val native: String) {
    HIRAGANA("Hiragana", "ひらがな"),
    KATAKANA("Katakana", "カタカナ"),
}

enum class KanaGroup(val title: String, val description: String) {
    BASIC("Basic kana (gojūon)", "The 46 core characters, in the order of the 50-sound table"),
    VOICED("Dakuten ゛ and handakuten ゜", "Two little marks turn k→g, s→z, t→d, h→b, and ゜ turns h→p"),
    SMALL("Small kana and marks", "Small ゃ ゅ ょ make combinations; small っ doubles the next consonant"),
    COMBO("Combinations (yōon)", "A kana ending in -i plus a small ゃ, ゅ or ょ"),
}

data class KanaInfo(
    val char: String,
    val romaji: String,
    val script: KanaScript,
    val group: KanaGroup,
    val example: String = "",       // Example word written with this kana
    val exampleRoman: String = "",
    val exampleMeaning: String = "",
    val tip: String = "",
    /** The kanji this kana was simplified from, if known. */
    val origin: String = "",
) {
    /** The same sound in the other script (あ ↔ ア). */
    val counterpart: String get() = Kana.convert(char, if (script == KanaScript.HIRAGANA) KanaScript.KATAKANA else KanaScript.HIRAGANA)
}

object Kana {

    private fun h(c: String, r: String, g: KanaGroup, ex: String = "", exR: String = "", exM: String = "", tip: String = "", origin: String = "") =
        KanaInfo(c, r, KanaScript.HIRAGANA, g, ex, exR, exM, tip, origin)

    private fun k(c: String, r: String, g: KanaGroup, ex: String = "", exR: String = "", exM: String = "", tip: String = "", origin: String = "") =
        KanaInfo(c, r, KanaScript.KATAKANA, g, ex, exR, exM, tip, origin)

    private val B = KanaGroup.BASIC
    private val V = KanaGroup.VOICED
    private val S = KanaGroup.SMALL

    val hiragana: List<KanaInfo> = listOf(
        h("あ", "a", B, "あめ", "ame", "rain", "As in 'father'.", "安"),
        h("い", "i", B, "いぬ", "inu", "dog", "As in 'see'. Two short strokes, the left one longer.", "以"),
        h("う", "u", B, "うみ", "umi", "sea", "Lips relaxed, not rounded.", "宇"),
        h("え", "e", B, "えき", "eki", "station", "As in 'get'.", "衣"),
        h("お", "o", B, "おちゃ", "ocha", "tea", "As in 'go', but short. Compare あ: お has a dot at the right.", "於"),
        h("か", "ka", B, "かさ", "kasa", "umbrella", "", "加"),
        h("き", "ki", B, "き", "ki", "tree", "Often handwritten with the bottom stroke split in two (4 strokes) — both are fine.", "幾"),
        h("く", "ku", B, "くち", "kuchi", "mouth", "One stroke, like a beak opening to the left.", "久"),
        h("け", "ke", B, "けむり", "kemuri", "smoke", "", "計"),
        h("こ", "ko", B, "こども", "kodomo", "child", "Two strokes; don't confuse with い (side by side).", "己"),
        h("さ", "sa", B, "さかな", "sakana", "fish", "Mirror image of ち. The last stroke may be joined (2 strokes) in print.", "左"),
        h("し", "shi", B, "しお", "shio", "salt", "Pronounced 'shi', not 'si'.", "之"),
        h("す", "su", B, "すし", "sushi", "sushi", "The 'u' is often almost silent: す → 's'.", "寸"),
        h("せ", "se", B, "せかい", "sekai", "world", "", "世"),
        h("そ", "so", B, "そら", "sora", "sky", "Written in one zig-zag stroke (or two, with the top separate).", "曽"),
        h("た", "ta", B, "たまご", "tamago", "egg", "", "太"),
        h("ち", "chi", B, "ちず", "chizu", "map", "Pronounced 'chi'. Mirror image of さ.", "知"),
        h("つ", "tsu", B, "つくえ", "tsukue", "desk", "Pronounced 'tsu', like the end of 'cats'.", "川"),
        h("て", "te", B, "て", "te", "hand", "", "天"),
        h("と", "to", B, "とり", "tori", "bird", "", "止"),
        h("な", "na", B, "なつ", "natsu", "summer", "", "奈"),
        h("に", "ni", B, "にく", "niku", "meat", "", "仁"),
        h("ぬ", "nu", B, "ぬいぐるみ", "nuigurumi", "stuffed toy", "Like め, but with a loop at the end.", "奴"),
        h("ね", "ne", B, "ねこ", "neko", "cat", "Ends in a loop. Compare れ (kick out) and わ (curve).", "祢"),
        h("の", "no", B, "のり", "nori", "seaweed", "One stroke, also used as the particle 'of'.", "乃"),
        h("は", "ha", B, "はな", "hana", "flower", "As the topic particle it is read 'wa'.", "波"),
        h("ひ", "hi", B, "ひと", "hito", "person", "", "比"),
        h("ふ", "fu", B, "ふゆ", "fuyu", "winter", "A soft sound between 'f' and 'h'.", "不"),
        h("へ", "he", B, "へや", "heya", "room", "As the direction particle it is read 'e'. Almost the same as katakana ヘ.", "部"),
        h("ほ", "ho", B, "ほし", "hoshi", "star", "Like は with an extra line on top.", "保"),
        h("ま", "ma", B, "まど", "mado", "window", "", "末"),
        h("み", "mi", B, "みず", "mizu", "water", "", "美"),
        h("む", "mu", B, "むし", "mushi", "insect", "", "武"),
        h("め", "me", B, "め", "me", "eye", "Like ぬ, without the loop.", "女"),
        h("も", "mo", B, "もり", "mori", "forest", "", "毛"),
        h("や", "ya", B, "やま", "yama", "mountain", "", "也"),
        h("ゆ", "yu", B, "ゆき", "yuki", "snow", "", "由"),
        h("よ", "yo", B, "よる", "yoru", "night", "", "与"),
        h("ら", "ra", B, "らいねん", "rainen", "next year", "Japanese r is a light tap, between r, l and d.", "良"),
        h("り", "ri", B, "りんご", "ringo", "apple", "Two strokes (sometimes joined into one).", "利"),
        h("る", "ru", B, "るす", "rusu", "not at home", "Ends in a loop; ろ does not.", "留"),
        h("れ", "re", B, "れきし", "rekishi", "history", "Ends with a kick out to the right.", "礼"),
        h("ろ", "ro", B, "ろうそく", "rōsoku", "candle", "Like る without the loop.", "呂"),
        h("わ", "wa", B, "わたし", "watashi", "I, me", "Ends in a curve. Compare ね and れ.", "和"),
        h("を", "o", B, "ほんをよむ", "hon o yomu", "read a book", "Only used as the object particle; pronounced 'o'.", "遠"),
        h("ん", "n", B, "ほん", "hon", "book", "The only kana that is just a consonant.", "无"),
        // voiced
        h("が", "ga", V, "がっこう", "gakkō", "school"), h("ぎ", "gi", V, "ぎんこう", "ginkō", "bank"),
        h("ぐ", "gu", V, "ぐあい", "guai", "condition, health"), h("げ", "ge", V, "げんき", "genki", "healthy, well"),
        h("ご", "go", V, "ごはん", "gohan", "rice, meal"),
        h("ざ", "za", V, "ざっし", "zasshi", "magazine"), h("じ", "ji", V, "じかん", "jikan", "time"),
        h("ず", "zu", V, "ちず", "chizu", "map"), h("ぜ", "ze", V, "ぜんぶ", "zenbu", "all"),
        h("ぞ", "zo", V, "かぞく", "kazoku", "family"),
        h("だ", "da", V, "だいがく", "daigaku", "university"),
        h("ぢ", "ji", V, "はなぢ", "hanaji", "nosebleed", "Rare: sounds like じ; used when ち is voiced (はな + ち)."),
        h("づ", "zu", V, "つづく", "tsuzuku", "to continue", "Rare: sounds like ず; used when つ is voiced (つ + つく)."),
        h("で", "de", V, "でんしゃ", "densha", "train"), h("ど", "do", V, "どこ", "doko", "where"),
        h("ば", "ba", V, "ばんごはん", "bangohan", "dinner"), h("び", "bi", V, "びょういん", "byōin", "hospital"),
        h("ぶ", "bu", V, "ぶどう", "budō", "grapes"), h("べ", "be", V, "べんきょう", "benkyō", "study"),
        h("ぼ", "bo", V, "ぼうし", "bōshi", "hat"),
        h("ぱ", "pa", V, "かんぱい", "kanpai", "cheers!", "The little circle ゜ (handakuten) only goes on the h-row."),
        h("ぴ", "pi", V, "えんぴつ", "enpitsu", "pencil"), h("ぷ", "pu", V, "てんぷら", "tenpura", "tempura"),
        h("ぺ", "pe", V, "ぺらぺら", "perapera", "fluent"), h("ぽ", "po", V, "さんぽ", "sanpo", "a walk"),
        // small kana
        h("っ", "(pause)", S, "きって", "kitte", "stamp", "Small っ doubles the next consonant: きて (kite) vs きって (kitte)."),
        h("ゃ", "ya", S, "おちゃ", "ocha", "tea", "Small ゃ joins the kana before it: ち + ゃ = ちゃ (cha)."),
        h("ゅ", "yu", S, "きゅう", "kyū", "nine", "Small ゅ joins the kana before it: き + ゅ = きゅ (kyu)."),
        h("ょ", "yo", S, "きょう", "kyō", "today", "Small ょ joins the kana before it: き + ょ = きょ (kyo)."),
    )

    val katakana: List<KanaInfo> = listOf(
        k("ア", "a", B, "アイス", "aisu", "ice cream", "Katakana is for foreign words, names and emphasis.", "阿"),
        k("イ", "i", B, "インク", "inku", "ink", "", "伊"),
        k("ウ", "u", B, "ウール", "ūru", "wool", "", "宇"),
        k("エ", "e", B, "エアコン", "eakon", "air conditioner", "Looks like the kanji 工 (craft), but smaller.", "江"),
        k("オ", "o", B, "オレンジ", "orenji", "orange", "", "於"),
        k("カ", "ka", B, "カメラ", "kamera", "camera", "Looks like the kanji 力 (power).", "加"),
        k("キ", "ki", B, "キロ", "kiro", "kilo", "", "幾"),
        k("ク", "ku", B, "クラス", "kurasu", "class", "Compare ワ (the first stroke of ワ is straight down).", "久"),
        k("ケ", "ke", B, "ケーキ", "kēki", "cake", "", "介"),
        k("コ", "ko", B, "コーヒー", "kōhī", "coffee", "", "己"),
        k("サ", "sa", B, "サラダ", "sarada", "salad", "", "散"),
        k("シ", "shi", B, "シャツ", "shatsu", "shirt", "シ vs ツ: the dots of シ are stacked on the left and its last stroke sweeps UP from the bottom.", "之"),
        k("ス", "su", B, "スープ", "sūpu", "soup", "", "須"),
        k("セ", "se", B, "セーター", "sētā", "sweater", "", "世"),
        k("ソ", "so", B, "ソファ", "sofa", "sofa", "ソ vs ン: the long stroke of ソ falls DOWN from the top.", "曽"),
        k("タ", "ta", B, "タクシー", "takushī", "taxi", "Like ク with an extra stroke; also looks like the kanji 夕 (evening).", "多"),
        k("チ", "chi", B, "チーズ", "chīzu", "cheese", "", "千"),
        k("ツ", "tsu", B, "ツアー", "tsuā", "tour", "ツ vs シ: the dots of ツ sit along the top and its last stroke falls DOWN.", "川"),
        k("テ", "te", B, "テレビ", "terebi", "TV", "", "天"),
        k("ト", "to", B, "トマト", "tomato", "tomato", "", "止"),
        k("ナ", "na", B, "ナイフ", "naifu", "knife", "", "奈"),
        k("ニ", "ni", B, "ニュース", "nyūsu", "news", "Same shape as the kanji 二 (two).", "仁"),
        k("ヌ", "nu", B, "ヌードル", "nūdoru", "noodles", "", "奴"),
        k("ネ", "ne", B, "ネクタイ", "nekutai", "necktie", "", "祢"),
        k("ノ", "no", B, "ノート", "nōto", "notebook", "A single falling stroke.", "乃"),
        k("ハ", "ha", B, "ハンバーガー", "hanbāgā", "hamburger", "Same shape as the kanji 八 (eight).", "八"),
        k("ヒ", "hi", B, "ヒーター", "hītā", "heater", "", "比"),
        k("フ", "fu", B, "フォーク", "fōku", "fork", "", "不"),
        k("ヘ", "he", B, "ヘリコプター", "herikoputā", "helicopter", "Almost identical to hiragana へ.", "部"),
        k("ホ", "ho", B, "ホテル", "hoteru", "hotel", "", "保"),
        k("マ", "ma", B, "マスク", "masuku", "mask", "", "末"),
        k("ミ", "mi", B, "ミルク", "miruku", "milk", "Three slanted strokes.", "三"),
        k("ム", "mu", B, "ムード", "mūdo", "mood", "", "牟"),
        k("メ", "me", B, "メール", "mēru", "email", "", "女"),
        k("モ", "mo", B, "モデル", "moderu", "model", "", "毛"),
        k("ヤ", "ya", B, "ヤード", "yādo", "yard", "", "也"),
        k("ユ", "yu", B, "ユーモア", "yūmoa", "humor", "", "由"),
        k("ヨ", "yo", B, "ヨット", "yotto", "yacht", "", "与"),
        k("ラ", "ra", B, "ラジオ", "rajio", "radio", "", "良"),
        k("リ", "ri", B, "リボン", "ribon", "ribbon", "", "利"),
        k("ル", "ru", B, "ルール", "rūru", "rule", "", "流"),
        k("レ", "re", B, "レモン", "remon", "lemon", "", "礼"),
        k("ロ", "ro", B, "ロボット", "robotto", "robot", "Looks like the kanji 口 (mouth), but smaller.", "呂"),
        k("ワ", "wa", B, "ワイン", "wain", "wine", "", "和"),
        k("ヲ", "o", B, "", "", "", "Very rare: the object particle を, in all-katakana text.", "乎"),
        k("ン", "n", B, "パン", "pan", "bread", "ン vs ソ: the long stroke of ン sweeps UP from the bottom."),
        // voiced
        k("ガ", "ga", V, "ガム", "gamu", "chewing gum"), k("ギ", "gi", V, "ギター", "gitā", "guitar"),
        k("グ", "gu", V, "グラス", "gurasu", "glass"), k("ゲ", "ge", V, "ゲーム", "gēmu", "game"),
        k("ゴ", "go", V, "ゴルフ", "gorufu", "golf"),
        k("ザ", "za", V, "ピザ", "piza", "pizza"), k("ジ", "ji", V, "ジュース", "jūsu", "juice"),
        k("ズ", "zu", V, "チーズ", "chīzu", "cheese"), k("ゼ", "ze", V, "ゼロ", "zero", "zero"),
        k("ゾ", "zo", V, "ゾーン", "zōn", "zone"),
        k("ダ", "da", V, "ダンス", "dansu", "dance"),
        k("ヂ", "ji", V, tip = "Very rare in katakana; ジ is used instead."),
        k("ヅ", "zu", V, tip = "Very rare in katakana; ズ is used instead."),
        k("デ", "de", V, "デパート", "depāto", "department store"), k("ド", "do", V, "ドア", "doa", "door"),
        k("バ", "ba", V, "バス", "basu", "bus"), k("ビ", "bi", V, "ビール", "bīru", "beer"),
        k("ブ", "bu", V, "ブーツ", "būtsu", "boots"), k("ベ", "be", V, "ベッド", "beddo", "bed"),
        k("ボ", "bo", V, "ボール", "bōru", "ball"),
        k("パ", "pa", V, "パン", "pan", "bread"), k("ピ", "pi", V, "ピアノ", "piano", "piano"),
        k("プ", "pu", V, "プール", "pūru", "swimming pool"), k("ペ", "pe", V, "ペン", "pen", "pen"),
        k("ポ", "po", V, "ポスト", "posuto", "mailbox"),
        k("ヴ", "vu", V, "ヴァイオリン", "vaiorin", "violin", "Only for the 'v' sound of foreign words; バイオリン is also common."),
        // small kana and marks
        k("ッ", "(pause)", S, "ベッド", "beddo", "bed", "Small ッ doubles the next consonant."),
        k("ャ", "ya", S, "シャツ", "shatsu", "shirt", "Small ャ joins the kana before it: シ + ャ = シャ (sha)."),
        k("ュ", "yu", S, "ジュース", "jūsu", "juice", "Small ュ joins the kana before it: ジ + ュ = ジュ (ju)."),
        k("ョ", "yo", S, "ショップ", "shoppu", "shop", "Small ョ joins the kana before it: シ + ョ = ショ (sho)."),
        k("ー", "(long)", S, "コーヒー", "kōhī", "coffee", "The long-vowel bar makes the vowel before it twice as long. Written vertically in vertical text."),
    )

    private val yoonBases = listOf("き", "し", "ち", "に", "ひ", "み", "り", "ぎ", "じ", "び", "ぴ")

    private val roma: Map<String, String> = buildMap {
        val rows = listOf(
            "あいうえお" to listOf("a", "i", "u", "e", "o"),
            "かきくけこ" to listOf("ka", "ki", "ku", "ke", "ko"),
            "さしすせそ" to listOf("sa", "shi", "su", "se", "so"),
            "たちつてと" to listOf("ta", "chi", "tsu", "te", "to"),
            "なにぬねの" to listOf("na", "ni", "nu", "ne", "no"),
            "はひふへほ" to listOf("ha", "hi", "fu", "he", "ho"),
            "まみむめも" to listOf("ma", "mi", "mu", "me", "mo"),
            "やゆよ" to listOf("ya", "yu", "yo"),
            "らりるれろ" to listOf("ra", "ri", "ru", "re", "ro"),
            "わゐゑをん" to listOf("wa", "i", "e", "o", "n"),
            "がぎぐげご" to listOf("ga", "gi", "gu", "ge", "go"),
            "ざじずぜぞ" to listOf("za", "ji", "zu", "ze", "zo"),
            "だぢづでど" to listOf("da", "ji", "zu", "de", "do"),
            "ばびぶべぼ" to listOf("ba", "bi", "bu", "be", "bo"),
            "ぱぴぷぺぽ" to listOf("pa", "pi", "pu", "pe", "po"),
            "ぁぃぅぇぉ" to listOf("a", "i", "u", "e", "o"),
            "ゃゅょゎ" to listOf("ya", "yu", "yo", "wa"),
        )
        for ((chars, rs) in rows) chars.forEachIndexed { i, c -> put(c.toString(), rs[i]) }
        put("ゔ", "vu")
        // yōon
        for (b in yoonBases) {
            val base = getValue(b)
            val stem = when (b) { "し" -> "sh"; "ち" -> "ch"; "じ" -> "j"; else -> base.dropLast(1) + "y" }
            put(b + "ゃ", stem + "a"); put(b + "ゅ", stem + "u"); put(b + "ょ", stem + "o")
        }
        put("ぢゃ", "ja"); put("ぢゅ", "ju"); put("ぢょ", "jo")
        // extended combinations used for foreign words (written in katakana)
        put("ふぁ", "fa"); put("ふぃ", "fi"); put("ふぇ", "fe"); put("ふぉ", "fo")
        put("てぃ", "ti"); put("でぃ", "di"); put("とぅ", "tu"); put("どぅ", "du")
        put("うぃ", "wi"); put("うぇ", "we"); put("うぉ", "wo")
        put("ゔぁ", "va"); put("ゔぃ", "vi"); put("ゔぇ", "ve"); put("ゔぉ", "vo")
        put("しぇ", "she"); put("じぇ", "je"); put("ちぇ", "che")
    }

    private val macron = mapOf('a' to 'ā', 'i' to 'ī', 'u' to 'ū', 'e' to 'ē', 'o' to 'ō')

    private fun combos(script: KanaScript): List<KanaInfo> = yoonBases.flatMap { b ->
        listOf("ゃ", "ゅ", "ょ").map { s ->
            val text = convert(b + s, script)
            KanaInfo(text, romaji(text), script, KanaGroup.COMBO)
        }
    }

    val hiraganaCombos: List<KanaInfo> = combos(KanaScript.HIRAGANA)
    val katakanaCombos: List<KanaInfo> = combos(KanaScript.KATAKANA)

    val all: List<KanaInfo> = hiragana + hiraganaCombos + katakana + katakanaCombos

    /** Single characters a learner writes and gets credit for (no combinations). */
    val singles: List<KanaInfo> = hiragana + katakana

    fun of(script: KanaScript) = all.filter { it.script == script }
    fun byGroup(script: KanaScript, group: KanaGroup) = all.filter { it.script == script && it.group == group }
    fun find(char: String) = all.firstOrNull { it.char == char }

    // ---- script conversion ----------------------------------------------------------------

    fun isHiragana(c: Char) = c in 'ぁ'..'ゖ' || c == 'ゝ' || c == 'ゞ'
    fun isKatakana(c: Char) = c in 'ァ'..'ヺ' || c == 'ー' || c == 'ヽ' || c == 'ヾ'
    fun isKana(c: Char) = isHiragana(c) || isKatakana(c)
    fun isKanji(c: Char) = c in '一'..'鿿' || c in '㐀'..'䶿' || c == '々'

    /** Hiragana ↔ katakana (ー and kanji are left as they are). */
    fun convert(text: String, to: KanaScript): String = buildString {
        for (c in text) append(
            when {
                to == KanaScript.KATAKANA && c in 'ぁ'..'ゖ' -> c + 0x60
                to == KanaScript.HIRAGANA && c in 'ァ'..'ヶ' -> c - 0x60
                else -> c
            },
        )
    }

    // ---- romaji (Hepburn) -----------------------------------------------------------------


    /** Hepburn romanization of kana text. Kanji and other characters pass through unchanged. */
    fun romaji(text: String): String {
        val s = convert(text, KanaScript.HIRAGANA)
        val out = StringBuilder()
        var i = 0
        var double = false
        var afterN = false
        while (i < s.length) {
            val c = s[i]
            if (c == 'っ') { double = true; afterN = false; i++; continue }
            if (c == 'ー') {
                val last = out.lastOrNull()
                if (last != null && last in macron) out.setCharAt(out.lastIndex, macron.getValue(last)) else out.append('-')
                afterN = false; i++; continue
            }
            val two = if (i + 1 < s.length) s.substring(i, i + 2) else null
            val piece: String
            if (two != null && roma.containsKey(two)) { piece = roma.getValue(two); i += 2 }
            else if (roma.containsKey(c.toString())) { piece = roma.getValue(c.toString()); i++ }
            else { double = false; afterN = false; out.append(c); i++; continue }
            if (double) { out.append(if (piece.startsWith("ch")) 't' else piece[0]); double = false }
            // ん before a vowel or y is written n' (kin'en vs kinen)
            if (afterN && piece[0] in "aiueoy") out.append('\'')
            afterN = c == 'ん'
            out.append(piece)
        }
        if (double) out.append('-')
        return out.toString()
    }

    // ---- the 50-sound table, used by the kana builder ---------------------------------------

    /** Consonant rows of the gojūon table: label + hiragana for a, i, u, e, o (null = no kana). */
    data class Row(val label: String, val kana: List<String?>, val voiced: String? = null, val semiVoiced: String? = null)

    val rows: List<Row> = listOf(
        Row("–", listOf("あ", "い", "う", "え", "お")),
        Row("k", listOf("か", "き", "く", "け", "こ"), voiced = "g"),
        Row("s", listOf("さ", "し", "す", "せ", "そ"), voiced = "z"),
        Row("t", listOf("た", "ち", "つ", "て", "と"), voiced = "d"),
        Row("n", listOf("な", "に", "ぬ", "ね", "の")),
        Row("h", listOf("は", "ひ", "ふ", "へ", "ほ"), voiced = "b", semiVoiced = "p"),
        Row("m", listOf("ま", "み", "む", "め", "も")),
        Row("y", listOf("や", null, "ゆ", null, "よ")),
        Row("r", listOf("ら", "り", "る", "れ", "ろ")),
        Row("w", listOf("わ", null, null, null, "を")),
    )

    val vowels = listOf("a", "i", "u", "e", "o")

    /** Add ゛ (dakuten) or ゜ (handakuten) to a kana; null if that kana can't take the mark. */
    fun withMark(kana: String, mark: Mark): String? {
        if (mark == Mark.NONE) return kana
        val c = kana.singleOrNull() ?: return null
        val h = convert(c.toString(), KanaScript.HIRAGANA)[0]
        val out = when (mark) {
            Mark.DAKUTEN -> when {
                h in "かきくけこさしすせそたちつてと" -> h + 1
                h in "はひふへほ" -> h + 1
                h == 'う' -> 'ゔ'
                else -> return null
            }
            Mark.HANDAKUTEN -> if (h in "はひふへほ") h + 2 else return null
            Mark.NONE -> h
        }
        return if (Kana.isKatakana(c)) convert(out.toString(), KanaScript.KATAKANA) else out.toString()
    }

    enum class Mark(val label: String) { NONE("none"), DAKUTEN("゛ dakuten"), HANDAKUTEN("゜ handakuten") }

    /** Kana ending in -i can combine with a small ゃ/ゅ/ょ. */
    fun combine(kana: String, small: String): String? {
        val h = convert(kana, KanaScript.HIRAGANA)
        if (h !in yoonBases && h != "ぢ") return null
        val text = h + small
        return if (kana.any { isKatakana(it) }) convert(text, KanaScript.KATAKANA) else text
    }
}
