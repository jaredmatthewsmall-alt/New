package com.nihongopen.ui

import androidx.compose.foundation.BorderStroke
import androidx.compose.foundation.background
import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.ExperimentalLayoutApi
import androidx.compose.foundation.layout.FlowRow
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxHeight
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.lazy.LazyColumn
import androidx.compose.foundation.lazy.LazyRow
import androidx.compose.foundation.lazy.grid.GridCells
import androidx.compose.foundation.lazy.grid.LazyVerticalGrid
import androidx.compose.foundation.lazy.grid.items
import androidx.compose.foundation.lazy.items
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.text.KeyboardActions
import androidx.compose.foundation.text.KeyboardOptions
import androidx.compose.foundation.verticalScroll
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.automirrored.outlined.ArrowBack
import androidx.compose.material.icons.automirrored.outlined.VolumeUp
import androidx.compose.material.icons.outlined.Add
import androidx.compose.material.icons.outlined.ArrowDropDown
import androidx.compose.material.icons.outlined.CheckCircle
import androidx.compose.material.icons.outlined.Close
import androidx.compose.material.icons.outlined.Delete
import androidx.compose.material.icons.outlined.Draw
import androidx.compose.material.icons.outlined.Edit
import androidx.compose.material.icons.outlined.Psychology
import androidx.compose.material.icons.outlined.Search
import androidx.compose.material3.AlertDialog
import androidx.compose.material3.AssistChip
import androidx.compose.material3.Button
import androidx.compose.material3.Card
import androidx.compose.material3.CardDefaults
import androidx.compose.material3.Checkbox
import androidx.compose.material3.FilledTonalIconButton
import androidx.compose.material3.CircularProgressIndicator
import androidx.compose.material3.DropdownMenu
import androidx.compose.material3.DropdownMenuItem
import androidx.compose.material3.FilledTonalButton
import androidx.compose.material3.FilterChip
import androidx.compose.material3.HorizontalDivider
import androidx.compose.material3.Icon
import androidx.compose.material3.IconButton
import androidx.compose.material3.LinearProgressIndicator
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.OutlinedButton
import androidx.compose.material3.OutlinedCard
import androidx.compose.material3.OutlinedTextField
import androidx.compose.material3.RadioButton
import androidx.compose.material3.SegmentedButton
import androidx.compose.material3.SegmentedButtonDefaults
import androidx.compose.material3.SingleChoiceSegmentedButtonRow
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.mutableStateListOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.produceState
import androidx.compose.runtime.remember
import androidx.compose.runtime.rememberCoroutineScope
import androidx.compose.runtime.saveable.rememberSaveable
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.platform.LocalConfiguration
import androidx.compose.ui.text.font.FontStyle
import androidx.compose.ui.text.input.ImeAction
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import com.nihongopen.data.BibleBooks
import com.nihongopen.data.JaText
import com.nihongopen.data.BibleVerse
import com.nihongopen.data.Book
import com.nihongopen.data.Progress.VerseMode
import com.nihongopen.data.SearchResult
import com.nihongopen.data.Verse
import com.nihongopen.data.VerseLibrary
import com.nihongopen.ink.Guide
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.delay
import kotlinx.coroutines.launch
import androidx.compose.material.icons.outlined.MusicNote
import com.nihongopen.data.Kana
import com.nihongopen.data.Song
import com.nihongopen.data.SongSection
import com.nihongopen.data.Songs

/** Worship songs: the whole song with readings and key words, and each section to read, copy-write and memorize. */
@Composable
fun SongsScreen(state: AppState) {
    var songId by rememberSaveable { mutableStateOf(Songs.all.first().id) }
    var sectionKey by rememberSaveable { mutableStateOf<String?>(null) }
    var tab by rememberSaveable { mutableStateOf(VerseTab.READ) }
    val song = Songs.find(songId) ?: Songs.all.first()
    val section = song.sections.firstOrNull { it.key == sectionKey }
    val wide = LocalConfiguration.current.screenWidthDp >= 900
    state.progress.version

    fun openSection(key: String?) { sectionKey = key; tab = VerseTab.READ }

    val detail: @Composable (Modifier) -> Unit = { mod ->
        if (section == null) {
            WholeSong(state, song, onSection = { openSection(it.key) }, modifier = mod)
        } else {
            SectionDetail(state, song, section, tab, { tab = it }, onBack = { openSection(null) }, modifier = mod)
        }
    }

    if (wide) {
        Row(Modifier.fillMaxSize().padding(24.dp), horizontalArrangement = Arrangement.spacedBy(24.dp)) {
            Column(Modifier.width(320.dp).fillMaxHeight().verticalScroll(rememberScrollState()), verticalArrangement = Arrangement.spacedBy(10.dp)) {
                Text("賛美 Songs", style = MaterialTheme.typography.headlineMedium)
                Songs.all.forEach { s ->
                    SongCard(s, selected = s.id == song.id) { songId = s.id; openSection(null) }
                }
                Text("Sections", style = MaterialTheme.typography.titleMedium, modifier = Modifier.padding(top = 8.dp))
                SectionItem("Whole song", "歌詞すべて", selected = section == null, done = false) { openSection(null) }
                song.sections.forEach { s ->
                    val v = song.verse(s)
                    SectionItem(s.labelEn, s.labelJa, selected = s == section,
                        done = state.progress.isVerseDone(v, VerseMode.COPY)) { openSection(s.key) }
                }
            }
            detail(Modifier.weight(1f).fillMaxHeight())
        }
    } else {
        Column(Modifier.fillMaxSize().padding(16.dp), verticalArrangement = Arrangement.spacedBy(8.dp)) {
            if (Songs.all.size > 1) {
                LazyRow(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                    items(Songs.all, key = { it.id }) { s ->
                        FilterChip(selected = s.id == song.id, onClick = { songId = s.id; openSection(null) }, label = { Text(s.titleJa) })
                    }
                }
            }
            LazyRow(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                item { FilterChip(selected = section == null, onClick = { openSection(null) }, label = { Text("Whole song") }) }
                items(song.sections, key = { it.key }) { s ->
                    FilterChip(selected = s == section, onClick = { openSection(s.key) }, label = { Text("${s.labelJa} ${s.labelEn}") })
                }
            }
            detail(Modifier.weight(1f).fillMaxWidth())
        }
    }
}

@Composable
private fun SongCard(song: Song, selected: Boolean, onClick: () -> Unit) {
    Card(
        onClick = onClick,
        colors = CardDefaults.cardColors(
            containerColor = if (selected) MaterialTheme.colorScheme.primaryContainer else MaterialTheme.colorScheme.surfaceContainerHigh,
        ),
        modifier = Modifier.fillMaxWidth(),
    ) {
        Row(Modifier.padding(16.dp), verticalAlignment = Alignment.CenterVertically) {
            Icon(Icons.Outlined.MusicNote, null, tint = MaterialTheme.colorScheme.primary)
            Spacer(Modifier.width(12.dp))
            Column {
                Text(song.titleJa, fontSize = 26.sp)
                Text(song.titleEn, style = MaterialTheme.typography.bodyMedium)
            }
        }
    }
}

@Composable
private fun SectionItem(en: String, ja: String, selected: Boolean, done: Boolean, onClick: () -> Unit) {
    OutlinedCard(
        onClick = onClick,
        colors = CardDefaults.outlinedCardColors(
            containerColor = if (selected) MaterialTheme.colorScheme.secondaryContainer else Color.Transparent,
        ),
        modifier = Modifier.fillMaxWidth(),
    ) {
        Row(Modifier.padding(horizontal = 16.dp, vertical = 12.dp), verticalAlignment = Alignment.CenterVertically) {
            Text(ja, style = MaterialTheme.typography.titleMedium, modifier = Modifier.width(110.dp))
            Text(en, style = MaterialTheme.typography.bodyMedium, modifier = Modifier.weight(1f))
            if (done) Icon(Icons.Outlined.CheckCircle, "Copy-written", tint = Good, modifier = Modifier.size(20.dp))
        }
    }
}

private enum class SongTab(val label: String) { LYRICS("Lyrics 歌詞"), WORDS("Words"), BEATS("Chorus beats"), SOUNDS("Pronunciation"), PLAN("7-day plan") }

private fun Song.say(text: String) = sayAs.fold(text) { t, (w, r) -> t.replace(w, r) }

@Composable
private fun WholeSong(state: AppState, song: Song, onSection: (SongSection) -> Unit, modifier: Modifier) {
    var tab by rememberSaveable { mutableStateOf(SongTab.LYRICS) }
    var slow by rememberSaveable { mutableStateOf(false) }

    fun speak(text: String) {
        val old = state.speaker.rate
        state.speaker.rate = if (slow) 0.55f else 0.85f
        state.speaker.speak(song.say(text))
        state.speaker.rate = old
    }

    Column(modifier, verticalArrangement = Arrangement.spacedBy(12.dp)) {
        Row(verticalAlignment = Alignment.CenterVertically) {
            Column(Modifier.weight(1f)) {
                Text(song.titleJa, style = MaterialTheme.typography.headlineLarge, color = MaterialTheme.colorScheme.primary)
                Text(song.titleEn, style = MaterialTheme.typography.titleMedium)
            }
            FilterChip(selected = slow, onClick = { slow = !slow }, label = { Text("Slow") })
            Spacer(Modifier.width(8.dp))
            FilledTonalButton(onClick = { speak(song.japanese) }, enabled = state.speaker.available) {
                Icon(Icons.AutoMirrored.Outlined.VolumeUp, null); Spacer(Modifier.width(8.dp)); Text("Listen to all")
            }
        }
        LazyRow(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
            items(SongTab.entries) { t -> FilterChip(selected = tab == t, onClick = { tab = t }, label = { Text(t.label) }) }
        }
        Column(Modifier.weight(1f).verticalScroll(rememberScrollState()), verticalArrangement = Arrangement.spacedBy(16.dp)) {
            when (tab) {
                SongTab.LYRICS -> Lyrics(song, onSection, ::speak)
                SongTab.WORDS -> Words(state, song, ::speak)
                SongTab.BEATS -> Beats(song, ::speak)
                SongTab.SOUNDS -> Sounds(song, ::speak)
                SongTab.PLAN -> Plan(state, song, onSection, onTab = { tab = it })
            }
        }
    }
}

@OptIn(ExperimentalLayoutApi::class)
@Composable
private fun Lyrics(song: Song, onSection: (SongSection) -> Unit, speak: (String) -> Unit) {
    var showRomaji by rememberSaveable { mutableStateOf(true) }
    var showKana by rememberSaveable { mutableStateOf(false) }
    var showEnglish by rememberSaveable { mutableStateOf(true) }

    Text(song.note, style = MaterialTheme.typography.bodySmall, color = MaterialTheme.colorScheme.onSurfaceVariant)
    FlowRow(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
        FilterChip(selected = showRomaji, onClick = { showRomaji = !showRomaji }, label = { Text("Romaji") })
        FilterChip(selected = showKana, onClick = { showKana = !showKana }, label = { Text("かな reading") })
        FilterChip(selected = showEnglish, onClick = { showEnglish = !showEnglish }, label = { Text("English") })
    }
    song.sections.forEach { s ->
        Card(colors = CardDefaults.cardColors(containerColor = MaterialTheme.colorScheme.surfaceContainerLow)) {
            Column(Modifier.padding(20.dp).fillMaxWidth(), verticalArrangement = Arrangement.spacedBy(10.dp)) {
                Row(verticalAlignment = Alignment.CenterVertically) {
                    Text("${s.labelJa}  ", style = MaterialTheme.typography.titleLarge, color = MaterialTheme.colorScheme.primary)
                    Text(s.labelEn, style = MaterialTheme.typography.titleMedium, modifier = Modifier.weight(1f))
                    FilledTonalIconButton(onClick = { speak(s.lines.joinToString(" ") { it.japanese }) }) {
                        Icon(Icons.AutoMirrored.Outlined.VolumeUp, "Listen to ${s.labelEn}")
                    }
                    Spacer(Modifier.width(8.dp))
                    OutlinedButton(onClick = { onSection(s) }) {
                        Icon(Icons.Outlined.Draw, null); Spacer(Modifier.width(6.dp)); Text("Practice")
                    }
                }
                s.lines.forEach { line ->
                    Column(
                        Modifier.fillMaxWidth().clip(RoundedCornerShape(8.dp)).clickable { speak(line.japanese) }.padding(vertical = 4.dp),
                    ) {
                        Text(line.japanese, fontSize = 28.sp, lineHeight = 38.sp)
                        if (showRomaji) Text(line.romaji, style = MaterialTheme.typography.titleMedium, color = MaterialTheme.colorScheme.secondary)
                        if (showKana) Text(line.kana, style = MaterialTheme.typography.bodyLarge, color = MaterialTheme.colorScheme.tertiary)
                        if (showEnglish) Text(line.english, style = MaterialTheme.typography.bodyLarge, fontStyle = FontStyle.Italic,
                            color = MaterialTheme.colorScheme.onSurfaceVariant)
                    }
                }
            }
        }
    }
    Text("Tap a line to hear it.", style = MaterialTheme.typography.bodySmall, color = MaterialTheme.colorScheme.onSurfaceVariant)
}

@Composable
private fun Words(state: AppState, song: Song, speak: (String) -> Unit) {
    Text("Important words to practise. Tap a row to hear it; ✎ writes it with the S Pen.", style = MaterialTheme.typography.bodyMedium)
    Card(colors = CardDefaults.cardColors(containerColor = MaterialTheme.colorScheme.surfaceContainerHigh)) {
        Column(Modifier.padding(vertical = 8.dp)) {
            Row(Modifier.padding(horizontal = 16.dp, vertical = 4.dp)) {
                listOf("Japanese" to 1.1f, "Romaji" to 0.9f, "Sounds like" to 1.1f, "Meaning" to 1.1f).forEach { (h, w) ->
                    Text(h, style = MaterialTheme.typography.labelLarge, color = MaterialTheme.colorScheme.onSurfaceVariant, modifier = Modifier.weight(w))
                }
                Spacer(Modifier.width(96.dp))
            }
            song.words.forEach { w ->
                HorizontalDivider()
                Row(Modifier.clickable { speak(w.kana) }.padding(horizontal = 16.dp, vertical = 8.dp), verticalAlignment = Alignment.CenterVertically) {
                    Column(Modifier.weight(1.1f)) {
                        Text(w.japanese, fontSize = 26.sp, color = MaterialTheme.colorScheme.primary)
                        if (w.kana != w.japanese) Text(w.kana, style = MaterialTheme.typography.bodySmall)
                    }
                    Text(w.roman, style = MaterialTheme.typography.bodyLarge, modifier = Modifier.weight(0.9f))
                    Text(w.soundsLike, style = MaterialTheme.typography.bodyLarge, color = MaterialTheme.colorScheme.secondary, modifier = Modifier.weight(1.1f))
                    Text(w.english, style = MaterialTheme.typography.bodyLarge, modifier = Modifier.weight(1.1f))
                    SpeakButton(state.speaker, w.kana)
                    IconButton(onClick = { state.practice(w.japanese) }) { Icon(Icons.Outlined.Draw, "Write ${w.japanese}") }
                }
            }
        }
    }
    Text("These words are also a flashcard category (Cards › Song: ${song.titleJa}).", style = MaterialTheme.typography.bodySmall,
        color = MaterialTheme.colorScheme.onSurfaceVariant)
}

@OptIn(ExperimentalLayoutApi::class)
@Composable
private fun Beats(song: Song, speak: (String) -> Unit) {
    Text("Start with the chorus, since it repeats throughout the song. Tap a beat to hear it (try Slow).", style = MaterialTheme.typography.bodyMedium)
    song.beats.forEach { line ->
        Card(colors = CardDefaults.cardColors(containerColor = MaterialTheme.colorScheme.surfaceContainerLow)) {
            Column(Modifier.padding(20.dp).fillMaxWidth(), verticalArrangement = Arrangement.spacedBy(12.dp)) {
                Row(verticalAlignment = Alignment.CenterVertically) {
                    Text(line.title.uppercase(), style = MaterialTheme.typography.labelLarge, color = MaterialTheme.colorScheme.primary, modifier = Modifier.weight(1f))
                    FilledTonalIconButton(onClick = { speak(line.japanese) }) { Icon(Icons.AutoMirrored.Outlined.VolumeUp, "Listen") }
                }
                Text(line.japanese, fontSize = 30.sp)
                FlowRow(horizontalArrangement = Arrangement.spacedBy(12.dp), verticalArrangement = Arrangement.spacedBy(12.dp)) {
                    line.beats.forEachIndexed { i, (ja, romaji, sounds) ->
                        OutlinedCard(onClick = { speak(ja) }) {
                            Column(Modifier.padding(14.dp)) {
                                Text("${i + 1}", style = MaterialTheme.typography.labelMedium, color = MaterialTheme.colorScheme.onSurfaceVariant)
                                Text(ja, fontSize = 26.sp, color = MaterialTheme.colorScheme.primary)
                                Text(romaji, style = MaterialTheme.typography.titleMedium)
                                Text(sounds, style = MaterialTheme.typography.bodyMedium, color = MaterialTheme.colorScheme.secondary)
                            }
                        }
                    }
                }
                Text(line.english, style = MaterialTheme.typography.bodyLarge, fontStyle = FontStyle.Italic, color = MaterialTheme.colorScheme.onSurfaceVariant)
            }
        }
    }
}

@Composable
private fun Sounds(song: Song, speak: (String) -> Unit) {
    Text("Japanese vowels", style = MaterialTheme.typography.titleLarge)
    Text("Japanese vowels always sound the same, unlike English vowels.", style = MaterialTheme.typography.bodyMedium)
    val vowelKana = listOf("あ", "い", "う", "え", "お")
    Card(colors = CardDefaults.cardColors(containerColor = MaterialTheme.colorScheme.surfaceContainerHigh)) {
        Column(Modifier.padding(vertical = 8.dp)) {
            Song.VOWELS.forEachIndexed { i, (v, said, example) ->
                if (i > 0) HorizontalDivider()
                Row(Modifier.clickable { speak(vowelKana[i]) }.padding(horizontal = 16.dp, vertical = 10.dp), verticalAlignment = Alignment.CenterVertically) {
                    Text(vowelKana[i], fontSize = 28.sp, color = MaterialTheme.colorScheme.primary, modifier = Modifier.width(56.dp))
                    Text(v, style = MaterialTheme.typography.titleLarge, modifier = Modifier.width(48.dp))
                    Text(said, style = MaterialTheme.typography.bodyLarge, modifier = Modifier.weight(1f))
                    Text("as in “$example”", style = MaterialTheme.typography.bodyLarge, color = MaterialTheme.colorScheme.onSurfaceVariant, modifier = Modifier.weight(1f))
                    Icon(Icons.AutoMirrored.Outlined.VolumeUp, null, tint = MaterialTheme.colorScheme.onSurfaceVariant)
                }
            }
        }
    }
    Text("Important pronunciation notes", style = MaterialTheme.typography.titleLarge)
    song.pronunciationNotes.forEach { n ->
        Row { Text("•  ", style = MaterialTheme.typography.bodyLarge); Text(n, style = MaterialTheme.typography.bodyLarge) }
    }
}

@Composable
private fun Plan(state: AppState, song: Song, onSection: (SongSection) -> Unit, onTab: (SongTab) -> Unit) {
    state.progress.version
    val done = song.plan.count { state.progress.isPlanDayDone(song.id, it.day) }
    Text("Seven-day learning plan", style = MaterialTheme.typography.titleLarge)
    LinearProgressIndicator(progress = { done / song.plan.size.toFloat() }, modifier = Modifier.fillMaxWidth())
    Text("$done of ${song.plan.size} days done", style = MaterialTheme.typography.bodyMedium)
    song.plan.forEach { d ->
        val checked = state.progress.isPlanDayDone(song.id, d.day)
        OutlinedCard(modifier = Modifier.fillMaxWidth()) {
            Row(Modifier.padding(horizontal = 12.dp, vertical = 8.dp), verticalAlignment = Alignment.CenterVertically) {
                Checkbox(checked = checked, onCheckedChange = { state.progress.setPlanDay(song.id, d.day, it) })
                Text("Day ${d.day}", style = MaterialTheme.typography.titleMedium, color = MaterialTheme.colorScheme.primary, modifier = Modifier.width(72.dp))
                Text(d.text, style = MaterialTheme.typography.bodyLarge, modifier = Modifier.weight(1f))
                TextButton(onClick = {
                    val section = d.sectionKey?.let { k -> song.sections.firstOrNull { it.key == k } }
                    when {
                        section != null -> onSection(section)
                        d.day == 1 -> onTab(SongTab.BEATS)
                        else -> onTab(SongTab.LYRICS)
                    }
                }) { Text("Open") }
            }
        }
    }
}

@Composable
private fun SectionDetail(
    state: AppState, song: Song, section: SongSection, tab: VerseTab, onTab: (VerseTab) -> Unit,
    onBack: () -> Unit, modifier: Modifier,
) {
    val verse = state.library.withKeyEdits(song.verse(section))
    Column(modifier, verticalArrangement = Arrangement.spacedBy(12.dp)) {
        Row(verticalAlignment = Alignment.CenterVertically) {
            IconButton(onClick = onBack) { Icon(Icons.AutoMirrored.Outlined.ArrowBack, "Whole song") }
            Column(Modifier.weight(1f)) {
                Text("${song.titleJa} ・ ${section.labelJa}", style = MaterialTheme.typography.headlineMedium, color = MaterialTheme.colorScheme.primary)
                Text("${song.titleEn} · ${section.labelEn}", style = MaterialTheme.typography.bodyMedium, color = MaterialTheme.colorScheme.onSurfaceVariant)
            }
            SingleChoiceSegmentedButtonRow {
                VerseTab.entries.forEachIndexed { i, t ->
                    SegmentedButton(selected = tab == t, onClick = { onTab(t) },
                        shape = SegmentedButtonDefaults.itemShape(i, VerseTab.entries.size)) { Text(t.label) }
                }
            }
        }
        androidx.compose.runtime.key(verse.id, tab) {
            when (tab) {
                VerseTab.READ -> ReadVerse(state, verse, onCopy = { onTab(VerseTab.COPY) }, onMemorize = { onTab(VerseTab.MEMORIZE) })
                VerseTab.COPY -> CopyVerse(state, verse, onDone = { onTab(VerseTab.READ) })
                VerseTab.MEMORIZE -> MemorizeVerse(state, verse, onDone = { onTab(VerseTab.READ) })
            }
        }
    }
}
