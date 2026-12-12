package com.hangulpen.ui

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
import com.hangulpen.data.Hangul
import com.hangulpen.data.Vocabulary
import com.hangulpen.ink.Guide
import com.hangulpen.ink.HandwritingRecognizer
import com.hangulpen.ink.Strictness
import kotlinx.coroutines.launch

enum class PracticeSet(val title: String) {
    CONSONANTS("Consonants"),
    VOWELS("Vowels"),
    SYLLABLES("Syllables"),
    WORDS("Words");

    val items: List<String> by lazy {
        when (this) {
            CONSONANTS -> (Hangul.consonants + Hangul.doubles).map { it.char }
            VOWELS -> (Hangul.vowels + Hangul.compounds).map { it.char }
            SYLLABLES -> listOf(
                "가", "나", "다", "라", "마", "바", "사", "아", "자", "차", "카", "타", "파", "하",
                "고", "노", "도", "로", "모", "보", "소", "오", "조", "호",
                "구", "누", "두", "무", "부", "수", "우", "주", "후",
                "한", "글", "말", "물", "밥", "집", "책", "꽃", "빵", "산", "눈", "밤", "돈", "문",
            )
            WORDS -> Vocabulary.words.map { it.korean }.filter { ' ' !in it && it.length in 2..4 }.distinct()
        }
    }
}

private fun meaningOf(text: String): String? {
    Hangul.find(text)?.let { return "${it.name} (${it.nameRoman}) — sound: ${it.sound}" }
    Vocabulary.words.firstOrNull { it.korean == text }?.let { return "${it.roman} — ${it.english}" }
    if (text.length == 1) {
        Hangul.decompose(text[0])?.let { p ->
            return "${Hangul.romanize(p.initial, p.medial, p.final)}  =  ${p.initial} + ${p.medial}" +
                (if (p.final.isNotEmpty()) " + ${p.final}" else "")
        }
    }
    return null
}

@OptIn(ExperimentalLayoutApi::class)
@Composable
fun WriteScreen(state: AppState) {
    var set by rememberSaveable { mutableStateOf(PracticeSet.CONSONANTS) }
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
    val isJamo = Hangul.find(target) != null
    val guide = if (isJamo) Guide.Jamo(target) else Guide.Text(target)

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
                LazyVerticalGrid(GridCells.Adaptive(if (set == PracticeSet.WORDS) 96.dp else 64.dp), Modifier.weight(1f)) {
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
                Text(target, fontSize = 56.sp, color = MaterialTheme.colorScheme.primary, modifier = Modifier.padding(horizontal = 8.dp))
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
                if (isJamo) {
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
