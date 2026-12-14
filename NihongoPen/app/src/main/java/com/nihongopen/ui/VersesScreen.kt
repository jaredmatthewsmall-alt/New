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
import kotlinx.coroutines.withContext

internal enum class VerseTab(val label: String) { READ("Read"), COPY("筆写 Copy-write"), MEMORIZE("Memorize") }
private enum class Section(val label: String) { MINE("My verses"), BIBLE("Bible") }

@Composable
fun VersesScreen(state: AppState) {
    var section by rememberSaveable { mutableStateOf(Section.MINE) }
    var theme by rememberSaveable { mutableStateOf<String?>(null) }
    var selectedId by rememberSaveable { mutableStateOf<String?>(null) }
    var tab by rememberSaveable { mutableStateOf(VerseTab.READ) }
    // Bible browser state
    var query by rememberSaveable { mutableStateOf("") }
    var bookNum by rememberSaveable { mutableStateOf<Int?>(null) }
    var chapter by rememberSaveable { mutableStateOf<Int?>(null) }
    val selection = remember { mutableStateListOf<BibleVerse>() }

    val lib = state.library
    val all = lib.verses()
    state.progress.version
    val verse = all.firstOrNull { it.id == selectedId } ?: all.first()
    val list = all.filter { theme == null || it.themeJa == theme }
    val wide = LocalConfiguration.current.screenWidthDp >= 900

    fun open(id: String) { selectedId = id; tab = VerseTab.READ; section = Section.MINE; theme = null }

    val sectionPicker: @Composable () -> Unit = {
        SingleChoiceSegmentedButtonRow(Modifier.fillMaxWidth()) {
            Section.entries.forEachIndexed { i, s ->
                SegmentedButton(selected = section == s, onClick = { section = s },
                    shape = SegmentedButtonDefaults.itemShape(i, Section.entries.size)) { Text(s.label) }
            }
        }
    }
    val detail: @Composable (Modifier) -> Unit = { mod ->
        VerseDetail(state, verse, tab, { tab = it }, onRemoved = { selectedId = null }, modifier = mod)
    }
    val results: @Composable (Modifier) -> Unit = { mod ->
        BibleResults(state, query, bookNum, chapter, selection, onSaved = ::open, modifier = mod)
    }
    val nav: @Composable (Modifier) -> Unit = { mod ->
        BibleNav(state, query, { query = it; selection.clear() }, bookNum, { bookNum = it; chapter = null },
            chapter, { chapter = it; query = ""; selection.clear() }, mod)
    }

    if (wide) {
        Row(Modifier.fillMaxSize().padding(24.dp), horizontalArrangement = Arrangement.spacedBy(24.dp)) {
            Column(Modifier.width(340.dp).fillMaxHeight(), verticalArrangement = Arrangement.spacedBy(10.dp)) {
                Text("聖書 Bible verses", style = MaterialTheme.typography.headlineMedium)
                sectionPicker()
                if (section == Section.MINE) {
                    ThemeChips(state, theme) { theme = it }
                    LazyColumn(verticalArrangement = Arrangement.spacedBy(8.dp), modifier = Modifier.weight(1f)) {
                        items(list, key = { it.id }) { v -> VerseListItem(state, v, v.id == verse.id) { selectedId = v.id; tab = VerseTab.READ } }
                    }
                } else {
                    nav(Modifier.weight(1f))
                }
            }
            if (section == Section.MINE) detail(Modifier.weight(1f).fillMaxHeight())
            else results(Modifier.weight(1f).fillMaxHeight())
        }
    } else {
        Column(Modifier.fillMaxSize().padding(16.dp), verticalArrangement = Arrangement.spacedBy(8.dp)) {
            sectionPicker()
            if (section == Section.MINE) {
                ThemeChips(state, theme) { theme = it }
                LazyRow(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                    items(list, key = { it.id }) { v ->
                        FilterChip(selected = v.id == verse.id, onClick = { selectedId = v.id; tab = VerseTab.READ }, label = { Text(v.refJa) })
                    }
                }
                detail(Modifier.weight(1f).fillMaxWidth())
            } else if (query.isBlank() && chapter == null) {
                nav(Modifier.weight(1f))
            } else {
                TextButton(onClick = { query = ""; chapter = null; selection.clear() }) {
                    Icon(Icons.AutoMirrored.Outlined.ArrowBack, null); Text(" Books & search")
                }
                results(Modifier.weight(1f).fillMaxWidth())
            }
        }
    }
}

// ------------------------------------------------------------------------------------ themes

@OptIn(ExperimentalLayoutApi::class)
@Composable
private fun ThemeChips(state: AppState, theme: String?, onSelect: (String?) -> Unit) {
    var creating by remember { mutableStateOf(false) }
    var deleting by remember { mutableStateOf<VerseLibrary.Theme?>(null) }
    val lib = state.library
    FlowRow(horizontalArrangement = Arrangement.spacedBy(6.dp)) {
        FilterChip(selected = theme == null, onClick = { onSelect(null) }, label = { Text("All") })
        lib.themes().forEach { t ->
            val count = lib.versesIn(t.ja).size
            FilterChip(
                selected = theme == t.ja,
                onClick = { onSelect(t.ja) },
                label = { Text("${t.ja} ${t.en} ($count)") },
                trailingIcon = if (t.custom && theme == t.ja && (t.ja != VerseLibrary.DEFAULT_THEME || count == 0)) {
                    { Icon(Icons.Outlined.Close, "Delete theme", Modifier.size(18.dp).clickable { deleting = t }) }
                } else null,
            )
        }
        AssistChip(onClick = { creating = true }, label = { Text("New theme") },
            leadingIcon = { Icon(Icons.Outlined.Add, null, Modifier.size(18.dp)) })
    }
    if (creating) NewThemeDialog(state, onDismiss = { creating = false }) { creating = false; onSelect(it) }
    deleting?.let { t ->
        AlertDialog(
            onDismissRequest = { deleting = null },
            title = { Text("Delete theme “${t.ja}”?") },
            text = { Text("Its verses move to “${VerseLibrary.DEFAULT_THEME} ${VerseLibrary.DEFAULT_THEME_EN}”. Nothing is lost.") },
            confirmButton = { TextButton(onClick = { lib.deleteTheme(t.ja); deleting = null; onSelect(null) }) { Text("Delete") } },
            dismissButton = { TextButton(onClick = { deleting = null }) { Text("Cancel") } },
        )
    }
}

@Composable
private fun NewThemeDialog(state: AppState, onDismiss: () -> Unit, onCreated: (String) -> Unit) {
    var ja by remember { mutableStateOf("") }
    var en by remember { mutableStateOf("") }
    var error by remember { mutableStateOf<String?>(null) }
    AlertDialog(
        onDismissRequest = onDismiss,
        title = { Text("New theme") },
        text = {
            Column(verticalArrangement = Arrangement.spacedBy(10.dp)) {
                OutlinedTextField(ja, { ja = it; error = null }, label = { Text("Theme name (e.g. 感謝)") }, singleLine = true, isError = error != null)
                OutlinedTextField(en, { en = it }, label = { Text("English name (optional, e.g. Thanksgiving)") }, singleLine = true)
                error?.let { Text(it, color = MaterialTheme.colorScheme.error) }
            }
        },
        confirmButton = {
            TextButton(onClick = {
                if (state.library.addTheme(ja, en)) onCreated(ja.trim())
                else error = if (ja.isBlank()) "Enter a name" else "That theme already exists"
            }) { Text("Create") }
        },
        dismissButton = { TextButton(onClick = onDismiss) { Text("Cancel") } },
    )
}

@Composable
private fun VerseListItem(state: AppState, v: Verse, selected: Boolean, onClick: () -> Unit) {
    OutlinedCard(
        onClick = onClick,
        border = BorderStroke(if (selected) 2.dp else 1.dp, if (selected) MaterialTheme.colorScheme.primary else MaterialTheme.colorScheme.outlineVariant),
        colors = CardDefaults.outlinedCardColors(
            containerColor = if (selected) MaterialTheme.colorScheme.primaryContainer else MaterialTheme.colorScheme.surface,
        ),
    ) {
        Column(Modifier.padding(14.dp).fillMaxWidth()) {
            Row(verticalAlignment = Alignment.CenterVertically) {
                Text(v.refJa, style = MaterialTheme.typography.titleMedium, modifier = Modifier.weight(1f))
                if (state.progress.isVerseDone(v, VerseMode.COPY)) DoneBadge("筆写")
                if (state.progress.isVerseDone(v, VerseMode.MEMORIZE)) DoneBadge("暗唱")
            }
            Text(v.japanese, style = MaterialTheme.typography.bodyMedium, maxLines = 1, overflow = TextOverflow.Ellipsis)
        }
    }
}

@Composable
private fun DoneBadge(label: String) {
    Row(Modifier.padding(start = 6.dp), verticalAlignment = Alignment.CenterVertically) {
        Icon(Icons.Outlined.CheckCircle, null, tint = Good, modifier = Modifier.size(14.dp))
        Text(label, style = MaterialTheme.typography.labelSmall, color = Good)
    }
}

// ------------------------------------------------------------------------------------ Bible browser

@Composable
private fun BibleNav(
    state: AppState,
    query: String, onQuery: (String) -> Unit,
    bookNum: Int?, onBook: (Int?) -> Unit,
    chapter: Int?, onChapter: (Int) -> Unit,
    modifier: Modifier,
) {
    val text = state.bible.text
    Column(modifier, verticalArrangement = Arrangement.spacedBy(8.dp)) {
        OutlinedTextField(
            value = query, onValueChange = onQuery,
            modifier = Modifier.fillMaxWidth(),
            singleLine = true,
            leadingIcon = { Icon(Icons.Outlined.Search, null) },
            trailingIcon = if (query.isNotEmpty()) { { IconButton(onClick = { onQuery("") }) { Icon(Icons.Outlined.Close, "Clear") } } } else null,
            placeholder = { Text("ヨハネ 3:16 · Psalm 23 · 愛 · shepherd") },
            keyboardOptions = KeyboardOptions(imeAction = ImeAction.Search),
            keyboardActions = KeyboardActions(onSearch = {}),
        )
        Text("Search a reference (Japanese or English) or any word.", style = MaterialTheme.typography.bodySmall,
            color = MaterialTheme.colorScheme.onSurfaceVariant)
        if (text == null) {
            Row(verticalAlignment = Alignment.CenterVertically) {
                CircularProgressIndicator(Modifier.size(16.dp), strokeWidth = 2.dp); Text("  Loading the Bible…")
            }
            return@Column
        }
        val book = bookNum?.let { BibleBooks.byNum(it) }
        if (book == null) {
            LazyColumn(Modifier.weight(1f)) {
                listOf("旧約 Old Testament" to true, "新約 New Testament" to false).forEach { (title, ot) ->
                    item { Text(title, style = MaterialTheme.typography.titleMedium, modifier = Modifier.padding(top = 10.dp, bottom = 4.dp)) }
                    items(BibleBooks.books.filter { it.oldTestament == ot }, key = { it.num }) { b -> BookRow(b) { onBook(b.num) } }
                }
            }
        } else {
            Row(verticalAlignment = Alignment.CenterVertically) {
                IconButton(onClick = { onBook(null) }) { Icon(Icons.AutoMirrored.Outlined.ArrowBack, "All books") }
                Text("${book.ja}  ${book.en}", style = MaterialTheme.typography.titleLarge)
            }
            Text("Chapter", style = MaterialTheme.typography.labelLarge)
            LazyVerticalGrid(GridCells.Adaptive(56.dp), Modifier.weight(1f)) {
                items((1..text.chapterCount(book.num)).toList()) { c ->
                    FilterChip(selected = c == chapter, onClick = { onChapter(c) }, label = { Text("$c") }, modifier = Modifier.padding(2.dp))
                }
            }
        }
    }
}

@Composable
private fun BookRow(b: Book, onClick: () -> Unit) {
    Row(
        Modifier.fillMaxWidth().clip(RoundedCornerShape(8.dp)).clickable(onClick = onClick).padding(horizontal = 8.dp, vertical = 10.dp),
        verticalAlignment = Alignment.CenterVertically,
    ) {
        Text(b.ja, style = MaterialTheme.typography.titleMedium, modifier = Modifier.weight(1f))
        Text(b.en, style = MaterialTheme.typography.bodyMedium, color = MaterialTheme.colorScheme.onSurfaceVariant)
    }
}

@Composable
private fun BibleResults(
    state: AppState, query: String, bookNum: Int?, chapter: Int?,
    selection: MutableList<BibleVerse>, onSaved: (String) -> Unit, modifier: Modifier,
) {
    val text = state.bible.text
    var notice by remember { mutableStateOf<String?>(null) }
    var saving by remember { mutableStateOf(false) }

    val result by produceState<SearchResult?>(null, text, query, bookNum, chapter) {
        value = when {
            text == null -> null
            query.isNotBlank() -> { delay(250); withContext(Dispatchers.Default) { text.search(query) } }
            bookNum != null && chapter != null -> text.chapter(bookNum, chapter).let { SearchResult(it, it.size) }
            else -> null
        }
    }

    fun toggle(v: BibleVerse) {
        notice = null
        if (selection.any { it == v }) { selection.remove(v); return }
        val first = selection.firstOrNull()
        if (first != null && (first.book != v.book || first.chapter != v.chapter)) {
            selection.clear()
            notice = "A passage is saved one chapter at a time — started a new selection."
        }
        selection += v
    }

    Column(modifier, verticalArrangement = Arrangement.spacedBy(8.dp)) {
        val r = result
        val title = when {
            query.isNotBlank() && r?.ref != null -> "${r.ref.book.ja} ${chapterLabel(r.ref.book.num, r.ref.chapter)} · ${r.ref.book.enRef} ${r.ref.chapter}"
            query.isNotBlank() -> "“$query” — ${r?.total ?: 0} verse(s)" + if ((r?.total ?: 0) > (r?.verses?.size ?: 0)) " (showing first ${r?.verses?.size})" else ""
            bookNum != null && chapter != null -> BibleBooks.byNum(bookNum).let { "${it.ja} ${chapterLabel(it.num, chapter)} · ${it.enRef} $chapter" }
            else -> "聖書 The Bible"
        }
        Text(title, style = MaterialTheme.typography.headlineSmall)
        if (r == null) {
            Text(
                if (text == null) "Loading the Bible…" else
                    "Search for a verse or pick a book and chapter, then tap verses to select them. " +
                        "Save them to one of your themes to read, copy-write and memorize.",
                style = MaterialTheme.typography.bodyLarge,
            )
            return@Column
        }
        if (r.verses.isEmpty()) { Text("No verses found."); return@Column }
        Text("Tap verses to select them (within one chapter).", style = MaterialTheme.typography.bodySmall,
            color = MaterialTheme.colorScheme.onSurfaceVariant)
        val showRef = query.isNotBlank() && r.ref == null
        LazyColumn(Modifier.weight(1f), verticalArrangement = Arrangement.spacedBy(6.dp)) {
            items(r.verses, key = { "${it.book}.${it.chapter}.${it.verse}" }) { v ->
                val selected = selection.contains(v)
                Card(
                    onClick = { toggle(v) },
                    colors = CardDefaults.cardColors(
                        containerColor = if (selected) MaterialTheme.colorScheme.primaryContainer else MaterialTheme.colorScheme.surfaceContainer,
                    ),
                ) {
                    Row(Modifier.padding(12.dp), verticalAlignment = Alignment.Top) {
                        Checkbox(checked = selected, onCheckedChange = { toggle(v) })
                        Column(Modifier.weight(1f)) {
                            Text(if (showRef) "${v.refJa} · ${v.refEn}" else "${v.verse}", style = MaterialTheme.typography.labelLarge,
                                color = MaterialTheme.colorScheme.primary)
                            Text(v.japanese.ifEmpty { "—" }, fontSize = 20.sp)
                            Text(v.english.ifEmpty { "—" }, style = MaterialTheme.typography.bodyMedium, fontStyle = FontStyle.Italic,
                                color = MaterialTheme.colorScheme.onSurfaceVariant)
                        }
                        if (state.library.contains(v.refEn)) DoneBadge("saved")
                    }
                }
            }
        }
        notice?.let { Text(it, color = MaterialTheme.colorScheme.tertiary) }
        if (selection.isNotEmpty()) {
            val s = selection.sortedBy { it.verse }
            val b = s.first().bookInfo
            Card(colors = CardDefaults.cardColors(containerColor = MaterialTheme.colorScheme.secondaryContainer)) {
                Row(Modifier.padding(14.dp).fillMaxWidth(), verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(10.dp)) {
                    Column(Modifier.weight(1f)) {
                        Text("${selection.size} selected", style = MaterialTheme.typography.labelLarge)
                        Text(BibleBooks.refJa(b, s.first().chapter, s.map { it.verse }), style = MaterialTheme.typography.titleMedium)
                    }
                    TextButton(onClick = { selection.clear() }) { Text("Clear") }
                    FilledTonalButton(onClick = { state.speaker.speak(s.joinToString(" ") { it.japanese }) }, enabled = state.speaker.available) {
                        Icon(Icons.AutoMirrored.Outlined.VolumeUp, null); Spacer(Modifier.width(6.dp)); Text("Listen")
                    }
                    Button(onClick = { saving = true }) { Text("Save & learn") }
                }
            }
        }
    }

    if (saving) {
        SaveToThemeDialog(state, onDismiss = { saving = false }) { themeJa ->
            val id = state.library.savePassage(selection.toList(), themeJa)
            saving = false
            selection.clear()
            onSaved(id)
        }
    }
}

@Composable
private fun SaveToThemeDialog(state: AppState, onDismiss: () -> Unit, onSave: (String) -> Unit) {
    val themes = state.library.themes()
    var chosen by remember { mutableStateOf(themes.firstOrNull { it.custom }?.ja ?: VerseLibrary.DEFAULT_THEME) }
    var creating by remember { mutableStateOf(false) }
    AlertDialog(
        onDismissRequest = onDismiss,
        title = { Text("Save to which theme?") },
        text = {
            Column(Modifier.verticalScroll(rememberScrollState())) {
                val options = (themes.map { it.ja to it.en } +
                    if (themes.none { it.ja == VerseLibrary.DEFAULT_THEME }) listOf(VerseLibrary.DEFAULT_THEME to VerseLibrary.DEFAULT_THEME_EN) else emptyList())
                options.forEach { (ja, en) ->
                    Row(Modifier.fillMaxWidth().clickable { chosen = ja }, verticalAlignment = Alignment.CenterVertically) {
                        RadioButton(selected = chosen == ja, onClick = { chosen = ja })
                        Text("$ja  $en")
                    }
                }
                TextButton(onClick = { creating = true }) { Icon(Icons.Outlined.Add, null); Text(" New theme…") }
            }
        },
        confirmButton = { TextButton(onClick = { onSave(chosen) }) { Text("Save & learn") } },
        dismissButton = { TextButton(onClick = onDismiss) { Text("Cancel") } },
    )
    if (creating) NewThemeDialog(state, onDismiss = { creating = false }) { creating = false; chosen = it }
}

// ------------------------------------------------------------------------------------ verse detail

@Composable
private fun VerseDetail(
    state: AppState, verse: Verse, tab: VerseTab, onTab: (VerseTab) -> Unit,
    onRemoved: () -> Unit, modifier: Modifier,
) {
    var themeMenu by remember { mutableStateOf(false) }
    var creatingTheme by remember { mutableStateOf(false) }
    var confirmRemove by remember { mutableStateOf(false) }
    val lib = state.library

    Column(modifier, verticalArrangement = Arrangement.spacedBy(12.dp)) {
        Row(verticalAlignment = Alignment.CenterVertically) {
            Column(Modifier.weight(1f)) {
                Text(verse.refJa, style = MaterialTheme.typography.headlineMedium, color = MaterialTheme.colorScheme.primary)
                Row(verticalAlignment = Alignment.CenterVertically) {
                    Text(verse.refEn, style = MaterialTheme.typography.bodyMedium, color = MaterialTheme.colorScheme.onSurfaceVariant)
                    Box {
                        TextButton(onClick = { themeMenu = true }) {
                            Text("Theme: ${verse.themeJa} ${verse.themeEn}"); Icon(Icons.Outlined.ArrowDropDown, null)
                        }
                        DropdownMenu(expanded = themeMenu, onDismissRequest = { themeMenu = false }) {
                            lib.themes().forEach { t ->
                                DropdownMenuItem(
                                    text = { Text("${t.ja}  ${t.en}") },
                                    onClick = { lib.setTheme(verse, t.ja); themeMenu = false },
                                    leadingIcon = if (t.ja == verse.themeJa) { { Icon(Icons.Outlined.CheckCircle, null) } } else null,
                                )
                            }
                            HorizontalDivider()
                            DropdownMenuItem(text = { Text("New theme…") }, onClick = { themeMenu = false; creatingTheme = true },
                                leadingIcon = { Icon(Icons.Outlined.Add, null) })
                        }
                    }
                    if (verse.userAdded) {
                        IconButton(onClick = { confirmRemove = true }) { Icon(Icons.Outlined.Delete, "Remove from my verses") }
                    }
                }
            }
            SingleChoiceSegmentedButtonRow {
                VerseTab.entries.forEachIndexed { i, t ->
                    SegmentedButton(selected = tab == t, onClick = { onTab(t) },
                        shape = SegmentedButtonDefaults.itemShape(i, VerseTab.entries.size)) { Text(t.label) }
                }
            }
        }
        // key(...) resets the practice state when the verse or mode changes
        androidx.compose.runtime.key(verse.id, tab) {
            when (tab) {
                VerseTab.READ -> ReadVerse(state, verse, onCopy = { onTab(VerseTab.COPY) }, onMemorize = { onTab(VerseTab.MEMORIZE) })
                VerseTab.COPY -> CopyVerse(state, verse, onDone = { onTab(VerseTab.READ) })
                VerseTab.MEMORIZE -> MemorizeVerse(state, verse, onDone = { onTab(VerseTab.READ) })
            }
        }
    }

    if (creatingTheme) NewThemeDialog(state, onDismiss = { creatingTheme = false }) { creatingTheme = false; lib.setTheme(verse, it) }
    if (confirmRemove) {
        AlertDialog(
            onDismissRequest = { confirmRemove = false },
            title = { Text("Remove ${verse.refJa}?") },
            text = { Text("It will be removed from your verses. You can add it again from the Bible.") },
            confirmButton = { TextButton(onClick = { lib.removePassage(verse.id); confirmRemove = false; onRemoved() }) { Text("Remove") } },
            dismissButton = { TextButton(onClick = { confirmRemove = false }) { Text("Cancel") } },
        )
    }
}

// ------------------------------------------------------------------------------------ Read

@OptIn(ExperimentalLayoutApi::class)
@Composable
internal fun ReadVerse(state: AppState, verse: Verse, onCopy: () -> Unit, onMemorize: () -> Unit) {
    var tapped by remember { mutableStateOf<String?>(null) }
    var slow by rememberSaveable { mutableStateOf(false) }
    var editing by rememberSaveable { mutableStateOf(false) }
    var adding by remember { mutableStateOf(false) }

    fun speak(text: String) {
        val old = state.speaker.rate
        state.speaker.rate = if (slow) 0.55f else 0.85f
        state.speaker.speak(verse.spoken(text))
        state.speaker.rate = old
    }

    Column(Modifier.verticalScroll(rememberScrollState()), verticalArrangement = Arrangement.spacedBy(16.dp)) {
        Card(colors = CardDefaults.cardColors(containerColor = MaterialTheme.colorScheme.surfaceContainerHigh)) {
            Column(Modifier.padding(24.dp).fillMaxWidth(), verticalArrangement = Arrangement.spacedBy(14.dp)) {
                FlowRow(horizontalArrangement = Arrangement.spacedBy(10.dp), verticalArrangement = Arrangement.spacedBy(6.dp)) {
                    JaText.segments(verse.japanese).forEach { seg ->
                        val word = seg.word
                        val gloss = verse.glossFor(word)
                        Text(
                            seg.display,
                            fontSize = 34.sp,
                            color = if (gloss != null) MaterialTheme.colorScheme.primary else MaterialTheme.colorScheme.onSurface,
                            modifier = Modifier
                                .clip(RoundedCornerShape(8.dp))
                                .background(if (tapped == word && word.isNotEmpty()) MaterialTheme.colorScheme.primaryContainer else Color.Transparent)
                                .clickable(enabled = word.isNotEmpty()) { tapped = word; speak(word) }
                                .padding(horizontal = 4.dp),
                        )
                    }
                }
                Text(verse.english, style = MaterialTheme.typography.titleMedium, fontStyle = FontStyle.Italic,
                    color = MaterialTheme.colorScheme.onSurfaceVariant)
                Row(verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(12.dp)) {
                    FilledTonalButton(onClick = { speak(verse.japanese) }, enabled = state.speaker.available) {
                        Icon(Icons.AutoMirrored.Outlined.VolumeUp, null); Spacer(Modifier.width(8.dp)); Text("Listen")
                    }
                    FilterChip(selected = slow, onClick = { slow = !slow }, label = { Text("Slow") })
                    Text("Tap any word to hear it", style = MaterialTheme.typography.bodySmall)
                }
            }
        }

        tapped?.let { w ->
            val g = verse.glossFor(w)
            Row(verticalAlignment = Alignment.CenterVertically) {
                Text(
                    if (g != null) "$w  —  contains ${g.first}: ${g.second}" else w,
                    style = MaterialTheme.typography.titleMedium, modifier = Modifier.weight(1f, fill = false),
                )
                if (g == null) TextButton(onClick = { adding = true }) { Icon(Icons.Outlined.Add, null); Text(" Make it a key word") }
            }
        }

        Row(verticalAlignment = Alignment.CenterVertically) {
            Text("Key words", style = MaterialTheme.typography.titleMedium, modifier = Modifier.weight(1f))
            FilterChip(selected = editing, onClick = { editing = !editing }, label = { Text("Edit") },
                leadingIcon = { Icon(Icons.Outlined.Edit, null, Modifier.size(18.dp)) })
        }
        if (verse.keyWords.isEmpty()) {
            Text("No key words yet — tap a word above, or use “Add key word”.", style = MaterialTheme.typography.bodyMedium,
                color = MaterialTheme.colorScheme.onSurfaceVariant)
        }
        FlowRow(horizontalArrangement = Arrangement.spacedBy(10.dp), verticalArrangement = Arrangement.spacedBy(10.dp)) {
            verse.keyWords.forEach { (k, meaning) ->
                OutlinedCard(onClick = { speak(k) }) {
                    Row(verticalAlignment = Alignment.CenterVertically) {
                        Column(Modifier.padding(start = 14.dp, end = if (editing) 0.dp else 14.dp, top = 10.dp, bottom = 10.dp)) {
                            Text(k, fontSize = 24.sp, color = MaterialTheme.colorScheme.primary)
                            Text(meaning, style = MaterialTheme.typography.bodySmall)
                        }
                        if (editing) IconButton(onClick = { state.library.removeKeyWord(verse, k) }) { Icon(Icons.Outlined.Close, "Remove $k") }
                    }
                }
            }
            OutlinedCard(onClick = { adding = true }) {
                Row(Modifier.padding(horizontal = 14.dp, vertical = 18.dp), verticalAlignment = Alignment.CenterVertically) {
                    Icon(Icons.Outlined.Add, null); Text(" Add key word")
                }
            }
        }

        Row(horizontalArrangement = Arrangement.spacedBy(12.dp)) {
            Button(onClick = onCopy) { Icon(Icons.Outlined.Draw, null); Spacer(Modifier.width(8.dp)); Text("Copy-write with S Pen (筆写)") }
            OutlinedButton(onClick = onMemorize) { Icon(Icons.Outlined.Psychology, null); Spacer(Modifier.width(8.dp)); Text("Memorize") }
        }
        Text(
            "筆写 (hitsusha, copying scripture by hand) is a quiet way to meditate on a verse — and great kanji and kana practice.",
            style = MaterialTheme.typography.bodySmall, color = MaterialTheme.colorScheme.onSurfaceVariant,
        )
    }

    if (adding) AddKeyWordDialog(state, verse, tapped.orEmpty()) { adding = false }
}

@OptIn(ExperimentalLayoutApi::class)
@Composable
private fun AddKeyWordDialog(state: AppState, verse: Verse, initial: String, onDismiss: () -> Unit) {
    var word by remember { mutableStateOf(initial) }
    var meaning by remember { mutableStateOf("") }
    val inVerse = word.isNotBlank() && verse.japanese.contains(word.trim())
    AlertDialog(
        onDismissRequest = onDismiss,
        title = { Text("Add a key word") },
        text = {
            Column(Modifier.verticalScroll(rememberScrollState()), verticalArrangement = Arrangement.spacedBy(10.dp)) {
                Text("Pick a word from the verse (you can shorten it, e.g. 愛して → 愛):", style = MaterialTheme.typography.bodySmall)
                FlowRow(horizontalArrangement = Arrangement.spacedBy(6.dp)) {
                    verse.words.distinct().forEach { w ->
                        FilterChip(selected = word == w, onClick = { word = w }, label = { Text(w) })
                    }
                }
                OutlinedTextField(word, { word = it }, label = { Text("Japanese word") }, singleLine = true,
                    isError = word.isNotBlank() && !inVerse,
                    supportingText = { if (word.isNotBlank() && !inVerse) Text("Must appear in this verse") })
                OutlinedTextField(meaning, { meaning = it }, label = { Text("Meaning (e.g. love)") }, singleLine = true)
            }
        },
        confirmButton = {
            TextButton(enabled = inVerse && meaning.isNotBlank(), onClick = {
                state.library.addKeyWord(verse, word, meaning); onDismiss()
            }) { Text("Add") }
        },
        dismissButton = { TextButton(onClick = onDismiss) { Text("Cancel") } },
    )
}

// ------------------------------------------------------------------------------------ Copy-write

@OptIn(ExperimentalLayoutApi::class)
@Composable
internal fun CopyVerse(state: AppState, verse: Verse, onDone: () -> Unit) {
    val words = verse.words
    var index by remember { mutableIntStateOf(0) }
    var showGuide by rememberSaveable { mutableStateOf(true) }
    var message by remember { mutableStateOf<Pair<Boolean?, String>?>(null) }
    var checking by remember { mutableStateOf(false) }
    val controller = rememberInkController()
    val scope = rememberCoroutineScope()
    val finished = index >= words.size

    LaunchedEffect(index) { controller.clear(); controller.setFeedback(null) }

    fun check(auto: Boolean = false) {
        if (finished || controller.strokeCount == 0 || checking) return
        scope.launch {
            checking = true
            val target = words[index]
            val r = controller.check(state.recognizer, target, state.progress.strictness, words.take(index).joinToString(""))
            checking = false
            if (auto && !r.ok) return@launch
            if (r.retry) { message = null to r.message; return@launch }
            controller.setFeedback(r.ok)
            message = r.ok to r.message
            if (r.ok) {
                state.speaker.speak(verse.spoken(target))
                delay(700)
                index++
                message = null
                if (index >= words.size) state.progress.markVerse(verse, VerseMode.COPY)
            }
        }
    }

    Column(verticalArrangement = Arrangement.spacedBy(10.dp)) {
        LinearProgressIndicator(progress = { index / words.size.toFloat() }, modifier = Modifier.fillMaxWidth())
        FlowRow(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
            words.forEachIndexed { i, w ->
                Text(
                    w, fontSize = 24.sp,
                    color = when {
                        i < index -> Good
                        i == index -> MaterialTheme.colorScheme.primary
                        else -> MaterialTheme.colorScheme.onSurfaceVariant.copy(alpha = 0.6f)
                    },
                    modifier = if (i == index) Modifier.background(MaterialTheme.colorScheme.primaryContainer, RoundedCornerShape(6.dp)).padding(horizontal = 4.dp) else Modifier,
                )
            }
        }
        if (finished) {
            Completion("筆写 complete!", "You copied ${verse.refJa} phrase by phrase.", state, verse, onDone)
            return@Column
        }
        val target = words[index]
        Row(verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(8.dp)) {
            Text("Phrase ${index + 1} of ${words.size}: ", style = MaterialTheme.typography.titleMedium)
            Text(target, fontSize = 28.sp, color = MaterialTheme.colorScheme.primary)
            verse.glossFor(target)?.let { Text("(${it.second})", style = MaterialTheme.typography.bodyMedium) }
            SpeakButton(state.speaker, target)
            Spacer(Modifier.weight(1f))
            FilterChip(selected = showGuide, onClick = { showGuide = !showGuide }, label = { Text("Trace guide") })
            InkToolbar(controller)
        }
        WritingSurface(
            controller = controller,
            guide = Guide.Text(target),
            showGuide = showGuide,
            onIdle = { check(auto = true) },
            modifier = Modifier.fillMaxWidth().weight(1f),
        )
        Row(verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(12.dp)) {
            Button(onClick = { check() }, enabled = controller.strokeCount > 0 && !checking) {
                if (checking) CircularProgressIndicator(Modifier.size(18.dp), strokeWidth = 2.dp) else Text("Check")
            }
            TextButton(onClick = { index++; message = null }) { Text("Skip phrase") }
            message?.let { (ok, text) ->
                Text(text, style = MaterialTheme.typography.titleMedium,
                    color = when (ok) { true -> Good; false -> Bad; null -> MaterialTheme.colorScheme.onSurface })
            }
            Spacer(Modifier.weight(1f))
            ModelStatus(state.recognizer)
        }
    }
}

// ------------------------------------------------------------------------------------ Memorize

@OptIn(ExperimentalLayoutApi::class)
@Composable
internal fun MemorizeVerse(state: AppState, verse: Verse, onDone: () -> Unit) {
    val words = verse.words
    // Blank out up to 3 key words (or the last word if the verse has none)
    val blanks = remember(verse.id) {
        val keyIdx = words.indices.filter { verse.glossFor(words[it]) != null }
        // No key words yet (e.g. a newly added passage): blank the longest words instead
        val pool = keyIdx.ifEmpty { words.indices.sortedByDescending { words[it].length }.take(6) }
        pool.shuffled().take(3).sorted()
    }
    var step by remember { mutableIntStateOf(0) }
    val results = remember { mutableStateListOf<Boolean>() }   // true = written correctly, false = revealed
    var hint by remember { mutableStateOf(false) }
    var message by remember { mutableStateOf<String?>(null) }
    var checking by remember { mutableStateOf(false) }
    val controller = rememberInkController()
    val scope = rememberCoroutineScope()
    val finished = step >= blanks.size

    LaunchedEffect(step) { controller.clear(); controller.setFeedback(null); hint = false; message = null }

    fun advance(correct: Boolean) {
        results += correct
        state.speaker.speak(verse.spoken(words[blanks[step]]))
        step++
        if (step >= blanks.size && results.all { it }) state.progress.markVerse(verse, VerseMode.MEMORIZE)
    }

    Column(verticalArrangement = Arrangement.spacedBy(10.dp)) {
        Text("Fill in the missing words from memory.", style = MaterialTheme.typography.titleMedium)
        Card(colors = CardDefaults.cardColors(containerColor = MaterialTheme.colorScheme.surfaceContainerHigh)) {
            FlowRow(Modifier.padding(18.dp).fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(10.dp), verticalArrangement = Arrangement.spacedBy(6.dp)) {
                words.forEachIndexed { i, w ->
                    val b = blanks.indexOf(i)
                    when {
                        b < 0 -> Text(w, fontSize = 28.sp)
                        b < step -> Text(w, fontSize = 28.sp, color = if (results[b]) Good else Bad)
                        else -> Box(
                            Modifier
                                .background(
                                    if (b == step) MaterialTheme.colorScheme.primaryContainer else MaterialTheme.colorScheme.surfaceVariant,
                                    RoundedCornerShape(6.dp),
                                )
                                .padding(horizontal = 6.dp),
                        ) { Text("□".repeat(w.length), fontSize = 28.sp, color = MaterialTheme.colorScheme.primary) }
                    }
                }
            }
        }
        Text(verse.english, style = MaterialTheme.typography.bodyLarge, fontStyle = FontStyle.Italic,
            color = MaterialTheme.colorScheme.onSurfaceVariant)

        if (finished) {
            val score = results.count { it }
            Completion(
                if (score == blanks.size) "暗唱 complete! よくできました!" else "$score / ${blanks.size} from memory",
                if (score == blanks.size) "You recalled every missing word of ${verse.refJa}." else "Try again to memorize it fully.",
                state, verse, onDone,
            )
            return@Column
        }
        val target = words[blanks[step]]
        val gloss = verse.glossFor(target)
        Row(verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(12.dp)) {
            Text("Blank ${step + 1} of ${blanks.size} • ${target.length} character(s)", style = MaterialTheme.typography.titleMedium)
            if (hint) Text("Hint: starts with “${target.first()}”" + (gloss?.let { " • ${it.second}" } ?: ""),
                color = MaterialTheme.colorScheme.tertiary)
            Spacer(Modifier.weight(1f))
            InkToolbar(controller)
        }
        WritingSurface(
            controller = controller,
            guide = Guide.Blank(target.length),
            modifier = Modifier.fillMaxWidth().weight(1f),
        )
        Row(verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(12.dp)) {
            Button(onClick = {
                if (checking) return@Button
                scope.launch {
                    checking = true
                    val before = words.take(blanks[step]).joinToString("")
                    val r = controller.check(state.recognizer, target, state.progress.strictness, before)
                    checking = false
                    if (r.retry) { message = r.message; return@launch }
                    controller.setFeedback(r.ok)
                    if (r.ok) { delay(500); advance(true) } else message = r.message
                }
            }, enabled = controller.strokeCount > 0 && !checking) { Text("Check") }
            OutlinedButton(onClick = { hint = true }, enabled = !hint) { Text("Hint") }
            TextButton(onClick = { advance(false) }) { Text("Reveal") }
            message?.let { Text(it, color = Bad, style = MaterialTheme.typography.titleMedium) }
            Spacer(Modifier.weight(1f))
            ModelStatus(state.recognizer)
        }
    }
}

@Composable
private fun Completion(title: String, body: String, state: AppState, verse: Verse, onDone: () -> Unit) {
    Card(colors = CardDefaults.cardColors(containerColor = Good.copy(alpha = 0.15f))) {
        Column(Modifier.padding(24.dp).fillMaxWidth(), verticalArrangement = Arrangement.spacedBy(10.dp)) {
            Text(title, style = MaterialTheme.typography.headlineSmall, color = Good)
            Text(body, style = MaterialTheme.typography.bodyLarge)
            Text(verse.japanese, fontSize = 26.sp)
            Row(horizontalArrangement = Arrangement.spacedBy(12.dp)) {
                FilledTonalButton(onClick = { state.speaker.speak(verse.spoken(verse.japanese)) }) {
                    Icon(Icons.AutoMirrored.Outlined.VolumeUp, null); Spacer(Modifier.width(8.dp)); Text("Listen")
                }
                Button(onClick = onDone) { Text("Back") }
            }
        }
    }
}

/** "3章", or "23篇" for a psalm (Japanese Bibles number psalms by 篇). */
private fun chapterLabel(book: Int, chapter: Int) = if (book == 19) "${chapter}篇" else "${chapter}章"
