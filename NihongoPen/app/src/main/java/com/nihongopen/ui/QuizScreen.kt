package com.nihongopen.ui

import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.width
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.automirrored.outlined.VolumeUp
import androidx.compose.material3.Button
import androidx.compose.material3.ButtonDefaults
import androidx.compose.material3.Card
import androidx.compose.material3.CardDefaults
import androidx.compose.material3.ElevatedCard
import androidx.compose.material3.FilledTonalButton
import androidx.compose.material3.Icon
import androidx.compose.material3.LinearProgressIndicator
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.OutlinedButton
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.rememberCoroutineScope
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import com.nihongopen.data.Kana
import com.nihongopen.data.KanjiDict
import com.nihongopen.data.Vocabulary
import androidx.compose.material3.FilterChip
import com.nihongopen.data.Word
import com.nihongopen.ink.Guide
import com.nihongopen.ink.Strictness
import kotlinx.coroutines.launch

enum class QuizMode(val title: String, val description: String, val handwriting: Boolean) {
    MEANING_WRITE("Meaning → Write", "See the English, write the Japanese with your S Pen", true),
    LISTEN_WRITE("Listen → Write", "Hear a word, write what you hear (dictation)", true),
    READ_CHOOSE("Read → Choose", "Read Japanese, pick the meaning", false),
    KANJI_CHOOSE("Kanji → Meaning", "See a kanji (N5 and N4), pick its meaning", false),
    READING_CHOOSE("Kanji word → Reading", "See a word written in kanji, pick how it's read", false),
}

/** [answer] is the correct choice (a meaning or a reading). */
private data class Question(val word: Word, val choices: List<String>, val answer: String = word.english)

private const val ROUND = 10

@Composable
fun QuizScreen(state: AppState) {
    var mode by remember { mutableStateOf<QuizMode?>(null) }
    var questions by remember { mutableStateOf(emptyList<Question>()) }
    var index by remember { mutableIntStateOf(0) }
    var score by remember { mutableIntStateOf(0) }
    var answered by remember { mutableStateOf<Boolean?>(null) }
    var picked by remember { mutableStateOf<String?>(null) }
    var readAs by remember { mutableStateOf<String?>(null) }
    var showHint by remember { mutableStateOf(false) }
    var notice by remember { mutableStateOf<String?>(null) }
    val controller = rememberInkController()
    val scope = rememberCoroutineScope()

    fun start(m: QuizMode) {
        if (m == QuizMode.KANJI_CHOOSE) {
            // Kanji as pseudo-words: the "word" shows the kanji, the answer is its meaning.
            val kanji = (KanjiDict.level(5) + KanjiDict.level(4)).shuffled().take(ROUND)
            val meanings = (KanjiDict.level(5) + KanjiDict.level(4)).map { it.meaning }.distinct()
            questions = kanji.map { k ->
                val w = Word(k.char, (k.kunPlain + k.on).firstOrNull().orEmpty(), (k.onKatakana + k.kun).joinToString("・"), k.meaning, "Kanji")
                Question(w, (meanings.filter { it != k.meaning }.shuffled().take(3) + k.meaning).shuffled(), k.meaning)
            }
            mode = m; index = 0; score = 0; answered = null; picked = null; readAs = null; showHint = false
            return
        }
        if (m == QuizMode.READING_CHOOSE) {
            val withKanji = Vocabulary.words.filter { it.hasKanji }
            questions = withKanji.shuffled().take(ROUND).map { w ->
                val wrong = withKanji.filter { it.kana != w.kana }.shuffled().take(3).map { it.kana }
                Question(w, (wrong + w.kana).shuffled(), w.kana)
            }
            mode = m; index = 0; score = 0; answered = null; picked = null; readAs = null; showHint = false
            return
        }
        val pool = Vocabulary.words.let { all ->
            // Favor words already being studied, mixed with fresh ones
            val started = all.filter { !state.progress.isNew(it) }
            (started.shuffled().take(6) + all.shuffled()).distinct().take(ROUND).shuffled()
        }
        questions = pool.map { w ->
            val wrong = Vocabulary.words.filter { it.english != w.english }.shuffled().take(3).map { it.english }
            Question(w, (wrong + w.english).shuffled())
        }
        mode = m; index = 0; score = 0; answered = null; picked = null; readAs = null; showHint = false
    }

    fun finish(correct: Boolean) {
        if (answered != null) return
        answered = correct
        if (correct) score++
        state.progress.recordQuiz(correct)
        questions.getOrNull(index)?.let { state.speaker.speak(it.word.kana.ifEmpty { it.word.japanese }) }
    }

    val kanjiAnswers = state.progress.answerInKanji

    fun next() {
        index++; answered = null; picked = null; readAs = null; showHint = false; notice = null
        controller.clear(); controller.setFeedback(null)
    }

    val m = mode
    if (m == null) {
        Column(Modifier.fillMaxSize().padding(32.dp), verticalArrangement = Arrangement.spacedBy(16.dp)) {
            ScreenTitle("Quiz", "$ROUND questions per round")
            QuizMode.entries.forEach { qm ->
                Card(onClick = { start(qm) }, modifier = Modifier.fillMaxWidth()) {
                    Column(Modifier.padding(24.dp)) {
                        Text(qm.title, style = MaterialTheme.typography.titleLarge)
                        Text(qm.description, style = MaterialTheme.typography.bodyLarge)
                        if (qm.handwriting) Text("✍️ S Pen handwriting", style = MaterialTheme.typography.labelLarge, color = MaterialTheme.colorScheme.primary)
                    }
                }
            }
            Text("Handwriting grading", style = MaterialTheme.typography.titleMedium)
            StrictnessPicker(state.progress)
            FilterChip(selected = state.progress.answerInKanji, onClick = { state.progress.answerInKanji = !state.progress.answerInKanji },
                label = { Text("Write answers with kanji (otherwise kana)") })
            Text(state.progress.strictness.description, style = MaterialTheme.typography.bodySmall)
            ModelStatus(state.recognizer)
        }
        return
    }

    val q = questions.getOrNull(index)
    if (q == null) {
        Column(Modifier.fillMaxSize().padding(32.dp), horizontalAlignment = Alignment.CenterHorizontally, verticalArrangement = Arrangement.Center) {
            Text(if (score >= ROUND * 0.8) "🏆" else "💪", fontSize = 72.sp)
            Text("$score / ${questions.size}", style = MaterialTheme.typography.displayMedium)
            Text(if (score >= ROUND * 0.8) "すばらしい! Excellent!" else "Keep practicing — がんばって!", style = MaterialTheme.typography.titleLarge)
            Spacer(Modifier.height(24.dp))
            Row(horizontalArrangement = Arrangement.spacedBy(12.dp)) {
                Button(onClick = { start(m) }) { Text("Play again") }
                OutlinedButton(onClick = { mode = null }) { Text("Choose mode") }
            }
        }
        return
    }

    LaunchedEffect(q, m) { if (m == QuizMode.LISTEN_WRITE) state.speaker.speak(q.word.kana) }
    val target = q.word.written(kanjiAnswers)

    Column(Modifier.fillMaxSize().padding(28.dp), verticalArrangement = Arrangement.spacedBy(14.dp)) {
        Row(verticalAlignment = Alignment.CenterVertically) {
            Text(m.title, style = MaterialTheme.typography.titleLarge, modifier = Modifier.weight(1f))
            Text("Score $score  •  ${index + 1}/${questions.size}", style = MaterialTheme.typography.titleMedium)
            TextButton(onClick = { mode = null }) { Text("Quit") }
        }
        LinearProgressIndicator(progress = { index / questions.size.toFloat() }, modifier = Modifier.fillMaxWidth())

        ElevatedCard(Modifier.fillMaxWidth()) {
            Row(Modifier.padding(24.dp), verticalAlignment = Alignment.CenterVertically) {
                Column(Modifier.weight(1f)) {
                    when (m) {
                        QuizMode.MEANING_WRITE -> {
                            Text(if (kanjiAnswers && q.word.hasKanji) "Write in Japanese (with kanji):" else "Write in Japanese (kana):", style = MaterialTheme.typography.labelLarge)
                            Text(q.word.english, style = MaterialTheme.typography.headlineLarge)
                        }
                        QuizMode.LISTEN_WRITE -> {
                            Text("Listen and write what you hear", style = MaterialTheme.typography.headlineSmall)
                        }
                        QuizMode.READ_CHOOSE, QuizMode.KANJI_CHOOSE -> {
                            Text("What does this mean?", style = MaterialTheme.typography.labelLarge)
                            Text(q.word.japanese, fontSize = 72.sp)
                        }
                        QuizMode.READING_CHOOSE -> {
                            Text("How is this read?", style = MaterialTheme.typography.labelLarge)
                            Text(q.word.japanese, fontSize = 72.sp)
                            Text(q.word.english, style = MaterialTheme.typography.titleMedium)
                        }
                    }
                    if (m.handwriting) {
                        Text(
                            "${target.length} character(s)" + if (showHint) "  •  hint: ${q.word.roman}" else "",
                            style = MaterialTheme.typography.bodyMedium,
                        )
                    }
                }
                if (m == QuizMode.LISTEN_WRITE || answered != null) {
                    FilledTonalButton(onClick = { state.speaker.speak(q.word.kana.ifEmpty { q.word.japanese }) }) {
                        Icon(Icons.AutoMirrored.Outlined.VolumeUp, null); Spacer(Modifier.width(6.dp)); Text("Play")
                    }
                }
            }
        }

        if (m.handwriting) {
            WritingSurface(
                controller = controller,
                guide = Guide.Blank(target.length),
                modifier = Modifier.fillMaxWidth().weight(1f),
            )
            Row(verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(12.dp)) {
                InkToolbar(controller)
                if (answered == null) {
                    Button(onClick = {
                        scope.launch {
                            val r = controller.check(state.recognizer, target, state.progress.strictness)
                            if (r.retry) { notice = r.message; return@launch }
                            notice = null
                            readAs = if (r.ok) null else r.message
                            controller.setFeedback(r.ok)
                            finish(r.ok)
                        }
                    }, enabled = controller.strokeCount > 0) { Text("Check") }
                    OutlinedButton(onClick = { showHint = true }, enabled = !showHint) { Text("Hint") }
                    TextButton(onClick = { finish(false) }) { Text("Give up") }
                    notice?.let { Text(it, color = MaterialTheme.colorScheme.error) }
                }
            }
        } else {
            Column(Modifier.fillMaxWidth().weight(1f), verticalArrangement = Arrangement.spacedBy(12.dp)) {
                q.choices.forEach { choice ->
                    val color = when {
                        answered == null -> MaterialTheme.colorScheme.surfaceContainerHigh
                        choice == q.answer -> Good.copy(alpha = 0.25f)
                        choice == picked -> Bad.copy(alpha = 0.25f)
                        else -> MaterialTheme.colorScheme.surfaceContainerHigh
                    }
                    Card(
                        onClick = { if (answered == null) { picked = choice; finish(choice == q.answer) } },
                        colors = CardDefaults.cardColors(containerColor = color),
                        modifier = Modifier.fillMaxWidth(),
                    ) {
                        Text(
                            if (m == QuizMode.READING_CHOOSE) "$choice   (${Kana.romaji(choice)})" else choice,
                            style = MaterialTheme.typography.titleLarge, modifier = Modifier.padding(20.dp),
                        )
                    }
                }
            }
        }

        answered?.let { ok ->
            Card(colors = CardDefaults.cardColors(containerColor = (if (ok) Good else Bad).copy(alpha = 0.15f))) {
                Row(Modifier.padding(18.dp).fillMaxWidth(), verticalAlignment = Alignment.CenterVertically) {
                    Column(Modifier.weight(1f)) {
                        Text(if (ok) "正解! Correct" else "Not quite", style = MaterialTheme.typography.titleLarge, color = if (ok) Good else Bad)
                        val reading = if (q.word.kana.isNotEmpty() && q.word.kana != q.word.japanese) " ${q.word.kana}" else ""
                        Text("${q.word.japanese}$reading  (${q.word.roman})  =  ${q.word.english}", style = MaterialTheme.typography.titleMedium)
                        if (!ok && readAs != null) Text(readAs!!, style = MaterialTheme.typography.bodyMedium)
                    }
                    // Recognition isn't perfect — outside Strict mode the learner may overrule it.
                    if (!ok && m.handwriting && readAs != null && state.progress.strictness != Strictness.STRICT) {
                        // Recognition isn't perfect — let the learner overrule it.
                        TextButton(onClick = { answered = true; score++; state.progress.creditQuiz() }) { Text("I wrote it correctly") }
                    }
                    Button(onClick = { next() }, colors = ButtonDefaults.buttonColors()) { Text(if (index + 1 < questions.size) "Next" else "Results") }
                }
            }
        }
    }
}
