package com.nihongopen.ui

import androidx.compose.foundation.border
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.automirrored.outlined.Undo
import androidx.compose.material.icons.outlined.CleaningServices
import androidx.compose.material.icons.outlined.Draw
import androidx.compose.material.icons.outlined.TouchApp
import androidx.compose.material3.AssistChip
import androidx.compose.material3.AssistChipDefaults
import androidx.compose.material3.CircularProgressIndicator
import androidx.compose.material3.FilledTonalIconButton
import androidx.compose.material3.Icon
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.rememberUpdatedState
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.unit.dp
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.material3.FilledIconToggleButton
import androidx.compose.ui.graphics.SolidColor
import androidx.compose.ui.graphics.vector.ImageVector
import androidx.compose.ui.graphics.vector.addPathNodes
import androidx.compose.ui.viewinterop.AndroidView
import com.nihongopen.ink.Guide
import com.nihongopen.ink.HandwritingRecognizer
import com.nihongopen.ink.InkView
import com.nihongopen.ink.CheckResult
import com.nihongopen.ink.Strictness
import com.nihongopen.ink.WritingChecker
import androidx.compose.material3.SegmentedButton
import androidx.compose.material3.SegmentedButtonDefaults
import androidx.compose.material3.SingleChoiceSegmentedButtonRow

/** Compose-side handle to an [InkView]. */
class InkController {
    internal var view: InkView? = null
    var strokeCount by mutableIntStateOf(0)
        internal set
    var stylusDetected by mutableStateOf(false)
        internal set
    var eraserActive by mutableStateOf(false)
        internal set
    var penOnly by mutableStateOf(false)
        private set

    fun undo() = view?.undo()

    // ---- eraser ----
    /** Current tool (pen or one of the erasers). */
    var tool by mutableStateOf(InkView.Tool.PEN)
        private set
    /** The eraser type last chosen; also what the S Pen side button does. */
    var eraserType by mutableStateOf(InkView.Tool.ERASE_STROKE)
        private set
    var eraserSize by mutableStateOf(EraserSize.MEDIUM)
        private set

    fun selectTool(t: InkView.Tool) {
        tool = t
        if (t != InkView.Tool.PEN) eraserType = t
        applyEraser()
    }
    fun selectEraserSize(size: EraserSize) { eraserSize = size; applyEraser() }
    internal fun applyEraser() {
        view?.let { it.tool = tool; it.sideButtonEraser = eraserType; it.eraserRadiusDp = eraserSize.radiusDp }
    }

    /** Render saved page strokes as a picture (for export). */
    fun renderPage(strokes: List<List<InkView.InkPoint>>, outWidth: Int, background: android.graphics.Bitmap? = null) =
        view?.renderPage(strokes, outWidth, background)

    /** Imported page image shown under the ink (null for a plain ruled page). */
    fun setPageBackground(bmp: android.graphics.Bitmap?) { view?.setPageBackground(bmp) }

    // ---- note pages ----
    fun setInkColor(color: Int) { view?.inkColor = color }
    fun exportStrokes(): List<List<InkView.InkPoint>> = view?.exportStrokes().orEmpty()
    fun importStrokes(strokes: List<List<InkView.InkPoint>>) {
        view?.importStrokes(strokes)
        strokeCount = strokes.size
    }

    /** Recognize a ruled page line by line; returns one string per handwritten line. */
    suspend fun recognizeLines(recognizer: HandwritingRecognizer): List<String> {
        val v = view ?: return emptyList()
        val lines = mutableListOf<String>()
        for (ink in v.inkByLine()) {
            val context = lines.joinToString(" ").takeLast(20)
            val best = recognizer.recognize(ink, v.width.toFloat(), v.lineHeight(), context).firstOrNull().orEmpty()
            if (best.isNotBlank()) lines += best
        }
        return lines
    }
    fun clear() = view?.clear()
    fun playStrokeOrder() = view?.playStrokeOrder()
    fun setFeedback(correct: Boolean?) = view?.setFeedback(correct)

    fun togglePenOnly() {
        penOnly = !penOnly
        view?.penOnly = penOnly
    }

    internal fun syncPenOnly(v: Boolean) { penOnly = v }

    /** Recognize the ink and grade it against [target] at the given strictness. */
    suspend fun check(recognizer: HandwritingRecognizer, target: String, level: Strictness, preContext: String = ""): CheckResult {
        val v = view ?: return CheckResult(false, "Write something first", retry = true)
        val candidates = recognize(recognizer, preContext)
        val r = WritingChecker.evaluate(target, candidates, v.strokePoints(), v.cells(), level)
        if (candidates.isEmpty() && recognizer.status != HandwritingRecognizer.Status.READY) {
            return r.copy(message = "Handwriting model is still loading…", retry = true)
        }
        return r
    }

    /** Run handwriting recognition on the current ink. */
    suspend fun recognize(recognizer: HandwritingRecognizer, preContext: String = ""): List<String> {
        val v = view ?: return emptyList()
        val (w, h) = v.writingAreaSize()
        return recognizer.recognize(v.toInk(), w, h, preContext)
    }
}

@Composable
fun rememberInkController() = remember { InkController() }

/**
 * The handwriting surface. Draw with the S Pen; hold the side button to erase.
 * [onIdle] fires ~1 s after the pen lifts (used for auto-checking).
 */
@Composable
fun WritingSurface(
    controller: InkController,
    guide: Guide,
    modifier: Modifier = Modifier,
    showGuide: Boolean = true,
    showStrokeNumbers: Boolean = true,
    onIdle: (() -> Unit)? = null,
    onInkChanged: ((Int) -> Unit)? = null,
) {
    val idle by rememberUpdatedState(onIdle)
    val changed by rememberUpdatedState(onInkChanged)
    AndroidView(
        modifier = modifier
            .clip(RoundedCornerShape(20.dp))
            .border(1.dp, MaterialTheme.colorScheme.outlineVariant, RoundedCornerShape(20.dp)),
        factory = { ctx ->
            InkView(ctx).also { v ->
                controller.view = v
                v.penOnly = controller.penOnly
                controller.view = v
                controller.applyEraser()
                v.listener = object : InkView.Listener {
                    override fun onInkChanged(strokeCount: Int) { controller.strokeCount = strokeCount; changed?.invoke(strokeCount) }
                    override fun onStylusDetected() {
                        controller.stylusDetected = true
                        controller.syncPenOnly(true)
                    }
                    override fun onPenIdle() { idle?.invoke() }
                    override fun onEraserChanged(active: Boolean) { controller.eraserActive = active }
                }
            }
        },
        update = { v ->
            controller.view = v
            v.setGuide(guide)
            v.showGuide = showGuide
            v.showStrokeNumbers = showStrokeNumbers
        },
    )
}

enum class EraserSize(val label: String, val radiusDp: Float) { SMALL("S", 6f), MEDIUM("M", 14f), LARGE("L", 28f) }

/** Undo / clear / pen-mode controls shared by every writing pad. [eraser] adds the eraser button. */
@Composable
fun InkToolbar(controller: InkController, modifier: Modifier = Modifier, eraser: Boolean = false) {
    Row(modifier, horizontalArrangement = Arrangement.spacedBy(8.dp), verticalAlignment = Alignment.CenterVertically) {
        FilledTonalIconButton(onClick = { controller.undo() }, enabled = controller.strokeCount > 0) {
            Icon(Icons.AutoMirrored.Outlined.Undo, contentDescription = "Undo")
        }
        if (eraser) {
            val on = controller.tool != InkView.Tool.PEN
            FilledIconToggleButton(
                checked = on,
                onCheckedChange = { controller.selectTool(if (it) controller.eraserType else InkView.Tool.PEN) },
            ) { Icon(EraserIcon, contentDescription = if (on) "Eraser on (tap for pen)" else "Eraser") }
        }
        FilledTonalIconButton(onClick = { controller.clear() }, enabled = controller.strokeCount > 0) {
            Icon(Icons.Outlined.CleaningServices, contentDescription = "Clear")
        }
        PenModeChip(controller)
    }
}

/** Eraser type and size, shown while the eraser is selected. */
@Composable
fun EraserOptions(controller: InkController, modifier: Modifier = Modifier) {
    Row(modifier, horizontalArrangement = Arrangement.spacedBy(12.dp), verticalAlignment = Alignment.CenterVertically) {
        Text("Eraser:", style = MaterialTheme.typography.labelLarge)
        val types = listOf(InkView.Tool.ERASE_STROKE to "Whole stroke", InkView.Tool.ERASE_AREA to "Precise")
        SingleChoiceSegmentedButtonRow {
            types.forEachIndexed { i, (t, label) ->
                SegmentedButton(
                    selected = controller.eraserType == t,
                    onClick = { controller.selectTool(t) },
                    shape = SegmentedButtonDefaults.itemShape(i, types.size),
                ) { Text(label) }
            }
        }
        Text("Size", style = MaterialTheme.typography.labelLarge)
        SingleChoiceSegmentedButtonRow {
            EraserSize.entries.forEachIndexed { i, sz ->
                SegmentedButton(
                    selected = controller.eraserSize == sz,
                    onClick = { controller.selectEraserSize(sz) },
                    shape = SegmentedButtonDefaults.itemShape(i, EraserSize.entries.size),
                    icon = {},
                ) {
                    Box(Modifier.size(28.dp), contentAlignment = Alignment.Center) {
                        Box(Modifier.size((sz.radiusDp * 0.8f + 4f).dp).border(2.dp, MaterialTheme.colorScheme.onSurface, CircleShape))
                    }
                }
            }
        }
        Text(
            if (controller.eraserType == InkView.Tool.ERASE_AREA) "Rub over just the part you want gone." else "Touch a stroke to remove all of it.",
            style = MaterialTheme.typography.bodySmall, color = MaterialTheme.colorScheme.onSurfaceVariant,
        )
    }
}

/** Eraser glyph (Material Design Icons "eraser", Apache 2.0). */
val EraserIcon: ImageVector by lazy {
    ImageVector.Builder("Eraser", 24.dp, 24.dp, 24f, 24f).addPath(
        pathData = addPathNodes(
            "M16.24,3.56l4.95,4.94c0.78,0.79 0.78,2.05 0,2.84L12,20.53a4.008,4.008 0,0 1,-5.66 0L2.81,17" +
                "c-0.78,-0.79 -0.78,-2.05 0,-2.84l10.6,-10.6c0.79,-0.78 2.05,-0.78 2.83,0M4.22,15.58l3.54,3.53" +
                "c0.78,0.79 2.04,0.79 2.83,0l3.53,-3.53l-4.95,-4.95l-4.95,4.95z",
        ),
        fill = SolidColor(androidx.compose.ui.graphics.Color.Black),
    ).build()
}

@Composable
fun PenModeChip(controller: InkController) {
    val label = when {
        controller.eraserActive && controller.tool == InkView.Tool.PEN -> "Erasing (side button)"
        controller.tool != InkView.Tool.PEN -> "Eraser on"
        controller.penOnly -> "S Pen only"
        else -> "Pen + finger"
    }
    AssistChip(
        onClick = { controller.togglePenOnly() },
        label = { Text(label) },
        leadingIcon = {
            Icon(
                if (controller.penOnly) Icons.Outlined.Draw else Icons.Outlined.TouchApp,
                contentDescription = null,
                modifier = Modifier.size(AssistChipDefaults.IconSize),
            )
        },
    )
}

@Composable
fun ModelStatus(recognizer: HandwritingRecognizer, modifier: Modifier = Modifier) {
    when (recognizer.status) {
        HandwritingRecognizer.Status.READY -> Unit
        HandwritingRecognizer.Status.ERROR -> Text(
            "Handwriting check unavailable: ${recognizer.errorMessage ?: "model not downloaded"}. " +
                "Connect to the internet once to download the ${recognizer.languageName} model.",
            color = MaterialTheme.colorScheme.error,
            style = MaterialTheme.typography.bodySmall,
            modifier = modifier,
        )
        else -> Row(modifier, verticalAlignment = Alignment.CenterVertically) {
            CircularProgressIndicator(Modifier.size(14.dp), strokeWidth = 2.dp)
            Text(
                if (recognizer.status == HandwritingRecognizer.Status.DOWNLOADING)
                    "  Downloading ${recognizer.languageName} handwriting model…" else "  Preparing handwriting recognition…",
                style = MaterialTheme.typography.bodySmall,
            )
        }
    }
}

/** Fills available space with a writing surface plus toolbar overlay hint. */
@Composable
fun PadHint(controller: InkController, modifier: Modifier = Modifier) {
    val text = when {
        controller.eraserActive -> "Eraser — release the side button to write"
        controller.stylusDetected -> "S Pen ready • palm rejection on • hold side button to erase"
        else -> "Write with your S Pen (finger works too)"
    }
    Box(modifier.padding(4.dp)) {
        Text(text, style = MaterialTheme.typography.labelMedium, color = MaterialTheme.colorScheme.onSurfaceVariant)
    }
}

/** Relaxed / Standard / Strict picker, saved across launches. */
@Composable
fun StrictnessPicker(progress: com.nihongopen.data.Progress, modifier: Modifier = Modifier) {
    SingleChoiceSegmentedButtonRow(modifier) {
        Strictness.entries.forEachIndexed { i, s ->
            SegmentedButton(
                selected = progress.strictness == s,
                onClick = { progress.strictness = s },
                shape = SegmentedButtonDefaults.itemShape(i, Strictness.entries.size),
            ) { Text(s.label) }
        }
    }
}
