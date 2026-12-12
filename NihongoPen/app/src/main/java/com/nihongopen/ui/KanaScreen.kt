package com.nihongopen.ui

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
import androidx.compose.material3.SegmentedButton
import androidx.compose.material3.SegmentedButtonDefaults
import androidx.compose.material3.SingleChoiceSegmentedButtonRow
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
import com.nihongopen.data.Kana
import com.nihongopen.data.KanaGroup
import com.nihongopen.data.KanaInfo
import com.nihongopen.data.KanaScript

@Composable
fun KanaScreen(state: AppState) {
    var script by rememberSaveable { mutableStateOf(KanaScript.HIRAGANA) }
    var selected by rememberSaveable { mutableStateOf("あ") }
    val wide = LocalConfiguration.current.screenWidthDp >= 900
    var showDialog by rememberSaveable { mutableStateOf(false) }
    state.progress.version

    val grid: @Composable (Modifier) -> Unit = { mod ->
        LazyVerticalGrid(
            columns = GridCells.Adaptive(96.dp),
            modifier = mod,
            horizontalArrangement = Arrangement.spacedBy(10.dp),
            verticalArrangement = Arrangement.spacedBy(10.dp),
        ) {
            item(span = { GridItemSpan(maxLineSpan) }) {
                Column {
                    ScreenTitle(
                        "Kana — the Japanese syllabaries",
                        "Hiragana writes Japanese words and grammar; katakana writes foreign words and names. Tap a kana to hear it.",
                    )
                    SingleChoiceSegmentedButtonRow {
                        KanaScript.entries.forEachIndexed { i, s ->
                            SegmentedButton(
                                selected = script == s,
                                onClick = {
                                    script = s
                                    selected = Kana.convert(selected, s)
                                },
                                shape = SegmentedButtonDefaults.itemShape(i, KanaScript.entries.size),
                            ) { Text("${s.native}  ${s.title}") }
                        }
                    }
                }
            }
            KanaGroup.entries.forEach { group ->
                item(span = { GridItemSpan(maxLineSpan) }) {
                    Column(Modifier.padding(top = 8.dp)) {
                        Text(group.title, style = MaterialTheme.typography.titleLarge)
                        Text(group.description, style = MaterialTheme.typography.bodySmall)
                    }
                }
                items(Kana.byGroup(script, group), key = { it.char }) { k ->
                    KanaTile(
                        kana = k,
                        selected = k.char == selected,
                        practiced = state.progress.isLetterPracticed(k.char),
                        onClick = {
                            selected = k.char
                            state.speaker.speak(k.char)
                            if (!wide) showDialog = true
                        },
                    )
                }
            }
        }
    }

    val kana = Kana.find(selected) ?: Kana.of(script).first()
    if (wide) {
        Row(Modifier.fillMaxSize().padding(24.dp), horizontalArrangement = Arrangement.spacedBy(24.dp)) {
            grid(Modifier.weight(1.4f).fillMaxHeight())
            Card(Modifier.weight(1f).fillMaxHeight()) {
                KanaDetail(state, kana, Modifier.padding(28.dp))
            }
        }
    } else {
        grid(Modifier.fillMaxSize().padding(16.dp))
        if (showDialog) {
            AlertDialog(
                onDismissRequest = { showDialog = false },
                confirmButton = { TextButton(onClick = { showDialog = false }) { Text("Close") } },
                text = { KanaDetail(state, kana, Modifier) },
            )
        }
    }
}

@Composable
private fun KanaTile(kana: KanaInfo, selected: Boolean, practiced: Boolean, onClick: () -> Unit) {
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
                Text(kana.char, fontSize = if (kana.char.length > 1) 32.sp else 42.sp)
                Text(kana.romaji, style = MaterialTheme.typography.labelLarge, color = MaterialTheme.colorScheme.onSurfaceVariant)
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
private fun KanaDetail(state: AppState, kana: KanaInfo, modifier: Modifier) {
    Column(modifier.verticalScroll(rememberScrollState()), verticalArrangement = Arrangement.spacedBy(12.dp)) {
        Row(verticalAlignment = Alignment.CenterVertically) {
            Text(kana.char, fontSize = if (kana.char.length > 1) 96.sp else 120.sp, color = MaterialTheme.colorScheme.primary)
            Spacer(Modifier.width(24.dp))
            Column {
                Text("Sound: ${kana.romaji}", style = MaterialTheme.typography.headlineSmall)
                Text("${kana.script.title} • ${kana.group.title}", style = MaterialTheme.typography.bodyMedium, color = MaterialTheme.colorScheme.onSurfaceVariant)
                val other = if (kana.script == KanaScript.HIRAGANA) "Katakana" else "Hiragana"
                Text("$other: ${kana.counterpart}", style = MaterialTheme.typography.titleMedium)
                if (kana.origin.isNotEmpty()) {
                    Text("Comes from the kanji ${kana.origin}", style = MaterialTheme.typography.bodyMedium)
                }
                if (kana.group == KanaGroup.COMBO) {
                    Text("= ${kana.char[0]} + small ${kana.char[1]}", style = MaterialTheme.typography.titleMedium)
                }
            }
        }
        Row(verticalAlignment = Alignment.CenterVertically) {
            SpeakButton(state.speaker, kana.char)
            Text("Hear it", Modifier.padding(start = 8.dp))
        }
        if (kana.tip.isNotBlank()) {
            Card(colors = CardDefaults.cardColors(containerColor = MaterialTheme.colorScheme.secondaryContainer)) {
                Text("💡 ${kana.tip}", Modifier.padding(16.dp).fillMaxWidth())
            }
        }
        if (kana.example.isNotEmpty()) {
            Text("Example", style = MaterialTheme.typography.titleMedium)
            Row(verticalAlignment = Alignment.CenterVertically) {
                Text(kana.example, fontSize = 40.sp, fontWeight = FontWeight.Medium)
                Spacer(Modifier.width(16.dp))
                Column(Modifier.weight(1f)) {
                    Text(kana.exampleRoman, style = MaterialTheme.typography.titleMedium)
                    Text(kana.exampleMeaning, style = MaterialTheme.typography.bodyLarge)
                }
                SpeakButton(state.speaker, kana.example)
            }
        }
        // The same consonant across the five vowels (or the combinations of this kana).
        val row = Kana.rows.firstOrNull { r -> r.kana.any { it != null && Kana.convert(it, kana.script) == kana.char } }
        if (row != null) {
            Text("The ${if (row.label == "–") "vowel" else "${row.label}-"} row", style = MaterialTheme.typography.titleMedium)
            Row(horizontalArrangement = Arrangement.spacedBy(6.dp)) {
                row.kana.filterNotNull().forEach { h ->
                    val c = Kana.convert(h, kana.script)
                    TextButton(onClick = { state.speaker.speak(c) }) { Text(c, fontSize = 30.sp) }
                }
            }
        }
        Spacer(Modifier.height(8.dp))
        Button(onClick = { state.practice(kana.char) }) {
            Icon(Icons.Outlined.Draw, null)
            Spacer(Modifier.width(8.dp))
            Text("Practice writing ${kana.char}")
        }
    }
}
