package com.nihongopen.data

import android.content.Context
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.setValue
import org.json.JSONArray
import org.json.JSONObject

/**
 * The learner's verse collection: built-in verses plus passages added from the Bible,
 * custom themes, theme changes, and added/removed key words. Stored in SharedPreferences as JSON.
 */
class VerseLibrary(context: Context) {

    data class Theme(val ja: String, val en: String, val custom: Boolean)

    private data class Passage(
        val book: Int, val chapter: Int, val verses: List<Int>,
        val japanese: String, val english: String, val theme: String,
    ) {
        val id get() = BibleBooks.refEn(BibleBooks.byNum(book), chapter, verses)
    }

    private val prefs = context.getSharedPreferences("verse_library", Context.MODE_PRIVATE)

    /** Bumped on every change so Compose recomposes. */
    var version by mutableIntStateOf(0)
        private set

    private var customThemes = mutableListOf<Pair<String, String>>()
    private var passages = mutableListOf<Passage>()
    private var themeOverride = mutableMapOf<String, String>()
    private var keyAdds = mutableMapOf<String, MutableList<Pair<String, String>>>()
    private var keyRemovals = mutableMapOf<String, MutableSet<String>>()

    init { load() }

    // ------------------------------------------------------------------ queries

    fun themes(): List<Theme> {
        val builtIn = Verses.themes.map { Theme(it.first, it.second, custom = false) }
        val custom = customThemes.map { Theme(it.first, it.second, custom = true) }
        return builtIn + custom
    }

    fun theme(ja: String): Theme = themes().firstOrNull { it.ja == ja } ?: Theme(ja, "", true)

    /** Every verse in the collection with the learner's changes applied. */
    fun verses(): List<Verse> {
        version // read for recomposition
        val builtIn = Verses.all.map { applyEdits(it) }
        val added = passages.map { p ->
            val book = BibleBooks.byNum(p.book)
            val t = theme(p.theme)
            applyEdits(
                Verse(
                    BibleBooks.refJa(book, p.chapter, p.verses), p.id, t.ja, t.en,
                    p.japanese, p.english, emptyList(), userAdded = true,
                ),
            )
        }
        return builtIn + added
    }

    fun versesIn(themeJa: String?) = verses().filter { themeJa == null || it.themeJa == themeJa }

    fun contains(id: String) = Verses.all.any { it.id == id } || passages.any { it.id == id }

    /** A verse from outside the library (a song section) with the learner's key-word edits applied. */
    fun withKeyEdits(v: Verse): Verse {
        version // read for recomposition
        val removed = keyRemovals[v.id].orEmpty()
        return v.copy(keyWords = (keyAdds[v.id].orEmpty() + v.keyWords.filter { it.first !in removed }).distinctBy { it.first })
    }

    private fun applyEdits(v: Verse): Verse {
        val themeJa = themeOverride[v.id] ?: v.themeJa
        val t = theme(themeJa)
        val removed = keyRemovals[v.id].orEmpty()
        // The learner's own entries come first so their meaning wins over a built-in one.
        val keys = (keyAdds[v.id].orEmpty() + v.keyWords.filter { it.first !in removed }).distinctBy { it.first }
        return v.copy(themeJa = t.ja, themeEn = t.en, keyWords = keys)
    }

    // ------------------------------------------------------------------ themes

    /** Returns false if the name is blank or already used. */
    fun addTheme(ja: String, en: String): Boolean {
        val name = ja.trim()
        if (name.isEmpty() || themes().any { it.ja == name }) return false
        customThemes += name to en.trim()
        save(); return true
    }

    /** Deletes a custom theme; its verses move to [DEFAULT_THEME]. */
    fun deleteTheme(ja: String) {
        if (customThemes.none { it.first == ja }) return
        customThemes.removeAll { it.first == ja }
        ensureDefaultTheme()
        passages = passages.map { if (it.theme == ja) it.copy(theme = DEFAULT_THEME) else it }.toMutableList()
        themeOverride.replaceAll { _, t -> if (t == ja) DEFAULT_THEME else t }
        save()
    }

    fun setTheme(verse: Verse, themeJa: String) {
        val i = passages.indexOfFirst { it.id == verse.id }
        if (i >= 0) passages[i] = passages[i].copy(theme = themeJa)
        else if (Verses.all.firstOrNull { it.id == verse.id }?.themeJa == themeJa) themeOverride.remove(verse.id)
        else themeOverride[verse.id] = themeJa
        save()
    }

    private fun ensureDefaultTheme() {
        if (themes().none { it.ja == DEFAULT_THEME }) customThemes += DEFAULT_THEME to DEFAULT_THEME_EN
    }

    // ------------------------------------------------------------------ passages

    /** Save verses (all from one chapter) to the collection. Returns the new verse's id. */
    fun savePassage(selection: List<BibleVerse>, themeJa: String): String {
        val sorted = selection.sortedBy { it.verse }
        val first = sorted.first()
        require(sorted.all { it.book == first.book && it.chapter == first.chapter }) { "one chapter at a time" }
        if (themeJa == DEFAULT_THEME) ensureDefaultTheme()
        val p = Passage(
            first.book, first.chapter, sorted.map { it.verse },
            sorted.joinToString(" ") { it.japanese }, sorted.joinToString(" ") { it.english }, themeJa,
        )
        passages.removeAll { it.id == p.id }
        passages += p
        save()
        return p.id
    }

    fun removePassage(id: String) {
        passages.removeAll { it.id == id }
        keyAdds.remove(id); keyRemovals.remove(id)
        save()
    }

    // ------------------------------------------------------------------ key words

    fun addKeyWord(verse: Verse, word: String, meaning: String): Boolean {
        val w = word.trim()
        if (w.isEmpty() || !verse.japanese.contains(w)) return false
        keyRemovals[verse.id]?.remove(w)
        val list = keyAdds.getOrPut(verse.id) { mutableListOf() }
        list.removeAll { it.first == w }
        list += w to meaning.trim()
        save(); return true
    }

    fun removeKeyWord(verse: Verse, word: String) {
        keyAdds[verse.id]?.removeAll { it.first == word }
        val builtIn = Verses.all.firstOrNull { it.id == verse.id }?.keyWords
            ?: Songs.all.flatMap { s -> s.sections.map { s.verse(it) } }.firstOrNull { it.id == verse.id }?.keyWords
        if (builtIn?.any { it.first == word } == true) {
            keyRemovals.getOrPut(verse.id) { mutableSetOf() } += word
        }
        save()
    }

    // ------------------------------------------------------------------ persistence

    private fun save() {
        val json = JSONObject()
        json.put("themes", JSONArray(customThemes.map { JSONArray(listOf(it.first, it.second)) }))
        json.put("passages", JSONArray(passages.map {
            JSONObject().put("b", it.book).put("c", it.chapter).put("v", JSONArray(it.verses))
                .put("ja", it.japanese).put("en", it.english).put("theme", it.theme)
        }))
        json.put("themeOverride", JSONObject(themeOverride as Map<*, *>))
        json.put("keyAdds", JSONObject().also { o ->
            keyAdds.forEach { (id, l) -> o.put(id, JSONArray(l.map { JSONArray(listOf(it.first, it.second)) })) }
        })
        json.put("keyRemovals", JSONObject().also { o -> keyRemovals.forEach { (id, s) -> o.put(id, JSONArray(s.toList())) } })
        prefs.edit().putString("library", json.toString()).apply()
        version++
    }

    private fun load() {
        val raw = prefs.getString("library", null) ?: return
        runCatching {
            val json = JSONObject(raw)
            customThemes = json.optJSONArray("themes").arrays().map { it.getString(0) to it.getString(1) }.toMutableList()
            passages = json.optJSONArray("passages").objects().map { o ->
                val v = o.getJSONArray("v")
                Passage(
                    o.getInt("b"), o.getInt("c"), (0 until v.length()).map { v.getInt(it) },
                    o.getString("ja"), o.getString("en"), o.getString("theme"),
                )
            }.toMutableList()
            json.optJSONObject("themeOverride")?.let { o -> o.keys().forEach { themeOverride[it] = o.getString(it) } }
            json.optJSONObject("keyAdds")?.let { o ->
                o.keys().forEach { id -> keyAdds[id] = o.getJSONArray(id).arrays().map { it.getString(0) to it.getString(1) }.toMutableList() }
            }
            json.optJSONObject("keyRemovals")?.let { o ->
                o.keys().forEach { id -> val a = o.getJSONArray(id); keyRemovals[id] = (0 until a.length()).map { a.getString(it) }.toMutableSet() }
            }
        }
    }

    private fun JSONArray?.arrays(): List<JSONArray> = if (this == null) emptyList() else (0 until length()).map { getJSONArray(it) }
    private fun JSONArray?.objects(): List<JSONObject> = if (this == null) emptyList() else (0 until length()).map { getJSONObject(it) }

    companion object {
        const val DEFAULT_THEME = "わたしの聖句"
        const val DEFAULT_THEME_EN = "My verses"
    }
}
