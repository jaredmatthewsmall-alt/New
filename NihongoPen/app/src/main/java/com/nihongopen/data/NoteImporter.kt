package com.nihongopen.data

import android.content.Context
import android.graphics.Bitmap
import android.graphics.Canvas
import android.graphics.Color
import android.graphics.ImageDecoder
import android.graphics.pdf.PdfRenderer
import android.net.Uri
import android.provider.OpenableColumns
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.withContext
import java.util.zip.ZipInputStream
import kotlin.math.min

/** Something shared into the app, or picked with the Import button. */
data class ImportRequest(val uris: List<Uri>, val sharedText: String? = null, val subject: String? = null)

class ImportException(message: String) : Exception(message)

/**
 * Turns files exported/shared from Samsung Notes (or anywhere else) into a [Note]:
 *  - PDF → one page per PDF page, shown as the page background so you can write on it
 *  - images → one page each
 *  - .txt / shared text / .docx → the note's text
 * Samsung Notes' own .sdocx format is proprietary, so we explain how to export a PDF instead.
 */
class NoteImporter(private val context: Context, private val store: NotesStore) {

    private val resolver get() = context.contentResolver

    suspend fun import(req: ImportRequest): Note {
        var note = store.newNote()
        val pages = mutableListOf<List<List<com.nihongopen.ink.InkView.InkPoint>>>()
        val backgrounds = mutableListOf<String?>()
        val texts = mutableListOf<String>()
        var title = req.subject?.trim().orEmpty()
        val problems = mutableListOf<String>()

        for (uri in req.uris) {
            val name = displayName(uri)
            val mime = resolver.getType(uri).orEmpty()
            val ext = name?.substringAfterLast('.', "")?.lowercase().orEmpty()
            if (title.isBlank()) title = DocText.titleFromFileName(name)
            try {
                when {
                    mime == "application/pdf" || ext == "pdf" -> renderPdf(uri).forEach { pages.add(emptyList()); backgrounds += it }
                    mime.startsWith("image/") || ext in setOf("jpg", "jpeg", "png", "webp", "heic", "heif", "gif", "bmp") -> {
                        pages.add(emptyList()); backgrounds += importImage(uri)
                    }
                    mime.startsWith("text/") || ext in setOf("txt", "md") -> texts += readText(uri)
                    ext == "docx" || mime == DOCX -> texts += readDocx(uri)
                    ext == "sdocx" || ext == "sdoc" || mime.contains("sdoc") -> problems += SDOCX_HELP
                    else -> problems += "“${name ?: "file"}” isn't a PDF, picture, text or Word file."
                }
            } catch (e: ImportException) {
                problems += e.message.orEmpty()
            } catch (e: SecurityException) {
                problems += "Nihongo Pen wasn't allowed to read “${name ?: "the file"}”. Try sharing it again."
            } catch (e: Exception) {
                problems += "Couldn't read “${name ?: "the file"}”: ${e.message ?: e.javaClass.simpleName}"
            }
        }
        req.sharedText?.takeIf { it.isNotBlank() }?.let { texts += it }

        if (pages.isEmpty() && texts.all { it.isBlank() }) {
            throw ImportException(problems.distinct().joinToString("\n\n").ifBlank { "There was nothing to import." })
        }
        if (pages.isEmpty()) { pages.add(emptyList()); backgrounds += null }
        note = note.copy(
            title = title.take(80),
            text = DocText.tidy(texts.filter { it.isNotBlank() }.joinToString("\n\n")),
            pages = pages,
            backgrounds = backgrounds,
        )
        store.save(note)
        return note
    }

    // ------------------------------------------------------------------ formats

    private suspend fun renderPdf(uri: Uri): List<String> {
        val names = mutableListOf<String>()
        val pfd = withContext(Dispatchers.IO) { resolver.openFileDescriptor(uri, "r") } ?: throw ImportException("Couldn't open the PDF.")
        pfd.use {
            val renderer = try { PdfRenderer(pfd) } catch (e: SecurityException) {
                throw ImportException("This PDF is password-protected. Export it from Samsung Notes without a password.")
            }
            renderer.use { r ->
                if (r.pageCount > MAX_PAGES) throw ImportException("That PDF has ${r.pageCount} pages; Nihongo Pen imports up to $MAX_PAGES at a time.")
                for (i in 0 until r.pageCount) {
                    val bmp = withContext(Dispatchers.Default) {
                        r.openPage(i).use { page ->
                            // Render at ~1600 px wide; very long pages are scaled down to stay within memory.
                            var w = PAGE_WIDTH
                            var h = (w.toLong() * page.height / page.width).toInt()
                            if (h > MAX_HEIGHT) { w = (w.toLong() * MAX_HEIGHT / h).toInt(); h = MAX_HEIGHT }
                            Bitmap.createBitmap(w, h.coerceAtLeast(1), Bitmap.Config.ARGB_8888).also { b ->
                                b.eraseColor(Color.WHITE)
                                page.render(b, null, null, PdfRenderer.Page.RENDER_MODE_FOR_DISPLAY)
                            }
                        }
                    }
                    names += store.saveImage(bmp)
                    bmp.recycle()
                }
            }
        }
        return names
    }

    private suspend fun importImage(uri: Uri): String {
        val decoded = withContext(Dispatchers.IO) {
            ImageDecoder.decodeBitmap(ImageDecoder.createSource(resolver, uri)) { decoder, info, _ ->
                decoder.allocator = ImageDecoder.ALLOCATOR_SOFTWARE
                val s = min(1f, min(PAGE_WIDTH * 1.25f / info.size.width, MAX_HEIGHT.toFloat() / info.size.height))
                if (s < 1f) decoder.setTargetSize((info.size.width * s).toInt().coerceAtLeast(1), (info.size.height * s).toInt().coerceAtLeast(1))
            }
        }
        // Flatten transparency onto white paper (JPEG has no alpha).
        val flat = Bitmap.createBitmap(decoded.width, decoded.height, Bitmap.Config.ARGB_8888)
        Canvas(flat).apply { drawColor(Color.WHITE); drawBitmap(decoded, 0f, 0f, null) }
        decoded.recycle()
        return store.saveImage(flat).also { flat.recycle() }
    }

    private suspend fun readText(uri: Uri): String = withContext(Dispatchers.IO) {
        resolver.openInputStream(uri)?.use { it.readBytes().toString(Charsets.UTF_8).removePrefix("﻿") }
            ?: throw ImportException("Couldn't open the text file.")
    }

    private suspend fun readDocx(uri: Uri): String = withContext(Dispatchers.IO) {
        resolver.openInputStream(uri)?.use { input ->
            ZipInputStream(input).use { zip ->
                generateSequence { zip.nextEntry }.firstOrNull { it.name == "word/document.xml" }
                    ?.let { DocText.fromDocxXml(zip.readBytes().toString(Charsets.UTF_8)) }
            }
        } ?: throw ImportException("That Word file couldn't be read.")
    }

    private fun displayName(uri: Uri): String? =
        runCatching {
            resolver.query(uri, arrayOf(OpenableColumns.DISPLAY_NAME), null, null, null)?.use { c ->
                if (c.moveToFirst()) c.getString(0) else null
            }
        }.getOrNull() ?: uri.lastPathSegment

    companion object {
        const val DOCX = "application/vnd.openxmlformats-officedocument.wordprocessingml.document"
        val MIME_TYPES = arrayOf("application/pdf", "image/*", "text/plain", DOCX, "application/octet-stream")
        private const val PAGE_WIDTH = 1600
        private const val MAX_HEIGHT = 8000
        private const val MAX_PAGES = 60
        const val SDOCX_HELP =
            "Samsung Notes files (.sdocx) can only be opened by Samsung Notes. In Samsung Notes, open the note, " +
                "tap Share (or ⋮ › Save as file), choose PDF, then pick Nihongo Pen."
    }
}
