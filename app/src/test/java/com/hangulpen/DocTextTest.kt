package com.hangulpen

import com.hangulpen.data.DocText
import org.junit.Assert.assertEquals
import org.junit.Test

class DocTextTest {
    @Test fun docxParagraphsRunsTabsAndEntities() {
        val xml = """<?xml version="1.0" encoding="UTF-8" standalone="yes"?>
            <w:document xmlns:w="x"><w:body>
            <w:p><w:pPr><w:pStyle w:val="Title"/></w:pPr><w:r><w:t>주일 설교</w:t></w:r></w:p>
            <w:p><w:r><w:t xml:space="preserve">요한복음 3:16 </w:t></w:r><w:r><w:rPr><w:b/></w:rPr><w:t>하나님이</w:t></w:r><w:r><w:tab/><w:t>A &amp; B &lt;ok&gt; &#xAC00;</w:t></w:r></w:p>
            <w:p/>
            <w:p><w:r><w:t>line1</w:t><w:br/><w:t>line2</w:t></w:r></w:p>
            </w:body></w:document>"""
        assertEquals("주일 설교\n요한복음 3:16 하나님이\tA & B <ok> 가\n\nline1\nline2", DocText.fromDocxXml(xml))
    }

    @Test fun tidyCollapsesBlankLines() {
        assertEquals("a\n\nb", DocText.tidy("a  \r\n\r\n\r\n\r\nb\n\n"))
    }

    @Test fun titleFromFileName() {
        assertEquals("Sunday notes", DocText.titleFromFileName("Sunday_notes.pdf"))
        assertEquals("", DocText.titleFromFileName(null))
    }
}
