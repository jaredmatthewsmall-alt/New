package com.nihongopen.ui

import android.content.ContentValues
import android.content.Context
import android.graphics.Bitmap
import android.graphics.Color
import android.graphics.Paint
import android.graphics.Rect
import android.graphics.RectF
import android.graphics.pdf.PdfDocument
import android.net.Uri
import android.os.Environment
import android.provider.MediaStore
import android.text.Layout
import android.text.StaticLayout
import android.text.TextPaint
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.withContext
import java.io.OutputStream

/** Saves handwritten notes outside the app: PNG pages to Pictures, whole notes as PDF to Downloads. */
object NoteExport {
    const val FOLDER = "Nihongo Pen"

    fun fileName(title: String): String =
        title.replace(Regex("[\\\\/:*?\"<>|\\n\\r\\t]"), " ").trim().take(60).ifBlank { "Note" }

    suspend fun savePng(context: Context, bitmap: Bitmap, name: String): Uri? =
        write(context, MediaStore.Images.Media.EXTERNAL_CONTENT_URI, "$name.png", "image/png",
            Environment.DIRECTORY_PICTURES + "/" + FOLDER) { bitmap.compress(Bitmap.CompressFormat.PNG, 100, it) }

    /**
     * One PDF page per handwritten page (rendered lazily by [renderPage] to keep memory low),
     * followed by the note's typed text, if any.
     */
    suspend fun savePdf(
        context: Context, name: String, title: String, pageCount: Int,
        renderPage: (Int) -> Bitmap?, text: String,
    ): Uri? {
        val doc = PdfDocument()
        try {
            withContext(Dispatchers.Default) { buildPdf(doc, title, pageCount, renderPage, text) }
            return write(context, MediaStore.Downloads.EXTERNAL_CONTENT_URI, "$name.pdf", "application/pdf",
                Environment.DIRECTORY_DOWNLOADS + "/" + FOLDER) { doc.writeTo(it) }
        } finally {
            doc.close()
        }
    }

    private const val PW = 595   // A4 in PostScript points
    private const val PH = 842
    private const val M = 36f

    private fun buildPdf(doc: PdfDocument, title: String, pageCount: Int, renderPage: (Int) -> Bitmap?, text: String) {
        var n = 0
        val titlePaint = TextPaint(Paint.ANTI_ALIAS_FLAG).apply { textSize = 14f; color = Color.DKGRAY; isFakeBoldText = true }
        val small = TextPaint(Paint.ANTI_ALIAS_FLAG).apply { textSize = 9f; color = Color.GRAY }
        val bmpPaint = Paint(Paint.FILTER_BITMAP_FLAG or Paint.ANTI_ALIAS_FLAG)
        for (i in 0 until pageCount) {
            val bmp = renderPage(i) ?: continue
            val page = doc.startPage(PdfDocument.PageInfo.Builder(PW, PH, ++n).create())
            val c = page.canvas
            c.drawText(title, M, M, titlePaint)
            c.drawText("Page ${i + 1} of $pageCount", PW - M - small.measureText("Page ${i + 1} of $pageCount"), M, small)
            val top = M + 12f
            val availW = PW - 2 * M
            val availH = PH - top - M
            val s = minOf(availW / bmp.width, availH / bmp.height)
            val w = bmp.width * s; val h = bmp.height * s
            c.drawBitmap(bmp, Rect(0, 0, bmp.width, bmp.height), RectF(M, top, M + w, top + h), bmpPaint)
            doc.finishPage(page)
            bmp.recycle()
        }
        if (text.isNotBlank()) {
            val body = TextPaint(Paint.ANTI_ALIAS_FLAG).apply { textSize = 12f; color = Color.BLACK }
            val width = (PW - 2 * M).toInt()
            val layout = StaticLayout.Builder.obtain(text, 0, text.length, body, width)
                .setAlignment(Layout.Alignment.ALIGN_NORMAL).setLineSpacing(0f, 1.25f).build()
            var line = 0
            var first = true
            while (line < layout.lineCount) {
                val page = doc.startPage(PdfDocument.PageInfo.Builder(PW, PH, ++n).create())
                val c = page.canvas
                var top = M
                if (first) { c.drawText("$title — text", M, M, titlePaint); top = M + 20f; first = false }
                val startY = layout.getLineTop(line)
                var end = line
                while (end < layout.lineCount && layout.getLineBottom(end) - startY <= PH - M - top) end++
                if (end == line) end = line + 1
                c.save()
                c.clipRect(M, top, PW - M, top + (layout.getLineBottom(end - 1) - startY))
                c.translate(M, top - startY)
                layout.draw(c)
                c.restore()
                doc.finishPage(page)
                line = end
            }
        }
        if (n == 0) { doc.finishPage(doc.startPage(PdfDocument.PageInfo.Builder(PW, PH, 1).create())) }
    }

    private suspend fun write(
        context: Context, collection: Uri, displayName: String, mime: String, relativePath: String,
        body: (OutputStream) -> Unit,
    ): Uri? = withContext(Dispatchers.IO) {
        val resolver = context.contentResolver
        val values = ContentValues().apply {
            put(MediaStore.MediaColumns.DISPLAY_NAME, displayName)
            put(MediaStore.MediaColumns.MIME_TYPE, mime)
            put(MediaStore.MediaColumns.RELATIVE_PATH, relativePath)
            put(MediaStore.MediaColumns.IS_PENDING, 1)
        }
        val uri = resolver.insert(collection, values) ?: return@withContext null
        try {
            resolver.openOutputStream(uri)?.use(body) ?: error("Couldn't open $displayName")
            resolver.update(uri, ContentValues().apply { put(MediaStore.MediaColumns.IS_PENDING, 0) }, null, null)
            uri
        } catch (e: Exception) {
            resolver.delete(uri, null, null)
            throw e
        }
    }
}
