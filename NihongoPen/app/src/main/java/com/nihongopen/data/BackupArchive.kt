package com.nihongopen.data

import org.json.JSONArray
import org.json.JSONObject
import java.io.File
import java.io.InputStream
import java.io.OutputStream
import java.util.zip.ZipEntry
import java.util.zip.ZipInputStream
import java.util.zip.ZipOutputStream

/**
 * The backup file format (a .zip), independent of Android so it can be unit tested:
 *
 *   manifest.json            format version, creation time, counts
 *   prefs/<name>.json        each settings file as {key: {"t": type, "v": value}}
 *   notes/<id>.json          notes, exactly as stored
 *   notes/img/<file>         imported page images
 *
 * Restoring REPLACES the app's data with the backup's.
 */
object BackupArchive {
    const val FORMAT = 1
    const val APP = "Nihongo Pen"

    data class Info(val created: Long, val notes: Int, val images: Int, val prefs: List<String>, val format: Int)

    /** Parsed backup, ready to apply. */
    class Contents(
        val info: Info,
        val prefs: Map<String, Map<String, Any?>>,
        val notes: Map<String, ByteArray>,
        val images: Map<String, ByteArray>,
    )

    class InvalidBackup(message: String) : Exception(message)

    private val SAFE_NAME = Regex("[A-Za-z0-9._-]{1,120}")

    fun write(out: OutputStream, prefs: Map<String, Map<String, Any?>>, notesDir: File, created: Long = System.currentTimeMillis()): Info {
        val noteFiles = notesDir.listFiles { f -> f.isFile && f.extension == "json" }.orEmpty().sortedBy { it.name }
        val imgFiles = File(notesDir, "img").listFiles { f -> f.isFile && !f.name.endsWith(".tmp") }.orEmpty().sortedBy { it.name }
        val info = Info(created, noteFiles.size, imgFiles.size, prefs.keys.sorted(), FORMAT)
        ZipOutputStream(out).use { zip ->
            fun put(name: String, bytes: ByteArray) { zip.putNextEntry(ZipEntry(name)); zip.write(bytes); zip.closeEntry() }
            put("manifest.json", JSONObject()
                .put("app", APP).put("format", FORMAT).put("created", created)
                .put("notes", info.notes).put("images", info.images).put("prefs", JSONArray(info.prefs))
                .toString(2).toByteArray())
            for ((name, map) in prefs) put("prefs/$name.json", encodePrefs(map).toString().toByteArray())
            for (f in noteFiles) put("notes/${f.name}", f.readBytes())
            for (f in imgFiles) put("notes/img/${f.name}", f.readBytes())
        }
        return info
    }

    fun read(input: InputStream): Contents {
        var manifest: JSONObject? = null
        val prefs = mutableMapOf<String, Map<String, Any?>>()
        val notes = mutableMapOf<String, ByteArray>()
        val images = mutableMapOf<String, ByteArray>()
        try {
            ZipInputStream(input).use { zip ->
                while (true) {
                    val e = zip.nextEntry ?: break
                    if (e.isDirectory) continue
                    val name = e.name
                    val bytes = zip.readBytes()
                    val base = name.substringAfterLast('/')
                    // Only accept the paths we write, with plain file names (no "../" tricks).
                    if (!SAFE_NAME.matches(base)) continue
                    when {
                        name == "manifest.json" -> manifest = JSONObject(String(bytes))
                        name == "prefs/$base" && base.endsWith(".json") -> prefs[base.removeSuffix(".json")] = decodePrefs(JSONObject(String(bytes)))
                        name == "notes/$base" && base.endsWith(".json") -> notes[base] = bytes
                        name == "notes/img/$base" -> images[base] = bytes
                    }
                }
            }
        } catch (e: java.util.zip.ZipException) {
            throw InvalidBackup("That file isn't a Nihongo Pen backup (it couldn't be opened as a .zip).")
        } catch (e: org.json.JSONException) {
            throw InvalidBackup("The backup file is damaged.")
        }
        val m = manifest ?: throw InvalidBackup("That file isn't a Nihongo Pen backup.")
        if (m.optString("app") != APP) throw InvalidBackup("That file isn't a Nihongo Pen backup.")
        val format = m.optInt("format", 0)
        if (format > FORMAT) throw InvalidBackup("This backup was made by a newer version of Nihongo Pen. Update the app, then restore.")
        return Contents(Info(m.optLong("created"), notes.size, images.size, prefs.keys.sorted(), format), prefs, notes, images)
    }

    /** Replace everything in [notesDir] with the backup's notes and images. */
    fun restoreNotes(c: Contents, notesDir: File) {
        val img = File(notesDir, "img")
        notesDir.mkdirs(); img.mkdirs()
        notesDir.listFiles { f -> f.isFile }.orEmpty().forEach { it.delete() }
        img.listFiles().orEmpty().forEach { it.delete() }
        for ((name, bytes) in c.notes) File(notesDir, name).writeBytes(bytes)
        for ((name, bytes) in c.images) File(img, name).writeBytes(bytes)
    }

    // ---------------------------------------------------------------- typed settings values

    fun encodePrefs(map: Map<String, Any?>): JSONObject {
        val o = JSONObject()
        for ((k, v) in map.toSortedMap()) {
            val (t, value) = when (v) {
                is Boolean -> "b" to v
                is Int -> "i" to v
                is Long -> "l" to v
                is Float -> "f" to v.toDouble()
                is String -> "s" to v
                is Set<*> -> "ss" to JSONArray(v.map { it.toString() }.sorted())
                else -> continue
            }
            o.put(k, JSONObject().put("t", t).put("v", value))
        }
        return o
    }

    fun decodePrefs(o: JSONObject): Map<String, Any?> {
        val out = LinkedHashMap<String, Any?>()
        for (k in o.keys()) {
            val e = o.getJSONObject(k)
            out[k] = when (e.getString("t")) {
                "b" -> e.getBoolean("v")
                "i" -> e.getInt("v")
                "l" -> e.getLong("v")
                "f" -> e.getDouble("v").toFloat()
                "s" -> e.getString("v")
                "ss" -> e.getJSONArray("v").let { a -> (0 until a.length()).map { a.getString(it) }.toSet() }
                else -> continue
            }
        }
        return out
    }
}
