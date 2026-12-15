package com.pulpitshow.remote

import android.app.Application
import android.content.Context
import android.graphics.Bitmap
import android.os.SystemClock
import androidx.lifecycle.AndroidViewModel
import androidx.lifecycle.viewModelScope
import kotlinx.coroutines.Job
import kotlinx.coroutines.delay
import kotlinx.coroutines.flow.MutableSharedFlow
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.flow.SharedFlow
import kotlinx.coroutines.flow.StateFlow
import kotlinx.coroutines.flow.asStateFlow
import kotlinx.coroutines.launch
import kotlinx.coroutines.sync.withPermit
import okhttp3.sse.EventSource
import org.json.JSONObject

sealed interface Conn {
    data object Idle : Conn
    data object Connecting : Conn
    data object Connected : Conn
    data class Reconnecting(val reason: String) : Conn
    data class Failed(val reason: String) : Conn
}

enum class Tab(val label: String) { Slides("Slides"), Playlist("Playlist"), Bible("Bible"), Songs("Songs"), Media("Media"), Stage("Stage"), Macros("Macros") }

/** Where the Bible tab's browser is: the book list, a book's chapters, or a chapter's verses. */
data class BibleBrowse(val book: Int? = null, val chapter: Int? = null, val verses: List<String> = emptyList(), val loading: Boolean = false)

data class BibleSearch(val query: String = "", val results: List<VerseHit> = emptyList(), val total: Int = 0, val busy: Boolean = false, val shown: Boolean = false)

class RemoteViewModel(app: Application) : AndroidViewModel(app) {
    private val prefs = app.getSharedPreferences("remote", Context.MODE_PRIVATE)

    private val _conn = MutableStateFlow<Conn>(Conn.Idle)
    val conn: StateFlow<Conn> = _conn.asStateFlow()

    private val _state = MutableStateFlow<RemoteState?>(null)
    val state: StateFlow<RemoteState?> = _state.asStateFlow()

    private val _preview = MutableStateFlow<Bitmap?>(null)
    val preview: StateFlow<Bitmap?> = _preview.asStateFlow()

    private val _messages = MutableSharedFlow<String>(extraBufferCapacity = 8)
    val messages: SharedFlow<String> = _messages

    val tab = MutableStateFlow(Tab.Slides)
    val browse = MutableStateFlow(BibleBrowse())
    val search = MutableStateFlow(BibleSearch())
    // What's typed in the Bible and Songs boxes, kept while switching tabs
    val bibleText = MutableStateFlow("")
    val songText = MutableStateFlow("")

    private val _found = MutableStateFlow<List<Found>>(emptyList())
    val found: StateFlow<List<Found>> = _found.asStateFlow()
    private val _finding = MutableStateFlow(false)
    val finding: StateFlow<Boolean> = _finding.asStateFlow()

    // ---- saved settings ----
    val savedServer: Server?
        get() {
            val host = prefs.getString("host", null) ?: return null
            return Server(host, prefs.getInt("port", 1789), prefs.getString("pin", "") ?: "")
        }
    val serverName: String get() = prefs.getString("name", null) ?: savedServer?.host.orEmpty()

    val volumeKeys = MutableStateFlow(prefs.getBoolean("volumeKeys", true))
    val keepScreenOn = MutableStateFlow(prefs.getBoolean("keepScreenOn", true))
    val showPreview = MutableStateFlow(prefs.getBoolean("showPreview", true))
    fun setVolumeKeys(v: Boolean) { volumeKeys.value = v; prefs.edit().putBoolean("volumeKeys", v).apply() }
    fun setKeepScreenOn(v: Boolean) { keepScreenOn.value = v; prefs.edit().putBoolean("keepScreenOn", v).apply() }
    /** Slides as pictures (as Pillar draws them) or as a text list */
    val slidePictures = MutableStateFlow(prefs.getBoolean("slidePictures", true))
    fun setSlidePictures(v: Boolean) { slidePictures.value = v; prefs.edit().putBoolean("slidePictures", v).apply() }

    // ---- thumbnails (slide and media pictures), kept in memory while connected ----
    private val thumbCache = object : android.util.LruCache<String, Bitmap>(24 * 1024 * 1024) {
        override fun sizeOf(key: String, value: Bitmap) = value.byteCount
    }
    private val thumbGate = kotlinx.coroutines.sync.Semaphore(3)   // don't flood Pillar while scrolling

    fun cachedThumb(key: String): Bitmap? = thumbCache.get(key)

    /** Fetches a picture once; a video's first frame can take a moment, so a miss is retried a few times. */
    suspend fun thumb(key: String, path: String): Bitmap? {
        thumbCache.get(key)?.let { return it }
        for (attempt in 0 until 3) {
            val c = client ?: return null
            val b = try { thumbGate.withPermit { c.image(path) } } catch (e: Exception) { null }
            if (b != null) { thumbCache.put(key, b); return b }
            delay(1500L * (attempt + 1))
        }
        return null
    }

    fun slideThumbKey(cur: CurItem, i: Int, sl: Slide) = "slide|${cur.key}|$i|${sl.label}|${sl.text}|${sl.media}"
    fun slideThumbPath(cur: CurItem, i: Int) = "/api/slide.jpg?key=${java.net.URLEncoder.encode(cur.key, "UTF-8")}&i=$i&w=480"
    fun mediaThumbPath(folder: String, file: String) =
        "/api/media.jpg?folder=${java.net.URLEncoder.encode(folder, "UTF-8")}&file=${java.net.URLEncoder.encode(file, "UTF-8")}&w=400"

    fun setShowPreview(v: Boolean) { showPreview.value = v; prefs.edit().putBoolean("showPreview", v).apply(); if (v) refreshPreviewSoon() else _preview.value = null }

    // ---- connection ----
    private var client: RemoteClient? = null
    private var events: EventSource? = null
    private var wanted = false
    private var retryJob: Job? = null
    private var visible = true
    private var lastLiveKey: String? = null

    init {
        if (prefs.getBoolean("autoConnect", false)) savedServer?.let { connect(it, prefs.getString("name", null)) }
        viewModelScope.launch {
            // Refresh the picture now and then (videos, countdowns, changes made on the computer)
            while (true) {
                delay(3000)
                if (visible && _conn.value == Conn.Connected && showPreview.value) loadPreview()
            }
        }
    }

    fun setVisible(v: Boolean) {
        visible = v
        if (v && wanted && _conn.value != Conn.Connected) reconnectNow()
        if (v) refreshPreviewSoon()
    }

    fun connect(server: Server, name: String? = null) {
        disconnectInternal()
        prefs.edit().putString("host", server.host).putInt("port", server.port).putString("pin", server.pin)
            .putString("name", name ?: server.host).apply()
        wanted = true
        client = RemoteClient(server)
        _conn.value = Conn.Connecting
        open()
    }

    private fun open() {
        val c = client ?: return
        retryJob?.cancel()
        viewModelScope.launch {
            try {
                handleState(c.state())     // checks the address and PIN before streaming
            } catch (e: AuthException) {
                fail(e.message ?: "Wrong PIN"); return@launch
            } catch (e: Exception) {
                if (_conn.value == Conn.Connecting && _state.value == null) fail(niceError(e)) else retry(niceError(e))
                return@launch
            }
            if (!wanted || client !== c) return@launch
            events?.cancel()
            events = c.events(
                onState = { o -> viewModelScope.launch { handleState(o) } },
                onOpen = { viewModelScope.launch { _conn.value = Conn.Connected } },
                onClosed = { t, code ->
                    viewModelScope.launch {
                        if (client !== c || !wanted) return@launch
                        when (code) {
                            401 -> fail("Wrong PIN. The PIN may have changed on the computer.")
                            429 -> fail("Too many wrong PINs. Wait a minute and try again.")
                            else -> retry(if (t != null) niceError(t) else "Pillar closed the connection")
                        }
                    }
                }
            )
        }
    }

    private fun retry(reason: String) {
        if (!wanted) return
        _conn.value = Conn.Reconnecting(reason)
        retryJob?.cancel()
        retryJob = viewModelScope.launch { delay(2500); if (wanted) open() }
    }

    fun reconnectNow() { if (wanted) { retryJob?.cancel(); open() } }

    private fun fail(reason: String) {
        wanted = false
        events?.cancel(); events = null
        _conn.value = Conn.Failed(reason)
    }

    private fun disconnectInternal() {
        thumbCache.evictAll()
        wanted = false
        retryJob?.cancel()
        events?.cancel(); events = null
        client?.close(); client = null
        _state.value = null
        _preview.value = null
        lastLiveKey = null
        browse.value = BibleBrowse()
        search.value = BibleSearch()
    }

    fun disconnect() {
        disconnectInternal()
        prefs.edit().putBoolean("autoConnect", false).apply()
        _conn.value = Conn.Idle
    }

    private fun handleState(o: JSONObject) {
        if (!o.optBoolean("ready", true)) return
        val s = RemoteState.parse(o, SystemClock.elapsedRealtime())
        val prev = _state.value
        _state.value = s
        if (_conn.value != Conn.Connected) {
            _conn.value = Conn.Connected
            // Once per connection: Pillar sends state every half second while a timer runs
            prefs.edit().putBoolean("autoConnect", true).apply()
        }
        // The open Bible changed translation: the browser's verses are stale
        if (prev?.bible?.id != null && prev.bible.id != s.bible?.id) browse.value = BibleBrowse()
        val liveKey = "${s.live.key}|${s.liveIdx}|${s.live.black}|${s.live.hidden}|${s.live.mediaName}|${s.live.label}|${s.audienceOn}"
        if (liveKey != lastLiveKey) { lastLiveKey = liveKey; refreshPreviewSoon() }
    }

    // ---- preview ----
    private var previewJob: Job? = null
    private fun refreshPreviewSoon() {
        if (!showPreview.value) return
        previewJob?.cancel()
        // Wait for the slide transition to finish on the computer
        previewJob = viewModelScope.launch { delay(550); loadPreview(); delay(900); loadPreview() }
    }
    private suspend fun loadPreview() {
        val c = client ?: return
        try { c.preview(640)?.let { _preview.value = it } } catch (_: Exception) {}
    }

    // ---- discovery ----
    fun find() {
        if (_finding.value) return
        _finding.value = true
        viewModelScope.launch {
            try { _found.value = RemoteClient.discover(getApplication()) } catch (_: Exception) { _found.value = emptyList() }
            _finding.value = false
        }
    }

    // ---- commands ----
    fun send(cmd: String, vararg args: Pair<String, Any?>, onOk: ((JSONObject) -> Unit)? = null, onError: ((JSONObject) -> Boolean)? = null) {
        val c = client ?: return
        val body = JSONObject().put("cmd", cmd)
        for ((k, v) in args) body.put(k, v ?: JSONObject.NULL)
        viewModelScope.launch {
            try {
                val r = c.cmd(body)
                if (r.optBoolean("ok")) onOk?.invoke(r)
                else if (onError?.invoke(r) != true) _messages.tryEmit(r.optString("error", "That didn't work"))
            } catch (e: AuthException) {
                fail(e.message ?: "Wrong PIN")
            } catch (e: Exception) {
                _messages.tryEmit("Not sent: ${niceError(e)}")
                retry(niceError(e))
            }
        }
    }

    fun next() = send("next")
    fun prev() = send("prev")
    fun goSlide(i: Int) = send("slide", "i" to i)

    fun openItem(i: Int, live: Boolean) = send("item", "i" to i, "live" to live, onOk = { tab.value = Tab.Slides })
    fun openSong(id: String, live: Boolean) = send("song", "id" to id, "live" to live, onOk = { tab.value = Tab.Slides })
    fun openPres(id: String, live: Boolean) = send("pres", "id" to id, "live" to live, onOk = { tab.value = Tab.Slides })

    /** A reference goes live straight away; anything else is a word search. */
    fun bibleGo(q: String) {
        val query = q.trim()
        if (query.isEmpty()) return
        search.value = search.value.copy(query = query, busy = true)
        send("bibleRef", "q" to query,
            onOk = {
                search.value = BibleSearch(query = query)
                tab.value = Tab.Slides
                _messages.tryEmit("Live: ${it.optString("label")}")
            },
            onError = { r ->
                if (r.optString("code") == "notRef") { bibleSearch(query); true }
                else { search.value = search.value.copy(busy = false); false }
            })
    }

    private fun bibleSearch(q: String) {
        send("bibleSearch", "q" to q, "limit" to 150,
            onOk = { r ->
                val hits = r.optJSONArray("results").objects { VerseHit(it.optInt("book"), it.optInt("chapter"), it.optInt("verse"), it.str("ref"), it.str("text")) }
                search.value = BibleSearch(query = q, results = hits, total = r.optInt("total"), busy = false, shown = true)
            },
            onError = { search.value = search.value.copy(busy = false); false })
    }
    fun clearSearch() { search.value = BibleSearch() }

    fun browseBook(book: Int?) { browse.value = BibleBrowse(book = book) }
    fun browseChapter(book: Int, chapter: Int) {
        browse.value = BibleBrowse(book = book, chapter = chapter, loading = true)
        send("chapter", "book" to book, "chapter" to chapter,
            onOk = { r -> if (browse.value.book == book && browse.value.chapter == chapter) browse.value = browse.value.copy(verses = r.optJSONArray("verses").strings(), loading = false) },
            onError = { browse.value = browse.value.copy(loading = false); false })
    }
    fun verseLive(book: Int, chapter: Int, verse: Int) = send("verse", "book" to book, "chapter" to chapter, "verse" to verse)

    override fun onCleared() {
        events?.cancel()
        client?.close()
    }

    private fun niceError(t: Throwable): String = when (t) {
        is java.net.ConnectException -> "Can't reach Pillar. Is Remote turned on, and is the phone on the same Wi-Fi?"
        is java.net.SocketTimeoutException -> "Pillar isn't answering"
        is java.net.UnknownHostException -> "Unknown address"
        is java.net.NoRouteToHostException -> "No route to the computer. Check the Wi-Fi network."
        else -> t.message ?: t.javaClass.simpleName
    }
}
