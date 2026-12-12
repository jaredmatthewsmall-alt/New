package com.nihongopen

import android.view.MotionEvent
import android.view.View
import android.view.ViewGroup
import androidx.activity.ComponentActivity
import androidx.compose.ui.test.junit4.createAndroidComposeRule
import androidx.compose.ui.test.onRoot
import com.github.takahirom.roborazzi.captureRoboImage
import com.nihongopen.data.KanjiDict
import com.nihongopen.data.StrokeData
import com.nihongopen.data.Progress
import com.nihongopen.ink.HandwritingRecognizer
import com.nihongopen.ink.InkView
import com.nihongopen.speech.Speaker
import com.nihongopen.ui.App
import com.nihongopen.ui.AppState
import com.nihongopen.ui.NihongoPenTheme
import com.nihongopen.ui.Screen
import org.junit.Assert.assertEquals
import org.junit.Assert.assertTrue
import org.junit.Rule
import org.junit.Test
import org.junit.runner.RunWith
import org.robolectric.RobolectricTestRunner
import org.robolectric.annotation.Config
import org.robolectric.annotation.GraphicsMode
import kotlin.math.cos
import kotlin.math.sin

/** Renders every screen at Galaxy Tab S10 Ultra resolution (2960 x 1848, landscape). */
@RunWith(RobolectricTestRunner::class)
@GraphicsMode(GraphicsMode.Mode.NATIVE)
@Config(sdk = [34], qualifiers = "w1480dp-h924dp-land-xhdpi")
class ScreenshotTest {

    @get:Rule val rule = createAndroidComposeRule<ComponentActivity>()

    private fun launch(screen: Screen): AppState {
        val a = rule.activity
        StrokeData.source = { TestAssets.lines("strokes.dat") }
        KanjiDict.source = { TestAssets.lines("kanji.dat") }
        val state = AppState(Progress(a), Speaker(a), HandwritingRecognizer(), com.nihongopen.data.BibleRepository(a), com.nihongopen.data.VerseLibrary(a), com.nihongopen.data.NotesStore(a))
        state.screen = screen
        rule.setContent { NihongoPenTheme { App(state) } }
        rule.waitForIdle()
        return state
    }

    private fun shot(name: String) = rule.onRoot().captureRoboImage("build/screenshots/$name.png")

    @Test fun home() { launch(Screen.HOME); shot("1_home") }
    @Test fun kana() { launch(Screen.KANA); shot("2_kana") }
    @Test fun kanji() { launch(Screen.KANJI); shot("2b_kanji") }
    @Test fun builder() { launch(Screen.BUILDER); shot("4_builder") }
    @Test fun cards() { launch(Screen.CARDS); shot("5_cards") }
    @Test fun quizMenu() { launch(Screen.QUIZ); shot("6_quiz") }

    @Test fun writeKanaWithStylus() {
        val state = launch(Screen.WRITE)
        state.practice("す")
        rule.waitForIdle()
        val ink = findInk(rule.activity.window.decorView)!!
        // Write す (a bar, then a looped downstroke) plus a dot with simulated S Pen input inside the practice cell
        val l = IntArray(2).also { ink.getLocationInWindow(it) }
        val cell = minOf(ink.width, ink.height) * 0.8f
        val ox = ink.width / 2f - cell / 2f
        val oy = ink.height / 2f - cell / 2f
        fun u(x: Float, y: Float) = floatArrayOf(ox + x * cell, oy + y * cell)
        rule.runOnUiThread {
            stroke(ink, listOf(u(0.15f, 0.3f), u(0.5f, 0.31f), u(0.85f, 0.3f)))
            stroke(ink, (0..30).map { i ->
                val a = -Math.PI / 2 - 2 * Math.PI * i / 30
                u(0.55f + 0.12f * cos(a).toFloat(), 0.5f + 0.1f * sin(a).toFloat())
            })
            stroke(ink, listOf(u(0.55f, 0.6f), u(0.5f, 0.75f), u(0.4f, 0.9f)))
        }
        rule.waitForIdle()
        assertEquals(3, ink.strokeCount)
        assertTrue("stylus should enable pen-only mode", ink.penOnly)

        // Finger (palm) touch must be ignored once the S Pen has been seen
        rule.runOnUiThread { stroke(ink, listOf(u(0.1f, 0.9f), u(0.9f, 0.9f)), tool = MotionEvent.TOOL_TYPE_FINGER) }
        assertEquals(3, ink.strokeCount)
        shot("3_write_kana")

        // Holding the S Pen side button erases the stroke under the pen
        rule.runOnUiThread { stroke(ink, listOf(u(0.4f, 0.31f), u(0.6f, 0.31f)), buttons = MotionEvent.BUTTON_STYLUS_PRIMARY) }
        assertEquals(2, ink.strokeCount)
        rule.runOnUiThread { ink.undo() }
        assertEquals(3, ink.strokeCount)
    }

    @Test fun writeWord() {
        val state = launch(Screen.WRITE)
        state.practice("日本")
        rule.waitForIdle()
        shot("3b_write_word")
    }

    @Test fun recognizerMatching() {
        assertTrue(HandwritingRecognizer.matches(listOf("日 本"), "日本"))
        assertTrue(HandwritingRecognizer.matches(listOf("力"), "カ")) // katakana カ vs kanji 力 written alone
    }

    private fun findInk(v: View): InkView? {
        if (v is InkView) return v
        if (v is ViewGroup) for (i in 0 until v.childCount) findInk(v.getChildAt(i))?.let { return it }
        return null
    }

    private fun stroke(view: View, pts: List<FloatArray>, tool: Int = MotionEvent.TOOL_TYPE_STYLUS, buttons: Int = 0) {
        val props = arrayOf(MotionEvent.PointerProperties().apply { id = 0; toolType = tool })
        var t = 1000L
        pts.forEachIndexed { i, p ->
            val action = when (i) { 0 -> MotionEvent.ACTION_DOWN; pts.lastIndex -> MotionEvent.ACTION_UP; else -> MotionEvent.ACTION_MOVE }
            val pressure = 0.3f + 0.6f * sin(Math.PI * i / pts.lastIndex.coerceAtLeast(1)).toFloat()
            val coords = arrayOf(MotionEvent.PointerCoords().apply { x = p[0]; y = p[1]; this.pressure = pressure; size = 0.1f })
            val e = MotionEvent.obtain(0, t, action, 1, props, coords, 0, buttons, 1f, 1f, 0, 0, 0x00004002, 0)
            view.dispatchTouchEvent(e)
            e.recycle()
            t += 16
            if (pts.size == 2 && i == 0) {
                // add a move between down and up so 2-point strokes have a segment
                val mid = arrayOf(MotionEvent.PointerCoords().apply { x = (pts[0][0] + pts[1][0]) / 2; y = (pts[0][1] + pts[1][1]) / 2; this.pressure = 0.8f })
                val m = MotionEvent.obtain(0, t, MotionEvent.ACTION_MOVE, 1, props, mid, 0, buttons, 1f, 1f, 0, 0, 0x00004002, 0)
                view.dispatchTouchEvent(m); m.recycle(); t += 16
            }
        }
    }
}
