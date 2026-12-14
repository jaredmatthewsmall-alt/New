package com.nihongopen.data

import android.content.Context
import android.content.SharedPreferences
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.mutableStateOf
import com.nihongopen.ink.Strictness
import androidx.compose.runtime.setValue
import java.time.LocalDate

/**
 * Lightweight progress store:
 *  - Leitner-box spaced repetition for vocabulary (box 0..5, each box has a longer review interval)
 *  - daily streak + counters for the dashboard
 */
class Progress(context: Context) {

    private val prefs: SharedPreferences = context.getSharedPreferences("progress", Context.MODE_PRIVATE)

    /** Bumped on every change so Compose screens recompose. */
    var version by mutableIntStateOf(0)
        private set

    /** How strictly handwriting is graded. Defaults to STANDARD. */
    private var strictnessState by mutableStateOf(
        runCatching { Strictness.valueOf(prefs.getString("strictness", null) ?: "") }.getOrDefault(Strictness.STANDARD)
    )
    var strictness: Strictness
        get() = strictnessState
        set(value) {
            strictnessState = value
            prefs.edit().putString("strictness", value.name).apply()
        }

    private val intervalsDays = longArrayOf(0, 1, 2, 4, 8, 16)
    private val dayMs = 24L * 60 * 60 * 1000

    fun box(word: Word): Int = prefs.getInt("box:${word.id}", -1)
    private fun due(word: Word): Long = prefs.getLong("due:${word.id}", 0L)

    fun isNew(word: Word) = box(word) < 0
    fun isDue(word: Word, now: Long = System.currentTimeMillis()) = !isNew(word) && due(word) <= now
    fun isMastered(word: Word) = box(word) >= 4

    /** Record a review. grade: 0 = again, 1 = good, 2 = easy. */
    fun review(word: Word, grade: Int) {
        val current = box(word).coerceAtLeast(0)
        val next = when (grade) {
            0 -> 0
            1 -> (current + 1).coerceAtMost(5)
            else -> (current + 2).coerceAtMost(5)
        }
        val dueAt = if (grade == 0) System.currentTimeMillis() + 60_000 else
            System.currentTimeMillis() + intervalsDays[next] * dayMs
        prefs.edit().putInt("box:${word.id}", next).putLong("due:${word.id}", dueAt).apply()
        recordActivity()
        if (grade > 0) bump("reviews")
    }

    /** Pick a study queue: due cards first, then new cards. */
    fun studyQueue(words: List<Word>, newLimit: Int = 10): List<Word> {
        val now = System.currentTimeMillis()
        val due = words.filter { isDue(it, now) }.sortedBy { due(it) }
        val fresh = words.filter { isNew(it) }.take(newLimit)
        return (due + fresh).ifEmpty { words.shuffled().take(10) }
    }

    fun dueCount(words: List<Word> = Vocabulary.words) = words.count { isDue(it) }
    fun learnedCount(words: List<Word> = Vocabulary.words) = words.count { !isNew(it) }
    fun masteredCount(words: List<Word> = Vocabulary.words) = words.count { isMastered(it) }

    // ---- writing practice ----

    fun markLetterPracticed(char: String) {
        prefs.edit().putBoolean("letter:$char", true).apply()
        recordActivity()
        bump("letters")
    }

    fun isLetterPracticed(char: String) = prefs.getBoolean("letter:$char", false)
    fun kanaPracticed(script: KanaScript) = Kana.singles.count { it.script == script && isLetterPracticed(it.char) }
    fun kanjiPracticed(level: Int? = null) =
        KanjiDict.all.count { (level == null || it.jlpt == level) && isLetterPracticed(it.char) }

    /** Cards and quizzes: answer in kanji (true) or kana (false). Kana by default. */
    private var answerKanjiState by mutableStateOf(prefs.getBoolean("answer_kanji", false))
    var answerInKanji: Boolean
        get() = answerKanjiState
        set(value) {
            answerKanjiState = value
            prefs.edit().putBoolean("answer_kanji", value).apply()
        }

    fun recordQuiz(correct: Boolean) {
        recordActivity()
        bump("quiz_total")
        if (correct) bump("quiz_correct")
    }

    /** The learner overruled the recognizer: count the answer as correct. */
    fun creditQuiz() = bump("quiz_correct")

    // ---- Bible verses ----

    enum class VerseMode { COPY, MEMORIZE }

    fun markVerse(verse: Verse, mode: VerseMode) {
        val key = "verse:${mode.name}:${verse.id}"
        if (!prefs.getBoolean(key, false)) prefs.edit().putBoolean(key, true).apply()
        recordActivity()
        bump("verses_${mode.name}")
    }

    fun isVerseDone(verse: Verse, mode: VerseMode) = prefs.getBoolean("verse:${mode.name}:${verse.id}", false)
    fun versesDone(mode: VerseMode, verses: List<Verse>) = verses.count { isVerseDone(it, mode) }

    // ---- song learning plans ----

    fun isPlanDayDone(songId: String, day: Int) = prefs.getBoolean("plan:$songId:$day", false)

    fun setPlanDay(songId: String, day: Int, done: Boolean) {
        prefs.edit().putBoolean("plan:$songId:$day", done).apply()
        if (done) recordActivity()
        version++
    }

    fun counter(key: String) = prefs.getInt("count:$key", 0)

    private fun bump(key: String) {
        prefs.edit().putInt("count:$key", counter(key) + 1).apply()
        version++
    }

    // ---- streak ----

    val streak: Int
        get() {
            val last = prefs.getString("last_day", null)?.let(LocalDate::parse) ?: return 0
            val today = LocalDate.now()
            return if (last == today || last == today.minusDays(1)) prefs.getInt("streak", 0) else 0
        }

    val studiedToday: Boolean
        get() = prefs.getString("last_day", null) == LocalDate.now().toString()

    private fun recordActivity() {
        val today = LocalDate.now()
        val last = prefs.getString("last_day", null)?.let(LocalDate::parse)
        val newStreak = when (last) {
            today -> prefs.getInt("streak", 1)
            today.minusDays(1) -> prefs.getInt("streak", 0) + 1
            else -> 1
        }
        prefs.edit().putString("last_day", today.toString()).putInt("streak", newStreak).apply()
        version++
    }

    fun reset() {
        prefs.edit().clear().putString("strictness", strictness.name).putBoolean("answer_kanji", answerInKanji).apply()
        version++
    }
}
