package com.nihongopen.ink

import android.animation.ValueAnimator
import android.annotation.SuppressLint
import android.content.Context
import android.graphics.Bitmap
import android.graphics.Canvas
import android.graphics.Color
import android.graphics.DashPathEffect
import android.graphics.Paint
import android.graphics.RectF
import android.graphics.Typeface
import android.os.Build
import android.view.MotionEvent
import android.view.View
import android.view.animation.LinearInterpolator
import com.nihongopen.data.Stroke
import com.nihongopen.data.StrokeData
import com.google.mlkit.vision.digitalink.Ink
import kotlin.math.hypot
import kotlin.math.max
import kotlin.math.min

/** What to show faintly under the user's ink. */
sealed interface Guide {
    data object None : Guide
    /** A single kana or kanji, drawn from stroke data, with optional stroke-order numbers. */
    data class Char(val char: String) : Guide
    /** A word or phrase; one practice cell per character. */
    data class Text(val text: String) : Guide
    /** Empty cells (e.g. quizzes where the answer must not be shown). */
    data class Blank(val cells: Int) : Guide
    /** A full ruled notebook page (note taking). [lineSpacingDp] = distance between ruled lines. */
    data class Page(val lineSpacingDp: Float = 64f) : Guide
}

/**
 * A handwriting surface tuned for the Galaxy S Pen:
 *  - pressure-sensitive line width (S Pen reports 4096 pressure levels)
 *  - uses every historical sample of each MotionEvent for smooth curves
 *  - requestUnbufferedDispatch() for the lowest possible input latency
 *  - palm rejection: once a stylus is seen, finger/palm touches are ignored ("pen only")
 *  - holding the S Pen side button (or using an eraser tool) erases whole strokes
 *  - system palm-rejection cancels (ACTION_CANCEL / FLAG_CANCELED) discard the stroke
 */
@SuppressLint("ViewConstructor")
class InkView(context: Context) : View(context) {

    data class InkPoint(val x: Float, val y: Float, val pressure: Float, val t: Long, val color: Int = DEFAULT_INK)

    interface Listener {
        fun onInkChanged(strokeCount: Int) {}
        fun onStylusDetected() {}
        fun onPenIdle() {}
        fun onEraserChanged(active: Boolean) {}
    }

    var listener: Listener? = null

    /** When true, only stylus input draws. Enabled automatically when an S Pen is first used. */
    var penOnly = false

    /** What the pen does: draw, erase whole strokes, or erase just the part under the tip. */
    enum class Tool { PEN, ERASE_STROKE, ERASE_AREA }

    var tool: Tool = Tool.PEN
        set(value) { field = value; if (value == Tool.PEN && !erasing) hoverEraser = false; invalidate() }

    /** Eraser used by the S Pen side button while the pen tool is selected. */
    var sideButtonEraser: Tool = Tool.ERASE_STROKE

    /** Eraser radius in dp; null = default size for the surface. */
    var eraserRadiusDp: Float? = null
        set(value) { field = value; invalidate() }

    /** Colour for new strokes (each stroke keeps the colour it was drawn with). */
    var inkColor: Int = DEFAULT_INK
    var stylusSeen = false
        private set

    var showGuide = true
        set(value) { field = value; invalidate() }
    var showStrokeNumbers = true
        set(value) { field = value; invalidate() }

    /** Delay after the pen lifts before [Listener.onPenIdle] fires. */
    var idleDelayMs = 1100L

    private var guide: Guide = Guide.None
    private var strokes: List<List<InkPoint>> = emptyList()
    private val undoStack = ArrayDeque<List<List<InkPoint>>>()
    private var current: MutableList<InkPoint>? = null
    private var activePointerId = MotionEvent.INVALID_POINTER_ID
    private var erasing = false
    private var eraseMode = Tool.ERASE_STROKE
    private var hoverX = -1f
    private var hoverY = -1f
    private var hoverEraser = false
    private var smoothedPressure = 0.5f
    private var feedback: Boolean? = null

    // ---- page mode: imported background + vertical scrolling (finger drag while "S Pen only") ----
    private var background: Bitmap? = null
    private var scrollOff = 0f
    private var scrollPointerId = MotionEvent.INVALID_POINTER_ID
    private var scrollLastY = 0f
    private var scrollStartY = 0f
    private var scrolling = false
    private val touchSlop = android.view.ViewConfiguration.get(context).scaledTouchSlop

    private var cache: Bitmap? = null
    private var cacheDirty = true

    private val density = resources.displayMetrics.density

    private val inkPaint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        color = Color.parseColor("#1F2A44")
        style = Paint.Style.STROKE
        strokeCap = Paint.Cap.ROUND
        strokeJoin = Paint.Join.ROUND
    }
    private val guidePaint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        color = Color.parseColor("#D9D4CC")
        style = Paint.Style.STROKE
        strokeCap = Paint.Cap.ROUND
        strokeJoin = Paint.Join.ROUND
    }
    private val guideTextPaint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        color = Color.parseColor("#E2DDD5")
        textAlign = Paint.Align.CENTER
        typeface = Typeface.DEFAULT
        // Draw Japanese glyph shapes (not Chinese variants) whatever the device language is.
        textLocale = java.util.Locale.JAPANESE
    }
    private val animPaint = Paint(guidePaint).apply { color = Color.parseColor("#E07A5F") }
    private val numberPaint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        color = Color.WHITE
        textAlign = Paint.Align.CENTER
        typeface = Typeface.DEFAULT_BOLD
    }
    private val numberBgPaint = Paint(Paint.ANTI_ALIAS_FLAG).apply { color = Color.parseColor("#C0392B") }
    private val cellPaint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        color = Color.parseColor("#E6B8A8")
        style = Paint.Style.STROKE
        strokeWidth = 2f * density
    }
    private val crossPaint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        color = Color.parseColor("#F0D5CB")
        style = Paint.Style.STROKE
        strokeWidth = 1.5f * density
        pathEffect = DashPathEffect(floatArrayOf(10f * density, 8f * density), 0f)
    }
    private val paperPaint = Paint().apply { color = Color.parseColor("#FFFDF8") }
    private val feedbackPaint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        style = Paint.Style.STROKE
        strokeWidth = 6f * density
    }
    private val eraserPaint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        color = Color.parseColor("#88C0392B")
        style = Paint.Style.STROKE
        strokeWidth = 2f * density
    }

    private val eraserFillPaint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        color = Color.parseColor("#22C0392B")
        style = Paint.Style.FILL
    }

    private var animator: ValueAnimator? = null
    private var animProgress = -1f   // -1 = not animating; otherwise strokes drawn so far (fractional)

    private val idleRunnable = Runnable { listener?.onPenIdle() }

    init {
        isFocusable = true
        isClickable = true
    }

    // ------------------------------------------------------------------ public API

    fun setGuide(g: Guide) {
        if (g == guide) return
        guide = g
        stopAnimation()
        clear(recordUndo = false)
        undoStack.clear()
        invalidate()
    }

    val strokeCount: Int get() = strokes.size

    fun undo() {
        if (undoStack.isEmpty()) return
        strokes = undoStack.removeLast()
        commitChange(pushUndo = false)
    }

    fun clear(recordUndo: Boolean = true) {
        if (strokes.isEmpty()) return
        if (recordUndo) pushUndo()
        strokes = emptyList()
        commitChange(pushUndo = false)
    }

    fun setFeedback(correct: Boolean?) {
        feedback = correct
        invalidate()
    }

    /** Animate the stroke order of the current character guide. */
    fun playStrokeOrder() {
        val g = guide as? Guide.Char ?: return
        val n = StrokeData.strokesFor(g.char)?.size ?: return
        stopAnimation()
        animator = ValueAnimator.ofFloat(0f, n.toFloat()).apply {
            duration = (if (n > 8) 450L else 650L) * n
            interpolator = LinearInterpolator()
            addUpdateListener { animProgress = it.animatedValue as Float; invalidate() }
            doOnEndCompat { animProgress = -1f; invalidate() }
            start()
        }
    }

    /** Convert the drawing into ML Kit's ink format (view coordinates). */
    fun toInk(): Ink {
        val builder = Ink.builder()
        for (s in strokes) {
            val sb = Ink.Stroke.builder()
            for (p in s) sb.addPoint(Ink.Point.create(p.x, p.y, p.t))
            builder.addStroke(sb.build())
        }
        return builder.build()
    }

    /** Raw stroke points (view coordinates) for structural checks. */
    fun strokePoints(): List<List<Pair<Float, Float>>> = strokes.map { s -> s.map { it.x to it.y } }

    // ------------------------------------------------------------------ notes: save / load / lines

    private var pendingImport: List<List<InkPoint>>? = null

    /** Strokes with coordinates divided by the view width, so they survive rotation and other screen sizes. */
    fun exportStrokes(): List<List<InkPoint>> {
        pendingImport?.let { return it }   // not laid out yet: still holding the loaded page
        val w = width.toFloat().takeIf { it > 0f } ?: return strokes
        return strokes.map { s -> s.map { it.copy(x = it.x / w, y = it.y / w) } }
    }

    /** Replace the drawing with saved (width-normalized) strokes. Clears undo history. */
    fun importStrokes(normalized: List<List<InkPoint>>) {
        scrollOff = 0f
        if (width == 0) { pendingImport = normalized; strokes = emptyList(); return }
        val w = width.toFloat()
        strokes = normalized.map { s -> s.map { it.copy(x = it.x * w, y = it.y * w) } }
        current = null
        undoStack.clear()
        cacheDirty = true
        invalidate()
    }

    /** For page mode: the handwriting split into ruled lines, top to bottom, each as its own [Ink]. */
    fun inkByLine(): List<Ink> {
        val groups = LineGrouper.group(strokes.map { s -> s.minOf { it.y } to s.maxOf { it.y } }, lineSpacing())
        return groups.map { idx -> idx.map { strokes[it] } }
            .map { lineStrokes ->
                val b = Ink.builder()
                for (s in lineStrokes.sortedBy { it.first().t }) {
                    val sb = Ink.Stroke.builder()
                    for (p in s) sb.addPoint(Ink.Point.create(p.x, p.y, p.t))
                    b.addStroke(sb.build())
                }
                b.build()
            }
    }

    fun lineHeight(): Float = lineSpacing()

    /** An imported page image (PDF page / picture), drawn under the ink at full page width. */
    fun setPageBackground(bmp: Bitmap?) {
        if (bmp === background) return
        background = bmp
        clampScroll()
        cacheDirty = true
        invalidate()
    }

    private fun backgroundHeight(w: Float = width.toFloat()): Float =
        background?.let { it.height * w / it.width } ?: 0f

    /** Height of the scrollable page: the view, the imported image, or the lowest ink, whichever is largest. */
    private fun contentHeight(): Float {
        if (page == null) return height.toFloat()
        val lowest = strokes.maxOfOrNull { s -> s.maxOf { it.y } } ?: 0f
        return maxOf(height.toFloat(), backgroundHeight(), lowest + lineSpacing())
    }

    private fun clampScroll() {
        scrollOff = scrollOff.coerceIn(0f, max(0f, contentHeight() - height))
    }

    /**
     * Render a saved (width-normalized) page onto ruled paper at [outWidth] pixels wide, keeping
     * this view's shape. Used to export notes as images / PDF pages.
     */
    fun renderPage(normalized: List<List<InkPoint>>, outWidth: Int, pageBackground: Bitmap? = null): Bitmap {
        val w = if (width > 0) width.toFloat() else 1000f
        val aspect = if (width > 0 && height > 0) height.toFloat() / width else 1.3f
        val lowest = normalized.maxOfOrNull { s -> s.maxOf { it.y } } ?: 0f
        val bgAspect = pageBackground?.let { it.height.toFloat() / it.width } ?: 0f
        // A page with an imported background is exactly as tall as the background (plus any ink below it).
        val rel = if (pageBackground != null) max(bgAspect, if (lowest > bgAspect) lowest + 0.03f else 0f) else max(aspect, lowest + 0.03f)
        val outH = (outWidth * rel).toInt().coerceAtLeast(1)
        val scale = outWidth / w
        val bmp = Bitmap.createBitmap(outWidth, outH, Bitmap.Config.ARGB_8888)
        val c = Canvas(bmp)
        c.drawPaint(paperPaint)
        val saved = background
        background = pageBackground
        drawRuledPage(c, outWidth.toFloat(), 0f, outH.toFloat(), scale)
        background = saved
        c.save()
        c.scale(scale, scale)
        for (s in normalized) drawStroke(c, s.map { it.copy(x = it.x * w, y = it.y * w) })
        c.restore()
        return bmp
    }

    fun cells(): List<Cell> = cellRects().map { Cell(it.left, it.top, it.width()) }

    /** The region the user writes in (for recognizer scaling hints). */
    fun writingAreaSize(): Pair<Float, Float> {
        val cells = cellRects()
        if (cells.isEmpty()) return width.toFloat() to height.toFloat()
        return (cells.last().right - cells.first().left) to cells.first().height()
    }

    // ------------------------------------------------------------------ layout helpers

    private val page: Guide.Page? get() = guide as? Guide.Page
    private fun lineSpacing(): Float = (page?.lineSpacingDp ?: 64f) * density

    private fun cellCount(): Int = when (val g = guide) {
        is Guide.Text -> g.text.length.coerceAtLeast(1)
        is Guide.Blank -> g.cells.coerceAtLeast(1)
        else -> 1
    }

    private fun cellRects(): List<RectF> {
        if (page != null) return emptyList()
        val n = cellCount()
        if (width == 0 || height == 0) return emptyList()
        val pad = 16f * density
        val availW = width - 2 * pad
        val availH = height - 2 * pad
        val size = min(availH, availW / n)
        val totalW = size * n
        val left = (width - totalW) / 2f
        val top = (height - size) / 2f
        return (0 until n).map { i -> RectF(left + i * size, top, left + (i + 1) * size, top + size) }
    }

    private fun baseStrokeWidth(): Float {
        if (page != null) return lineSpacing() * 0.045f
        val cell = cellRects().firstOrNull()?.width() ?: (300f * density)
        return (cell * 0.032f).coerceIn(3f * density, 14f * density)
    }

    private fun widthFor(pressure: Float): Float = baseStrokeWidth() * (0.35f + 0.95f * pressure)

    // ------------------------------------------------------------------ input

    @SuppressLint("ClickableViewAccessibility")
    override fun onTouchEvent(e: MotionEvent): Boolean {
        if (page != null && penOnly && handleFingerScroll(e)) return true
        val idx = e.actionIndex
        val tool = e.getToolType(idx)
        val isPen = tool == MotionEvent.TOOL_TYPE_STYLUS || tool == MotionEvent.TOOL_TYPE_ERASER

        when (e.actionMasked) {
            MotionEvent.ACTION_DOWN, MotionEvent.ACTION_POINTER_DOWN -> {
                if (isPen && !stylusSeen) {
                    stylusSeen = true
                    penOnly = true
                    listener?.onStylusDetected()
                }
                if (!isPen && penOnly) return true          // palm / finger rejected
                if (activePointerId != MotionEvent.INVALID_POINTER_ID) {
                    // A pen arriving while a finger/palm stroke is in progress wins.
                    if (!isPen) return true
                    current = null
                }
                parent?.requestDisallowInterceptTouchEvent(true)
                requestUnbufferedDispatch(e)
                removeCallbacks(idleRunnable)
                stopAnimation()
                if (feedback != null) setFeedback(null)

                activePointerId = e.getPointerId(idx)
                setErasing(isEraserInput(e, idx))
                if (erasing) {
                    pushUndo()
                    eraseAt(e.getX(idx), (e.getY(idx) + scrollOff))
                } else {
                    smoothedPressure = pressureOf(e, idx, -1)
                    current = mutableListOf(InkPoint(e.getX(idx), (e.getY(idx) + scrollOff), smoothedPressure, e.eventTime, inkColor))
                }
                invalidate()
                return true
            }

            MotionEvent.ACTION_MOVE -> {
                val p = e.findPointerIndex(activePointerId)
                if (p < 0) return true
                val nowErasing = isEraserInput(e, p)
                if (nowErasing != erasing) {
                    // Side button pressed/released mid-stroke
                    if (nowErasing) { finishStroke(); pushUndo() } else {
                        current = mutableListOf(InkPoint(e.getX(p), (e.getY(p) + scrollOff), pressureOf(e, p, -1), e.eventTime, inkColor))
                    }
                    setErasing(nowErasing)
                }
                if (erasing) {
                    for (h in 0 until e.historySize) eraseAt(e.getHistoricalX(p, h), (e.getHistoricalY(p, h) + scrollOff))
                    eraseAt(e.getX(p), (e.getY(p) + scrollOff))
                    hoverX = e.getX(p); hoverY = (e.getY(p) + scrollOff); hoverEraser = true
                } else {
                    val cur = current ?: return true
                    for (h in 0 until e.historySize) {
                        cur += sample(e.getHistoricalX(p, h), (e.getHistoricalY(p, h) + scrollOff), pressureOf(e, p, h), e.getHistoricalEventTime(h))
                    }
                    cur += sample(e.getX(p), (e.getY(p) + scrollOff), pressureOf(e, p, -1), e.eventTime)
                }
                invalidate()
                return true
            }

            MotionEvent.ACTION_POINTER_UP, MotionEvent.ACTION_UP -> {
                if (e.getPointerId(idx) != activePointerId) return true
                val canceled = Build.VERSION.SDK_INT >= 33 && (e.flags and MotionEvent.FLAG_CANCELED) != 0
                if (canceled) current = null else finishStroke()
                endGesture()
                return true
            }

            MotionEvent.ACTION_CANCEL -> {
                current = null                                   // palm rejected by the system
                endGesture()
                return true
            }
        }
        return true
    }

    /**
     * In page mode with "S Pen only", a finger drags the page up and down. Returns true when the
     * event was fully handled as a scroll. Large contacts (a resting palm) never scroll.
     */
    private fun handleFingerScroll(e: MotionEvent): Boolean {
        val idx = e.actionIndex
        val isFinger = e.getToolType(idx) == MotionEvent.TOOL_TYPE_FINGER
        when (e.actionMasked) {
            MotionEvent.ACTION_DOWN, MotionEvent.ACTION_POINTER_DOWN -> {
                if (!isFinger) {                              // pen arrives: stop scrolling, let it write
                    scrollPointerId = MotionEvent.INVALID_POINTER_ID; scrolling = false
                    return false
                }
                val palm = e.getTouchMajor(idx) > 40f * density
                if (activePointerId == MotionEvent.INVALID_POINTER_ID && scrollPointerId == MotionEvent.INVALID_POINTER_ID && !palm) {
                    scrollPointerId = e.getPointerId(idx)
                    scrollLastY = e.getY(idx); scrollStartY = scrollLastY; scrolling = false
                    parent?.requestDisallowInterceptTouchEvent(true)
                }
                return true                                   // fingers never draw in pen-only mode
            }
            MotionEvent.ACTION_MOVE -> {
                if (scrollPointerId == MotionEvent.INVALID_POINTER_ID) return false
                val p = e.findPointerIndex(scrollPointerId)
                if (p < 0) return false
                val y = e.getY(p)
                if (!scrolling && kotlin.math.abs(y - scrollStartY) > touchSlop) scrolling = true
                if (scrolling) {
                    val before = scrollOff
                    scrollOff -= y - scrollLastY
                    clampScroll()
                    if (scrollOff != before) { cacheDirty = true; invalidate() }
                }
                scrollLastY = y
                return activePointerId == MotionEvent.INVALID_POINTER_ID
            }
            MotionEvent.ACTION_POINTER_UP, MotionEvent.ACTION_UP -> {
                if (e.getPointerId(idx) == scrollPointerId) {
                    scrollPointerId = MotionEvent.INVALID_POINTER_ID; scrolling = false
                    return true
                }
                return false
            }
            MotionEvent.ACTION_CANCEL -> {
                scrollPointerId = MotionEvent.INVALID_POINTER_ID; scrolling = false
                return false
            }
        }
        return false
    }

    override fun onHoverEvent(e: MotionEvent): Boolean {
        val tool = e.getToolType(0)
        if (tool != MotionEvent.TOOL_TYPE_STYLUS && tool != MotionEvent.TOOL_TYPE_ERASER) return super.onHoverEvent(e)
        when (e.actionMasked) {
            MotionEvent.ACTION_HOVER_ENTER, MotionEvent.ACTION_HOVER_MOVE -> {
                hoverX = e.x; hoverY = e.y + scrollOff
                hoverEraser = isEraserInput(e, 0)
            }
            MotionEvent.ACTION_HOVER_EXIT -> { hoverX = -1f; hoverEraser = false }
        }
        invalidate()
        return true
    }

    private fun isEraserInput(e: MotionEvent, idx: Int): Boolean =
        tool != Tool.PEN || isHardwareEraser(e, idx)

    private fun isHardwareEraser(e: MotionEvent, idx: Int): Boolean =
        e.getToolType(idx) == MotionEvent.TOOL_TYPE_ERASER ||
            (e.buttonState and MotionEvent.BUTTON_STYLUS_PRIMARY) != 0 ||
            (e.buttonState and MotionEvent.BUTTON_SECONDARY) != 0

    /** Which eraser applies: the selected eraser tool, else the side-button eraser. */
    private fun eraserFor(): Tool = if (tool != Tool.PEN) tool else sideButtonEraser

    private fun eraserRadius(): Float =
        eraserRadiusDp?.let { it * density } ?: if (page != null) lineSpacing() * 0.22f else baseStrokeWidth() * 2.5f

    private fun pressureOf(e: MotionEvent, idx: Int, historyPos: Int): Float {
        val tool = e.getToolType(idx)
        if (tool != MotionEvent.TOOL_TYPE_STYLUS && tool != MotionEvent.TOOL_TYPE_ERASER) return 0.55f
        val raw = if (historyPos < 0) e.getPressure(idx) else e.getHistoricalPressure(idx, historyPos)
        return raw.coerceIn(0.05f, 1f)
    }

    private fun sample(x: Float, y: Float, pressure: Float, t: Long): InkPoint {
        smoothedPressure += (pressure - smoothedPressure) * 0.35f   // low-pass to avoid jagged width
        return InkPoint(x, y, smoothedPressure, t, inkColor)
    }

    private fun finishStroke() {
        val cur = current ?: return
        current = null
        if (cur.size == 1) cur += cur[0].copy(x = cur[0].x + 0.5f, t = cur[0].t + 1) // dots
        pushUndo()
        strokes = strokes + listOf(cur.toList())
        commitChange(pushUndo = false)
    }

    private fun endGesture() {
        activePointerId = MotionEvent.INVALID_POINTER_ID
        if (erasing) {
            if (undoStack.lastOrNull() === strokes) undoStack.removeLast()  // nothing was erased
            commitChange(pushUndo = false)
        }
        setErasing(false)
        hoverEraser = false
        parent?.requestDisallowInterceptTouchEvent(false)
        removeCallbacks(idleRunnable)
        if (strokes.isNotEmpty()) postDelayed(idleRunnable, idleDelayMs)
        invalidate()
    }

    private fun setErasing(value: Boolean) {
        if (value) eraseMode = eraserFor()
        if (erasing != value) {
            erasing = value
            listener?.onEraserChanged(value)
        }
    }

    /** Erase at a point. Listeners are told once, when the gesture ends (see [endGesture]). */
    private fun eraseAt(x: Float, y: Float) {
        val r = eraserRadius()
        val next = if (eraseMode == Tool.ERASE_AREA) {
            InkEraser.eraseArea(strokes, x, y, r, { it.x }, { it.y }) { a, b, f ->
                InkPoint(a.x + (b.x - a.x) * f, a.y + (b.y - a.y) * f, a.pressure + (b.pressure - a.pressure) * f,
                    a.t + ((b.t - a.t) * f).toLong(), a.color)
            }
        } else {
            InkEraser.eraseStrokes(strokes, x, y, r, { it.x }, { it.y })
        }
        if (next !== strokes) {
            strokes = next
            cacheDirty = true
        }
    }

    private fun pushUndo() {
        undoStack.addLast(strokes)
        if (undoStack.size > 100) undoStack.removeFirst()
    }

    private fun commitChange(pushUndo: Boolean) {
        if (pushUndo) pushUndo()
        cacheDirty = true
        listener?.onInkChanged(strokes.size)
        invalidate()
    }

    private fun stopAnimation() {
        animator?.cancel()
        animator = null
        animProgress = -1f
    }

    // ------------------------------------------------------------------ drawing

    override fun onSizeChanged(w: Int, h: Int, oldw: Int, oldh: Int) {
        super.onSizeChanged(w, h, oldw, oldh)
        cache?.recycle()
        cache = null
        if (page != null && oldw > 0 && w > 0 && w != oldw && strokes.isNotEmpty()) {
            val s = w.toFloat() / oldw
            strokes = strokes.map { st -> st.map { it.copy(x = it.x * s, y = it.y * s) } }
            scrollOff *= s
        } else if (page == null && oldw > 0 && oldh > 0 && strokes.isNotEmpty() && (w != oldw || h != oldh)) {
            // Keep ink aligned with the cells when the layout changes (rotation, split screen).
            val oldCells = cellRectsFor(oldw, oldh)
            val newCells = cellRects()
            if (oldCells.isNotEmpty() && newCells.isNotEmpty()) {
                val s = newCells[0].width() / oldCells[0].width()
                strokes = strokes.map { st ->
                    st.map { it.copy(x = newCells[0].left + (it.x - oldCells[0].left) * s, y = newCells[0].top + (it.y - oldCells[0].top) * s) }
                }
            }
        }
        pendingImport?.let { if (w > 0) { pendingImport = null; importStrokes(it) } }
        clampScroll()
        cacheDirty = true
    }

    private fun cellRectsFor(w: Int, h: Int): List<RectF> {
        val n = cellCount()
        val pad = 16f * density
        val size = min(h - 2 * pad, (w - 2 * pad) / n)
        val left = (w - size * n) / 2f
        val top = (h - size) / 2f
        return (0 until n).map { i -> RectF(left + i * size, top, left + (i + 1) * size, top + size) }
    }

    override fun onDraw(canvas: Canvas) {
        canvas.drawPaint(paperPaint)
        if (page != null) {
            canvas.save(); canvas.translate(0f, -scrollOff)
            drawRuledPage(canvas, width.toFloat(), scrollOff, scrollOff + height, 1f)
            canvas.restore()
        }
        val cells = cellRects()
        drawCells(canvas, cells)
        if (showGuide || animProgress >= 0f) drawGuide(canvas, cells)

        if (cacheDirty || cache == null) rebuildCache()
        cache?.let { canvas.drawBitmap(it, 0f, 0f, null) }
        canvas.save(); canvas.translate(0f, -scrollOff)
        current?.let { drawStroke(canvas, it) }

        if (hoverEraser && hoverX >= 0) {
            val r = eraserRadius()
            if ((if (erasing) eraseMode else eraserFor()) == Tool.ERASE_AREA) canvas.drawCircle(hoverX, hoverY, r, eraserFillPaint)
            canvas.drawCircle(hoverX, hoverY, r, eraserPaint)
        }
        canvas.restore()
        val total = contentHeight()
        if (page != null && total > height + 1f) {               // scroll position indicator
            val h = height * height / total
            val top = (height - h) * (scrollOff / (total - height))
            canvas.drawRoundRect(width - 6f * density, top + 2f * density, width - 2f * density, top + h - 2f * density,
                2f * density, 2f * density, scrollbarPaint)
        }
        if (cells.isNotEmpty()) feedback?.let {
            feedbackPaint.color = if (it) Color.parseColor("#2E9E5B") else Color.parseColor("#D64545")
            val all = RectF(cells.first().left, cells.first().top, cells.last().right, cells.last().bottom)
            all.inset(-4f * density, -4f * density)
            canvas.drawRoundRect(all, 12f * density, 12f * density, feedbackPaint)
        }
    }

    private val rulePaint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        color = Color.parseColor("#D6E2EE"); strokeWidth = 1.5f * density
    }
    private val marginPaint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        color = Color.parseColor("#F0C4BB"); strokeWidth = 1.5f * density
    }

    private val scrollbarPaint = Paint(Paint.ANTI_ALIAS_FLAG).apply { color = Color.parseColor("#661F2A44") }
    private val bgPaint = Paint(Paint.FILTER_BITMAP_FLAG or Paint.ANTI_ALIAS_FLAG)

    /** Ruled lines + imported background for content rows [top, bottom), at [scale] × view size. */
    private fun drawRuledPage(canvas: Canvas, w: Float, top: Float, bottom: Float, scale: Float) {
        val bgH = backgroundHeight(w)
        val sp = lineSpacing() * scale
        var y = sp * (kotlin.math.floor(max(top, bgH) / sp) + 1)
        val rule = if (scale == 1f) rulePaint else Paint(rulePaint).apply { strokeWidth *= scale }
        while (y < bottom) { canvas.drawLine(0f, y, w, y, rule); y += sp }
        if (bottom > bgH) {
            val margin = if (scale == 1f) marginPaint else Paint(marginPaint).apply { strokeWidth *= scale }
            canvas.drawLine(48f * density * scale, max(top, bgH), 48f * density * scale, bottom, margin)
        }
        background?.let { canvas.drawBitmap(it, null, RectF(0f, 0f, w, bgH), bgPaint) }
    }

    private fun rebuildCache() {
        if (width == 0 || height == 0) return
        val bmp = cache ?: Bitmap.createBitmap(width, height, Bitmap.Config.ARGB_8888).also { cache = it }
        bmp.eraseColor(Color.TRANSPARENT)
        val c = Canvas(bmp)
        c.translate(0f, -scrollOff)
        for (s in strokes) drawStroke(c, s)
        cacheDirty = false
    }

    private fun drawStroke(canvas: Canvas, s: List<InkPoint>) {
        if (s.isEmpty()) return
        inkPaint.color = s[0].color
        if (s.size == 1) {
            inkPaint.strokeWidth = widthFor(s[0].pressure)
            canvas.drawPoint(s[0].x, s[0].y, inkPaint)
            return
        }
        for (i in 1 until s.size) {
            val a = s[i - 1]
            val b = s[i]
            inkPaint.strokeWidth = widthFor((a.pressure + b.pressure) / 2f)
            canvas.drawLine(a.x, a.y, b.x, b.y, inkPaint)
        }
    }

    private fun drawCells(canvas: Canvas, cells: List<RectF>) {
        for (r in cells) {
            canvas.drawLine(r.centerX(), r.top, r.centerX(), r.bottom, crossPaint)
            canvas.drawLine(r.left, r.centerY(), r.right, r.centerY(), crossPaint)
            canvas.drawLine(r.left, r.top, r.right, r.bottom, crossPaint.also { it.alpha = 90 })
            canvas.drawLine(r.right, r.top, r.left, r.bottom, crossPaint)
            crossPaint.alpha = 255
            canvas.drawRect(r, cellPaint)
        }
    }

    private fun drawGuide(canvas: Canvas, cells: List<RectF>) {
        when (val g = guide) {
            is Guide.Char -> {
                val r = cells.firstOrNull() ?: return
                val strokesU = StrokeData.strokesFor(g.char)
                if (strokesU == null) {
                    drawGlyph(canvas, g.char, r)
                    return
                }
                // KanjiVG draws in a 109-unit box with its own margin, so only a small inset is needed.
                val inset = r.width() * 0.03f
                val box = RectF(r.left + inset, r.top + inset, r.right - inset, r.bottom - inset)
                guidePaint.strokeWidth = baseStrokeWidth() * 1.6f
                animPaint.strokeWidth = guidePaint.strokeWidth
                if (showGuide) strokesU.forEach { drawUnitStroke(canvas, it, box, guidePaint, 1f) }
                if (animProgress >= 0f) {
                    strokesU.forEachIndexed { i, st ->
                        val f = (animProgress - i).coerceIn(0f, 1f)
                        if (f > 0f) drawUnitStroke(canvas, st, box, animPaint, f)
                    }
                }
                if (showStrokeNumbers && (showGuide || animProgress >= 0f)) {
                    val radius = if (strokesU.size > 10) max(9f * density, r.width() * 0.026f) else max(11f * density, r.width() * 0.035f)
                    numberPaint.textSize = radius * 1.2f
                    strokesU.forEachIndexed { i, st ->
                        if (animProgress >= 0f && animProgress < i) return@forEachIndexed
                        val p = st.first()
                        // Offset the badge slightly so it doesn't sit on the stroke itself
                        val cx = box.left + p.x * box.width() - radius * 0.9f
                        val cy = box.top + p.y * box.height() - radius * 0.9f
                        canvas.drawCircle(cx, cy, radius, numberBgPaint)
                        canvas.drawText("${i + 1}", cx, cy + numberPaint.textSize * 0.36f, numberPaint)
                    }
                }
            }
            is Guide.Text -> if (showGuide) g.text.forEachIndexed { i, ch ->
                cells.getOrNull(i)?.let { drawGlyph(canvas, ch.toString(), it) }
            }
            else -> Unit
        }
    }

    private fun drawGlyph(canvas: Canvas, text: String, r: RectF) {
        guideTextPaint.textSize = r.height() * 0.78f
        val fm = guideTextPaint.fontMetrics
        canvas.drawText(text, r.centerX(), r.centerY() - (fm.ascent + fm.descent) / 2f, guideTextPaint)
    }

    /** Draw a unit-box stroke into [box]; [fraction] of its length for animation. */
    private fun drawUnitStroke(canvas: Canvas, st: Stroke, box: RectF, paint: Paint, fraction: Float) {
        val pts = st.map { box.left + it.x * box.width() to box.top + it.y * box.height() }
        var total = 0f
        for (i in 1 until pts.size) total += hypot(pts[i].first - pts[i - 1].first, pts[i].second - pts[i - 1].second)
        var remaining = total * fraction
        for (i in 1 until pts.size) {
            val (ax, ay) = pts[i - 1]
            val (bx, by) = pts[i]
            val seg = hypot(bx - ax, by - ay)
            if (remaining <= 0f) break
            if (seg <= remaining) {
                canvas.drawLine(ax, ay, bx, by, paint)
                remaining -= seg
            } else {
                val t = remaining / seg
                canvas.drawLine(ax, ay, ax + (bx - ax) * t, ay + (by - ay) * t, paint)
                break
            }
        }
    }

    override fun onDetachedFromWindow() {
        super.onDetachedFromWindow()
        removeCallbacks(idleRunnable)
        stopAnimation()
    }

    companion object {
        val DEFAULT_INK = Color.parseColor("#1F2A44")
    }

    private inline fun ValueAnimator.doOnEndCompat(crossinline block: () -> Unit) {
        addListener(object : android.animation.AnimatorListenerAdapter() {
            override fun onAnimationEnd(animation: android.animation.Animator) = block()
        })
    }
}
