package com.hangulpen

import android.content.Intent
import android.net.Uri
import android.os.Bundle
import androidx.core.content.IntentCompat
import com.hangulpen.data.ImportRequest
import androidx.activity.ComponentActivity
import androidx.activity.compose.setContent
import androidx.activity.enableEdgeToEdge
import androidx.lifecycle.lifecycleScope
import com.hangulpen.data.BibleRepository
import com.hangulpen.data.NotesStore
import com.hangulpen.data.Progress
import com.hangulpen.data.VerseLibrary
import com.hangulpen.ink.HandwritingRecognizer
import com.hangulpen.speech.Speaker
import com.hangulpen.ui.App
import com.hangulpen.ui.AppState
import com.hangulpen.ui.HangulPenTheme
import kotlinx.coroutines.launch

class MainActivity : ComponentActivity() {

    private lateinit var state: AppState

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        enableEdgeToEdge()
        state = AppState(
            progress = Progress(this),
            speaker = Speaker(this),
            recognizer = HandwritingRecognizer(),
            bible = BibleRepository(this),
            library = VerseLibrary(this),
            notes = NotesStore(this),
        )
        // Fetch the Korean handwriting model in the background (one-time ~20 MB download).
        lifecycleScope.launch { state.recognizer.prepare() }
        // Unpack the bundled Bible (~31k verses) in the background so search is instant later.
        lifecycleScope.launch { state.bible.load() }
        setContent { HangulPenTheme { App(state) } }
        if (savedInstanceState == null) handleShare(intent)
    }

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
