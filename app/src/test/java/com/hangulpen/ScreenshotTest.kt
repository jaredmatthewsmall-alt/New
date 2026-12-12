package com.hangulpen

import android.view.MotionEvent
import android.view.View
import android.view.ViewGroup
import androidx.activity.ComponentActivity
import androidx.compose.ui.test.junit4.createAndroidComposeRule
import androidx.compose.ui.test.onRoot
import com.github.takahirom.roborazzi.captureRoboImage
import com.hangulpen.data.Hangul
import com.hangulpen.data.Progress
import com.hangulpen.ink.HandwritingRecognizer
import com.hangulpen.ink.InkView
import com.hangulpen.speech.Speaker
import com.hangulpen.ui.App
import com.hangulpen.ui.AppState
import com.hangulpen.ui.HangulPenTheme
import com.hangulpen.ui.Screen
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
        val state = AppState(Progress(a), Speaker(a), HandwritingRecognizer(), com.hangulpen.data.BibleRepository(a), com.hangulpen.data.VerseLibrary(a), com.hangulpen.data.NotesStore(a))
        state.screen = screen
        rule.setContent { HangulPenTheme { App(state) } }
        rule.waitForIdle()
        return state
    }

    private fun shot(name: String) = rule.onRoot().captureRoboImage("build/screenshots/$name.png")

    @Test fun home() { launch(Screen.HOME); shot("1_home") }
    @Test fun alphabet() { launch(Screen.ALPHABET); shot("2_alphabet") }
    @Test fun builder() { launch(Screen.BUILDER); shot("4_builder") }
    @Test fun cards() { launch(Screen.CARDS); shot("5_cards") }
    @Test fun quizMenu() { launch(Screen.QUIZ); shot("6_quiz") }

    @Test fun writeJamoWithStylus() {
        val state = launch(Screen.WRITE)
        state.practice("ㅎ")
        rule.waitForIdle()
        val ink = findInk(rule.activity.window.decorView)!!
        // Write ㅎ with simulated S Pen input (pressure ramps up/down) inside the practice cell
        val l = IntArray(2).also { ink.getLocationInWindow(it) }
        val cell = minOf(ink.width, ink.height) * 0.8f
        val ox = ink.width / 2f - cell / 2f
        val oy = ink.height / 2f - cell / 2f
        fun u(x: Float, y: Float) = floatArrayOf(ox + x * cell, oy + y * cell)
        rule.runOnUiThread {
            stroke(ink, listOf(u(0.5f, 0.12f), u(0.5f, 0.22f)))
            stroke(ink, listOf(u(0.22f, 0.3f), u(0.5f, 0.31f), u(0.78f, 0.3f)))
            stroke(ink, (0..30).map { i ->
                val a = -Math.PI / 2 - 2 * Math.PI * i / 30
                u(0.5f + 0.2f * cos(a).toFloat(), 0.63f + 0.2f * sin(a).toFloat())
            })
        }
        rule.waitForIdle()
        assertEquals(3, ink.strokeCount)
        assertTrue("stylus should enable pen-only mode", ink.penOnly)

        // Finger (palm) touch must be ignored once the S Pen has been seen
        rule.runOnUiThread { stroke(ink, listOf(u(0.1f, 0.9f), u(0.9f, 0.9f)), tool = MotionEvent.TOOL_TYPE_FINGER) }
        assertEquals(3, ink.strokeCount)
        shot("3_write_jamo")

        // Holding the S Pen side button erases the stroke under the pen
        rule.runOnUiThread { stroke(ink, listOf(u(0.4f, 0.31f), u(0.6f, 0.31f)), buttons = MotionEvent.BUTTON_STYLUS_PRIMARY) }
        assertEquals(2, ink.strokeCount)
        rule.runOnUiThread { ink.undo() }
        assertEquals(3, ink.strokeCount)
    }

    @Test fun writeWord() {
        val state = launch(Screen.WRITE)
        state.practice("한국")
        rule.waitForIdle()
        shot("3b_write_word")
    }

    @Test fun syllableMath() {
        assertEquals("한", Hangul.compose("ㅎ", "ㅏ", "ㄴ"))
        assertEquals("값", Hangul.compose("ㄱ", "ㅏ", "ㅄ"))
        assertEquals(Hangul.Parts("ㄱ", "ㅜ", "ㄱ"), Hangul.decompose('국'))
        assertTrue(HandwritingRecognizer.matches(listOf("한 국"), "한국"))
        assertTrue(HandwritingRecognizer.matches(listOf("ᄀ"), "ㄱ")) // conjoining vs compatibility jamo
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
