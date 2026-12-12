package com.nihongopen.data

/** Plain-text helpers for imported documents (pure Kotlin, unit tested). */
object DocText {

    /** Extract readable text from a Word document's word/document.xml. */
    fun fromDocxXml(xml: String): String {
        val sb = StringBuilder()
        val tag = Regex("<(/?)([a-zA-Z0-9:]+)([^>]*?)(/?)>|([^<]+)")
        var inText = false
        for (m in tag.findAll(xml)) {
            val textRun = m.groups[5]
            if (textRun != null) { if (inText) sb.append(unescape(textRun.value)); continue }
            val closing = m.groupValues[1] == "/"
            val selfClosing = m.groupValues[4] == "/"
            when (m.groupValues[2]) {
                "w:t" -> inText = !closing && !selfClosing
                "w:tab" -> if (!closing) sb.append('\t')
                "w:br", "w:cr" -> if (!closing) sb.append('\n')
                "w:p" -> if (closing || selfClosing) sb.append('\n')
            }
        }
        return tidy(sb.toString())
    }

    /** Trim trailing spaces and collapse runs of 3+ blank lines. */
    fun tidy(text: String): String =
        text.replace("\r\n", "\n").replace('\r', '\n')
            .lines().joinToString("\n") { it.trimEnd() }
            .replace(Regex("\n{3,}"), "\n\n").trim()

    /** File title without extension (Samsung Notes names exported files after the note's title). */
    fun titleFromFileName(name: String?): String =
        name.orEmpty().substringBeforeLast('.').replace('_', ' ').trim()

    private fun unescape(s: String) = s
        .replace("&lt;", "<").replace("&gt;", ">").replace("&quot;", "\"").replace("&apos;", "'")
        .replace(Regex("&#(x?)([0-9a-fA-F]+);")) { m ->
            val code = if (m.groupValues[1] == "x") m.groupValues[2].toInt(16) else m.groupValues[2].toInt()
            String(Character.toChars(code))
        }
        .replace("&amp;", "&")
}
