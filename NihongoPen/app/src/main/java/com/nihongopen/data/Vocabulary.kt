package com.nihongopen.data

/**
 * A vocabulary word. [japanese] is the usual written form (with kanji where they're normally used),
 * [kana] its reading. Words normally written only in kana have japanese == kana.
 */
data class Word(val japanese: String, val kana: String, val roman: String, val english: String, val category: String) {
    val id: String get() = "$category:$japanese"
    val hasKanji: Boolean get() = japanese.any { Kana.isKanji(it) }
    /** The form to write: kanji (if the word has any and [kanji] is on) or kana. */
    fun written(kanji: Boolean): String = if (kanji && hasKanji) japanese else kana
}

object Vocabulary {

    /** "日本|にほん" → kanji form + reading; a bare kana word is its own reading. */
    private fun cat(name: String, vararg w: Pair<String, String>) = w.map { (jp, en) ->
        val (written, reading) = if ('|' in jp) jp.split('|').let { it[0] to it[1] } else jp to jp
        Word(written, reading, Kana.romaji(reading), en, name)
    }

    val words: List<Word> = listOf(
        cat(
            "Greetings",
            "こんにちは" to "hello, good afternoon",
            "おはようございます" to "good morning",
            "こんばんは" to "good evening",
            "ありがとう" to "thank you",
            "すみません" to "excuse me, sorry",
            "ごめんなさい" to "I'm sorry",
            "はい" to "yes",
            "いいえ" to "no",
            "さようなら" to "goodbye",
            "おやすみなさい" to "good night",
            "いただきます" to "(said before eating)",
            "ごちそうさま" to "(said after eating) thanks for the meal",
            "お願いします|おねがいします" to "please",
            "大丈夫|だいじょうぶ" to "it's okay, all right",
        ),
        cat(
            "Numbers",
            "一|いち" to "one",
            "二|に" to "two",
            "三|さん" to "three",
            "四|よん" to "four",
            "五|ご" to "five",
            "六|ろく" to "six",
            "七|なな" to "seven",
            "八|はち" to "eight",
            "九|きゅう" to "nine",
            "十|じゅう" to "ten",
            "百|ひゃく" to "hundred",
            "千|せん" to "thousand",
            "万|まん" to "ten thousand",
            "円|えん" to "yen",
        ),
        cat(
            "People & Family",
            "人|ひと" to "person",
            "私|わたし" to "I, me",
            "友達|ともだち" to "friend",
            "先生|せんせい" to "teacher",
            "学生|がくせい" to "student",
            "家族|かぞく" to "family",
            "父|ちち" to "(my) father",
            "母|はは" to "(my) mother",
            "子供|こども" to "child",
            "男|おとこ" to "man",
            "女|おんな" to "woman",
            "名前|なまえ" to "name",
        ),
        cat(
            "Food & Drink",
            "水|みず" to "water",
            "お茶|おちゃ" to "tea",
            "ご飯|ごはん" to "rice, meal",
            "肉|にく" to "meat",
            "魚|さかな" to "fish",
            "野菜|やさい" to "vegetables",
            "卵|たまご" to "egg",
            "パン" to "bread",
            "コーヒー" to "coffee",
            "牛乳|ぎゅうにゅう" to "milk",
            "果物|くだもの" to "fruit",
            "おいしい" to "delicious",
            "朝ご飯|あさごはん" to "breakfast",
        ),
        cat(
            "Places",
            "日本|にほん" to "Japan",
            "学校|がっこう" to "school",
            "駅|えき" to "station",
            "店|みせ" to "shop",
            "家|いえ" to "house, home",
            "病院|びょういん" to "hospital",
            "銀行|ぎんこう" to "bank",
            "教会|きょうかい" to "church",
            "会社|かいしゃ" to "company, office",
            "部屋|へや" to "room",
            "トイレ" to "toilet",
            "ホテル" to "hotel",
        ),
        cat(
            "Time",
            "今日|きょう" to "today",
            "明日|あした" to "tomorrow",
            "昨日|きのう" to "yesterday",
            "今|いま" to "now",
            "朝|あさ" to "morning",
            "夜|よる" to "night",
            "時間|じかん" to "time, hours",
            "週末|しゅうまつ" to "weekend",
            "毎日|まいにち" to "every day",
            "年|とし" to "year",
            "月曜日|げつようび" to "Monday",
            "日曜日|にちようび" to "Sunday",
        ),
        cat(
            "Verbs",
            "行く|いく" to "to go",
            "来る|くる" to "to come",
            "食べる|たべる" to "to eat",
            "飲む|のむ" to "to drink",
            "見る|みる" to "to see, to watch",
            "聞く|きく" to "to hear, to listen, to ask",
            "話す|はなす" to "to speak",
            "読む|よむ" to "to read",
            "書く|かく" to "to write",
            "買う|かう" to "to buy",
            "寝る|ねる" to "to sleep",
            "分かる|わかる" to "to understand",
            "祈る|いのる" to "to pray",
            "する" to "to do",
        ),
        cat(
            "Adjectives",
            "大きい|おおきい" to "big",
            "小さい|ちいさい" to "small",
            "高い|たかい" to "expensive; tall",
            "安い|やすい" to "cheap",
            "新しい|あたらしい" to "new",
            "古い|ふるい" to "old (things)",
            "暑い|あつい" to "hot (weather)",
            "寒い|さむい" to "cold (weather)",
            "楽しい|たのしい" to "fun, enjoyable",
            "難しい|むずかしい" to "difficult",
            "易しい|やさしい" to "easy",
            "忙しい|いそがしい" to "busy",
            "好き|すき" to "liked, favourite",
            "元気|げんき" to "well, energetic",
        ),
        cat(
            "Things & Nature",
            "本|ほん" to "book",
            "電話|でんわ" to "telephone",
            "お金|おかね" to "money",
            "車|くるま" to "car",
            "傘|かさ" to "umbrella",
            "花|はな" to "flower",
            "木|き" to "tree",
            "山|やま" to "mountain",
            "川|かわ" to "river",
            "海|うみ" to "sea",
            "空|そら" to "sky",
            "雨|あめ" to "rain",
            "雪|ゆき" to "snow",
            "猫|ねこ" to "cat",
            "犬|いぬ" to "dog",
        ),
    ).flatten() + Songs.all.flatMap { song ->
        song.words.map { Word(it.japanese, it.kana, it.roman.lowercase(), it.english.lowercase(), "Song: ${song.titleJa}") }
    }

    val categories: List<String> = words.map { it.category }.distinct()

    fun inCategory(category: String) = words.filter { it.category == category }
}
