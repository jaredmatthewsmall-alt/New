package com.nihongopen

import com.nihongopen.data.KanjiDict
import com.nihongopen.data.StrokeData
import java.io.File
import java.util.zip.GZIPInputStream

/** Loads the app's gzipped assets in plain JVM tests (run from the app module, the repo root or tools/checker-test). */
object TestAssets {
    private val dir: File by lazy {
        listOf(System.getProperty("assets.dir") ?: "", "src/main/assets", "app/src/main/assets", "NihongoPen/app/src/main/assets")
            .map(::File).first { File(it, "strokes.dat").isFile }
    }

    fun lines(name: String): Sequence<String> =
        GZIPInputStream(File(dir, name).inputStream()).bufferedReader(Charsets.UTF_8).use { it.readLines() }.asSequence()

    fun init() {
        if (StrokeData.source == null) StrokeData.source = { lines("strokes.dat") }
        if (KanjiDict.source == null) KanjiDict.source = { lines("kanji.dat") }
    }
}
