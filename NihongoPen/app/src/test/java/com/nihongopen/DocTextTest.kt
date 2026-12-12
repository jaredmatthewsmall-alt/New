package com.nihongopen

import com.nihongopen.data.DocText
import org.junit.Assert.assertEquals
import org.junit.Test

class DocTextTest {
    @Test fun docxParagraphsRunsTabsAndEntities() {
        val xml = """<?xml version="1.0" encoding="UTF-8" standalone="yes"?>
            <w:document xmlns:w="x"><w:body>
            <w:p><w:pPr><w:pStyle w:val="Title"/></w:pPr><w:r><w:t>主日礼拝</w:t></w:r></w:p>
            <w:p><w:r><w:t xml:space="preserve">ヨハネ 3:16 </w:t></w:r><w:r><w:rPr><w:b/></w:rPr><w:t>神は</w:t></w:r><w:r><w:tab/><w:t>A &amp; B &lt;ok&gt; &#x3042;</w:t></w:r></w:p>
            <w:p/>
            <w:p><w:r><w:t>line1</w:t><w:br/><w:t>line2</w:t></w:r></w:p>
            </w:body></w:document>"""
        assertEquals("主日礼拝\nヨハネ 3:16 神は\tA & B <ok> あ\n\nline1\nline2", DocText.fromDocxXml(xml))
    }

    @Test fun tidyCollapsesBlankLines() {
        assertEquals("a\n\nb", DocText.tidy("a  \r\n\r\n\r\n\r\nb\n\n"))
    }

    @Test fun titleFromFileName() {
        assertEquals("Sunday notes", DocText.titleFromFileName("Sunday_notes.pdf"))
        assertEquals("", DocText.titleFromFileName(null))
    }
}
