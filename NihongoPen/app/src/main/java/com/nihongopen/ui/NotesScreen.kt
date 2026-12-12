package com.nihongopen.ui

import android.content.ClipData
import android.content.ClipboardManager
import android.content.Context
import android.content.Intent
import android.widget.Toast
import androidx.activity.compose.rememberLauncherForActivityResult
import androidx.activity.result.contract.ActivityResultContracts
import androidx.compose.material.icons.outlined.FileOpen
import com.nihongopen.data.ImportException
import com.nihongopen.data.ImportRequest
import com.nihongopen.data.NoteImporter
import androidx.compose.material.icons.outlined.Image
import androidx.compose.material.icons.outlined.IosShare
import androidx.compose.material.icons.outlined.PictureAsPdf
import androidx.compose.material.icons.outlined.Save
import androidx.compose.material3.DropdownMenu
import androidx.compose.material3.DropdownMenuItem
import androidx.compose.foundation.BorderStroke
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxHeight
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.heightIn
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.lazy.LazyColumn
import androidx.compose.foundation.lazy.items
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.automirrored.outlined.ArrowBack
import androidx.compose.material.icons.automirrored.outlined.NavigateBefore
import androidx.compose.material.icons.automirrored.outlined.NavigateNext
import androidx.compose.material.icons.automirrored.outlined.VolumeUp
import androidx.compose.material.icons.outlined.Add
import androidx.compose.material.icons.outlined.ContentCopy
import androidx.compose.material.icons.outlined.Delete
import androidx.compose.material.icons.automirrored.outlined.NoteAdd
import androidx.compose.material.icons.outlined.Search
import androidx.compose.material.icons.outlined.Share
import androidx.compose.material.icons.outlined.TextFields
import androidx.compose.material3.AlertDialog
import androidx.compose.material3.Button
import androidx.compose.material3.Card
import androidx.compose.material3.CardDefaults
import androidx.compose.material3.Checkbox
import androidx.compose.material3.CircularProgressIndicator
import androidx.compose.material3.FilledTonalButton
import androidx.compose.material3.Icon
import androidx.compose.material3.IconButton
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.OutlinedTextField
import androidx.compose.material3.SegmentedButton
import androidx.compose.material3.SegmentedButtonDefaults
import androidx.compose.material3.SingleChoiceSegmentedButtonRow
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
import androidx.compose.runtime.Composable
import androidx.compose.runtime.DisposableEffect
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.rememberCoroutineScope
import androidx.compose.runtime.rememberUpdatedState
import androidx.compose.runtime.saveable.rememberSaveable
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.platform.LocalConfiguration
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.unit.dp
import com.nihongopen.data.Note
import com.nihongopen.data.NoteSummary
import com.nihongopen.ink.Guide
import com.nihongopen.ink.HandwritingRecognizer
import com.nihongopen.ink.InkView
import kotlinx.coroutines.delay
import kotlinx.coroutines.launch
import java.text.DateFormat
import java.util.Date

private val inkColors = listOf(
    InkView.DEFAULT_INK to "Ink",
    android.graphics.Color.parseColor("#1E5BB8") to "Blue",
    android.graphics.Color.parseColor("#C0392B") to "Red",
    android.graphics.Color.parseColor("#2E7D5B") to "Green",
)

@Composable
fun NotesScreen(state: AppState) {
    val store = state.notes
    val scope = rememberCoroutineScope()
    var selectedId by rememberSaveable { mutableStateOf<String?>(null) }
    var search by rememberSaveable { mutableStateOf("") }
    val wide = LocalConfiguration.current.screenWidthDp >= 900

    LaunchedEffect(Unit) { store.refresh() }

    val context = LocalContext.current
    var importing by remember { mutableStateOf(false) }
    var importError by remember { mutableStateOf<String?>(null) }
    var showSamsungHelp by remember { mutableStateOf(false) }
    fun runImport(req: ImportRequest) {
        if (importing) return
        importing = true
        scope.launch {
            try {
                val n = NoteImporter(context, store).import(req)
                selectedId = n.id
                val what = when {
                    n.backgrounds.any { it != null } -> "${n.pages.size} page${if (n.pages.size > 1) "s" else ""}"
                    else -> "text"
                }
                Toast.makeText(context, "Imported “${n.displayTitle}” ($what)", Toast.LENGTH_SHORT).show()
            } catch (e: ImportException) {
                importError = e.message
            } catch (e: Exception) {
                importError = "Import failed: ${e.message ?: e.javaClass.simpleName}"
            } finally {
                importing = false
            }
        }
    }
    // Something shared from Samsung Notes / another app
    LaunchedEffect(state.pendingImport) {
        state.pendingImport?.let { req -> state.pendingImport = null; runImport(req) }
    }
    val picker = rememberLauncherForActivityResult(ActivityResultContracts.OpenMultipleDocuments()) { uris ->
        if (uris.isNotEmpty()) runImport(ImportRequest(uris))
    }
    val onImport = { picker.launch(NoteImporter.MIME_TYPES) }

    fun newNote() {
        val n = store.newNote()
        scope.launch { store.save(n); selectedId = n.id }
    }

    val list: @Composable (Modifier) -> Unit = { mod ->
        NotesList(
            store.summaries, selectedId, search, { search = it }, onOpen = { selectedId = it }, onNew = ::newNote,
            onImport = onImport, onSamsungHelp = { showSamsungHelp = true }, importing = importing, modifier = mod,
        )
    }

    if (wide) {
        Row(Modifier.fillMaxSize().padding(24.dp), horizontalArrangement = Arrangement.spacedBy(20.dp)) {
            list(Modifier.width(300.dp).fillMaxHeight())
            val id = selectedId
            if (id == null) EmptyEditor(::newNote, Modifier.weight(1f).fillMaxHeight())
            else androidx.compose.runtime.key(id) {
                NoteEditor(state, id, onDeleted = { selectedId = null }, onBack = null, modifier = Modifier.weight(1f).fillMaxHeight())
            }
        }
    } else {
        val id = selectedId
        if (id == null) list(Modifier.fillMaxSize().padding(16.dp))
        else androidx.compose.runtime.key(id) {
            NoteEditor(state, id, onDeleted = { selectedId = null }, onBack = { selectedId = null }, modifier = Modifier.fillMaxSize().padding(16.dp))
        }
    }

    importError?.let { msg ->
        AlertDialog(
            onDismissRequest = { importError = null },
            title = { Text("Couldn't import") },
            text = { Text(msg) },
            confirmButton = { TextButton(onClick = { importError = null }) { Text("OK") } },
        )
    }
    if (showSamsungHelp) {
        AlertDialog(
            onDismissRequest = { showSamsungHelp = false },
            title = { Text("Import from Samsung Notes") },
            text = {
                Column(verticalArrangement = Arrangement.spacedBy(8.dp)) {
                    Text("Fastest way — share it:", style = MaterialTheme.typography.titleSmall)
                    Text("1. In Samsung Notes, open the note.\n2. Tap Share (or ⋮ › Share).\n3. Choose PDF file (keeps your handwriting) or Text.\n4. Pick Nihongo Pen.")
                    Text("Or save a file first:", style = MaterialTheme.typography.titleSmall)
                    Text("In Samsung Notes tap ⋮ › Save as file › PDF (or Word / Image / Text), then tap Import here and choose it from Documents or Downloads.")
                    Text(
                        "Each PDF page becomes a page you can write on. Tap Convert to text to read printed or handwritten text from it. " +
                            "Samsung's own .sdocx files can only be opened by Samsung Notes.",
                        style = MaterialTheme.typography.bodySmall, color = MaterialTheme.colorScheme.onSurfaceVariant,
                    )
                }
            },
            confirmButton = { TextButton(onClick = { showSamsungHelp = false; onImport() }) { Text("Choose file") } },
            dismissButton = { TextButton(onClick = { showSamsungHelp = false }) { Text("Close") } },
        )
    }
}

@Composable
private fun NotesList(
    notes: List<NoteSummary>, selectedId: String?, search: String, onSearch: (String) -> Unit,
    onOpen: (String) -> Unit, onNew: () -> Unit, onImport: () -> Unit, onSamsungHelp: () -> Unit,
    importing: Boolean, modifier: Modifier,
) {
    val fmt = remember { DateFormat.getDateTimeInstance(DateFormat.MEDIUM, DateFormat.SHORT) }
    Column(modifier, verticalArrangement = Arrangement.spacedBy(10.dp)) {
        ScreenTitle("Notes", "Handwrite with the S Pen, then convert to text")
        Button(onClick = onNew, modifier = Modifier.fillMaxWidth()) {
            Icon(Icons.AutoMirrored.Outlined.NoteAdd, null); Spacer(Modifier.width(8.dp)); Text("New note")
        }
        Row(verticalAlignment = Alignment.CenterVertically) {
            FilledTonalButton(onClick = onImport, enabled = !importing, modifier = Modifier.weight(1f)) {
                if (importing) CircularProgressIndicator(Modifier.size(18.dp), strokeWidth = 2.dp)
                else Icon(Icons.Outlined.FileOpen, null, Modifier.size(18.dp))
                Spacer(Modifier.width(8.dp)); Text(if (importing) "Importing…" else "Import")
            }
            TextButton(onClick = onSamsungHelp) { Text("From Samsung Notes") }
        }
        OutlinedTextField(
            search, onSearch, Modifier.fillMaxWidth(), singleLine = true,
            leadingIcon = { Icon(Icons.Outlined.Search, null) }, placeholder = { Text("Search notes") },
        )
        val shown = notes.filter { search.isBlank() || it.title.contains(search, true) || it.preview.contains(search, true) }
        if (shown.isEmpty()) Text(if (notes.isEmpty()) "No notes yet." else "No matching notes.", color = MaterialTheme.colorScheme.onSurfaceVariant)
        LazyColumn(verticalArrangement = Arrangement.spacedBy(8.dp), modifier = Modifier.weight(1f)) {
            items(shown, key = { it.id }) { n ->
                val sel = n.id == selectedId
                Card(
                    onClick = { onOpen(n.id) },
                    colors = CardDefaults.cardColors(
                        containerColor = if (sel) MaterialTheme.colorScheme.primaryContainer else MaterialTheme.colorScheme.surfaceContainer,
                    ),
                    border = if (sel) BorderStroke(2.dp, MaterialTheme.colorScheme.primary) else null,
                ) {
                    Column(Modifier.padding(14.dp).fillMaxWidth()) {
                        Text(n.title, style = MaterialTheme.typography.titleMedium, maxLines = 1, overflow = TextOverflow.Ellipsis)
                        Text(
                            fmt.format(Date(n.updated)) + (if (n.hasInk) " • ✍️ ${n.pages} page${if (n.pages > 1) "s" else ""}" else ""),
                            style = MaterialTheme.typography.labelMedium, color = MaterialTheme.colorScheme.onSurfaceVariant,
                        )
                        if (n.preview.isNotBlank()) Text(n.preview, style = MaterialTheme.typography.bodySmall, maxLines = 2, overflow = TextOverflow.Ellipsis)
                    }
                }
            }
        }
    }
}

@Composable
private fun EmptyEditor(onNew: () -> Unit, modifier: Modifier) {
    Column(modifier, horizontalAlignment = Alignment.CenterHorizontally, verticalArrangement = Arrangement.Center) {
        Text("✍️", style = MaterialTheme.typography.displayMedium)
        Text("Pick a note or start a new one", style = MaterialTheme.typography.titleLarge)
        Spacer(Modifier.size(12.dp))
        Button(onClick = onNew) { Text("New note") }
    }
}

private enum class NoteLang(val label: String) { JA("日本語"), EN("English") }

@Composable
private fun NoteEditor(state: AppState, id: String, onDeleted: () -> Unit, onBack: (() -> Unit)?, modifier: Modifier) {
    val store = state.notes
    val scope = rememberCoroutineScope()
    val context = LocalContext.current
    val controller = rememberInkController()
    var note by remember { mutableStateOf<Note?>(null) }
    var page by remember { mutableIntStateOf(0) }
    var dirty by remember { mutableIntStateOf(0) }
    var color by rememberSaveable { mutableIntStateOf(InkView.DEFAULT_INK) }
    var lang by rememberSaveable { mutableStateOf(NoteLang.JA) }
    var converting by remember { mutableStateOf(false) }
    var converted by remember { mutableStateOf<String?>(null) }
    var convertError by remember { mutableStateOf<String?>(null) }
    var confirmDelete by remember { mutableStateOf(false) }
    var savedVersion by remember { mutableIntStateOf(0) }
    var savedAt by remember { mutableStateOf<Long?>(null) }
    var saving by remember { mutableStateOf(false) }
    var exportMenu by remember { mutableStateOf(false) }
    var exporting by remember { mutableStateOf(false) }
    val wide = LocalConfiguration.current.screenWidthDp >= 900

    LaunchedEffect(id) { note = store.load(id) ?: store.newNote().copy(id = id); page = 0 }
    // Show the current page's ink whenever the note loads or the page changes
    LaunchedEffect(note?.id, page) { note?.let { controller.importStrokes(it.pages.getOrElse(page) { emptyList() }) } }
    // Imported page image (PDF page / picture) under the ink
    var pageBg by remember { mutableStateOf<android.graphics.Bitmap?>(null) }
    val bgName = note?.background(page)
    LaunchedEffect(bgName) {
        pageBg = bgName?.let { store.loadImage(it) }
        controller.setPageBackground(pageBg)
    }
    LaunchedEffect(color) { controller.setInkColor(color) }
    // Autosave shortly after the last change
    LaunchedEffect(dirty) {
        if (dirty > 0) {
            delay(700)
            val v = dirty
            note?.let { saving = true; store.save(it); saving = false; savedVersion = v; savedAt = System.currentTimeMillis() }
        }
    }
    val latest by rememberUpdatedState(note)
    val latestDirty by rememberUpdatedState(dirty)
    val latestSaved by rememberUpdatedState(savedVersion)
    DisposableEffect(id) { onDispose { if (latestDirty != latestSaved) latest?.let { store.saveNow(it); scope.launch { store.refresh() } } } }

    val n = note ?: run {
        Box(modifier, contentAlignment = Alignment.Center) { CircularProgressIndicator() }
        return
    }
    fun update(f: (Note) -> Note) { note?.let { note = f(it); dirty++ } }   // always from the latest state
    fun syncInk() = update { it.copy(pages = it.pages.toMutableList().also { p -> p[page] = controller.exportStrokes() }) }

    fun saveNow() {
        syncInk()
        val v = dirty
        scope.launch {
            note?.let { saving = true; store.save(it); saving = false; savedVersion = v; savedAt = System.currentTimeMillis() }
            Toast.makeText(context, "Note saved", Toast.LENGTH_SHORT).show()
        }
    }

    fun exportPng() {
        syncInk()
        val cur = note ?: return
        val strokes = cur.pages.getOrElse(page) { emptyList() }
        val bmp = controller.renderPage(strokes, 2000, pageBg) ?: return
        exporting = true
        scope.launch {
            val name = NoteExport.fileName(cur.displayTitle) + if (cur.pages.size > 1) " p${page + 1}" else ""
            val msg = try {
                NoteExport.savePng(context, bmp, name)?.let { "Saved to Gallery › Pictures/${NoteExport.FOLDER}" } ?: "Couldn't save the image"
            } catch (e: Exception) { "Couldn't save the image: ${e.message}" }
            bmp.recycle(); exporting = false
            Toast.makeText(context, msg, Toast.LENGTH_LONG).show()
        }
    }

    fun exportPdf() {
        syncInk()
        val cur = note ?: return
        exporting = true
        scope.launch {
            val msg = try {
                NoteExport.savePdf(
                    context, NoteExport.fileName(cur.displayTitle), cur.displayTitle, cur.pages.size,
                    renderPage = { i ->
                        val bg = cur.background(i)?.let { kotlinx.coroutines.runBlocking { store.loadImage(it) } }
                        controller.renderPage(cur.pages[i], 1600, bg).also { bg?.recycle() }
                    }, text = cur.text,
                )?.let { "Saved to Downloads/${NoteExport.FOLDER}" } ?: "Couldn't save the PDF"
            } catch (e: Exception) { "Couldn't save the PDF: ${e.message}" }
            exporting = false
            Toast.makeText(context, msg, Toast.LENGTH_LONG).show()
        }
    }

    val recognizer = if (lang == NoteLang.JA) state.recognizer else state.recognizerEn
    fun convert() {
        if (converting) return
        scope.launch {
            converting = true; convertError = null
            // Imported page: read its printed/handwritten text first
            var pageText = ""
            var ocrError: String? = null
            pageBg?.let { bg ->
                pageText = try { state.pageReader.read(bg) } catch (e: Exception) {
                    ocrError = "Couldn't read the imported page yet (${e.message ?: "text model not ready"}). " +
                        "Make sure you're online so Google Play services can download the text model, then try again."
                    ""
                }
            }
            val hasInk = controller.strokeCount > 0
            if (hasInk && recognizer.status != HandwritingRecognizer.Status.READY) recognizer.prepare()
            val lines = if (hasInk && recognizer.status == HandwritingRecognizer.Status.READY) controller.recognizeLines(recognizer) else emptyList()
            converting = false
            val inkText = lines.joinToString("\n")
            when {
                pageBg != null && (pageText.isNotBlank() || inkText.isNotBlank()) ->
                    converted = listOf(pageText, inkText).filter { it.isNotBlank() }.joinToString("\n\n")
                pageBg != null && ocrError != null -> convertError = ocrError
                pageBg != null && !hasInk -> convertError = "Couldn't find any text on this page."
                recognizer.status != HandwritingRecognizer.Status.READY ->
                    convertError = "The ${recognizer.languageName} handwriting model isn't available yet — connect to the internet and try again."
                lines.isEmpty() -> convertError = "Couldn't read any handwriting on this page."
                else -> converted = lines.joinToString("\n")
            }
        }
    }

    Column(modifier, verticalArrangement = Arrangement.spacedBy(10.dp)) {
        // Title row
        Row(verticalAlignment = Alignment.CenterVertically) {
            if (onBack != null) IconButton(onClick = onBack) { Icon(Icons.AutoMirrored.Outlined.ArrowBack, "Back") }
            OutlinedTextField(
                n.title, { t -> update { it.copy(title = t) } }, Modifier.weight(1f), singleLine = true,
                placeholder = { Text("Title") }, textStyle = MaterialTheme.typography.titleLarge,
            )
            Spacer(Modifier.width(8.dp))
            Column(horizontalAlignment = Alignment.End) {
                Button(onClick = { saveNow() }) {
                    Icon(Icons.Outlined.Save, null, Modifier.size(18.dp)); Spacer(Modifier.width(6.dp)); Text("Save")
                }
                val timeFmt = remember { DateFormat.getTimeInstance(DateFormat.SHORT) }
                Text(
                    when {
                        saving -> "Saving…"
                        dirty != savedVersion -> "Unsaved changes"
                        savedAt != null -> "Saved ✓ ${timeFmt.format(Date(savedAt!!))}"
                        else -> "Saved ✓"
                    },
                    style = MaterialTheme.typography.labelSmall, color = MaterialTheme.colorScheme.onSurfaceVariant,
                )
            }
            Box {
                IconButton(onClick = { exportMenu = true }, enabled = !exporting) {
                    if (exporting) CircularProgressIndicator(Modifier.size(20.dp), strokeWidth = 2.dp)
                    else Icon(Icons.Outlined.IosShare, "Export")
                }
                DropdownMenu(expanded = exportMenu, onDismissRequest = { exportMenu = false }) {
                    DropdownMenuItem(
                        text = { Text("Save this page as image (Gallery)") },
                        leadingIcon = { Icon(Icons.Outlined.Image, null) },
                        onClick = { exportMenu = false; exportPng() },
                    )
                    DropdownMenuItem(
                        text = { Text("Save whole note as PDF (Downloads)") },
                        leadingIcon = { Icon(Icons.Outlined.PictureAsPdf, null) },
                        onClick = { exportMenu = false; exportPdf() },
                    )
                }
            }
            IconButton(onClick = { confirmDelete = true }) { Icon(Icons.Outlined.Delete, "Delete note") }
        }
        // Pen toolbar
        Row(verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(8.dp)) {
            inkColors.forEach { (c, _) ->
                Box(
                    Modifier.size(32.dp).background(Color(c), CircleShape)
                        .border(if (c == color) 3.dp else 1.dp, if (c == color) MaterialTheme.colorScheme.primary else MaterialTheme.colorScheme.outline, CircleShape)
                        .clickable { color = c; controller.selectTool(InkView.Tool.PEN) },
                )
            }
            InkToolbar(controller, eraser = true)
            Spacer(Modifier.weight(1f))
            IconButton(onClick = { syncInk(); page = (page - 1).coerceAtLeast(0) }, enabled = page > 0) {
                Icon(Icons.AutoMirrored.Outlined.NavigateBefore, "Previous page")
            }
            Text("Page ${page + 1} / ${n.pages.size}", style = MaterialTheme.typography.labelLarge)
            IconButton(onClick = { syncInk(); page = (page + 1).coerceAtMost(n.pages.lastIndex) }, enabled = page < n.pages.lastIndex) {
                Icon(Icons.AutoMirrored.Outlined.NavigateNext, "Next page")
            }
            TextButton(onClick = {
                syncInk()
                update { it.copy(pages = it.pages + listOf(emptyList())) }
                page = n.pages.size  // index of the new page
            }) { Icon(Icons.Outlined.Add, null); Text("Page") }
        }

        if (controller.tool != InkView.Tool.PEN) EraserOptions(controller)

        val canvas: @Composable (Modifier) -> Unit = { mod ->
            Column(mod, verticalArrangement = Arrangement.spacedBy(8.dp)) {
                WritingSurface(
                    controller = controller,
                    guide = Guide.Page(),
                    onInkChanged = { syncInk() },
                    modifier = Modifier.fillMaxWidth().weight(1f),
                )
                Row(verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(10.dp)) {
                    SingleChoiceSegmentedButtonRow {
                        NoteLang.entries.forEachIndexed { i, l ->
                            SegmentedButton(selected = lang == l, onClick = { lang = l },
                                shape = SegmentedButtonDefaults.itemShape(i, NoteLang.entries.size)) { Text(l.label) }
                        }
                    }
                    Button(onClick = { convert() }, enabled = (controller.strokeCount > 0 || pageBg != null) && !converting) {
                        if (converting) CircularProgressIndicator(Modifier.size(18.dp), strokeWidth = 2.dp)
                        else Icon(Icons.Outlined.TextFields, null)
                        Spacer(Modifier.width(8.dp)); Text("Convert to text")
                    }
                    convertError?.let { Text(it, color = MaterialTheme.colorScheme.error, style = MaterialTheme.typography.bodySmall) }
                }
                Text(
                    if (pageBg != null) "Imported page — write on it with the S Pen; drag with a finger to scroll. Convert reads the page's text and your handwriting."
                    else "Write on the lines — each ruled line becomes a line of text.", style = MaterialTheme.typography.bodySmall,
                    color = MaterialTheme.colorScheme.onSurfaceVariant)
                ModelStatus(recognizer)
            }
        }
        val textPane: @Composable (Modifier) -> Unit = { mod ->
            Column(mod, verticalArrangement = Arrangement.spacedBy(8.dp)) {
                Text("Text", style = MaterialTheme.typography.titleMedium)
                OutlinedTextField(
                    n.text, { t -> update { it.copy(text = t) } },
                    Modifier.fillMaxWidth().weight(1f),
                    placeholder = { Text("Type here, or convert your handwriting.") },
                )
                Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                    FilledTonalButton(onClick = { copy(context, n.text) }, enabled = n.text.isNotBlank()) {
                        Icon(Icons.Outlined.ContentCopy, null, Modifier.size(18.dp)); Spacer(Modifier.width(6.dp)); Text("Copy")
                    }
                    FilledTonalButton(onClick = { share(context, n.displayTitle, n.text) }, enabled = n.text.isNotBlank()) {
                        Icon(Icons.Outlined.Share, null, Modifier.size(18.dp)); Spacer(Modifier.width(6.dp)); Text("Share")
                    }
                    FilledTonalButton(onClick = { state.speaker.speak(n.text) }, enabled = n.text.isNotBlank() && state.speaker.available) {
                        Icon(Icons.AutoMirrored.Outlined.VolumeUp, null, Modifier.size(18.dp)); Spacer(Modifier.width(6.dp)); Text("Listen")
                    }
                }
            }
        }

        if (wide) {
            Row(Modifier.weight(1f), horizontalArrangement = Arrangement.spacedBy(16.dp)) {
                canvas(Modifier.weight(1.6f).fillMaxHeight())
                textPane(Modifier.weight(1f).fillMaxHeight())
            }
        } else {
            canvas(Modifier.weight(1.4f).fillMaxWidth())
            textPane(Modifier.weight(1f).fillMaxWidth().heightIn(min = 160.dp))
        }
    }

    converted?.let { initial ->
        ConvertedDialog(
            initial = initial,
            onDismiss = { converted = null },
            onCopy = { copy(context, it) },
            onInsert = { text, replace, clearInk ->
                update { it.copy(text = if (replace || it.text.isBlank()) text else it.text.trimEnd() + "\n" + text) }
                if (clearInk) { controller.clear(); syncInk() }
                converted = null
            },
        )
    }
    if (confirmDelete) {
        AlertDialog(
            onDismissRequest = { confirmDelete = false },
            title = { Text("Delete “${n.displayTitle}”?") },
            text = { Text("The handwriting and text will be permanently deleted.") },
            confirmButton = {
                TextButton(onClick = {
                    confirmDelete = false; dirty = 0
                    scope.launch { store.delete(n.id); onDeleted() }
                }) { Text("Delete") }
            },
            dismissButton = { TextButton(onClick = { confirmDelete = false }) { Text("Cancel") } },
        )
    }
}

@Composable
private fun ConvertedDialog(
    initial: String, onDismiss: () -> Unit, onCopy: (String) -> Unit,
    onInsert: (text: String, replace: Boolean, clearInk: Boolean) -> Unit,
) {
    var text by remember { mutableStateOf(initial) }
    var clearInk by remember { mutableStateOf(false) }
    AlertDialog(
        onDismissRequest = onDismiss,
        title = { Text("Converted text") },
        text = {
            Column(verticalArrangement = Arrangement.spacedBy(8.dp)) {
                Text("Check and fix anything that was misread:", style = MaterialTheme.typography.bodySmall)
                OutlinedTextField(text, { text = it }, Modifier.fillMaxWidth().heightIn(min = 140.dp))
                Row(verticalAlignment = Alignment.CenterVertically, modifier = Modifier.clickable { clearInk = !clearInk }) {
                    Checkbox(clearInk, { clearInk = it }); Text("Clear the handwriting from this page")
                }
            }
        },
        confirmButton = {
            Row {
                TextButton(onClick = { onCopy(text) }) { Text("Copy") }
                TextButton(onClick = { onInsert(text, true, clearInk) }) { Text("Replace text") }
                TextButton(onClick = { onInsert(text, false, clearInk) }) { Text("Add to note") }
            }
        },
        dismissButton = { TextButton(onClick = onDismiss) { Text("Cancel") } },
    )
}

private fun copy(context: Context, text: String) {
    val cm = context.getSystemService(Context.CLIPBOARD_SERVICE) as ClipboardManager
    cm.setPrimaryClip(ClipData.newPlainText("Note", text))
}

private fun share(context: Context, title: String, text: String) {
    val send = Intent(Intent.ACTION_SEND).setType("text/plain")
        .putExtra(Intent.EXTRA_SUBJECT, title).putExtra(Intent.EXTRA_TEXT, text)
    context.startActivity(Intent.createChooser(send, "Share note").addFlags(Intent.FLAG_ACTIVITY_NEW_TASK))
}
