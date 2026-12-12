package com.hangulpen.ui

import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.ExperimentalLayoutApi
import androidx.compose.foundation.layout.FlowRow
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.layout.widthIn
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.verticalScroll
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.outlined.Draw
import androidx.compose.material.icons.outlined.LocalFireDepartment
import androidx.compose.material3.AlertDialog
import androidx.compose.material3.Card
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.material3.CardDefaults
import androidx.compose.material3.ElevatedCard
import androidx.compose.material3.Icon
import androidx.compose.material3.LinearProgressIndicator
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.OutlinedButton
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
import androidx.compose.runtime.Composable
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import com.hangulpen.data.Hangul
import com.hangulpen.data.Vocabulary
import com.hangulpen.data.Progress

@OptIn(ExperimentalLayoutApi::class)
@Composable
fun HomeScreen(state: AppState) {
    val p = state.progress
    p.version // recompose on progress changes
    val total = Vocabulary.words.size
    val quizTotal = p.counter("quiz_total")
    val accuracy = if (quizTotal == 0) "—" else "${p.counter("quiz_correct") * 100 / quizTotal}%"

    Column(
        Modifier.fillMaxSize().verticalScroll(rememberScrollState()).padding(32.dp),
        verticalArrangement = Arrangement.spacedBy(20.dp),
    ) {
        Row(verticalAlignment = Alignment.CenterVertically) {
            Column(Modifier.weight(1f)) {
                Text("안녕하세요!", fontSize = 44.sp, color = MaterialTheme.colorScheme.primary)
                Text("Let's learn Korean with your S Pen.", style = MaterialTheme.typography.titleMedium)
            }
            ElevatedCard {
                Row(Modifier.padding(horizontal = 20.dp, vertical = 14.dp), verticalAlignment = Alignment.CenterVertically) {
                    Icon(Icons.Outlined.LocalFireDepartment, null, tint = Color(0xFFE67E22), modifier = Modifier.size(32.dp))
                    Spacer(Modifier.width(8.dp))
                    Column {
                        Text("${p.streak}-day streak", style = MaterialTheme.typography.titleMedium)
                        Text(
                            if (p.studiedToday) "Studied today ✓" else "Study today to keep it going",
                            style = MaterialTheme.typography.bodySmall,
                        )
                    }
                }
            }
        }

        if (state.speaker.missingVoice) {
            Card(colors = CardDefaults.cardColors(containerColor = MaterialTheme.colorScheme.errorContainer)) {
                Row(Modifier.padding(16.dp), verticalAlignment = Alignment.CenterVertically) {
                    Text("Korean voice not installed — audio is disabled.", Modifier.weight(1f))
                    TextButton(onClick = { state.speaker.installVoiceData() }) { Text("Install voice") }
                }
            }
        }

        FlowRow(horizontalArrangement = Arrangement.spacedBy(16.dp), verticalArrangement = Arrangement.spacedBy(16.dp)) {
            StatCard("Letters written", "${p.lettersPracticed()} / ${Hangul.all.size}", p.lettersPracticed() / Hangul.all.size.toFloat())
            StatCard("Words started", "${p.learnedCount()} / $total", p.learnedCount() / total.toFloat())
            StatCard("Words mastered", "${p.masteredCount()} / $total", p.masteredCount() / total.toFloat())
            StatCard("Cards due now", "${p.dueCount()}", null)
            StatCard("Quiz accuracy", accuracy, null)
            val myVerses = state.library.verses()
            StatCard("Verses copied (필사)", "${p.versesDone(Progress.VerseMode.COPY, myVerses)} / ${myVerses.size}", p.versesDone(Progress.VerseMode.COPY, myVerses) / myVerses.size.coerceAtLeast(1).toFloat())
        }

        Text("Continue learning", style = MaterialTheme.typography.titleLarge)
        FlowRow(horizontalArrangement = Arrangement.spacedBy(16.dp), verticalArrangement = Arrangement.spacedBy(16.dp)) {
            ActionCard("1. Learn Hangul", "Meet all 40 letters, hear them and see examples.", "ㄱ ㅏ") { state.screen = Screen.ALPHABET }
            ActionCard("2. Write with S Pen", "Trace letters with stroke-order guides; your writing is checked.", "가") { state.screen = Screen.WRITE }
            ActionCard("3. Build syllables", "Snap consonants and vowels into blocks.", "ㅎ+ㅏ+ㄴ") { state.screen = Screen.BUILDER }
            ActionCard("4. Flashcards", "${p.dueCount()} due • spaced repetition vocabulary.", "물") { state.screen = Screen.CARDS }
            ActionCard("5. Quiz", "Write answers by hand or pick from choices.", "?") { state.screen = Screen.QUIZ }
            ActionCard("6. Bible verses", "Search the whole Bible; read, copy-write (필사) and memorize verses.", "말씀") { state.screen = Screen.VERSES }
        }

        Card(colors = CardDefaults.cardColors(containerColor = MaterialTheme.colorScheme.secondaryContainer)) {
            Column(Modifier.padding(20.dp).fillMaxWidth(), verticalArrangement = Arrangement.spacedBy(6.dp)) {
                Row(verticalAlignment = Alignment.CenterVertically) {
                    Icon(Icons.Outlined.Draw, null)
                    Spacer(Modifier.width(8.dp))
                    Text("S Pen tips", style = MaterialTheme.typography.titleMedium)
                }
                Text("• Pressure changes line thickness — press lightly for thin strokes, firmly for bold ones.")
                Text("• Rest your palm on the screen: once the S Pen is detected, finger and palm touches are ignored.")
                Text("• Hold the S Pen side button while writing to erase strokes.")
                Text("• Toggle \"S Pen only\" on a writing pad to allow finger drawing too.")
                ModelStatus(state.recognizer)
            }
        }
        BackupCard()
        Spacer(Modifier.height(8.dp))
        var confirmReset by remember { mutableStateOf(false) }
        OutlinedButton(onClick = { confirmReset = true }) { Text("Reset progress") }
        if (confirmReset) {
            AlertDialog(
                onDismissRequest = { confirmReset = false },
                title = { Text("Reset all progress?") },
                text = { Text("This clears your streak, flashcard schedule and practiced letters.") },
                confirmButton = { TextButton(onClick = { state.progress.reset(); confirmReset = false }) { Text("Reset") } },
                dismissButton = { TextButton(onClick = { confirmReset = false }) { Text("Cancel") } },
            )
        }
    }
}

@Composable
private fun StatCard(label: String, value: String, fraction: Float?) {
    ElevatedCard(Modifier.width(220.dp)) {
        Column(Modifier.padding(18.dp)) {
            Text(label, style = MaterialTheme.typography.labelLarge, color = MaterialTheme.colorScheme.onSurfaceVariant)
            Text(value, style = MaterialTheme.typography.headlineSmall)
            if (fraction != null) {
                Spacer(Modifier.height(8.dp))
                LinearProgressIndicator(progress = { fraction.coerceIn(0f, 1f) }, modifier = Modifier.fillMaxWidth())
            }
        }
    }
}

@Composable
private fun ActionCard(title: String, body: String, glyph: String, onClick: () -> Unit) {
    Card(onClick = onClick, modifier = Modifier.widthIn(min = 260.dp, max = 340.dp)) {
        Row(Modifier.padding(18.dp), verticalAlignment = Alignment.CenterVertically) {
            Text(glyph, fontSize = 30.sp, color = MaterialTheme.colorScheme.primary, modifier = Modifier.width(84.dp))
            Column {
                Text(title, style = MaterialTheme.typography.titleMedium)
                Text(body, style = MaterialTheme.typography.bodySmall)
            }
        }
    }
}
