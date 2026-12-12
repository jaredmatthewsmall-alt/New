package com.nihongopen

import com.nihongopen.data.BackupArchive
import org.junit.Assert.assertArrayEquals
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertTrue
import org.junit.Test
import java.io.ByteArrayInputStream
import java.io.ByteArrayOutputStream
import java.io.File
import java.nio.file.Files
import java.util.zip.ZipEntry
import java.util.zip.ZipOutputStream

class BackupArchiveTest {
    private fun tempDir(): File = Files.createTempDirectory("hp").toFile()

    @Test fun roundTripRestoresEverythingAndReplacesOldData() {
        val src = tempDir()
        File(src, "a.json").writeText("""{"id":"a","title":"主日"}""")
        File(src, "b.json").writeText("""{"id":"b"}""")
        File(src, "a.tmp").writeText("partial")                      // not backed up
        File(src, "img").mkdirs()
        val jpg = ByteArray(5000) { (it * 7).toByte() }
        File(src, "img/p1.jpg").writeBytes(jpg)
        val prefs = mapOf(
            "progress" to mapOf<String, Any?>("streak" to 5, "due:x" to 1234567890123L, "kana:あ" to true,
                "strictness" to "STRICT", "ratio" to 0.5f, "set" to setOf("b", "a")),
            "verse_library" to mapOf<String, Any?>("library" to """{"themes":[]}"""),
        )
        val out = ByteArrayOutputStream()
        val info = BackupArchive.write(out, prefs, src, created = 42L)
        assertEquals(2, info.notes); assertEquals(1, info.images)

        val c = BackupArchive.read(ByteArrayInputStream(out.toByteArray()))
        assertEquals(42L, c.info.created)
        assertEquals(prefs, c.prefs)

        val dst = tempDir()
        File(dst, "old.json").writeText("{}")
        File(dst, "img").mkdirs(); File(dst, "img/old.jpg").writeText("x")
        BackupArchive.restoreNotes(c, dst)
        assertEquals(setOf("a.json", "b.json"), dst.listFiles { f -> f.isFile }!!.map { it.name }.toSet())
        assertEquals("""{"id":"a","title":"主日"}""", File(dst, "a.json").readText())
        assertArrayEquals(jpg, File(dst, "img/p1.jpg").readBytes())
        assertFalse(File(dst, "img/old.jpg").exists())
    }

    @Test fun rejectsNonBackupsAndPathTricks() {
        fun zip(vararg entries: Pair<String, String>): ByteArray {
            val bo = ByteArrayOutputStream()
            ZipOutputStream(bo).use { z -> for ((n, t) in entries) { z.putNextEntry(ZipEntry(n)); z.write(t.toByteArray()); z.closeEntry() } }
            return bo.toByteArray()
        }
        fun fails(bytes: ByteArray) = runCatching { BackupArchive.read(ByteArrayInputStream(bytes)) }.exceptionOrNull() is BackupArchive.InvalidBackup
        assertTrue(fails("not a zip".toByteArray()))
        assertTrue(fails(zip("notes/a.json" to "{}")))                                       // no manifest
        assertTrue(fails(zip("manifest.json" to """{"app":"Other","format":1}""")))
        assertTrue(fails(zip("manifest.json" to """{"app":"Nihongo Pen","format":99}""")))   // newer version
        val c = BackupArchive.read(ByteArrayInputStream(zip(
            "manifest.json" to """{"app":"Nihongo Pen","format":1,"created":1}""",
            "notes/../../evil.json" to "{}",
            "notes/img/../x.jpg" to "x",
            "notes/ok.json" to "{}",
        )))
        assertEquals(setOf("ok.json"), c.notes.keys)
        assertTrue(c.images.isEmpty())
    }
}
