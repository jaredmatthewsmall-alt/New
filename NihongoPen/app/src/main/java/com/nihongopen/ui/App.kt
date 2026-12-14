package com.nihongopen.ui

import androidx.activity.compose.BackHandler
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.safeDrawingPadding
import androidx.compose.foundation.layout.padding
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.automirrored.outlined.MenuBook
import androidx.compose.material.icons.outlined.Brush
import androidx.compose.material.icons.outlined.Draw
import androidx.compose.material.icons.outlined.EditNote
import androidx.compose.material.icons.outlined.Extension
import androidx.compose.material.icons.outlined.Home
import androidx.compose.material.icons.outlined.MusicNote
import androidx.compose.material.icons.outlined.Quiz
import androidx.compose.material.icons.outlined.Style
import androidx.compose.material.icons.outlined.Translate
import androidx.compose.material3.Icon
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.NavigationBar
import androidx.compose.material3.NavigationBarItem
import androidx.compose.material3.NavigationRail
import androidx.compose.material3.NavigationRailItem
import androidx.compose.material3.Scaffold
import androidx.compose.material3.Surface
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.graphics.vector.ImageVector
import androidx.compose.ui.platform.LocalConfiguration
import androidx.compose.ui.unit.dp
import com.nihongopen.data.BibleRepository
import com.nihongopen.data.NotesStore
import com.nihongopen.data.Progress
import com.nihongopen.data.VerseLibrary
import com.nihongopen.ink.HandwritingRecognizer
import com.nihongopen.speech.Speaker

enum class Screen(val label: String, val icon: ImageVector) {
    HOME("Home", Icons.Outlined.Home),
    KANA("Kana", Icons.Outlined.Translate),
    KANJI("Kanji", Icons.Outlined.Brush),
    WRITE("Write", Icons.Outlined.Draw),
    BUILDER("Build", Icons.Outlined.Extension),
    CARDS("Cards", Icons.Outlined.Style),
    QUIZ("Quiz", Icons.Outlined.Quiz),
    VERSES("Verses", Icons.AutoMirrored.Outlined.MenuBook),
    SONGS("Songs", Icons.Outlined.MusicNote),
    NOTES("Notes", Icons.Outlined.EditNote),
}

/** App-wide state and services. */
class AppState(
    val progress: Progress,
    val speaker: Speaker,
    val recognizer: HandwritingRecognizer,
    val bible: BibleRepository,
    val library: VerseLibrary,
    val notes: NotesStore,
) {
    /** English handwriting for notes; its model downloads the first time it's used. */
    val recognizerEn = HandwritingRecognizer("en-US", "English")

    /** Reads text from imported page images (PDF pages / pictures). */
    val pageReader = com.nihongopen.ink.PageTextReader()

    /** A note shared into the app (e.g. from Samsung Notes), waiting for the Notes screen to import it. */
    var pendingImport by mutableStateOf<com.nihongopen.data.ImportRequest?>(null)

    fun importShared(req: com.nihongopen.data.ImportRequest) {
        pendingImport = req
        screen = Screen.NOTES
    }

    var screen by mutableStateOf(Screen.HOME)

    /** Text requested for writing practice from another screen. */
    var practiceRequest by mutableStateOf<String?>(null)

    fun practice(text: String) {
        practiceRequest = text
        screen = Screen.WRITE
    }
}

@Composable
fun App(state: AppState) {
    val wide = LocalConfiguration.current.screenWidthDp >= 720

    BackHandler(enabled = state.screen != Screen.HOME) { state.screen = Screen.HOME }

    if (wide) {
        Surface(color = MaterialTheme.colorScheme.background) {
            Row(Modifier.fillMaxSize().safeDrawingPadding()) {
                NavigationRail(
                    containerColor = MaterialTheme.colorScheme.surfaceContainer,
                    header = {
                        Text(
                            "日",
                            style = MaterialTheme.typography.headlineLarge,
                            color = MaterialTheme.colorScheme.primary,
                            modifier = Modifier.padding(vertical = 12.dp),
                        )
                    },
                ) {
                    Screen.entries.forEach { s ->
                        NavigationRailItem(
                            selected = state.screen == s,
                            onClick = { state.screen = s },
                            icon = { Icon(s.icon, contentDescription = s.label) },
                            label = { Text(s.label) },
                            modifier = Modifier.padding(vertical = 4.dp),
                        )
                    }
                }
                Box(Modifier.fillMaxSize(), contentAlignment = Alignment.TopStart) { Content(state) }
            }
        }
    } else {
        Scaffold(
            bottomBar = {
                NavigationBar {
                    Screen.entries.forEach { s ->
                        NavigationBarItem(
                            selected = state.screen == s,
                            onClick = { state.screen = s },
                            icon = { Icon(s.icon, contentDescription = s.label) },
                            label = { Text(s.label) },
                        )
                    }
                }
            },
        ) { pad ->
            Box(Modifier.fillMaxSize().padding(pad)) { Content(state) }
        }
    }
}

@Composable
private fun Content(state: AppState) {
    when (state.screen) {
        Screen.HOME -> HomeScreen(state)
        Screen.KANA -> KanaScreen(state)
        Screen.KANJI -> KanjiScreen(state)
        Screen.WRITE -> WriteScreen(state)
        Screen.BUILDER -> BuilderScreen(state)
        Screen.CARDS -> FlashcardScreen(state)
        Screen.QUIZ -> QuizScreen(state)
        Screen.VERSES -> VersesScreen(state)
        Screen.SONGS -> SongsScreen(state)
        Screen.NOTES -> NotesScreen(state)
    }
}
