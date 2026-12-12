package com.nihongopen.ink

import android.graphics.Bitmap
import com.google.mlkit.vision.common.InputImage
import com.google.mlkit.vision.text.TextRecognition
import com.google.mlkit.vision.text.japanese.JapaneseTextRecognizerOptions
import kotlinx.coroutines.tasks.await

/**
 * Reads printed or handwritten text from an imported page image (Japanese + English) using ML Kit
 * text recognition through Google Play services. The model downloads automatically the first time.
 */
class PageTextReader {
    private val client by lazy { TextRecognition.getClient(JapaneseTextRecognizerOptions.Builder().build()) }

    /** Returns the text in reading order, one line per detected line. */
    suspend fun read(bitmap: Bitmap): String {
        val result = client.process(InputImage.fromBitmap(bitmap, 0)).await()
        return result.textBlocks
            .sortedWith(compareBy({ it.boundingBox?.top ?: 0 }, { it.boundingBox?.left ?: 0 }))
            .joinToString("\n\n") { b -> b.lines.joinToString("\n") { it.text } }
    }

    fun close() { runCatching { client.close() } }
}
