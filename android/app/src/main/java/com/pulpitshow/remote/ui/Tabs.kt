package com.pulpitshow.remote.ui

import androidx.compose.foundation.ExperimentalFoundationApi
import androidx.compose.foundation.Image
import androidx.compose.foundation.layout.aspectRatio
import androidx.compose.foundation.lazy.grid.rememberLazyGridState
import androidx.compose.runtime.produceState
import androidx.compose.ui.graphics.asImageBitmap
import androidx.compose.ui.layout.ContentScale
import com.pulpitshow.remote.CurItem
import com.pulpitshow.remote.Slide
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.clickable
import androidx.compose.foundation.combinedClickable
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.IntrinsicSize
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.PaddingValues
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.RowScope
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxHeight
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.heightIn
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.horizontalScroll
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.lazy.LazyColumn
import androidx.compose.foundation.lazy.grid.GridCells
import androidx.compose.foundation.lazy.grid.GridItemSpan
import androidx.compose.foundation.lazy.grid.LazyVerticalGrid
import androidx.compose.foundation.lazy.grid.itemsIndexed
import androidx.compose.foundation.lazy.grid.items
import androidx.compose.foundation.lazy.items
import androidx.compose.foundation.lazy.itemsIndexed
import androidx.compose.foundation.lazy.rememberLazyListState
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.text.KeyboardActions
import androidx.compose.foundation.text.KeyboardOptions
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.filled.ArrowDropDown
import androidx.compose.material.icons.filled.Clear
import androidx.compose.material.icons.filled.PlayArrow
import androidx.compose.material.icons.filled.Search
import androidx.compose.material3.Button
import androidx.compose.material3.ButtonDefaults
import androidx.compose.material3.Checkbox
import androidx.compose.material3.CircularProgressIndicator
import androidx.compose.material3.DropdownMenu
import androidx.compose.material3.DropdownMenuItem
import androidx.compose.material3.FilledIconButton
import androidx.compose.material3.Icon
import androidx.compose.material3.IconButton
import androidx.compose.material3.IconButtonDefaults
import androidx.compose.material3.OutlinedButton
import androidx.compose.material3.OutlinedTextField
import androidx.compose.material3.Switch
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.collectAsState
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableLongStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.saveable.rememberSaveable
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.hapticfeedback.HapticFeedbackType
import androidx.compose.ui.platform.LocalFocusManager
import androidx.compose.ui.platform.LocalHapticFeedback
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.input.ImeAction
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import android.os.SystemClock
import kotlinx.coroutines.delay
import com.pulpitshow.remote.RemoteState
import com.pulpitshow.remote.RemoteViewModel
import com.pulpitshow.remote.formatTime
import com.pulpitshow.remote.valueAt

private val typeIcon = mapOf("bible" to "📖", "song" to "♪", "text" to "T", "media" to "🖼")

@Composable
private fun Empty(text: String) {
    Box(Modifier.fillMaxSize().padding(24.dp), contentAlignment = Alignment.Center) { Text(text, color = Muted, fontSize = 15.sp) }
}

@Composable
private fun Header(title: String, sub: String = "", trailing: @Composable () -> Unit = {}) {
    Row(Modifier.fillMaxWidth().padding(horizontal = 12.dp, vertical = 8.dp), verticalAlignment = Alignment.CenterVertically) {
        Column(Modifier.weight(1f)) {
            Text(title, fontWeight = FontWeight.SemiBold, fontSize = 16.sp, maxLines = 1, overflow = TextOverflow.Ellipsis)
            if (sub.isNotBlank()) Text(sub, color = Muted, fontSize = 12.sp, maxLines = 1, overflow = TextOverflow.Ellipsis)
        }
        trailing()
    }
}

@Composable
private fun ListRow(selected: Boolean = false, live: Boolean = false, onClick: () -> Unit, onLongClick: (() -> Unit)? = null, content: @Composable RowScope.() -> Unit) {
    @OptIn(ExperimentalFoundationApi::class)
    Row(
        Modifier.fillMaxWidth().padding(horizontal = 10.dp, vertical = 3.dp).clip(RoundedCornerShape(8.dp))
            .background(if (selected) Blue2 else Panel)
            .then(if (live) Modifier.border(2.dp, Accent, RoundedCornerShape(8.dp)) else Modifier)
            .combinedClickable(onClick = onClick, onLongClick = onLongClick)
            .padding(horizontal = 12.dp, vertical = 10.dp),
        verticalAlignment = Alignment.CenterVertically
    ) { content() }
}

// ================= SLIDES =================
@Composable
fun SlidesTab(vm: RemoteViewModel, s: RemoteState) {
    val cur = s.cur ?: return Empty("Nothing is open.\nPick something in Playlist, Bible or Songs.")
    val list = rememberLazyListState()
    val grid = rememberLazyGridState()
    val haptic = LocalHapticFeedback.current
    val picturesPref by vm.slidePictures.collectAsState()
    val pictures = picturesPref && s.thumbs
    LaunchedEffect(s.liveIdx, cur.key, pictures) {
        if (s.liveIdx >= 0) { if (pictures) grid.animateScrollToItem(s.liveIdx) else list.animateScrollToItem(maxOf(0, s.liveIdx - 1)) }
    }
    Column {
        Header(cur.title, listOfNotNull(cur.sub.ifBlank { null }, "${s.slides.size} slide${if (s.slides.size == 1) "" else "s"}").joinToString("  ·  ")) {
            if (s.thumbs) TextButton(onClick = { vm.setSlidePictures(!picturesPref) }) { Text(if (pictures) "☰ Text" else "▦ Pictures") }
            if (s.itemIdx < 0) TextButton(onClick = { vm.send("addToPlaylist") }) { Text("＋ Playlist") }
        }
        if (s.slides.isEmpty()) return Empty("This item has no slides.")
        if (pictures) {
            LazyVerticalGrid(GridCells.Adaptive(150.dp), state = grid, contentPadding = PaddingValues(start = 8.dp, end = 8.dp, bottom = 16.dp),
                horizontalArrangement = Arrangement.spacedBy(8.dp), verticalArrangement = Arrangement.spacedBy(8.dp)) {
                itemsIndexed(s.slides) { i, sl ->
                    SlideCard(vm, cur, i, sl, live = i == s.liveIdx) { haptic.performHapticFeedback(HapticFeedbackType.LongPress); vm.goSlide(i) }
                }
            }
            return@Column
        }
        LazyColumn(state = list, contentPadding = PaddingValues(bottom = 16.dp)) {
            itemsIndexed(s.slides) { i, sl ->
                val live = i == s.liveIdx
                val groupColor = sl.color?.let { Color(it) }
                Row(
                    Modifier.fillMaxWidth().padding(horizontal = 10.dp, vertical = 4.dp).height(IntrinsicSize.Min).clip(RoundedCornerShape(8.dp))
                        .background(if (live) Color(0xFF223A72) else Panel)
                        .border(if (live) 2.dp else 1.dp, if (live) Accent else Line, RoundedCornerShape(8.dp))
                        .clickable { haptic.performHapticFeedback(HapticFeedbackType.LongPress); vm.goSlide(i) }
                ) {
                    // Group colour down the left edge, like the slide captions in Pillar
                    Box(Modifier.width(5.dp).fillMaxHeight().background(groupColor ?: Color.Transparent))
                    Row(Modifier.weight(1f).padding(start = 7.dp, top = 12.dp, end = 12.dp, bottom = 12.dp)) {
                        Text("${i + 1}", color = if (live) Accent else Muted, fontWeight = FontWeight.Bold, fontSize = 15.sp, modifier = Modifier.width(30.dp))
                        Column(Modifier.weight(1f)) {
                            val group = sl.group ?: sl.label.ifBlank { null }
                            if (group != null || sl.tag != null) Row(verticalAlignment = Alignment.CenterVertically) {
                                if (group != null) Text(group, color = groupColor?.let { lighten(it) } ?: if (live) Accent else Muted, fontSize = 12.sp,
                                    fontWeight = FontWeight.SemiBold, modifier = Modifier.weight(1f), maxLines = 1, overflow = TextOverflow.Ellipsis)
                                else Spacer(Modifier.weight(1f))
                                if (sl.tag != null) Text(sl.tag, color = Color.White, fontSize = 11.sp, fontWeight = FontWeight.SemiBold,
                                    modifier = Modifier.clip(RoundedCornerShape(4.dp)).background(groupColor ?: Line).padding(horizontal = 6.dp, vertical = 1.dp))
                            }
                            if (sl.media != null) Text("🖼  ${sl.media}", fontSize = 15.sp)
                            else Text(sl.text.ifBlank { "(blank)" }, fontSize = 15.sp, maxLines = 6, overflow = TextOverflow.Ellipsis, lineHeight = 20.sp)
                            if (sl.notes.isNotBlank()) Text("✎ ${sl.notes}", color = Muted, fontSize = 12.sp, maxLines = 2, overflow = TextOverflow.Ellipsis)
                        }
                    }
                }
            }
        }
    }
}

/** A picture from Pillar, 16:9, fetched once and kept while connected; [placeholder] shows until it arrives. */
@Composable
fun Thumb(vm: RemoteViewModel, key: String, path: String, modifier: Modifier = Modifier, placeholder: @Composable () -> Unit = {}) {
    val bmp by produceState(vm.cachedThumb(key), key) { if (value == null) value = vm.thumb(key, path) }
    Box(modifier.fillMaxWidth().aspectRatio(16f / 9f).background(Color.Black), contentAlignment = Alignment.Center) {
        val b = bmp
        if (b != null) Image(b.asImageBitmap(), contentDescription = null, contentScale = ContentScale.Fit, modifier = Modifier.fillMaxSize())
        else placeholder()
    }
}

/** One slide as Pillar draws it, with its number, group colour and label underneath. */
@Composable
private fun SlideCard(vm: RemoteViewModel, cur: CurItem, i: Int, sl: Slide, live: Boolean, onClick: () -> Unit) {
    val groupColor = sl.color?.let { Color(it) }
    Column(
        Modifier.clip(RoundedCornerShape(8.dp)).background(if (live) Color(0xFF223A72) else Panel)
            .border(if (live) 3.dp else 1.dp, if (live) Accent else Line, RoundedCornerShape(8.dp))
            .clickable(onClick = onClick).padding(if (live) 3.dp else 1.dp)
    ) {
        Thumb(vm, vm.slideThumbKey(cur, i, sl), vm.slideThumbPath(cur, i), Modifier.clip(RoundedCornerShape(topStart = 6.dp, topEnd = 6.dp))) {
            Text(sl.media?.let { "🖼  $it" } ?: sl.text.ifBlank { "(blank)" }, color = Color.White, fontSize = 11.sp, lineHeight = 13.sp,
                maxLines = 4, overflow = TextOverflow.Ellipsis, modifier = Modifier.padding(6.dp))
        }
        Row(Modifier.fillMaxWidth().background(groupColor ?: Color.Transparent).padding(horizontal = 6.dp, vertical = 3.dp),
            verticalAlignment = Alignment.CenterVertically) {
            Text("${i + 1}", color = if (groupColor != null) Color.White else if (live) Accent else Muted, fontWeight = FontWeight.Bold, fontSize = 12.sp)
            Text(sl.group ?: sl.label.ifBlank { sl.media ?: "" }, color = if (groupColor != null) Color.White else Muted, fontSize = 12.sp,
                maxLines = 1, overflow = TextOverflow.Ellipsis, modifier = Modifier.weight(1f).padding(start = 6.dp))
            if (sl.tag != null) Text(sl.tag, color = Color.White, fontSize = 10.sp, fontWeight = FontWeight.SemiBold,
                modifier = Modifier.clip(RoundedCornerShape(3.dp)).background(Color(0x55000000)).padding(horizontal = 4.dp))
        }
    }
}

/** A group colour brightened enough to read as text on the dark panels. */
private fun lighten(c: Color) = Color(
    red = c.red + (1f - c.red) * 0.45f, green = c.green + (1f - c.green) * 0.45f, blue = c.blue + (1f - c.blue) * 0.45f,
)

// ================= PLAYLIST =================
@Composable
fun PlaylistTab(vm: RemoteViewModel, s: RemoteState) {
    var open by remember { mutableStateOf(false) }
    val pl = s.playlists.find { it.id == s.plId }
    Column {
        Box(Modifier.padding(horizontal = 10.dp, vertical = 6.dp)) {
            OutlinedButton(onClick = { open = true }, modifier = Modifier.fillMaxWidth(), shape = RoundedCornerShape(8.dp)) {
                Text("▤  " + (pl?.name ?: "Playlist"), color = Color.White, modifier = Modifier.weight(1f), maxLines = 1, overflow = TextOverflow.Ellipsis)
                Icon(Icons.Default.ArrowDropDown, null)
            }
            DropdownMenu(expanded = open, onDismissRequest = { open = false }) {
                s.playlists.forEach { p ->
                    DropdownMenuItem(text = { Text("${p.name}  (${p.count})") }, onClick = { open = false; vm.send("playlist", "id" to p.id) })
                }
            }
        }
        if (s.items.isEmpty()) return Empty("This playlist is empty.\nAdd items in Pillar, or open a song or passage and tap ＋ Playlist.")
        Text("Tap to open · ▶ to show the first slide now", color = Muted, fontSize = 12.sp, modifier = Modifier.padding(horizontal = 14.dp))
        LazyColumn(contentPadding = PaddingValues(vertical = 6.dp)) {
            itemsIndexed(s.items) { i, it ->
                val isLive = s.live.key == "pl:${it.id}"
                ListRow(selected = i == s.itemIdx, live = isLive, onClick = { vm.openItem(i, false) }, onLongClick = { vm.openItem(i, true) }) {
                    Text(typeIcon[it.type] ?: "•", fontSize = 18.sp, modifier = Modifier.width(30.dp))
                    Text(it.title, fontSize = 16.sp, modifier = Modifier.weight(1f), maxLines = 2, overflow = TextOverflow.Ellipsis)
                    if (isLive) Badge("LIVE", Color(0xFF8A6D00))
                    GoButton { vm.openItem(i, true) }
                }
            }
        }
    }
}

@Composable
private fun GoButton(onClick: () -> Unit) {
    FilledIconButton(
        onClick = onClick, modifier = Modifier.size(40.dp),
        colors = IconButtonDefaults.filledIconButtonColors(containerColor = Blue3, contentColor = Color.White)
    ) { Icon(Icons.Default.PlayArrow, contentDescription = "Show now") }
}

// ================= BIBLE =================
@Composable
fun BibleTab(vm: RemoteViewModel, s: RemoteState) {
    val search by vm.search.collectAsState()
    val browse by vm.browse.collectAsState()
    val q by vm.bibleText.collectAsState()
    var transOpen by remember { mutableStateOf(false) }
    val focus = LocalFocusManager.current
    val bible = s.bible ?: return Empty("No Bible loaded.")
    fun go() { focus.clearFocus(); vm.bibleGo(q) }

    Column {
        Row(Modifier.padding(horizontal = 10.dp, vertical = 6.dp), verticalAlignment = Alignment.CenterVertically) {
            OutlinedTextField(
                value = q, onValueChange = { vm.bibleText.value = it }, singleLine = true, modifier = Modifier.weight(1f),
                placeholder = { Text("John 3:16, ps 23, or words") },
                leadingIcon = { Icon(Icons.Default.Search, null) },
                trailingIcon = { if (q.isNotEmpty()) IconButton(onClick = { vm.bibleText.value = ""; vm.clearSearch() }) { Icon(Icons.Default.Clear, "Clear") } },
                keyboardOptions = KeyboardOptions(imeAction = ImeAction.Go),
                keyboardActions = KeyboardActions(onGo = { go() })
            )
            Spacer(Modifier.width(8.dp))
            Button(onClick = { go() }, enabled = q.isNotBlank() && !search.busy, modifier = Modifier.height(56.dp), shape = RoundedCornerShape(8.dp)) {
                if (search.busy) CircularProgressIndicator(Modifier.size(18.dp), strokeWidth = 2.dp) else Text("Go", fontWeight = FontWeight.Bold)
            }
        }
        Row(Modifier.padding(horizontal = 10.dp), verticalAlignment = Alignment.CenterVertically) {
            Text("References go live at once. Words search.", color = Muted, fontSize = 12.sp, modifier = Modifier.weight(1f))
            Box {
                TextButton(onClick = { transOpen = true }) { Text(bible.id); Icon(Icons.Default.ArrowDropDown, null) }
                DropdownMenu(expanded = transOpen, onDismissRequest = { transOpen = false }) {
                    s.bibles.forEach { b -> DropdownMenuItem(text = { Text("${b.id} — ${b.name}") }, onClick = { transOpen = false; vm.send("bibleSelect", "id" to b.id) }) }
                }
            }
        }
        if (search.shown) {
            Header("${"%,d".format(search.total)} verse${if (search.total == 1) "" else "s"} found" + if (search.total > search.results.size) " (showing ${search.results.size})" else "", "Tap a verse to show it") {
                TextButton(onClick = { vm.clearSearch() }) { Text("Browse") }
            }
            LazyColumn(contentPadding = PaddingValues(bottom = 16.dp)) {
                items(search.results) { h ->
                    ListRow(onClick = { vm.verseLive(h.book, h.chapter, h.verse) }) {
                        Column {
                            Text(h.ref, color = Accent, fontWeight = FontWeight.SemiBold, fontSize = 13.sp)
                            Text(h.text, fontSize = 15.sp, lineHeight = 20.sp)
                        }
                    }
                }
            }
            return@Column
        }
        // Browser: books → chapters → verses
        val book = browse.book
        val chapter = browse.chapter
        when {
            book == null -> LazyVerticalGrid(GridCells.Adaptive(88.dp), contentPadding = PaddingValues(8.dp)) {
                bible.books.forEachIndexed { i, b ->
                    if (i == 0) item(span = { GridItemSpan(maxLineSpan) }) { Text("Old Testament", color = Muted, fontSize = 12.sp, modifier = Modifier.padding(6.dp)) }
                    if (i == 39) item(span = { GridItemSpan(maxLineSpan) }) { Text("New Testament", color = Muted, fontSize = 12.sp, modifier = Modifier.padding(6.dp)) }
                    item { GridButton(b.name, selected = s.cur?.kind == "bible" && s.cur.title.startsWith(b.name + " ")) { vm.browseBook(i) } }
                }
            }
            chapter == null -> Column {
                val b = bible.books.getOrNull(book) ?: return@Column
                Header(b.name, "Choose a chapter") { TextButton(onClick = { vm.browseBook(null) }) { Text("◀ Books") } }
                LazyVerticalGrid(GridCells.Adaptive(56.dp), contentPadding = PaddingValues(8.dp)) {
                    items((1..b.chapters).toList()) { c -> GridButton("$c") { vm.browseChapter(book, c) } }
                }
            }
            else -> Column {
                val b = bible.books.getOrNull(book) ?: return@Column
                Header("${b.name} $chapter", "Tap a verse to show it") {
                    TextButton(onClick = { vm.browseBook(book) }) { Text("◀ Chapters") }
                }
                if (browse.loading) Box(Modifier.fillMaxWidth().padding(24.dp), contentAlignment = Alignment.Center) { CircularProgressIndicator() }
                LazyColumn(contentPadding = PaddingValues(bottom = 16.dp)) {
                    itemsIndexed(browse.verses) { i, t ->
                        ListRow(onClick = { vm.verseLive(book, chapter, i + 1) }) {
                            Text("${i + 1}", color = Accent, fontWeight = FontWeight.Bold, fontSize = 13.sp, modifier = Modifier.width(30.dp))
                            Text(t, fontSize = 15.sp, lineHeight = 20.sp, modifier = Modifier.weight(1f))
                        }
                    }
                    item {
                        Row(Modifier.fillMaxWidth().padding(10.dp), horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                            if (chapter > 1) OutlinedButton(onClick = { vm.browseChapter(book, chapter - 1) }, modifier = Modifier.weight(1f)) { Text("◀ Chapter ${chapter - 1}") }
                            if (chapter < b.chapters) OutlinedButton(onClick = { vm.browseChapter(book, chapter + 1) }, modifier = Modifier.weight(1f)) { Text("Chapter ${chapter + 1} ▶") }
                        }
                    }
                }
            }
        }
    }
}

@Composable
private fun GridButton(label: String, selected: Boolean = false, onClick: () -> Unit) {
    Box(
        Modifier.padding(3.dp).heightIn(min = 44.dp).clip(RoundedCornerShape(6.dp)).background(if (selected) Blue2 else Panel2)
            .clickable(onClick = onClick).padding(horizontal = 4.dp, vertical = 8.dp),
        contentAlignment = Alignment.Center
    ) { Text(label, fontSize = 13.sp, maxLines = 2, overflow = TextOverflow.Ellipsis, lineHeight = 15.sp) }
}

// ================= SONGS =================
@Composable
fun SongsTab(vm: RemoteViewModel, s: RemoteState) {
    val q by vm.songText.collectAsState()
    var presMode by rememberSaveable { mutableStateOf(false) }
    val showPres = presMode && s.presentations.isNotEmpty()
    val songs = remember(q, s.songs) { s.songs.filter { q.isBlank() || it.title.contains(q, true) || it.author.contains(q, true) } }
    val pres = remember(q, s.presentations) { s.presentations.filter { q.isBlank() || it.title.contains(q, true) || it.lib.contains(q, true) } }
    Column {
        if (s.presentations.isNotEmpty()) Row(Modifier.padding(start = 10.dp, end = 10.dp, top = 6.dp), horizontalArrangement = Arrangement.spacedBy(8.dp)) {
            listOf(false to "♪  Songs", true to "▭  Presentations").forEach { (mode, label) ->
                val on = showPres == mode
                OutlinedButton(onClick = { presMode = mode }, modifier = Modifier.weight(1f), shape = RoundedCornerShape(8.dp),
                    colors = ButtonDefaults.outlinedButtonColors(containerColor = if (on) Accent else Color.Transparent, contentColor = if (on) Blue else Color.White)) {
                    Text(label, maxLines = 1)
                }
            }
        }
        OutlinedTextField(
            value = q, onValueChange = { vm.songText.value = it }, singleLine = true, placeholder = { Text(if (showPres) "Search presentations" else "Search songs") },
            leadingIcon = { Icon(Icons.Default.Search, null) },
            trailingIcon = { if (q.isNotEmpty()) IconButton(onClick = { vm.songText.value = "" }) { Icon(Icons.Default.Clear, "Clear") } },
            modifier = Modifier.fillMaxWidth().padding(horizontal = 10.dp, vertical = 6.dp)
        )
        if (showPres) {
            if (pres.isEmpty()) return Empty("No presentations match.")
            LazyColumn(contentPadding = PaddingValues(bottom = 16.dp)) {
                items(pres, key = { it.id }) { p ->
                    ListRow(selected = s.cur?.key == "pres:${p.id}", onClick = { vm.openPres(p.id, false) }, onLongClick = { vm.openPres(p.id, true) }) {
                        Text("▭", color = Accent, fontSize = 18.sp, modifier = Modifier.width(30.dp))
                        Column(Modifier.weight(1f)) {
                            Text(p.title, fontSize = 16.sp, maxLines = 1, overflow = TextOverflow.Ellipsis)
                            if (p.lib.isNotBlank()) Text(p.lib, color = Muted, fontSize = 12.sp, maxLines = 1, overflow = TextOverflow.Ellipsis)
                        }
                        GoButton { vm.openPres(p.id, true) }
                    }
                }
            }
            return@Column
        }
        if (songs.isEmpty()) return Empty(if (s.songs.isEmpty()) "No songs yet. Add songs in Pillar." else "No songs match.")
        LazyColumn(contentPadding = PaddingValues(bottom = 16.dp)) {
            items(songs, key = { it.id }) { song ->
                val isOpen = s.cur?.key == "song:${song.id}"
                ListRow(selected = isOpen, onClick = { vm.openSong(song.id, false) }, onLongClick = { vm.openSong(song.id, true) }) {
                    Text("♪", color = Accent, fontSize = 18.sp, modifier = Modifier.width(30.dp))
                    Column(Modifier.weight(1f)) {
                        Text(song.title, fontSize = 16.sp, maxLines = 1, overflow = TextOverflow.Ellipsis)
                        if (song.author.isNotBlank()) Text(song.author, color = Muted, fontSize = 12.sp, maxLines = 1, overflow = TextOverflow.Ellipsis)
                    }
                    GoButton { vm.openSong(song.id, true) }
                }
            }
        }
    }
}

// ================= MEDIA =================
@Composable
fun MediaTab(vm: RemoteViewModel, s: RemoteState) {
    Column {
        Row(Modifier.padding(horizontal = 10.dp, vertical = 6.dp), horizontalArrangement = Arrangement.spacedBy(8.dp), verticalAlignment = Alignment.CenterVertically) {
            Text(s.live.mediaName?.let { "▶ $it" } ?: "No media live", modifier = Modifier.weight(1f), maxLines = 1, overflow = TextOverflow.Ellipsis,
                color = if (s.live.mediaName != null) Accent else Muted)
            if (s.live.mediaType == "video") {
                OutlinedButton(onClick = { vm.send("mediaCtl", "action" to "toggle") }) { Text("⏯ Play/Pause") }
                OutlinedButton(onClick = { vm.send("mediaCtl", "action" to "restart") }) { Text("⏮") }
            }
        }
        if (s.media.all { it.files.isEmpty() }) return Empty("No media yet. Add pictures and videos to folders in Pillar.")
        if (s.thumbs) {
            LazyVerticalGrid(GridCells.Adaptive(150.dp), contentPadding = PaddingValues(start = 8.dp, end = 8.dp, bottom = 16.dp),
                horizontalArrangement = Arrangement.spacedBy(8.dp), verticalArrangement = Arrangement.spacedBy(8.dp)) {
                s.media.filter { it.files.isNotEmpty() }.forEach { f ->
                    item(key = "h" + f.id, span = { GridItemSpan(maxLineSpan) }) {
                        Text("📁  ${f.name}  ·  ${if (f.mode == "background") "background" else "full screen"}", color = Muted, fontSize = 13.sp,
                            modifier = Modifier.padding(start = 6.dp, top = 10.dp))
                    }
                    items(f.files, key = { f.id + "/" + it.id }) { m ->
                        val live = s.live.mediaName == m.name
                        Column(
                            Modifier.clip(RoundedCornerShape(8.dp)).background(if (live) Color(0xFF223A72) else Panel)
                                .border(if (live) 3.dp else 1.dp, if (live) Accent else Line, RoundedCornerShape(8.dp))
                                .clickable { vm.send("media", "folder" to f.id, "file" to m.id) }.padding(if (live) 3.dp else 1.dp)
                        ) {
                            Thumb(vm, "media|${f.id}|${m.id}", vm.mediaThumbPath(f.id, m.id), Modifier.clip(RoundedCornerShape(topStart = 6.dp, topEnd = 6.dp))) {
                                Text(if (m.type == "video") "🎞" else "🖼", fontSize = 28.sp)
                            }
                            Text((if (m.type == "video") "▶ " else "") + m.name, fontSize = 13.sp, maxLines = 1, overflow = TextOverflow.Ellipsis,
                                color = if (live) Accent else Color.White, modifier = Modifier.padding(horizontal = 6.dp, vertical = 4.dp))
                        }
                    }
                }
            }
            return@Column
        }
        LazyColumn(contentPadding = PaddingValues(bottom = 16.dp)) {
            s.media.filter { it.files.isNotEmpty() }.forEach { f ->
                item(key = "h" + f.id) {
                    Text("📁  ${f.name}  ·  ${if (f.mode == "background") "background" else "full screen"}", color = Muted, fontSize = 13.sp,
                        modifier = Modifier.padding(start = 14.dp, top = 10.dp, bottom = 4.dp))
                }
                items(f.files, key = { f.id + "/" + it.id }) { m ->
                    ListRow(live = s.live.mediaName == m.name, onClick = { vm.send("media", "folder" to f.id, "file" to m.id) }) {
                        Text(if (m.type == "video") "🎞" else "🖼", fontSize = 18.sp, modifier = Modifier.width(30.dp))
                        Text(m.name, fontSize = 16.sp, modifier = Modifier.weight(1f), maxLines = 1, overflow = TextOverflow.Ellipsis)
                    }
                }
            }
        }
    }
}

// ================= STAGE (screens, timers, messages, layouts) =================
@Composable
fun StageTab(vm: RemoteViewModel, s: RemoteState) {
    var now by remember { mutableLongStateOf(SystemClock.elapsedRealtime()) }
    LaunchedEffect(Unit) { while (true) { now = SystemClock.elapsedRealtime(); delay(250) } }
    var msg by rememberSaveable { mutableStateOf(s.message.text) }
    var flash by rememberSaveable { mutableStateOf(s.message.flash) }
    val focus = LocalFocusManager.current

    LazyColumn(contentPadding = PaddingValues(bottom = 24.dp)) {
        item {
            Section("Screens")
            SwitchRow("Audience screens (projector)", s.audienceOn) { vm.send("screen", "group" to "audience", "on" to it) }
            SwitchRow("Stage screens", s.stageOn) { vm.send("screen", "group" to "stage", "on" to it) }
        }
        item { Section("Timers") }
        if (s.timers.isEmpty()) item { Text("No timers. Add them in Pillar.", color = Muted, modifier = Modifier.padding(14.dp)) }
        items(s.timers, key = { it.id }) { t ->
            val v = t.valueAt(s.receivedAt, now)
            val onStage = s.stageTimerId == t.id
            ListRow(onClick = {}) {
                Column(Modifier.weight(1f)) {
                    Text(t.name, fontSize = 15.sp, maxLines = 1, overflow = TextOverflow.Ellipsis)
                    Text(
                        formatTime(v), fontSize = 26.sp, fontWeight = FontWeight.Bold,
                        color = when { t.mode != "countup" && v < 0 -> Danger; t.mode != "countup" && v <= 60 -> Warn; else -> Color.White }
                    )
                    Text(when (t.mode) { "totime" -> "Countdown to ${t.target}"; "countup" -> "Elapsed time"; else -> "${formatTime(t.duration)} countdown" }, color = Muted, fontSize = 11.sp)
                }
                IconToggle("📺", onStage, "Show on stage display") { vm.send("timer", "id" to t.id, "action" to "stage") }
                IconToggle("↺", false, "Reset") { vm.send("timer", "id" to t.id, "action" to "reset") }
                if (t.mode != "totime") IconToggle(if (t.running) "❚❚" else "▶", t.running, if (t.running) "Pause" else "Start") { vm.send("timer", "id" to t.id, "action" to "toggle") }
            }
        }
        item {
            Section("Message to the stage")
            Column(Modifier.padding(horizontal = 12.dp), verticalArrangement = Arrangement.spacedBy(6.dp)) {
                OutlinedTextField(value = msg, onValueChange = { msg = it }, placeholder = { Text("Message") }, modifier = Modifier.fillMaxWidth(), maxLines = 3)
                Row(Modifier.horizontalScroll(rememberScrollState()), horizontalArrangement = Arrangement.spacedBy(6.dp)) {
                    listOf("Please wrap up", "5 minutes", "Come to the stage", "Mic check").forEach { p ->
                        Box(Modifier.clip(RoundedCornerShape(14.dp)).background(Panel2).clickable { msg = p }.padding(horizontal = 10.dp, vertical = 5.dp)) { Text(p, fontSize = 12.sp) }
                    }
                }
                Row(verticalAlignment = Alignment.CenterVertically) {
                    Checkbox(checked = flash, onCheckedChange = { flash = it })
                    Text("Flash", modifier = Modifier.weight(1f))
                    if (s.message.on) Badge("Showing", Color(0xFF2E7D4F))
                    Spacer(Modifier.width(8.dp))
                    OutlinedButton(onClick = { vm.send("messageHide") }) { Text("Hide") }
                    Spacer(Modifier.width(8.dp))
                    Button(onClick = { focus.clearFocus(); vm.send("message", "text" to msg, "flash" to flash) }, enabled = msg.isNotBlank()) { Text("Show") }
                }
                if (s.message.on && s.message.text.isNotBlank()) Text("On stage: “${s.message.text}”", color = Muted, fontSize = 12.sp)
            }
        }
        if (s.stage.isNotEmpty()) {
            item { Section("Stage layouts") }
            items(s.stage, key = { "st" + it.id }) { sc ->
                var open by remember { mutableStateOf(false) }
                ListRow(onClick = { open = true }) {
                    Text(sc.name, modifier = Modifier.weight(1f))
                    Box {
                        TextButton(onClick = { open = true }) { Text(s.layouts.find { it.first == sc.layout }?.second ?: sc.layout); Icon(Icons.Default.ArrowDropDown, null) }
                        DropdownMenu(expanded = open, onDismissRequest = { open = false }) {
                            s.layouts.forEach { (k, label) -> DropdownMenuItem(text = { Text(label) }, onClick = { open = false; vm.send("stageLayout", "screen" to sc.id, "layout" to k) }) }
                        }
                    }
                }
            }
        }
    }
}

@Composable
private fun Section(title: String) {
    Text(title.uppercase(), color = Muted, fontSize = 12.sp, fontWeight = FontWeight.SemiBold, letterSpacing = 1.sp,
        modifier = Modifier.padding(start = 14.dp, top = 14.dp, bottom = 4.dp))
}

@Composable
private fun SwitchRow(label: String, on: Boolean, onChange: (Boolean) -> Unit) {
    ListRow(onClick = { onChange(!on) }) {
        Text(label, modifier = Modifier.weight(1f), fontSize = 15.sp)
        Switch(checked = on, onCheckedChange = onChange)
    }
}

@Composable
private fun IconToggle(glyph: String, on: Boolean, description: String, onClick: () -> Unit) {
    Box(
        Modifier.padding(start = 6.dp).size(46.dp).clip(RoundedCornerShape(8.dp)).background(if (on) Accent else Panel2).clickable(onClickLabel = description, onClick = onClick),
        contentAlignment = Alignment.Center
    ) { Text(glyph, fontSize = if (glyph == "↺") 24.sp else 18.sp, fontWeight = FontWeight.Bold, color = if (on) Color(0xFF111111) else Color.White) }
}

// ================= MACROS =================
@Composable
fun MacrosTab(vm: RemoteViewModel, s: RemoteState) {
    if (s.macros.isEmpty()) return Empty("No macros. Make them in Pillar.")
    val haptic = LocalHapticFeedback.current
    LazyVerticalGrid(GridCells.Adaptive(150.dp), contentPadding = PaddingValues(8.dp)) {
        items(s.macros, key = { it.id }) { m ->
            val c = parseColor(m.color)
            Row(
                Modifier.padding(4.dp).height(72.dp).clip(RoundedCornerShape(10.dp)).background(Panel2)
                    .clickable { haptic.performHapticFeedback(HapticFeedbackType.LongPress); vm.send("macro", "id" to m.id) },
                verticalAlignment = Alignment.CenterVertically
            ) {
                Box(Modifier.width(8.dp).fillMaxHeight().background(c))
                Text(m.name, fontSize = 14.sp, fontWeight = FontWeight.SemiBold, maxLines = 3, overflow = TextOverflow.Ellipsis, lineHeight = 17.sp,
                    modifier = Modifier.padding(horizontal = 10.dp))
            }
        }
    }
}

private fun parseColor(hex: String): Color = try {
    Color(android.graphics.Color.parseColor(if (hex.startsWith("#")) hex else "#$hex"))
} catch (_: Exception) { Blue2 }
