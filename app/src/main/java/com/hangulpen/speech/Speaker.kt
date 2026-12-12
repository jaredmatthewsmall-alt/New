package com.hangulpen.speech

import android.content.Context
import android.content.Intent
import android.speech.tts.TextToSpeech
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.setValue
import com.hangulpen.data.Hangul
import java.util.Locale

/** Korean text-to-speech (Samsung TTS and Google TTS both ship Korean voices). */
class Speaker(private val context: Context) : TextToSpeech.OnInitListener {

    var available by mutableStateOf(false)
        private set
    var missingVoice by mutableStateOf(false)
        private set

    var rate: Float = 0.85f

    private val tts = TextToSpeech(context.applicationContext, this)

    override fun onInit(status: Int) {
        if (status != TextToSpeech.SUCCESS) return
        val result = tts.setLanguage(Locale.KOREAN)
        missingVoice = result == TextToSpeech.LANG_MISSING_DATA || result == TextToSpeech.LANG_NOT_SUPPORTED
        available = !missingVoice
    }

    /**
     * Speak Korean text. A bare jamo (e.g. "ㄱ") is spoken by its letter name (기역),
     * which is what TTS engines pronounce reliably; vowels are spoken as their syllable (아).
     */
    fun speak(text: String) {
        if (!available) return
        val spoken = Hangul.find(text)?.name ?: text
        tts.setSpeechRate(rate)
        tts.speak(spoken, TextToSpeech.QUEUE_FLUSH, null, spoken.hashCode().toString())
    }

    fun installVoiceData() {
        val i = Intent(TextToSpeech.Engine.ACTION_INSTALL_TTS_DATA).addFlags(Intent.FLAG_ACTIVITY_NEW_TASK)
        runCatching { context.startActivity(i) }
    }

    fun shutdown() = tts.shutdown()
}
