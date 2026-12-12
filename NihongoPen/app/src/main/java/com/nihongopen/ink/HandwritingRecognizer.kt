package com.nihongopen.ink

import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.setValue
import com.google.mlkit.common.model.DownloadConditions
import com.google.mlkit.common.model.RemoteModelManager
import com.google.mlkit.vision.digitalink.DigitalInkRecognition
import com.google.mlkit.vision.digitalink.DigitalInkRecognitionModel
import com.google.mlkit.vision.digitalink.DigitalInkRecognitionModelIdentifier
import com.google.mlkit.vision.digitalink.DigitalInkRecognizer
import com.google.mlkit.vision.digitalink.DigitalInkRecognizerOptions
import com.google.mlkit.vision.digitalink.Ink
import com.google.mlkit.vision.digitalink.RecognitionContext
import com.google.mlkit.vision.digitalink.WritingArea
import kotlinx.coroutines.sync.Mutex
import kotlinx.coroutines.sync.withLock
import kotlinx.coroutines.tasks.await

/**
 * On-device handwriting recognition (Google ML Kit Digital Ink).
 * Each language model (~20 MB) is downloaded once, then works fully offline.
 */
class HandwritingRecognizer(val languageTag: String = "ja", val languageName: String = "Japanese") {

    enum class Status { CHECKING, DOWNLOADING, READY, ERROR }

    var status by mutableStateOf(Status.CHECKING)
        private set
    var errorMessage by mutableStateOf<String?>(null)
        private set

    private val mutex = Mutex()
    private var recognizer: DigitalInkRecognizer? = null
    private val model: DigitalInkRecognitionModel? = runCatching {
        DigitalInkRecognitionModelIdentifier.fromLanguageTag(languageTag)?.let {
            DigitalInkRecognitionModel.builder(it).build()
        }
    }.getOrNull()

    suspend fun prepare() = mutex.withLock {
        if (status == Status.READY) return@withLock
        val m = model ?: run {
            status = Status.ERROR; errorMessage = "$languageName handwriting model unavailable"; return@withLock
        }
        try {
            status = Status.CHECKING
            val manager = RemoteModelManager.getInstance()
            if (!manager.isModelDownloaded(m).await()) {
                status = Status.DOWNLOADING
                manager.download(m, DownloadConditions.Builder().build()).await()
            }
            recognizer = DigitalInkRecognition.getClient(DigitalInkRecognizerOptions.builder(m).build())
            status = Status.READY
            errorMessage = null
        } catch (t: Throwable) {
            status = Status.ERROR
            errorMessage = t.message ?: "Could not download the handwriting model"
        }
    }

    /** Returns candidate texts, best first. Empty if not ready or nothing recognized. */
    suspend fun recognize(ink: Ink, areaWidth: Float, areaHeight: Float, preContext: String = ""): List<String> {
        if (ink.strokes.isEmpty()) return emptyList()
        if (status != Status.READY) prepare()
        val r = recognizer ?: return emptyList()
        return try {
            val ctx = RecognitionContext.builder()
                .setPreContext(preContext)
                .setWritingArea(WritingArea(areaWidth, areaHeight))
                .build()
            r.recognize(ink, ctx).await().candidates.map { it.text }
        } catch (t: Throwable) {
            emptyList()
        }
    }

    fun close() {
        recognizer?.close()
        recognizer = null
    }

    companion object {
        fun matches(candidates: List<String>, target: String, topN: Int = 1) =
            WritingChecker.matches(candidates, target, topN)
    }
}
