package com.pulpitshow.remote

import android.graphics.Bitmap
import androidx.compose.ui.graphics.asAndroidBitmap
import androidx.compose.ui.test.ExperimentalTestApi
import androidx.compose.ui.test.captureToImage
import androidx.compose.ui.test.hasSetTextAction
import androidx.compose.ui.test.hasScrollToNodeAction
import androidx.compose.ui.test.performScrollToNode
import androidx.compose.ui.test.hasClickAction
import androidx.compose.ui.test.hasText
import androidx.compose.ui.test.junit4.createAndroidComposeRule
import androidx.compose.ui.test.onAllNodesWithText
import androidx.compose.ui.test.onNodeWithText
import androidx.compose.ui.test.onNodeWithContentDescription
import androidx.compose.ui.test.onRoot
import androidx.compose.ui.test.printToString
import androidx.compose.ui.test.performClick
import androidx.compose.ui.test.performScrollTo
import androidx.compose.ui.test.performImeAction
import androidx.compose.ui.test.performTextInput
import okhttp3.OkHttpClient
import okhttp3.Request
import org.json.JSONObject
import org.junit.Assume.assumeTrue
import org.junit.Rule
import org.junit.Test
import org.junit.runner.RunWith
import org.robolectric.RobolectricTestRunner
import org.robolectric.annotation.Config
import org.robolectric.annotation.GraphicsMode
import java.io.File

/**
 * Drives a real Pillar running on this machine (set PULPIT_HOST / PULPIT_PIN; skipped otherwise).
 * Saves screenshots to build/screens.
 */
@OptIn(ExperimentalTestApi::class)
@RunWith(RobolectricTestRunner::class)
@GraphicsMode(GraphicsMode.Mode.NATIVE)
@Config(sdk = [35], qualifiers = "w400dp-h860dp-xhdpi")
class EndToEndTest {
    @get:Rule val rule = createAndroidComposeRule<MainActivity>()

    private val host = System.getenv("PULPIT_HOST")
    private val pin = System.getenv("PULPIT_PIN") ?: "123456"
    private val out = File("build/screens").apply { mkdirs() }

    /** Lets time pass on the fake clock, so snackbars go away and delays finish. */
    private fun settle(ms: Long = 5000) {
        org.robolectric.Shadows.shadowOf(android.os.Looper.getMainLooper()).idleFor(java.time.Duration.ofMillis(ms))
        rule.mainClock.advanceTimeBy(ms)
        rule.waitForIdle()
    }

    private fun shot(name: String) {
        rule.waitForIdle()
        rule.runOnUiThread {
            val v = rule.activity.window.decorView
            val bmp = Bitmap.createBitmap(v.width, v.height, Bitmap.Config.ARGB_8888)
            v.draw(android.graphics.Canvas(bmp))
            File(out, "$name.png").outputStream().use { bmp.compress(Bitmap.CompressFormat.PNG, 100, it) }
        }
    }

    private fun serverState(): JSONObject {
        val r = OkHttpClient().newCall(Request.Builder().url("http://$host:1789/api/state").header("X-PIN", pin).build()).execute()
        return JSONObject(r.body!!.string())
    }

    private fun waitText(text: String, ms: Long = 8000) =
        rule.waitUntil(ms) { rule.onAllNodesWithText(text, substring = true).fetchSemanticsNodes().isNotEmpty() }

    @Test fun drivesPillar() {
        assumeTrue("PULPIT_HOST not set", host != null)
        shot("1-connect")
        rule.onNode(hasSetTextAction() and hasText("Computer address")).performTextInput(host!!)
        rule.onNode(hasSetTextAction() and hasText("PIN")).performTextInput(pin)
        rule.onNodeWithText("Connect").performClick()
        waitText("Next")
        rule.waitUntil(5000) { rule.onAllNodesWithText("Slides").fetchSemanticsNodes().isNotEmpty() }

        // Bible: a reference goes live
        rule.onNodeWithText("Bible").performClick()
        rule.onNode(hasSetTextAction()).performTextInput("ps 23")
        rule.onNode(hasSetTextAction()).performImeAction()
        rule.waitUntil(8000) { serverState().optJSONObject("cur")?.optString("title") == "Psalms 23" }
        waitText("The LORD is my shepherd")
        val vm = androidx.lifecycle.ViewModelProvider(rule.activity)[RemoteViewModel::class.java]
        rule.waitUntil(10000) { org.robolectric.Shadows.shadowOf(android.os.Looper.getMainLooper()).idleFor(java.time.Duration.ofMillis(300)); vm.preview.value != null }
        shot("2-slides")

        rule.onNodeWithText("Next  ▶").performClick()
        rule.waitUntil(5000) { serverState().optInt("liveIdx") == 1 }
        val wasBlack = serverState().getJSONObject("live").optBoolean("black")
        rule.onNode(hasText("Black") and hasClickAction()).performClick()
        rule.waitUntil(5000) { serverState().getJSONObject("live").optBoolean("black") != wasBlack }
        rule.onNode(hasText("Black") and hasClickAction()).performClick()
        rule.waitUntil(5000) { serverState().getJSONObject("live").optBoolean("black") == wasBlack }

        // Word search
        rule.onNodeWithText("Bible").performClick()
        rule.onNodeWithContentDescription("Clear").performClick()
        rule.onNode(hasSetTextAction()).performTextInput("still waters")
        rule.onNode(hasSetTextAction()).performImeAction()
        waitText("verse found")
        waitText("beside the still waters")
        shot("3-bible-search")
        rule.onNodeWithText("Browse").performClick()
        settle()
        rule.onNode(hasScrollToNodeAction()).performScrollToNode(hasText("John"))
        rule.onNodeWithText("John").performClick()
        rule.onNodeWithText("Choose a chapter").assertExists()
        rule.onNodeWithText("3").performClick()
        waitText("There was a man of the Pharisees")
        rule.onNodeWithText("There was a man of the Pharisees", substring = true).performClick()
        rule.waitUntil(5000) { serverState().getJSONObject("live").optString("label") == "John 3:1" }
        shot("3b-bible-browse")

        // Songs
        rule.onNodeWithText("Songs").performClick()
        waitText("Amazing Grace")
        rule.onNodeWithText("Amazing Grace").performClick()
        rule.waitUntil(5000) { serverState().optJSONObject("cur")?.optString("title") == "Amazing Grace" }
        waitText("Verse 1")
        rule.onNodeWithText("Verse 1", substring = true).performClick()
        rule.waitUntil(5000) { serverState().optInt("liveIdx") == 0 && serverState().getJSONObject("live").optString("label").startsWith("Amazing Grace") }
        shot("4-song")
        // Group colours and slide labels (Pillar 1.2): only if the test library has the song
        if (rule.onAllNodesWithText("Songs").fetchSemanticsNodes().isNotEmpty() && serverState().optJSONArray("songs")?.toString()?.contains("Group Test") == true) {
            rule.onNodeWithText("Songs").performClick()
            waitText("Group Test")
            rule.onNodeWithText("Group Test").performClick()
            rule.waitUntil(5000) { serverState().optJSONObject("cur")?.optString("title") == "Group Test" }
            waitText("Repeat")
            rule.onNodeWithText("Chorus again").performClick()
            rule.waitUntil(5000) { serverState().optInt("liveIdx") == 2 }
            shot("4b-groups")
        }

        // Stage: timers and a message
        rule.onNodeWithText("Stage").performScrollTo().performClick()
        waitText("TIMERS")
        rule.onNode(hasScrollToNodeAction()).performScrollToNode(hasText("Sermon"))
        shot("5-stage")
        settle(1000)
        rule.onNode(hasScrollToNodeAction()).performScrollToNode(hasText("Show") and hasClickAction())
        rule.onNodeWithText("Please wrap up").performClick()
        rule.onNode(hasText("Show") and hasClickAction()).performClick()
        rule.waitUntil(5000) { serverState().getJSONObject("message").let { it.optBoolean("on") && it.optString("text") == "Please wrap up" } }
        shot("5b-stage-message")
        rule.onNodeWithText("Hide").performClick()
        rule.waitUntil(5000) { !serverState().getJSONObject("message").optBoolean("on") }

        rule.onNodeWithText("Macros").performScrollTo().performClick()
        waitText("Wrap Up")
        shot("6-macros")
        rule.onNodeWithText("Wrap Up").performClick()
        rule.waitUntil(5000) { serverState().optString("stageTimerId") == "tm5" }
        rule.onNodeWithText("Disconnect").assertDoesNotExist()
    }
}
