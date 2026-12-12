package com.nihongopen.data

import android.content.Context
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.setValue
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.sync.Mutex
import kotlinx.coroutines.sync.withLock
import kotlinx.coroutines.withContext
import java.util.zip.GZIPInputStream

/** Loads the bundled Bible (assets/bible.dat: gzipped TSV, ~31k verses. Not named .gz because the Android build unpacks .gz assets) once, off the main thread. */
class BibleRepository(private val context: Context) {
    var text by mutableStateOf<BibleText?>(null)
        private set
    private val mutex = Mutex()

    suspend fun load(): BibleText = mutex.withLock {
        text ?: withContext(Dispatchers.IO) {
            context.assets.open("bible.dat").use { raw ->
                GZIPInputStream(raw).bufferedReader(Charsets.UTF_8).useLines { BibleText.parse(it) }
            }
        }.also { text = it }
    }
}
