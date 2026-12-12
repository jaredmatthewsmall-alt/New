package com.hangulpen.data

enum class JamoGroup(val title: String, val description: String) {
    CONSONANT("Basic consonants", "14 core consonants"),
    DOUBLE("Double consonants", "Tense sounds, written as doubled letters"),
    VOWEL("Basic vowels", "10 core vowels"),
    COMPOUND("Compound vowels", "Vowels built from two basic vowels"),
}

data class Jamo(
    val char: String,
    val name: String,          // Korean name of the letter
    val nameRoman: String,     // Romanized name
    val sound: String,         // Approximate sound / romanization
    val group: JamoGroup,
    val example: String,       // Example word
    val exampleRoman: String,
    val exampleMeaning: String,
    val tip: String = "",
)

object Hangul {

    val consonants = listOf(
        Jamo("ㄱ", "기역", "giyeok", "g / k", JamoGroup.CONSONANT, "고기", "gogi", "meat", "Shaped like the tongue touching the back of the mouth."),
        Jamo("ㄴ", "니은", "nieun", "n", JamoGroup.CONSONANT, "나무", "namu", "tree", "Tongue tip touching the ridge behind the teeth."),
        Jamo("ㄷ", "디귿", "digeut", "d / t", JamoGroup.CONSONANT, "다리", "dari", "leg; bridge", "ㄴ with an extra stroke on top."),
        Jamo("ㄹ", "리을", "rieul", "r / l", JamoGroup.CONSONANT, "라면", "ramyeon", "ramen", "Flap 'r' between vowels, 'l' at the end of a syllable."),
        Jamo("ㅁ", "미음", "mieum", "m", JamoGroup.CONSONANT, "물", "mul", "water", "A closed mouth — a square."),
        Jamo("ㅂ", "비읍", "bieup", "b / p", JamoGroup.CONSONANT, "바다", "bada", "sea", "Lips pressed together, then released."),
        Jamo("ㅅ", "시옷", "siot", "s", JamoGroup.CONSONANT, "사과", "sagwa", "apple", "Shaped like a tooth."),
        Jamo("ㅇ", "이응", "ieung", "silent / ng", JamoGroup.CONSONANT, "우유", "uyu", "milk", "Silent at the start of a syllable, 'ng' at the end."),
        Jamo("ㅈ", "지읒", "jieut", "j", JamoGroup.CONSONANT, "자동차", "jadongcha", "car"),
        Jamo("ㅊ", "치읓", "chieut", "ch", JamoGroup.CONSONANT, "책", "chaek", "book", "ㅈ with a stroke on top = aspirated."),
        Jamo("ㅋ", "키읔", "kieuk", "k (aspirated)", JamoGroup.CONSONANT, "커피", "keopi", "coffee", "ㄱ plus a stroke = a puff of air."),
        Jamo("ㅌ", "티읕", "tieut", "t (aspirated)", JamoGroup.CONSONANT, "토끼", "tokki", "rabbit", "ㄷ plus a stroke = a puff of air."),
        Jamo("ㅍ", "피읖", "pieup", "p (aspirated)", JamoGroup.CONSONANT, "포도", "podo", "grapes"),
        Jamo("ㅎ", "히읗", "hieut", "h", JamoGroup.CONSONANT, "하늘", "haneul", "sky"),
    )

    val doubles = listOf(
        Jamo("ㄲ", "쌍기역", "ssang-giyeok", "kk", JamoGroup.DOUBLE, "꽃", "kkot", "flower", "Tense — no puff of air."),
        Jamo("ㄸ", "쌍디귿", "ssang-digeut", "tt", JamoGroup.DOUBLE, "딸", "ttal", "daughter"),
        Jamo("ㅃ", "쌍비읍", "ssang-bieup", "pp", JamoGroup.DOUBLE, "빵", "ppang", "bread"),
        Jamo("ㅆ", "쌍시옷", "ssang-siot", "ss", JamoGroup.DOUBLE, "쌀", "ssal", "uncooked rice"),
        Jamo("ㅉ", "쌍지읒", "ssang-jieut", "jj", JamoGroup.DOUBLE, "짜다", "jjada", "salty"),
    )

    val vowels = listOf(
        Jamo("ㅏ", "아", "a", "a", JamoGroup.VOWEL, "아기", "agi", "baby", "As in 'father'."),
        Jamo("ㅑ", "야", "ya", "ya", JamoGroup.VOWEL, "야구", "yagu", "baseball", "An extra stroke adds a 'y' sound."),
        Jamo("ㅓ", "어", "eo", "eo", JamoGroup.VOWEL, "어머니", "eomeoni", "mother", "Like the 'u' in 'cup', with a rounder mouth."),
        Jamo("ㅕ", "여", "yeo", "yeo", JamoGroup.VOWEL, "여자", "yeoja", "woman"),
        Jamo("ㅗ", "오", "o", "o", JamoGroup.VOWEL, "오이", "oi", "cucumber", "Horizontal vowels sit under the consonant."),
        Jamo("ㅛ", "요", "yo", "yo", JamoGroup.VOWEL, "요리", "yori", "cooking"),
        Jamo("ㅜ", "우", "u", "u", JamoGroup.VOWEL, "우유", "uyu", "milk", "As in 'moon'."),
        Jamo("ㅠ", "유", "yu", "yu", JamoGroup.VOWEL, "유리", "yuri", "glass"),
        Jamo("ㅡ", "으", "eu", "eu", JamoGroup.VOWEL, "그림", "geurim", "picture", "Unrounded 'oo' — lips spread flat."),
        Jamo("ㅣ", "이", "i", "i", JamoGroup.VOWEL, "이", "i", "tooth; two", "As in 'see'."),
    )

    val compounds = listOf(
        Jamo("ㅐ", "애", "ae", "ae", JamoGroup.COMPOUND, "개", "gae", "dog", "As in 'bed' (ㅏ + ㅣ)."),
        Jamo("ㅒ", "얘", "yae", "yae", JamoGroup.COMPOUND, "얘기", "yaegi", "talk, story"),
        Jamo("ㅔ", "에", "e", "e", JamoGroup.COMPOUND, "게", "ge", "crab", "Sounds almost identical to ㅐ today (ㅓ + ㅣ)."),
        Jamo("ㅖ", "예", "ye", "ye", JamoGroup.COMPOUND, "예", "ye", "yes (polite)"),
        Jamo("ㅘ", "와", "wa", "wa", JamoGroup.COMPOUND, "사과", "sagwa", "apple", "ㅗ + ㅏ"),
        Jamo("ㅙ", "왜", "wae", "wae", JamoGroup.COMPOUND, "돼지", "dwaeji", "pig", "ㅗ + ㅐ"),
        Jamo("ㅚ", "외", "oe", "oe (≈ we)", JamoGroup.COMPOUND, "회사", "hoesa", "company", "ㅗ + ㅣ"),
        Jamo("ㅝ", "워", "wo", "wo", JamoGroup.COMPOUND, "뭐", "mwo", "what", "ㅜ + ㅓ"),
        Jamo("ㅞ", "웨", "we", "we", JamoGroup.COMPOUND, "웨이터", "weiteo", "waiter", "ㅜ + ㅔ"),
        Jamo("ㅟ", "위", "wi", "wi", JamoGroup.COMPOUND, "귀", "gwi", "ear", "ㅜ + ㅣ"),
        Jamo("ㅢ", "의", "ui", "ui", JamoGroup.COMPOUND, "의사", "uisa", "doctor", "ㅡ + ㅣ"),
    )

    val all: List<Jamo> = consonants + doubles + vowels + compounds
    fun byGroup(group: JamoGroup) = all.filter { it.group == group }
    fun find(char: String) = all.firstOrNull { it.char == char }

    // ---- Unicode syllable composition ----------------------------------------------------

    /** Initial consonants in Unicode order. */
    val initials = listOf("ㄱ", "ㄲ", "ㄴ", "ㄷ", "ㄸ", "ㄹ", "ㅁ", "ㅂ", "ㅃ", "ㅅ", "ㅆ", "ㅇ", "ㅈ", "ㅉ", "ㅊ", "ㅋ", "ㅌ", "ㅍ", "ㅎ")

    /** Medial vowels in Unicode order. */
    val medials = listOf("ㅏ", "ㅐ", "ㅑ", "ㅒ", "ㅓ", "ㅔ", "ㅕ", "ㅖ", "ㅗ", "ㅘ", "ㅙ", "ㅚ", "ㅛ", "ㅜ", "ㅝ", "ㅞ", "ㅟ", "ㅠ", "ㅡ", "ㅢ", "ㅣ")

    /** Final consonants (batchim) in Unicode order; index 0 = none. */
    val finals = listOf("", "ㄱ", "ㄲ", "ㄳ", "ㄴ", "ㄵ", "ㄶ", "ㄷ", "ㄹ", "ㄺ", "ㄻ", "ㄼ", "ㄽ", "ㄾ", "ㄿ", "ㅀ", "ㅁ", "ㅂ", "ㅄ", "ㅅ", "ㅆ", "ㅇ", "ㅈ", "ㅊ", "ㅋ", "ㅌ", "ㅍ", "ㅎ")

    /** The batchim offered in the builder (single + common). */
    val commonFinals = listOf("", "ㄱ", "ㄴ", "ㄷ", "ㄹ", "ㅁ", "ㅂ", "ㅅ", "ㅇ", "ㅈ", "ㅊ", "ㅋ", "ㅌ", "ㅍ", "ㅎ", "ㄲ", "ㅆ")

    /** What a final consonant actually sounds like (the 7 representative sounds). */
    val finalSound = mapOf(
        "ㄱ" to "k", "ㄲ" to "k", "ㅋ" to "k",
        "ㄴ" to "n",
        "ㄷ" to "t", "ㅅ" to "t", "ㅆ" to "t", "ㅈ" to "t", "ㅊ" to "t", "ㅌ" to "t", "ㅎ" to "t",
        "ㄹ" to "l",
        "ㅁ" to "m",
        "ㅂ" to "p", "ㅍ" to "p",
        "ㅇ" to "ng",
    )

    fun compose(initial: String, medial: String, final: String = ""): String? {
        val i = initials.indexOf(initial)
        val m = medials.indexOf(medial)
        val f = finals.indexOf(final)
        if (i < 0 || m < 0 || f < 0) return null
        return (0xAC00 + (i * 21 + m) * 28 + f).toChar().toString()
    }

    data class Parts(val initial: String, val medial: String, val final: String)

    fun decompose(syllable: Char): Parts? {
        val code = syllable.code - 0xAC00
        if (code < 0 || code > 11171) return null
        return Parts(initials[code / (21 * 28)], medials[(code % (21 * 28)) / 28], finals[code % 28])
    }

    private val initialRoman = mapOf(
        "ㄱ" to "g", "ㄲ" to "kk", "ㄴ" to "n", "ㄷ" to "d", "ㄸ" to "tt", "ㄹ" to "r", "ㅁ" to "m", "ㅂ" to "b",
        "ㅃ" to "pp", "ㅅ" to "s", "ㅆ" to "ss", "ㅇ" to "", "ㅈ" to "j", "ㅉ" to "jj", "ㅊ" to "ch", "ㅋ" to "k",
        "ㅌ" to "t", "ㅍ" to "p", "ㅎ" to "h",
    )
    private val medialRoman = mapOf(
        "ㅏ" to "a", "ㅐ" to "ae", "ㅑ" to "ya", "ㅒ" to "yae", "ㅓ" to "eo", "ㅔ" to "e", "ㅕ" to "yeo", "ㅖ" to "ye",
        "ㅗ" to "o", "ㅘ" to "wa", "ㅙ" to "wae", "ㅚ" to "oe", "ㅛ" to "yo", "ㅜ" to "u", "ㅝ" to "wo", "ㅞ" to "we",
        "ㅟ" to "wi", "ㅠ" to "yu", "ㅡ" to "eu", "ㅢ" to "ui", "ㅣ" to "i",
    )

    /** Romanization of a single, isolated syllable (Revised Romanization). */
    fun romanize(initial: String, medial: String, final: String): String =
        (initialRoman[initial] ?: "") + (medialRoman[medial] ?: "") + (finalSound[final] ?: "")
}
