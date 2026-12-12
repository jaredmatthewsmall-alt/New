package com.nihongopen.ui

import androidx.compose.animation.core.animateFloatAsState
import androidx.compose.animation.core.tween
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.lazy.LazyRow
import androidx.compose.foundation.lazy.items
import androidx.compose.material3.Button
import androidx.compose.material3.ButtonDefaults
import androidx.compose.material3.ElevatedCard
import androidx.compose.material3.FilledTonalButton
import androidx.compose.material3.FilterChip
import androidx.compose.material3.LinearProgressIndicator
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.OutlinedButton
import androidx.compose.material3.SegmentedButton
import androidx.compose.material3.SegmentedButtonDefaults
import androidx.compose.material3.SingleChoiceSegmentedButtonRow
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.rememberCoroutineScope
import androidx.compose.runtime.saveable.rememberSaveable
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.graphics.graphicsLayer
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import com.nihongopen.data.Vocabulary
import com.nihongopen.data.Word
import com.nihongopen.ink.Guide
import com.nihongopen.ink.HandwritingRecognizer
import kotlinx.coroutines.launch

@Composable
fun FlashcardScreen(state: AppState) {
    var category by rememberSaveable { mutableStateOf<String?>(null) }
    var writeMode by rememberSaveable { mutableStateOf(false) }   // false: JA→EN, true: EN→write JA
    var queue by remember { mutableStateOf(emptyList<Word>()) }
    var pos by remember { mutableIntStateOf(0) }
    var flipped by remember { mutableStateOf(false) }
    var writeResult by remember { mutableStateOf<Pair<Boolean, String>?>(null) }
    val controller = rememberInkController()
    val scope = rememberCoroutineScope()
    val p = state.progress
    p.version

    fun rebuild() {
        val pool = category?.let { Vocabulary.inCategory(it) } ?: Vocabulary.words
        queue = p.studyQueue(pool)
        pos = 0; flipped = false; writeResult = null
    }
    LaunchedEffect(category) { rebuild() }

    val word = queue.getOrNull(pos)
    LaunchedEffect(word, writeMode) {
        controller.clear(); controller.setFeedback(null); writeResult = null
        if (word != null && !writeMode) state.speaker.speak(word.kana)
    }

    fun grade(g: Int) {
        word ?: return
        p.review(word, g)
        flipped = false
        pos++
    }

    val kanjiAnswers = p.answerInKanji
    fun checkWriting() {
        val w = word ?: return
        if (controller.strokeCount == 0) return
        scope.launch {
            val r = controller.check(state.recognizer, w.written(kanjiAnswers), state.progress.strictness)
            if (r.retry) { writeResult = false to r.message; return@launch }
            controller.setFeedback(r.ok)
            writeResult = r.ok to r.message
            flipped = true
            state.speaker.speak(w.kana)
        }
    }

    Column(Modifier.fillMaxSize().padding(28.dp), verticalArrangement = Arrangement.spacedBy(14.dp)) {
        Row(verticalAlignment = Alignment.CenterVertically) {
            ScreenTitle("Flashcards", "Spaced repetition: cards you know come back less often", Modifier.weight(1f))
            SingleChoiceSegmentedButtonRow {
                SegmentedButton(selected = !writeMode, onClick = { writeMode = false }, shape = SegmentedButtonDefaults.itemShape(0, 2)) { Text("Read 日本語 → EN") }
                SegmentedButton(selected = writeMode, onClick = { writeMode = true }, shape = SegmentedButtonDefaults.itemShape(1, 2)) { Text("Write EN → 日本語") }
            }
        }
        LazyRow(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
            item { FilterChip(selected = category == null, onClick = { category = null }, label = { Text("All (${p.dueCount()} due)") }) }
            items(Vocabulary.categories) { c ->
                FilterChip(
                    selected = category == c, onClick = { category = c },
                    label = { Text("$c (${p.dueCount(Vocabulary.inCategory(c))})") },
                )
            }
        }

        if (queue.isNotEmpty()) {
            LinearProgressIndicator(progress = { pos / queue.size.toFloat() }, modifier = Modifier.fillMaxWidth())
        }

        if (word == null) {
            Column(Modifier.fillMaxWidth().weight(1f), horizontalAlignment = Alignment.CenterHorizontally, verticalArrangement = Arrangement.Center) {
                Text("🎉", fontSize = 64.sp)
                Text("Session complete!", style = MaterialTheme.typography.headlineMedium)
                Text("${p.learnedCount()} words started • ${p.masteredCount()} mastered", style = MaterialTheme.typography.titleMedium)
                Spacer(Modifier.height(16.dp))
                Button(onClick = { rebuild() }) { Text("Study more") }
            }
            return@Column
        }

        Text(
            "Card ${pos + 1} of ${queue.size}" + if (p.isNew(word)) " • NEW" else " • review (box ${p.box(word)})",
            style = MaterialTheme.typography.labelLarge,
        )

        if (!writeMode) {
            // Classic flip card
            val rotation by animateFloatAsState(if (flipped) 180f else 0f, tween(350), label = "flip")
            ElevatedCard(
                onClick = { flipped = !flipped },
                modifier = Modifier.fillMaxWidth().weight(1f).graphicsLayer { rotationY = rotation; cameraDistance = 16 * density },
            ) {
                Box(Modifier.fillMaxSize().graphicsLayer { if (rotation > 90f) rotationY = 180f }, contentAlignment = Alignment.Center) {
                    if (rotation <= 90f) {
                        Column(horizontalAlignment = Alignment.CenterHorizontally) {
                            Text(word.japanese, fontSize = 96.sp)
                            Text("Tap to reveal", style = MaterialTheme.typography.labelLarge, color = MaterialTheme.colorScheme.onSurfaceVariant)
                        }
                    } else {
                        CardBack(state, word)
                    }
                }
            }
        } else {
            // Write the Japanese with the S Pen, then check
            val target = word.written(kanjiAnswers)
            ElevatedCard(Modifier.fillMaxWidth()) {
                Row(Modifier.padding(20.dp), verticalAlignment = Alignment.CenterVertically) {
                    Column(Modifier.weight(1f)) {
                        Text(if (kanjiAnswers && word.hasKanji) "Write in Japanese (with kanji):" else "Write in Japanese (kana):", style = MaterialTheme.typography.labelLarge)
                        Text(word.english, style = MaterialTheme.typography.headlineMedium)
                        Text("${target.length} character(s) • ${word.category}", style = MaterialTheme.typography.bodySmall)
                        FilterChip(selected = kanjiAnswers, onClick = { p.answerInKanji = !kanjiAnswers }, label = { Text("Answer with kanji") })
                    }
                    if (flipped) {
                        Column(horizontalAlignment = Alignment.End) {
                            Text(word.japanese, fontSize = 48.sp, color = MaterialTheme.colorScheme.primary)
                            if (word.kana != word.japanese) Text(word.kana, style = MaterialTheme.typography.titleLarge)
                            Text(word.roman, style = MaterialTheme.typography.titleMedium)
                        }
                        Spacer(Modifier.width(12.dp))
                        SpeakButton(state.speaker, word.kana)
                    }
                }
            }
            WritingSurface(
                controller = controller,
                guide = Guide.Blank(target.length),
                modifier = Modifier.fillMaxWidth().weight(1f),
            )
            Row(verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(12.dp)) {
                InkToolbar(controller)
                FilledTonalButton(onClick = { checkWriting() }, enabled = controller.strokeCount > 0) { Text("Check") }
                OutlinedButton(onClick = { flipped = true; state.speaker.speak(word.kana) }) { Text("Show answer") }
                writeResult?.let { (ok, msg) ->
                    Text(
                        msg,
                        color = if (ok) Good else Bad, style = MaterialTheme.typography.titleMedium,
                    )
                }
            }
        }

        if (flipped) {
            Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(16.dp, Alignment.CenterHorizontally)) {
                Button(onClick = { grade(0) }, colors = ButtonDefaults.buttonColors(containerColor = Bad)) { Text("Again") }
                Button(onClick = { grade(1) }, colors = ButtonDefaults.buttonColors(containerColor = MaterialTheme.colorScheme.secondary)) { Text("Good") }
                Button(onClick = { grade(2) }, colors = ButtonDefaults.buttonColors(containerColor = Good)) { Text("Easy") }
            }
        } else if (!writeMode) {
            Text("Do you know it? Tap the card to check.", Modifier.fillMaxWidth(), textAlign = TextAlign.Center)
        }
    }
}

@Composable
private fun CardBack(state: AppState, word: Word) {
    Column(horizontalAlignment = Alignment.CenterHorizontally, verticalArrangement = Arrangement.spacedBy(8.dp)) {
        Text(word.japanese, fontSize = 64.sp, color = MaterialTheme.colorScheme.primary)
        if (word.kana != word.japanese) Text(word.kana, style = MaterialTheme.typography.headlineMedium)
        Text(word.roman, style = MaterialTheme.typography.headlineSmall)
        Text(word.english, style = MaterialTheme.typography.headlineMedium)
        Row(horizontalArrangement = Arrangement.spacedBy(12.dp), verticalAlignment = Alignment.CenterVertically) {
            SpeakButton(state.speaker, word.kana)
            OutlinedButton(onClick = { state.practice(word.japanese) }) { Text("Practice writing") }
        }
    }
}
