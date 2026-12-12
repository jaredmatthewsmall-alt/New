package com.hangulpen.ui

import androidx.compose.foundation.BorderStroke
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.aspectRatio
import androidx.compose.foundation.layout.fillMaxHeight
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.lazy.grid.GridCells
import androidx.compose.foundation.lazy.grid.GridItemSpan
import androidx.compose.foundation.lazy.grid.LazyVerticalGrid
import androidx.compose.foundation.lazy.grid.items
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.verticalScroll
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.outlined.CheckCircle
import androidx.compose.material.icons.outlined.Draw
import androidx.compose.material3.AlertDialog
import androidx.compose.material3.Button
import androidx.compose.material3.Card
import androidx.compose.material3.CardDefaults
import androidx.compose.material3.Icon
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.OutlinedCard
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.saveable.rememberSaveable
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.platform.LocalConfiguration
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import com.hangulpen.data.Hangul
import com.hangulpen.data.Jamo
import com.hangulpen.data.JamoGroup

@Composable
fun AlphabetScreen(state: AppState) {
    var selected by rememberSaveable { mutableStateOf("ㄱ") }
    val wide = LocalConfiguration.current.screenWidthDp >= 900
    var showDialog by rememberSaveable { mutableStateOf(false) }
    state.progress.version

    val grid: @Composable (Modifier) -> Unit = { mod ->
        LazyVerticalGrid(
            columns = GridCells.Adaptive(112.dp),
            modifier = mod,
            horizontalArrangement = Arrangement.spacedBy(12.dp),
            verticalArrangement = Arrangement.spacedBy(12.dp),
        ) {
            item(span = { GridItemSpan(maxLineSpan) }) {
                ScreenTitle("Hangul — the Korean alphabet", "Tap a letter to hear it. Letters stack into syllable blocks: 한 = ㅎ + ㅏ + ㄴ")
            }
            JamoGroup.entries.forEach { group ->
                item(span = { GridItemSpan(maxLineSpan) }) {
                    Column(Modifier.padding(top = 8.dp)) {
                        Text(group.title, style = MaterialTheme.typography.titleLarge)
                        Text(group.description, style = MaterialTheme.typography.bodySmall)
                    }
                }
                items(Hangul.byGroup(group), key = { it.char }) { j ->
                    LetterTile(
                        jamo = j,
                        selected = j.char == selected,
                        practiced = state.progress.isLetterPracticed(j.char),
                        onClick = {
                            selected = j.char
                            state.speaker.speak(j.char)
                            if (!wide) showDialog = true
                        },
                    )
                }
            }
        }
    }

    val jamo = Hangul.find(selected) ?: Hangul.all.first()
    if (wide) {
        Row(Modifier.fillMaxSize().padding(24.dp), horizontalArrangement = Arrangement.spacedBy(24.dp)) {
            grid(Modifier.weight(1.4f).fillMaxHeight())
            Card(Modifier.weight(1f).fillMaxHeight()) {
                LetterDetail(state, jamo, Modifier.padding(28.dp))
            }
        }
    } else {
        grid(Modifier.fillMaxSize().padding(16.dp))
        if (showDialog) {
            AlertDialog(
                onDismissRequest = { showDialog = false },
                confirmButton = { TextButton(onClick = { showDialog = false }) { Text("Close") } },
                text = { LetterDetail(state, jamo, Modifier) },
            )
        }
    }
}

@Composable
private fun LetterTile(jamo: Jamo, selected: Boolean, practiced: Boolean, onClick: () -> Unit) {
    OutlinedCard(
        onClick = onClick,
        modifier = Modifier.aspectRatio(0.9f),
        border = BorderStroke(if (selected) 3.dp else 1.dp, if (selected) MaterialTheme.colorScheme.primary else MaterialTheme.colorScheme.outlineVariant),
        colors = CardDefaults.outlinedCardColors(
            containerColor = if (selected) MaterialTheme.colorScheme.primaryContainer else MaterialTheme.colorScheme.surface,
        ),
    ) {
        Box(Modifier.fillMaxSize()) {
            Column(Modifier.fillMaxSize(), horizontalAlignment = Alignment.CenterHorizontally, verticalArrangement = Arrangement.Center) {
                Text(jamo.char, fontSize = 46.sp)
                Text(jamo.sound, style = MaterialTheme.typography.labelLarge, color = MaterialTheme.colorScheme.onSurfaceVariant)
            }
            if (practiced) {
                Icon(
                    Icons.Outlined.CheckCircle, "Practiced",
                    tint = Good,
                    modifier = Modifier.align(Alignment.TopEnd).padding(6.dp),
                )
            }
        }
    }
}

@Composable
private fun LetterDetail(state: AppState, jamo: Jamo, modifier: Modifier) {
    Column(modifier.verticalScroll(rememberScrollState()), verticalArrangement = Arrangement.spacedBy(12.dp)) {
        Row(verticalAlignment = Alignment.CenterVertically) {
            Text(jamo.char, fontSize = 120.sp, color = MaterialTheme.colorScheme.primary)
            Spacer(Modifier.width(24.dp))
            Column {
                Text("Sound: ${jamo.sound}", style = MaterialTheme.typography.headlineSmall)
                Text("Name: ${jamo.name} (${jamo.nameRoman})", style = MaterialTheme.typography.titleMedium)
                Text(jamo.group.title, style = MaterialTheme.typography.bodyMedium, color = MaterialTheme.colorScheme.onSurfaceVariant)
            }
        }
        Row(verticalAlignment = Alignment.CenterVertically) {
            SpeakButton(state.speaker, jamo.char)
            Text("Hear the letter name", Modifier.padding(start = 8.dp))
        }
        if (jamo.tip.isNotBlank()) {
            Card(colors = CardDefaults.cardColors(containerColor = MaterialTheme.colorScheme.secondaryContainer)) {
                Text("💡 ${jamo.tip}", Modifier.padding(16.dp).fillMaxWidth())
            }
        }
        Text("Example", style = MaterialTheme.typography.titleMedium)
        Row(verticalAlignment = Alignment.CenterVertically) {
            Text(jamo.example, fontSize = 40.sp, fontWeight = FontWeight.Medium)
            Spacer(Modifier.width(16.dp))
            Column(Modifier.weight(1f)) {
                Text(jamo.exampleRoman, style = MaterialTheme.typography.titleMedium)
                Text(jamo.exampleMeaning, style = MaterialTheme.typography.bodyLarge)
            }
            SpeakButton(state.speaker, jamo.example)
        }
        if (jamo.group == JamoGroup.CONSONANT || jamo.group == JamoGroup.DOUBLE) {
            Text("With vowels", style = MaterialTheme.typography.titleMedium)
            Row(horizontalArrangement = Arrangement.spacedBy(10.dp)) {
                listOf("ㅏ", "ㅓ", "ㅗ", "ㅜ", "ㅡ", "ㅣ").forEach { v ->
                    val syl = Hangul.compose(jamo.char, v) ?: return@forEach
                    TextButton(onClick = { state.speaker.speak(syl) }) { Text(syl, fontSize = 30.sp) }
                }
            }
        } else {
            Text("With consonants", style = MaterialTheme.typography.titleMedium)
            Row(horizontalArrangement = Arrangement.spacedBy(10.dp)) {
                listOf("ㅇ", "ㄱ", "ㄴ", "ㅁ", "ㅅ", "ㅎ").forEach { c ->
                    val syl = Hangul.compose(c, jamo.char) ?: return@forEach
                    TextButton(onClick = { state.speaker.speak(syl) }) { Text(syl, fontSize = 30.sp) }
                }
            }
        }
        Spacer(Modifier.height(8.dp))
        Button(onClick = { state.practice(jamo.char) }) {
            Icon(Icons.Outlined.Draw, null)
            Spacer(Modifier.width(8.dp))
            Text("Practice writing ${jamo.char}")
        }
    }
}
