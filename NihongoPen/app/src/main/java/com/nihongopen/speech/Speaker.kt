package com.nihongopen.speech

import android.content.Context
import android.content.Intent
import android.speech.tts.TextToSpeech
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.setValue
import java.util.Locale

/** Japanese text-to-speech (Samsung TTS and Google TTS both ship Japanese voices). */
class Speaker(private val context: Context) : TextToSpeech.OnInitListener {

    var available by mutableStateOf(false)
        private set
    var missingVoice by mutableStateOf(false)
        private set

    var rate: Float = 0.85f

    private val tts = TextToSpeech(context.applicationContext, this)

    override fun onInit(status: Int) {
        if (status != TextToSpeech.SUCCESS) return
        val result = tts.setLanguage(Locale.JAPANESE)
        missingVoice = result == TextToSpeech.LANG_MISSING_DATA || result == TextToSpeech.LANG_NOT_SUPPORTED
        available = !missingVoice
    }

    /**
     * Speak Japanese text. Marks that TTS engines skip or misread on their own are spoken
     * the way a teacher would say them: ー as a long vowel, っ as a short pause.
     */
    fun speak(text: String) {
        if (!available) return
        val spoken = when (text) {
            "ー" -> "ちょうおん"          // the long-vowel mark
            "っ", "ッ" -> "ちいさいつ"     // "small tsu"
            "ゃ", "ャ" -> "ちいさいや"
            "ゅ", "ュ" -> "ちいさいゆ"
            "ょ", "ョ" -> "ちいさいよ"
            "を", "ヲ" -> "お"
            else -> com.nihongopen.data.JaText.forSpeech(text)
        }
        tts.setSpeechRate(rate)
        tts.speak(spoken, TextToSpeech.QUEUE_FLUSH, null, spoken.hashCode().toString())
    }

    fun installVoiceData() {
        val i = Intent(TextToSpeech.Engine.ACTION_INSTALL_TTS_DATA).addFlags(Intent.FLAG_ACTIVITY_NEW_TASK)
        runCatching { context.startActivity(i) }
    }

    fun shutdown() = tts.shutdown()
}
