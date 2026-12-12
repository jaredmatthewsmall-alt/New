package com.nihongopen.ui

import androidx.compose.foundation.layout.Arrangement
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
import androidx.compose.foundation.lazy.LazyRow
import androidx.compose.foundation.lazy.grid.GridCells
import androidx.compose.foundation.lazy.grid.LazyVerticalGrid
import androidx.compose.foundation.lazy.grid.itemsIndexed
import androidx.compose.foundation.lazy.itemsIndexed
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.automirrored.outlined.ArrowBack
import androidx.compose.material.icons.automirrored.outlined.ArrowForward
import androidx.compose.material.icons.outlined.CheckCircle
import androidx.compose.material.icons.outlined.PlayCircle
import androidx.compose.material.icons.outlined.Spellcheck
import androidx.compose.material3.Button
import androidx.compose.material3.Card
import androidx.compose.material3.CircularProgressIndicator
import androidx.compose.material3.FilterChip
import androidx.compose.material3.Icon
import androidx.compose.material3.IconButton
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
import androidx.compose.runtime.saveable.rememberSaveable
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.platform.LocalConfiguration
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import com.nihongopen.data.Kana
import com.nihongopen.data.KanjiDict
import com.nihongopen.data.StrokeData
import com.nihongopen.data.Vocabulary
import com.nihongopen.ink.Guide
import com.nihongopen.ink.HandwritingRecognizer
import com.nihongopen.ink.Strictness
import kotlinx.coroutines.launch

enum class PracticeSet(val title: String) {
    HIRAGANA("Hiragana"),
    KATAKANA("Katakana"),
    KANJI_N5("Kanji N5"),
    KANJI_N4("Kanji N4"),
    KANJI_N3("Kanji N3"),
    KANJI_N2("Kanji N2"),
    KANJI_N1("Kanji N1"),
    WORDS("Words");

    val items: List<String> by lazy {
        when (this) {
            HIRAGANA -> Kana.hiragana.map { it.char }
            KATAKANA -> Kana.katakana.map { it.char }
            KANJI_N5 -> KanjiDict.level(5).map { it.char }
            KANJI_N4 -> KanjiDict.level(4).map { it.char }
            KANJI_N3 -> KanjiDict.level(3).map { it.char }
            KANJI_N2 -> KanjiDict.level(2).map { it.char }
            KANJI_N1 -> KanjiDict.level(1).map { it.char }
            WORDS -> Vocabulary.words.map { it.japanese }.filter { it.length in 1..5 }.distinct()
        }
    }

    val isKanji get() = name.startsWith("KANJI")
}

private fun meaningOf(text: String): String? {
    Kana.find(text)?.let { k ->
        val other = k.counterpart
        return "${k.romaji}" + (if (other != k.char) "  •  ${if (k.script.name == "HIRAGANA") "katakana" else "hiragana"} $other" else "") +
            (if (k.example.isNotEmpty()) "  •  ${k.example} (${k.exampleMeaning})" else "")
    }
    KanjiDict.find(text)?.let { k ->
        val readings = (k.onKatakana + k.kun).take(4).joinToString("・")
        return "${k.meaning}  •  $readings  •  ${k.strokes} strokes"
    }
    Vocabulary.words.firstOrNull { it.japanese == text || it.kana == text }?.let {
        return (if (it.kana != text) "${it.kana}  " else "") + "${it.roman} — ${it.english}"
    }
    if (text.all { Kana.isKana(it) }) return Kana.romaji(text)
    return null
}

@OptIn(ExperimentalLayoutApi::class)
@Composable
fun WriteScreen(state: AppState) {
    var set by rememberSaveable { mutableStateOf(PracticeSet.HIRAGANA) }
    var index by rememberSaveable { mutableIntStateOf(0) }
    var custom by rememberSaveable { mutableStateOf<String?>(null) }
    var showGuide by rememberSaveable { mutableStateOf(true) }
    var showNumbers by rememberSaveable { mutableStateOf(true) }
    var autoCheck by rememberSaveable { mutableStateOf(true) }
    var result by remember { mutableStateOf<String?>(null) }
    var correct by remember { mutableStateOf<Boolean?>(null) }
    var checking by remember { mutableStateOf(false) }

    val controller = rememberInkController()
    val scope = rememberCoroutineScope()

    // Handle "Practice writing X" requests from other screens
    LaunchedEffect(state.practiceRequest) {
        val req = state.practiceRequest ?: return@LaunchedEffect
        val owner = PracticeSet.entries.firstOrNull { req in it.items }
        if (owner != null) {
            set = owner; index = owner.items.indexOf(req); custom = null
        } else {
            custom = req
        }
        state.practiceRequest = null
    }

    val target = custom ?: set.items[index.coerceIn(0, set.items.lastIndex)]
    val isChar = StrokeData.has(target)
    val guide = if (isChar) Guide.Char(target) else Guide.Text(target)

    LaunchedEffect(target) { result = null; correct = null; controller.setFeedback(null) }

    fun select(i: Int) { custom = null; index = i.coerceIn(0, set.items.lastIndex) }
    fun next() = if (custom != null) { custom = null } else select((index + 1) % set.items.size)
    fun prev() = select(if (index == 0) set.items.lastIndex else index - 1)

    fun check(auto: Boolean = false) {
        if (controller.strokeCount == 0 || checking) return
        scope.launch {
            checking = true
            val level = state.progress.strictness
            val r = controller.check(state.recognizer, target, level)
            checking = false
            // Auto-check stays quiet unless it's right: the learner may just be pausing between strokes.
            if (auto && !r.ok) return@launch
            if (r.retry) { result = r.message; correct = null; return@launch }
            correct = r.ok
            controller.setFeedback(r.ok)
            // Tracing over the guide is a warm-up; the ✓ is earned by writing from memory.
            val traced = showGuide && level != Strictness.RELAXED
            result = when {
                !r.ok -> r.message
                traced -> "Good tracing! Now hide the guide and write it from memory to earn the ✓"
                else -> r.message
            }
            if (r.ok) {
                if (!traced) state.progress.markLetterPracticed(target)
                state.speaker.speak(target)
            }
        }
    }

    val wide = LocalConfiguration.current.screenWidthDp >= 900

    val picker: @Composable (Modifier) -> Unit = { mod ->
        Column(mod) {
            ScreenTitle("Writing practice", "Trace, then write on your own")
            Text("Grading", style = MaterialTheme.typography.labelLarge)
            StrictnessPicker(state.progress, Modifier.padding(bottom = 4.dp))
            Text(state.progress.strictness.description, style = MaterialTheme.typography.bodySmall,
                color = MaterialTheme.colorScheme.onSurfaceVariant, modifier = Modifier.padding(bottom = 10.dp))
            FlowRow(horizontalArrangement = Arrangement.spacedBy(6.dp)) {
                PracticeSet.entries.forEach { s ->
                    FilterChip(selected = s == set && custom == null, onClick = { set = s; select(0) }, label = { Text(s.title) })
                }
            }
            Spacer(Modifier.height(12.dp))
            if (wide) {
                LazyVerticalGrid(GridCells.Adaptive(if (set == PracticeSet.WORDS) 120.dp else 64.dp), Modifier.weight(1f)) {
                    itemsIndexed(set.items) { i, item -> ItemButton(item, i == index && custom == null, state.progress.isLetterPracticed(item)) { select(i) } }
                }
            } else {
                LazyRow {
                    itemsIndexed(set.items) { i, item -> ItemButton(item, i == index && custom == null, state.progress.isLetterPracticed(item)) { select(i) } }
                }
            }
        }
    }

    val practice: @Composable (Modifier) -> Unit = { mod ->
        Column(mod, verticalArrangement = Arrangement.spacedBy(10.dp)) {
            // Header: target + meaning
            Row(verticalAlignment = Alignment.CenterVertically) {
                IconButton(onClick = { prev() }) { Icon(Icons.AutoMirrored.Outlined.ArrowBack, "Previous") }
                Text(target, fontSize = if (target.length > 3) 40.sp else 56.sp, color = MaterialTheme.colorScheme.primary, modifier = Modifier.padding(horizontal = 8.dp))
                Column(Modifier.weight(1f)) {
                    meaningOf(target)?.let { Text(it, style = MaterialTheme.typography.titleMedium, maxLines = 2, overflow = TextOverflow.Ellipsis) }
                    PadHint(controller)
                }
                SpeakButton(state.speaker, target)
                IconButton(onClick = { next() }) { Icon(Icons.AutoMirrored.Outlined.ArrowForward, "Next") }
            }
            // Tools
            Row(horizontalArrangement = Arrangement.spacedBy(8.dp), verticalAlignment = Alignment.CenterVertically) {
                FilterChip(selected = showGuide, onClick = { showGuide = !showGuide }, label = { Text("Trace guide") })
                if (isChar) {
                    FilterChip(selected = showNumbers, onClick = { showNumbers = !showNumbers }, label = { Text("Stroke numbers") })
                    OutlinedButton(onClick = { controller.playStrokeOrder() }) {
                        Icon(Icons.Outlined.PlayCircle, null, Modifier.size(18.dp)); Spacer(Modifier.width(6.dp)); Text("Stroke order")
                    }
                }
                FilterChip(selected = autoCheck, onClick = { autoCheck = !autoCheck }, label = { Text("Auto-check") })
                Spacer(Modifier.weight(1f))
                InkToolbar(controller)
            }
            WritingSurface(
                controller = controller,
                guide = guide,
                showGuide = showGuide,
                showStrokeNumbers = showNumbers,
                onIdle = { if (autoCheck) check(auto = true) },
                modifier = Modifier.weight(1f).fillMaxWidth(),
            )
            Row(verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(12.dp)) {
                Button(onClick = { check() }, enabled = controller.strokeCount > 0 && !checking) {
                    if (checking) CircularProgressIndicator(Modifier.size(18.dp), strokeWidth = 2.dp)
                    else Icon(Icons.Outlined.Spellcheck, null)
                    Spacer(Modifier.width(8.dp)); Text("Check my writing")
                }
                result?.let {
                    Text(
                        it, style = MaterialTheme.typography.titleMedium,
                        color = when (correct) { true -> Good; false -> Bad; null -> MaterialTheme.colorScheme.onSurface },
                    )
                }
                Spacer(Modifier.weight(1f))
                if (correct == true) {
                    TextButton(onClick = { controller.clear(); controller.setFeedback(null); result = null; correct = null }) { Text("Write again") }
                    Button(onClick = { next() }) { Text("Next") ; Icon(Icons.AutoMirrored.Outlined.ArrowForward, null) }
                }
                ModelStatus(state.recognizer)
            }
            if (!showGuide) {
                Text("Guide hidden — write from memory!", style = MaterialTheme.typography.labelMedium, color = MaterialTheme.colorScheme.tertiary)
            }
        }
    }

    if (wide) {
        Row(Modifier.fillMaxSize().padding(24.dp), horizontalArrangement = Arrangement.spacedBy(24.dp)) {
            picker(Modifier.width(320.dp).fillMaxHeight())
            practice(Modifier.weight(1f).fillMaxHeight())
        }
    } else {
        Column(Modifier.fillMaxSize().padding(16.dp)) {
            picker(Modifier.fillMaxWidth())
            practice(Modifier.weight(1f).fillMaxWidth())
        }
    }
}

@Composable
private fun ItemButton(text: String, selected: Boolean, done: Boolean, onClick: () -> Unit) {
    Card(
        onClick = onClick,
        modifier = Modifier.padding(4.dp),
        colors = androidx.compose.material3.CardDefaults.cardColors(
            containerColor = if (selected) MaterialTheme.colorScheme.primaryContainer else MaterialTheme.colorScheme.surfaceContainerHigh,
        ),
    ) {
        Row(Modifier.padding(horizontal = 10.dp, vertical = 8.dp).fillMaxWidth(), horizontalArrangement = Arrangement.Center, verticalAlignment = Alignment.CenterVertically) {
            Text(text, fontSize = 24.sp, maxLines = 1)
            if (done) Icon(Icons.Outlined.CheckCircle, "done", tint = Good, modifier = Modifier.size(14.dp).padding(start = 2.dp))
        }
    }
}
