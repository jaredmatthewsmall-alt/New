package com.pulpitshow.remote

import org.json.JSONObject
import org.junit.Assert.assertEquals
import org.junit.Assert.assertNull
import org.junit.Test
import org.junit.runner.RunWith
import org.robolectric.RobolectricTestRunner

@RunWith(RobolectricTestRunner::class)   // org.json is part of Android
@org.robolectric.annotation.Config(sdk = [35])
class ModelTest {
    @Test fun parsesState() {
        val o = JSONObject(
            """{"screens":{"audience":true,"stage":false},
               "live":{"label":"John 3:16","black":true,"hidden":false,"media":null,"key":"bible:KJV:42:3:16:16:0"},
               "cur":{"key":"bible:KJV:42:3:16:16:0","kind":"bible","title":"John 3:16","sub":"KJV"},
               "slides":[{"label":"3:16","text":"For God so loved","notes":"","media":null}],
               "liveIdx":0,"playlists":[{"id":"a","name":"Sunday","count":2}],"plId":"a",
               "items":[{"id":"x","title":"Amazing Grace","type":"song"}],"itemIdx":-1,
               "songs":[],"media":[{"id":"f","name":"BG","mode":"background","files":[{"id":"m","name":"Clouds","type":"video"}]}],
               "bibles":[{"id":"KJV","name":"King James Version"}],
               "bible":{"id":"KJV","name":"King James Version","books":[{"name":"Genesis","chapters":50}]},
               "timers":[{"id":"t","name":"Sermon","mode":"countdown","running":true,"duration":2100,"target":"00:00","overrun":false}],
               "timerValues":{"t":5},"stageTimerId":null,"message":{"text":"","on":false,"flash":false},
               "macros":[{"id":"mm","name":"Wrap Up","color":"#c3c7ce"}],"stage":[{"id":"s1","name":"Stage 1","layout":"standard"}],
               "layouts":{"standard":"Current + Next","lyrics":"Lyrics (large)"}}"""
        )
        val s = RemoteState.parse(o, 1000)
        assertEquals(true, s.live.black)
        assertEquals("bible:KJV:42:3:16:16:0", s.live.key)
        assertNull(s.live.mediaName)
        assertNull(s.stageTimerId)
        assertEquals("For God so loved", s.slides[0].text)
        assertEquals(50, s.bible!!.books[0].chapters)
        assertEquals("Clouds", s.media[0].files[0].name)
        assertEquals(listOf("standard", "lyrics"), s.layouts.map { it.first })
        val t = s.timers[0]
        assertEquals(5, t.value)
        assertEquals(2, t.valueAt(1000, 4000))
        assertEquals(0, t.valueAt(1000, 20000))      // no overrun: stops at 0
    }

    @Test fun formatsTime() {
        assertEquals("5:07", formatTime(307))
        assertEquals("1:02:03", formatTime(3723))
        assertEquals("−0:30", formatTime(-30))
    }
}
