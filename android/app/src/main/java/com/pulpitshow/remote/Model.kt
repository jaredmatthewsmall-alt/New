package com.pulpitshow.remote

import org.json.JSONArray
import org.json.JSONObject

// What Pillar sends in /api/state and the "state" event (see desktop src/remote-control.js).

data class LiveInfo(val key: String?, val label: String, val black: Boolean, val hidden: Boolean, val mediaName: String?, val mediaIsLogo: Boolean, val mediaType: String?)
data class CurItem(val key: String, val kind: String, val title: String, val sub: String)
/** One slide. [group] is the group the slide is in (carried from the last label), [color] its ARGB caption
 *  colour, and [tag] a slide label such as "Repeat" — sent by Pillar 1.2+, worked out here for older versions. */
data class Slide(
    val label: String, val text: String, val notes: String, val media: String?,
    val group: String? = null, val color: Long? = null, val tag: String? = null,
)

/** "#rrggbb" -> opaque ARGB, or null. */
fun parseHexColor(hex: String?): Long? {
    val h = hex?.trim()?.removePrefix("#") ?: return null
    if (h.length != 6) return null
    return h.toLongOrNull(16)?.let { 0xFF000000L or it }
}

/** Pillar's default caption colours, for versions that don't send one. */
fun defaultGroupColor(label: String): Long? {
    val l = label.lowercase()
    return when {
        Regex("pre-?chorus").containsMatchIn(l) -> 0xFFC0661C
        "chorus" in l -> 0xFFB3302A
        "bridge" in l -> 0xFF7440B0
        "verse" in l || Regex("^\\d+$").matches(l) -> 0xFF2A5CB4
        Regex("intro|outro|ending|tag").containsMatchIn(l) -> 0xFF24806A
        else -> null
    }
}

/** Fills in group and colour for each slide when the server didn't send them. */
fun withGroups(slides: List<Slide>): List<Slide> {
    var group: String? = null
    var color: Long? = null
    return slides.map { sl ->
        if (sl.label.isNotBlank()) { group = sl.label; color = defaultGroupColor(sl.label) }
        sl.copy(group = sl.group ?: group, color = sl.color ?: if (sl.group == null) color else null)
    }
}
data class Playlist(val id: String, val name: String, val count: Int)
data class PlaylistItem(val id: String, val title: String, val type: String)
data class Song(val id: String, val title: String, val author: String)
data class Presentation(val id: String, val title: String, val lib: String)
data class MediaFile(val id: String, val name: String, val type: String)
data class MediaFolder(val id: String, val name: String, val mode: String, val files: List<MediaFile>)
data class BibleInfo(val id: String, val name: String)
data class Book(val name: String, val chapters: Int)
data class Bible(val id: String, val name: String, val books: List<Book>)
data class Timer(val id: String, val name: String, val mode: String, val running: Boolean, val duration: Int, val target: String, val overrun: Boolean, val value: Int)
data class StageMessage(val text: String, val on: Boolean, val flash: Boolean)
data class Macro(val id: String, val name: String, val color: String)
data class StageScreen(val id: String, val name: String, val layout: String)

data class RemoteState(
    val audienceOn: Boolean,
    val stageOn: Boolean,
    val live: LiveInfo,
    val cur: CurItem?,
    val slides: List<Slide>,
    val liveIdx: Int,
    val playlists: List<Playlist>,
    val plId: String,
    val items: List<PlaylistItem>,
    val itemIdx: Int,
    val songs: List<Song>,
    val presentations: List<Presentation> = emptyList(),
    /** Pillar can send pictures of slides and media files (1.2.1+) */
    val thumbs: Boolean = false,
    val media: List<MediaFolder>,
    val bibles: List<BibleInfo>,
    val bible: Bible?,
    val timers: List<Timer>,
    val stageTimerId: String?,
    val message: StageMessage,
    val macros: List<Macro>,
    val stage: List<StageScreen>,
    val layouts: List<Pair<String, String>>,
    /** When this phone received the state (elapsedRealtime ms), for ticking timers. */
    val receivedAt: Long
) {
    companion object {
        fun parse(o: JSONObject, receivedAt: Long): RemoteState {
            val scr = o.optJSONObject("screens") ?: JSONObject()
            val lv = o.optJSONObject("live") ?: JSONObject()
            val md = lv.optJSONObject("media")
            val values = o.optJSONObject("timerValues") ?: JSONObject()
            val b = o.optJSONObject("bible")
            val msg = o.optJSONObject("message") ?: JSONObject()
            val lay = o.optJSONObject("layouts") ?: JSONObject()
            return RemoteState(
                audienceOn = scr.optBoolean("audience"),
                stageOn = scr.optBoolean("stage"),
                live = LiveInfo(
                    key = lv.optStringOrNull("key"), label = lv.str("label"), black = lv.optBoolean("black"), hidden = lv.optBoolean("hidden"),
                    mediaName = md?.str("name"), mediaIsLogo = md?.optBoolean("logo") ?: false, mediaType = md?.str("type")
                ),
                cur = o.optJSONObject("cur")?.let { CurItem(it.str("key"), it.str("kind"), it.str("title"), it.str("sub")) },
                slides = withGroups(o.optJSONArray("slides").objects {
                    Slide(it.str("label"), it.str("text"), it.str("notes"), it.optStringOrNull("media"),
                        it.optStringOrNull("group"), parseHexColor(it.optStringOrNull("color")), it.optStringOrNull("tag"))
                }),
                liveIdx = o.optInt("liveIdx", -1),
                playlists = o.optJSONArray("playlists").objects { Playlist(it.str("id"), it.str("name"), it.optInt("count")) },
                plId = o.str("plId"),
                items = o.optJSONArray("items").objects { PlaylistItem(it.str("id"), it.str("title"), it.str("type")) },
                itemIdx = o.optInt("itemIdx", -1),
                songs = o.optJSONArray("songs").objects { Song(it.str("id"), it.str("title"), it.str("author")) },
                presentations = o.optJSONArray("presentations").objects { Presentation(it.str("id"), it.str("title"), it.str("lib")) },
                thumbs = o.optBoolean("thumbs"),
                media = o.optJSONArray("media").objects { f ->
                    MediaFolder(f.str("id"), f.str("name"), f.str("mode"), f.optJSONArray("files").objects { MediaFile(it.str("id"), it.str("name"), it.str("type")) })
                },
                bibles = o.optJSONArray("bibles").objects { BibleInfo(it.str("id"), it.str("name")) },
                bible = b?.let { Bible(it.str("id"), it.str("name"), it.optJSONArray("books").objects { k -> Book(k.str("name"), k.optInt("chapters")) }) },
                timers = o.optJSONArray("timers").objects {
                    Timer(
                        it.str("id"), it.str("name"), it.str("mode"), it.optBoolean("running"), it.optInt("duration"),
                        it.str("target"), it.optBoolean("overrun", true), values.optInt(it.str("id"), 0)
                    )
                },
                stageTimerId = o.optStringOrNull("stageTimerId"),
                message = StageMessage(msg.str("text"), msg.optBoolean("on"), msg.optBoolean("flash")),
                macros = o.optJSONArray("macros").objects { Macro(it.str("id"), it.str("name"), it.str("color")) },
                stage = o.optJSONArray("stage").objects { StageScreen(it.str("id"), it.str("name"), it.str("layout")) },
                layouts = lay.keys().asSequence().map { it to lay.optString(it) }.toList(),
                receivedAt = receivedAt
            )
        }
    }
}

/** A timer's value now, counting on from the value Pillar sent. */
fun Timer.valueAt(receivedAt: Long, now: Long): Int {
    val elapsed = ((now - receivedAt) / 1000).toInt()
    val v = when {
        mode == "totime" -> value - elapsed
        !running -> value
        mode == "countup" -> value + elapsed
        else -> value - elapsed
    }
    return if (!overrun && mode != "countup") maxOf(0, v) else v
}

fun formatTime(sec: Int): String {
    val neg = sec < 0
    val s = kotlin.math.abs(sec)
    val h = s / 3600; val m = s % 3600 / 60; val r = s % 60
    val body = if (h > 0) "%d:%02d:%02d".format(h, m, r) else "%d:%02d".format(m, r)
    return (if (neg) "−" else "") + body
}

data class VerseHit(val book: Int, val chapter: Int, val verse: Int, val ref: String, val text: String)

// ---- JSON helpers ----
internal fun JSONObject.str(key: String): String = if (isNull(key)) "" else optString(key, "")
internal fun JSONObject.optStringOrNull(key: String): String? = if (!has(key) || isNull(key)) null else optString(key)
internal fun <T> JSONArray?.objects(fn: (JSONObject) -> T): List<T> {
    if (this == null) return emptyList()
    val out = ArrayList<T>(length())
    for (i in 0 until length()) optJSONObject(i)?.let { out.add(fn(it)) }
    return out
}
internal fun JSONArray?.strings(): List<String> {
    if (this == null) return emptyList()
    return (0 until length()).map { optString(it) }
}
