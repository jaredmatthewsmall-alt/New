package com.nihongopen

import android.content.Intent
import android.net.Uri
import android.os.Bundle
import androidx.core.content.IntentCompat
import com.nihongopen.data.ImportRequest
import androidx.activity.ComponentActivity
import androidx.activity.compose.setContent
import androidx.activity.enableEdgeToEdge
import androidx.lifecycle.lifecycleScope
import com.nihongopen.data.BibleRepository
import com.nihongopen.data.NotesStore
import com.nihongopen.data.Progress
import com.nihongopen.data.VerseLibrary
import com.nihongopen.ink.HandwritingRecognizer
import com.nihongopen.speech.Speaker
import com.nihongopen.ui.App
import com.nihongopen.ui.AppState
import com.nihongopen.ui.NihongoPenTheme
import com.nihongopen.data.KanjiDict
import com.nihongopen.data.StrokeData
import java.util.zip.GZIPInputStream
import kotlinx.coroutines.launch

class MainActivity : ComponentActivity() {

    private lateinit var state: AppState

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        enableEdgeToEdge()
        // Stroke order (KanjiVG) and the kanji dictionary are parsed once, off the main thread.
        StrokeData.source = { asset("strokes.dat") }
        KanjiDict.source = { asset("kanji.dat") }
        Thread { StrokeData.size; KanjiDict.all }.start()
        state = AppState(
            progress = Progress(this),
            speaker = Speaker(this),
            recognizer = HandwritingRecognizer(),
            bible = BibleRepository(this),
            library = VerseLibrary(this),
            notes = NotesStore(this),
        )
        // Fetch the Japanese handwriting model in the background (one-time download).
        lifecycleScope.launch { state.recognizer.prepare() }
        // Unpack the bundled Bible (~31k verses) in the background so search is instant later.
        lifecycleScope.launch { state.bible.load() }
        setContent { NihongoPenTheme { App(state) } }
        if (savedInstanceState == null) handleShare(intent)
    }

    /** All lines of a gzipped text asset. */
    private fun asset(name: String): Sequence<String> =
        GZIPInputStream(assets.open(name)).bufferedReader(Charsets.UTF_8).use { it.readLines() }.asSequence()

    override fun onNewIntent(intent: Intent) {
        super.onNewIntent(intent)
        setIntent(intent)
        handleShare(intent)
    }

    /** A note shared from Samsung Notes (or any app): PDF, images, text or a Word file. */
    private fun handleShare(intent: Intent?) {
        intent ?: return
        val uris: List<Uri> = when (intent.action) {
            Intent.ACTION_SEND -> listOfNotNull(IntentCompat.getParcelableExtra(intent, Intent.EXTRA_STREAM, Uri::class.java))
            Intent.ACTION_SEND_MULTIPLE ->
                IntentCompat.getParcelableArrayListExtra(intent, Intent.EXTRA_STREAM, Uri::class.java).orEmpty()
            else -> return
        }
        val text = intent.getCharSequenceExtra(Intent.EXTRA_TEXT)?.toString()
        if (uris.isEmpty() && text.isNullOrBlank()) return
        state.importShared(ImportRequest(uris, if (uris.isEmpty()) text else null, intent.getStringExtra(Intent.EXTRA_SUBJECT)))
    }

    override fun onDestroy() {
        super.onDestroy()
        state.speaker.shutdown()
        state.recognizer.close()
        state.recognizerEn.close()
        state.pageReader.close()
    }
}
