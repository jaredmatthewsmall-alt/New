package com.nihongopen.ui

import androidx.compose.foundation.BorderStroke
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.ExperimentalLayoutApi
import androidx.compose.foundation.layout.FlowRow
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
import androidx.compose.material.icons.outlined.Search
import androidx.compose.material3.AlertDialog
import androidx.compose.material3.AssistChip
import androidx.compose.material3.Button
import androidx.compose.material3.Card
import androidx.compose.material3.CardDefaults
import androidx.compose.material3.FilterChip
import androidx.compose.material3.HorizontalDivider
import androidx.compose.material3.Icon
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.OutlinedCard
import androidx.compose.material3.OutlinedTextField
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.saveable.rememberSaveable
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.platform.LocalConfiguration
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import com.nihongopen.data.Kana
import com.nihongopen.data.KanaScript
import com.nihongopen.data.Kanji
import com.nihongopen.data.KanjiDict

/** Search kanji by the character, an English meaning or a reading (kana or romaji). */
private fun Kanji.matches(q: String): Boolean {
    if (q.isBlank()) return true
    val t = q.trim().lowercase()
    if (char == t) return true
    if (t.any { Kana.isKana(it) }) {
        val h = Kana.convert(t, KanaScript.HIRAGANA)
        return on.any { it == h } || kunPlain.any { it.startsWith(h) }
    }
    if (meanings.any { m -> m.lowercase().split(' ', ',').any { it == t } || m.lowercase() == t }) return true
    return (on + kunPlain).any { Kana.romaji(it) == t }
}

@OptIn(ExperimentalLayoutApi::class)
@Composable
fun KanjiScreen(state: AppState) {
    var level by rememberSaveable { mutableIntStateOf(5) }
    var query by rememberSaveable { mutableStateOf("") }
    var selected by rememberSaveable { mutableStateOf("日") }
    var showDialog by rememberSaveable { mutableStateOf(false) }
    val wide = LocalConfiguration.current.screenWidthDp >= 900
    state.progress.version

    val list = remember(level, query) {
        if (query.isBlank()) KanjiDict.level(level) else KanjiDict.all.filter { it.matches(query) }
    }

    val grid: @Composable (Modifier) -> Unit = { mod ->
        LazyVerticalGrid(
            columns = GridCells.Adaptive(86.dp),
            modifier = mod,
            horizontalArrangement = Arrangement.spacedBy(8.dp),
            verticalArrangement = Arrangement.spacedBy(8.dp),
        ) {
            item(span = { GridItemSpan(maxLineSpan) }) {
                Column(verticalArrangement = Arrangement.spacedBy(8.dp)) {
                    ScreenTitle(
                        "Kanji — 漢字",
                        "All ${KanjiDict.all.size} kanji of the JLPT, from N5 (beginner) to N1. Each one has stroke order for writing practice.",
                    )
                    FlowRow(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                        KanjiDict.levels.forEach { n ->
                            val total = KanjiDict.level(n).size
                            FilterChip(
                                selected = query.isBlank() && level == n,
                                onClick = { level = n; query = "" },
                                label = { Text("N$n  ${state.progress.kanjiPracticed(n)}/$total") },
                            )
                        }
                    }
                    OutlinedTextField(
                        query, { query = it }, singleLine = true,
                        modifier = Modifier.fillMaxWidth(),
                        leadingIcon = { Icon(Icons.Outlined.Search, null) },
                        placeholder = { Text("Search: water · みず · mizu · 水") },
                    )
                    if (query.isNotBlank()) Text("${list.size} found", style = MaterialTheme.typography.labelLarge)
                }
            }
            items(list, key = { it.char }) { k ->
                KanjiTile(
                    k, selected = k.char == selected, practiced = state.progress.isLetterPracticed(k.char),
                    onClick = {
                        selected = k.char
                        if (!wide) showDialog = true
                    },
                )
            }
        }
    }

    val kanji = KanjiDict.find(selected) ?: KanjiDict.all.firstOrNull()
    if (kanji == null) {
        Text("Loading kanji…", Modifier.padding(32.dp))
        return
    }
    if (wide) {
        Row(Modifier.fillMaxSize().padding(24.dp), horizontalArrangement = Arrangement.spacedBy(24.dp)) {
            grid(Modifier.weight(1.3f).fillMaxHeight())
            Card(Modifier.weight(1f).fillMaxHeight()) { KanjiDetail(state, kanji, Modifier.padding(28.dp)) }
        }
    } else {
        grid(Modifier.fillMaxSize().padding(16.dp))
        if (showDialog) {
            AlertDialog(
                onDismissRequest = { showDialog = false },
                confirmButton = { TextButton(onClick = { showDialog = false }) { Text("Close") } },
                text = { KanjiDetail(state, kanji, Modifier) },
            )
        }
    }
}

@Composable
private fun KanjiTile(k: Kanji, selected: Boolean, practiced: Boolean, onClick: () -> Unit) {
    OutlinedCard(
        onClick = onClick,
        modifier = Modifier.aspectRatio(0.85f),
        border = BorderStroke(if (selected) 3.dp else 1.dp, if (selected) MaterialTheme.colorScheme.primary else MaterialTheme.colorScheme.outlineVariant),
        colors = CardDefaults.outlinedCardColors(
            containerColor = if (selected) MaterialTheme.colorScheme.primaryContainer else MaterialTheme.colorScheme.surface,
        ),
    ) {
        Box(Modifier.fillMaxSize()) {
            Column(Modifier.fillMaxSize().padding(4.dp), horizontalAlignment = Alignment.CenterHorizontally, verticalArrangement = Arrangement.Center) {
                Text(k.char, fontSize = 38.sp)
                Text(
                    k.meanings.firstOrNull().orEmpty().lowercase(), style = MaterialTheme.typography.labelSmall,
                    color = MaterialTheme.colorScheme.onSurfaceVariant, maxLines = 1, overflow = TextOverflow.Ellipsis,
                )
            }
            if (practiced) Icon(Icons.Outlined.CheckCircle, "Practiced", tint = Good, modifier = Modifier.align(Alignment.TopEnd).padding(4.dp))
        }
    }
}

@OptIn(ExperimentalLayoutApi::class)
@Composable
fun KanjiDetail(state: AppState, k: Kanji, modifier: Modifier) {
    Column(modifier.verticalScroll(rememberScrollState()), verticalArrangement = Arrangement.spacedBy(12.dp)) {
        Row(verticalAlignment = Alignment.CenterVertically) {
            Text(k.char, fontSize = 120.sp, color = MaterialTheme.colorScheme.primary)
            Spacer(Modifier.width(24.dp))
            Column(verticalArrangement = Arrangement.spacedBy(4.dp)) {
                Text(k.meaning, style = MaterialTheme.typography.headlineSmall)
                Text(
                    "JLPT N${k.jlpt} • ${k.strokes} strokes" + if (k.grade > 0) " • school grade ${k.grade}" else "",
                    style = MaterialTheme.typography.bodyMedium, color = MaterialTheme.colorScheme.onSurfaceVariant,
                )
            }
        }
        if (k.on.isNotEmpty()) {
            Text("On'yomi (Chinese reading — used in compound words)", style = MaterialTheme.typography.labelLarge)
            FlowRow(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                k.on.zip(k.onKatakana).forEach { (h, kata) ->
                    AssistChip(onClick = { state.speaker.speak(h) }, label = { Text("$kata  ${Kana.romaji(h)}", fontSize = 18.sp) })
                }
            }
        }
        if (k.kun.isNotEmpty()) {
            Text("Kun'yomi (Japanese reading — used alone; kana in brackets are written after the kanji)", style = MaterialTheme.typography.labelLarge)
            FlowRow(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                k.kun.zip(k.kunPlain).forEach { (shown, plain) ->
                    AssistChip(onClick = { state.speaker.speak(plain) }, label = { Text("$shown  ${Kana.romaji(plain)}", fontSize = 18.sp) })
                }
            }
        }
        if (k.examples.isNotEmpty()) {
            HorizontalDivider()
            Text("Example words", style = MaterialTheme.typography.titleMedium)
            k.examples.forEach { e ->
                Row(verticalAlignment = Alignment.CenterVertically) {
                    Text(e.word, fontSize = 32.sp, modifier = Modifier.width(140.dp))
                    Column(Modifier.weight(1f)) {
                        Text("${e.reading}  ${Kana.romaji(e.reading)}", style = MaterialTheme.typography.titleMedium)
                        Text(e.meaning, style = MaterialTheme.typography.bodyMedium)
                    }
                    SpeakButton(state.speaker, e.reading)
                }
            }
        }
        Spacer(Modifier.height(8.dp))
        Button(onClick = { state.practice(k.char) }) {
            Icon(Icons.Outlined.Draw, null)
            Spacer(Modifier.width(8.dp))
            Text("Practice writing ${k.char}")
        }
    }
}
