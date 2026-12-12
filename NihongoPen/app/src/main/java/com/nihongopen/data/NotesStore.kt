package com.nihongopen.data

import android.content.Context
import android.graphics.Bitmap
import android.graphics.BitmapFactory
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.setValue
import com.nihongopen.ink.InkView.InkPoint
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.withContext
import org.json.JSONArray
import org.json.JSONObject
import java.io.File
import java.util.UUID

/** A note: typed text plus one or more handwritten pages (strokes normalized to page width). */
data class Note(
    val id: String,
    val title: String,
    val created: Long,
    val updated: Long,
    val text: String,
    val pages: List<List<List<InkPoint>>>,
    /** Imported page images (file names in the notes image folder), parallel to [pages]; null = plain ruled page. */
    val backgrounds: List<String?> = emptyList(),
) {
    fun background(page: Int): String? = backgrounds.getOrNull(page)

    val displayTitle get() = title.ifBlank { text.lineSequence().firstOrNull { it.isNotBlank() }?.take(40) ?: "Untitled note" }
}

data class NoteSummary(val id: String, val title: String, val updated: Long, val preview: String, val pages: Int, val hasInk: Boolean)

/** Stores each note as JSON in app-private storage (files/notes/<id>.json). */
class NotesStore(context: Context) {
    private val dir = File(context.filesDir, "notes").apply { mkdirs() }
    private val imgDir = File(dir, "img").apply { mkdirs() }

    /** Store an imported page image; returns its file name for [Note.backgrounds]. */
    suspend fun saveImage(bmp: Bitmap): String = withContext(Dispatchers.IO) {
        val name = UUID.randomUUID().toString() + ".jpg"
        val tmp = File(imgDir, "$name.tmp")
        tmp.outputStream().use { bmp.compress(Bitmap.CompressFormat.JPEG, 92, it) }
        tmp.renameTo(File(imgDir, name))
        name
    }

    suspend fun loadImage(name: String): Bitmap? = withContext(Dispatchers.IO) {
        runCatching { BitmapFactory.decodeFile(File(imgDir, File(name).name).path) }.getOrNull()
    }

    var summaries by mutableStateOf<List<NoteSummary>>(emptyList())
        private set

    suspend fun refresh() = withContext(Dispatchers.IO) {
        summaries = dir.listFiles { f -> f.extension == "json" }.orEmpty()
            .mapNotNull { runCatching { decode(it.readText()) }.getOrNull() }
            .map { n ->
                NoteSummary(n.id, n.displayTitle, n.updated, n.text.take(120).replace('\n', ' '), n.pages.size, n.pages.any { it.isNotEmpty() } || n.backgrounds.any { it != null })
            }
            .sortedByDescending { it.updated }
    }

    fun newNote(): Note {
        val now = System.currentTimeMillis()
        return Note(UUID.randomUUID().toString(), "", now, now, "", listOf(emptyList()))
    }

    suspend fun load(id: String): Note? = withContext(Dispatchers.IO) {
        runCatching { decode(File(dir, "$id.json").readText()) }.getOrNull()
    }

    suspend fun save(note: Note) {
        withContext(Dispatchers.IO) { saveNow(note) }
        refresh()
    }

    /** Synchronous save for when the screen is closing. */
    fun saveNow(note: Note) {
        val f = File(dir, "${note.id}.json")
        val tmp = File(dir, "${note.id}.tmp")
        tmp.writeText(encode(note.copy(updated = System.currentTimeMillis())))
        tmp.renameTo(f)
    }

    suspend fun delete(id: String) {
        withContext(Dispatchers.IO) {
            val f = File(dir, "$id.json")
            runCatching { decode(f.readText()) }.getOrNull()?.backgrounds?.filterNotNull()
                ?.forEach { File(imgDir, File(it).name).delete() }
            f.delete()
        }
        refresh()
    }

    // ---------------------------------------------------------------- JSON

    private fun encode(n: Note): String = JSONObject()
        .put("id", n.id).put("title", n.title).put("created", n.created).put("updated", n.updated).put("text", n.text)
        .put("pages", JSONArray(n.pages.map { page ->
            JSONArray(page.map { stroke ->
                val flat = JSONArray()
                for (p in stroke) {
                    flat.put(round(p.x, 10000f)).put(round(p.y, 10000f)).put(round(p.pressure, 100f)).put(p.t)
                }
                JSONObject().put("c", stroke.firstOrNull()?.color ?: 0).put("p", flat)
            })
        }))
        .put("bg", JSONArray(n.backgrounds.map { it ?: JSONObject.NULL }))
        .toString()

    private fun decode(s: String): Note {
        val o = JSONObject(s)
        val pagesJson = o.optJSONArray("pages") ?: JSONArray()
        val pages = (0 until pagesJson.length()).map { i ->
            val page = pagesJson.getJSONArray(i)
            (0 until page.length()).map { j ->
                val st = page.getJSONObject(j)
                val color = st.getInt("c")
                val flat = st.getJSONArray("p")
                (0 until flat.length() / 4).map { k ->
                    InkPoint(
                        flat.getDouble(4 * k).toFloat(), flat.getDouble(4 * k + 1).toFloat(),
                        flat.getDouble(4 * k + 2).toFloat(), flat.getLong(4 * k + 3), color,
                    )
                }
            }
        }
        return Note(
            o.getString("id"), o.optString("title"), o.optLong("created"), o.optLong("updated"), o.optString("text"),
            pages.ifEmpty { listOf(emptyList()) },
            o.optJSONArray("bg")?.let { a -> (0 until a.length()).map { if (a.isNull(it)) null else a.getString(it) } }.orEmpty(),
        )
    }

    private fun round(v: Float, scale: Float) = Math.round(v * scale) / scale.toDouble()
}
