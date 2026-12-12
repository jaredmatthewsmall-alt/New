package com.hangulpen.ui

import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.ExperimentalLayoutApi
import androidx.compose.foundation.layout.FlowRow
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.padding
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
import com.hangulpen.data.Hangul

private val verticalVowels = setOf("ㅏ", "ㅐ", "ㅑ", "ㅒ", "ㅓ", "ㅔ", "ㅕ", "ㅖ", "ㅣ")
private val horizontalVowels = setOf("ㅗ", "ㅛ", "ㅜ", "ㅠ", "ㅡ")

@OptIn(ExperimentalLayoutApi::class)
@Composable
fun BuilderScreen(state: AppState) {
    var initial by rememberSaveable { mutableStateOf("ㅎ") }
    var medial by rememberSaveable { mutableStateOf("ㅏ") }
    var final by rememberSaveable { mutableStateOf("ㄴ") }

    val syllable = Hangul.compose(initial, medial, final) ?: "?"
    val roman = Hangul.romanize(initial, medial, final)
    val layout = when (medial) {
        in verticalVowels -> "Vertical vowel → consonant on the left, vowel on the right"
        in horizontalVowels -> "Horizontal vowel → consonant on top, vowel underneath"
        else -> "Combined vowel → wraps below and to the right of the consonant"
    }

    Column(Modifier.fillMaxSize().verticalScroll(rememberScrollState()).padding(32.dp), verticalArrangement = Arrangement.spacedBy(18.dp)) {
        ScreenTitle("Syllable builder", "Every Korean syllable is a block: consonant + vowel (+ optional final consonant, 받침)")

        Card(colors = CardDefaults.cardColors(containerColor = MaterialTheme.colorScheme.surfaceContainerHigh)) {
            Row(Modifier.padding(24.dp).fillMaxWidth(), verticalAlignment = Alignment.CenterVertically) {
                Text(syllable, fontSize = 150.sp, color = MaterialTheme.colorScheme.primary)
                Spacer(Modifier.width(32.dp))
                Column(Modifier.weight(1f), verticalArrangement = Arrangement.spacedBy(6.dp)) {
                    Text(
                        "$initial + $medial" + (if (final.isNotEmpty()) " + $final" else ""),
                        fontSize = 36.sp,
                    )
                    Text("Sounds like: $roman", style = MaterialTheme.typography.headlineSmall)
                    Text(layout, style = MaterialTheme.typography.bodyLarge)
                    if (final.isNotEmpty()) {
                        Text(
                            "Final $final is pronounced “${Hangul.finalSound[final]}” at the end of a syllable",
                            style = MaterialTheme.typography.bodyMedium, color = MaterialTheme.colorScheme.onSurfaceVariant,
                        )
                    }
                    if (initial == "ㅇ") {
                        Text("ㅇ at the start is silent — it just fills the consonant slot.", style = MaterialTheme.typography.bodyMedium, color = MaterialTheme.colorScheme.onSurfaceVariant)
                    }
                    Row(horizontalArrangement = Arrangement.spacedBy(12.dp), verticalAlignment = Alignment.CenterVertically) {
                        SpeakButton(state.speaker, syllable)
                        Button(onClick = { state.practice(syllable) }) {
                            Icon(Icons.Outlined.Draw, null); Spacer(Modifier.width(8.dp)); Text("Write it")
                        }
                        OutlinedButton(onClick = {
                            initial = Hangul.initials.random()
                            medial = Hangul.medials.random()
                            final = Hangul.commonFinals.random()
                            Hangul.compose(initial, medial, final)?.let(state.speaker::speak)
                        }) { Icon(Icons.Outlined.Casino, null); Spacer(Modifier.width(8.dp)); Text("Random") }
                    }
                }
            }
        }

        Text("1. First consonant (초성)", style = MaterialTheme.typography.titleMedium)
        FlowRow(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
            Hangul.initials.forEach { c ->
                JamoChip(c, c == initial) { initial = c; Hangul.compose(c, medial, final)?.let(state.speaker::speak) }
            }
        }
        Text("2. Vowel (중성)", style = MaterialTheme.typography.titleMedium)
        FlowRow(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
            Hangul.medials.forEach { v ->
                JamoChip(v, v == medial) { medial = v; Hangul.compose(initial, v, final)?.let(state.speaker::speak) }
            }
        }
        Text("3. Final consonant — 받침 (optional)", style = MaterialTheme.typography.titleMedium)
        FlowRow(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
            Hangul.commonFinals.forEach { f ->
                JamoChip(f.ifEmpty { "none" }, f == final) { final = f; Hangul.compose(initial, medial, f)?.let(state.speaker::speak) }
            }
        }
    }
}

@Composable
private fun JamoChip(label: String, selected: Boolean, onClick: () -> Unit) {
    FilterChip(
        selected = selected,
        onClick = onClick,
        label = { Text(label, fontSize = if (label.length == 1) 26.sp else 16.sp, modifier = Modifier.padding(vertical = 6.dp)) },
    )
}
