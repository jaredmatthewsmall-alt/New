package com.nihongopen.ui

import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.ExperimentalLayoutApi
import androidx.compose.foundation.layout.FlowRow
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.verticalScroll
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.outlined.Casino
import androidx.compose.material.icons.outlined.Draw
import androidx.compose.material3.Button
import androidx.compose.material3.Card
import androidx.compose.material3.CardDefaults
import androidx.compose.material3.FilterChip
import androidx.compose.material3.Icon
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.OutlinedButton
import androidx.compose.material3.SegmentedButton
import androidx.compose.material3.SegmentedButtonDefaults
import androidx.compose.material3.SingleChoiceSegmentedButtonRow
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.saveable.rememberSaveable
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import com.nihongopen.data.Kana
import com.nihongopen.data.KanaScript

/** What the builder makes from the chosen kana and options, plus notes on each rule used. */
private data class Built(val text: String?, val notes: List<String>)

private fun build(base: String, script: KanaScript, mark: Kana.Mark, small: String, sokuon: Boolean, long: Boolean): Built {
    val notes = mutableListOf<String>()
    var k: String = Kana.convert(base, script)
    val marked = Kana.withMark(k, mark) ?: return Built(null, listOf("${mark.label.substringAfter(' ')} can't go on $k — only the k, s, t and h rows take ゛, and only the h row takes ゜."))
    if (mark == Kana.Mark.DAKUTEN) notes += "゛ (dakuten) voices the consonant: k→g, s→z, t→d, h→b.  $k → $marked"
    if (mark == Kana.Mark.HANDAKUTEN) notes += "゜ (handakuten) turns h into p.  $k → $marked"
    k = marked
    if (small.isNotEmpty()) {
        val combined = Kana.combine(k, small) ?: return Built(null, listOf("Small ${Kana.convert(small, script)} only joins kana ending in -i (き, し, ち, に, ひ, み, り, ぎ, じ, び, ぴ)."))
        notes += "Small ${Kana.convert(small, script)} merges with the kana before it into one syllable: $k + ${Kana.convert(small, script)} = $combined"
        k = combined
    }
    if (sokuon) {
        val tsu = Kana.convert("っ", script)
        if (Kana.romaji(k).first() in "aiueon") return Built(null, listOf("Small $tsu doubles a consonant, so it can't go before a vowel or ん."))
        notes += "Small $tsu before a kana doubles its consonant — a short pause: $k → $tsu$k"
        k = tsu + k
    }
    if (long) {
        notes += if (script == KanaScript.KATAKANA) "ー makes the vowel twice as long (used in katakana words): $k → ${k}ー"
        else "ー is mostly used in katakana; in hiragana long vowels are written with a kana (おかあさん, くうき)."
        k += "ー"
    }
    return Built(k, notes)
}

@OptIn(ExperimentalLayoutApi::class)
@Composable
fun BuilderScreen(state: AppState) {
    var base by rememberSaveable { mutableStateOf("き") }
    var script by rememberSaveable { mutableStateOf(KanaScript.HIRAGANA) }
    var mark by rememberSaveable { mutableStateOf(Kana.Mark.NONE) }
    var small by rememberSaveable { mutableStateOf("ょ") }
    var sokuon by rememberSaveable { mutableStateOf(false) }
    var long by rememberSaveable { mutableStateOf(false) }

    val built = build(base, script, mark, small, sokuon, long)
    fun say(m: Kana.Mark = mark, sm: String = small, so: Boolean = sokuon, lo: Boolean = long) {
        build(base, script, m, sm, so, lo).text?.let(state.speaker::speak)
    }

    Column(Modifier.fillMaxSize().verticalScroll(rememberScrollState()).padding(32.dp), verticalArrangement = Arrangement.spacedBy(18.dp)) {
        ScreenTitle("Kana builder", "Start from the 50-sound table, then add the marks and small kana that make every other sound")

        Card(colors = CardDefaults.cardColors(containerColor = MaterialTheme.colorScheme.surfaceContainerHigh)) {
            Row(Modifier.padding(24.dp).fillMaxWidth(), verticalAlignment = Alignment.CenterVertically) {
                Text(built.text ?: "—", fontSize = 120.sp, color = MaterialTheme.colorScheme.primary)
                Spacer(Modifier.width(32.dp))
                Column(Modifier.weight(1f), verticalArrangement = Arrangement.spacedBy(6.dp)) {
                    if (built.text != null) {
                        Text("Sounds like: ${Kana.romaji(built.text)}", style = MaterialTheme.typography.headlineSmall)
                        val other = Kana.convert(built.text, if (script == KanaScript.HIRAGANA) KanaScript.KATAKANA else KanaScript.HIRAGANA)
                        Text("${if (script == KanaScript.HIRAGANA) "Katakana" else "Hiragana"}: $other", style = MaterialTheme.typography.titleMedium)
                    }
                    built.notes.forEach {
                        Text(it, style = MaterialTheme.typography.bodyLarge, color = if (built.text == null) MaterialTheme.colorScheme.error else MaterialTheme.colorScheme.onSurface)
                    }
                    Row(horizontalArrangement = Arrangement.spacedBy(12.dp), verticalAlignment = Alignment.CenterVertically) {
                        if (built.text != null) {
                            SpeakButton(state.speaker, built.text)
                            Button(onClick = { state.practice(built.text) }) {
                                Icon(Icons.Outlined.Draw, null); Spacer(Modifier.width(8.dp)); Text("Write it")
                            }
                        }
                        OutlinedButton(onClick = {
                            base = Kana.rows.flatMap { it.kana }.filterNotNull().random()
                            mark = Kana.Mark.entries.random()
                            small = listOf("", "", "ゃ", "ゅ", "ょ").random()
                            sokuon = false; long = false
                            if (build(base, script, mark, small, false, false).text == null) { mark = Kana.Mark.NONE; small = "" }
                            build(base, script, mark, small, false, false).text?.let(state.speaker::speak)
                        }) { Icon(Icons.Outlined.Casino, null); Spacer(Modifier.width(8.dp)); Text("Random") }
                    }
                }
            }
        }

        SingleChoiceSegmentedButtonRow {
            KanaScript.entries.forEachIndexed { i, s ->
                SegmentedButton(selected = script == s, onClick = { script = s }, shape = SegmentedButtonDefaults.itemShape(i, 2)) {
                    Text("${s.native} ${s.title}")
                }
            }
        }

        Text("1. Pick a kana (the 50-sound table, 五十音)", style = MaterialTheme.typography.titleMedium)
        Column(verticalArrangement = Arrangement.spacedBy(4.dp)) {
            Row(verticalAlignment = Alignment.CenterVertically) {
                Box(Modifier.width(44.dp))
                Kana.vowels.forEach { v ->
                    Box(Modifier.size(64.dp, 28.dp), contentAlignment = Alignment.Center) {
                        Text(v, style = MaterialTheme.typography.labelLarge, color = MaterialTheme.colorScheme.onSurfaceVariant)
                    }
                }
            }
            Kana.rows.forEach { row ->
                Row(verticalAlignment = Alignment.CenterVertically) {
                    Box(Modifier.width(44.dp), contentAlignment = Alignment.Center) {
                        Text(row.label, style = MaterialTheme.typography.labelLarge, color = MaterialTheme.colorScheme.onSurfaceVariant)
                    }
                    row.kana.forEach { h ->
                        Box(Modifier.size(64.dp, 56.dp).padding(2.dp), contentAlignment = Alignment.Center) {
                            if (h != null) FilterChip(
                                selected = h == base,
                                onClick = {
                                    base = h
                                    build(h, script, mark, small, sokuon, long).text?.let(state.speaker::speak)
                                },
                                label = { Text(Kana.convert(h, script), fontSize = 24.sp) },
                            )
                        }
                    }
                }
            }
            Row(verticalAlignment = Alignment.CenterVertically) {
                Box(Modifier.width(44.dp), contentAlignment = Alignment.Center) { Text("n", style = MaterialTheme.typography.labelLarge) }
                Box(Modifier.size(64.dp, 56.dp).padding(2.dp), contentAlignment = Alignment.Center) {
                    FilterChip(selected = base == "ん", onClick = { base = "ん"; state.speaker.speak(Kana.convert("ん", script)) },
                        label = { Text(Kana.convert("ん", script), fontSize = 24.sp) })
                }
            }
        }

        Text("2. Marks: ゛ dakuten and ゜ handakuten", style = MaterialTheme.typography.titleMedium)
        FlowRow(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
            Kana.Mark.entries.forEach { m ->
                FilterChip(selected = mark == m, onClick = { mark = m; say(m = m) }, label = { Text(m.label, fontSize = 18.sp) },
                    enabled = Kana.withMark(base, m) != null)
            }
        }
        Text("3. Small ゃ ゅ ょ (combinations, 拗音)", style = MaterialTheme.typography.titleMedium)
        FlowRow(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
            listOf("", "ゃ", "ゅ", "ょ").forEach { s ->
                val label = if (s.isEmpty()) "none" else Kana.convert(s, script)
                FilterChip(selected = small == s, onClick = { small = s; say(sm = s) }, label = { Text(label, fontSize = 20.sp) },
                    enabled = s.isEmpty() || Kana.combine(Kana.withMark(base, mark) ?: base, s) != null)
            }
        }
        Text("4. Extras", style = MaterialTheme.typography.titleMedium)
        FlowRow(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
            FilterChip(selected = sokuon, onClick = { sokuon = !sokuon; say(so = sokuon) }, label = { Text("${Kana.convert("っ", script)} before (double consonant)") })
            FilterChip(selected = long, onClick = { long = !long; say(lo = long) }, label = { Text("ー after (long vowel)") })
        }
    }
}
