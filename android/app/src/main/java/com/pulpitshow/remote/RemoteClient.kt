package com.pulpitshow.remote

import android.content.Context
import android.graphics.Bitmap
import android.graphics.BitmapFactory
import android.net.ConnectivityManager
import android.net.wifi.WifiManager
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.withContext
import okhttp3.MediaType.Companion.toMediaType
import okhttp3.OkHttpClient
import okhttp3.Request
import okhttp3.RequestBody.Companion.toRequestBody
import okhttp3.Response
import okhttp3.sse.EventSource
import okhttp3.sse.EventSourceListener
import okhttp3.sse.EventSources
import org.json.JSONObject
import java.io.IOException
import java.net.DatagramPacket
import java.net.DatagramSocket
import java.net.Inet4Address
import java.net.InetAddress
import java.net.SocketTimeoutException
import java.util.concurrent.TimeUnit

data class Server(val host: String, val port: Int, val pin: String)
data class Found(val name: String, val host: String, val port: Int)

class AuthException(msg: String) : IOException(msg)

/** Talks to the Pillar remote server (desktop src/remote.js). */
class RemoteClient(val server: Server) {
    private val base = "http://${hostForUrl(server.host)}:${server.port}"

    private val http = OkHttpClient.Builder()
        .connectTimeout(4, TimeUnit.SECONDS)
        .readTimeout(12, TimeUnit.SECONDS)
        .writeTimeout(6, TimeUnit.SECONDS)
        .retryOnConnectionFailure(true)
        .build()

    // Server-Sent Events stay open, with a ping every 15 s, so allow longer between bytes.
    private val sseHttp = http.newBuilder().readTimeout(40, TimeUnit.SECONDS).build()

    private fun req(path: String) = Request.Builder().url(base + path).header("X-PIN", server.pin)

    private fun checkAuth(r: Response) {
        if (r.code == 401) throw AuthException("Wrong PIN")
        if (r.code == 429) throw AuthException("Too many wrong PINs. Wait a minute and try again.")
    }

    /** Runs a command. Returns the JSON reply; ok=false replies come back as-is with an "error". */
    suspend fun cmd(body: JSONObject): JSONObject = withContext(Dispatchers.IO) {
        val r = http.newCall(req("/api/cmd").post(body.toString().toRequestBody(JSON)).build()).execute()
        r.use {
            checkAuth(it)
            val text = it.body?.string().orEmpty()
            try { JSONObject(text) } catch (e: Exception) { JSONObject().put("ok", false).put("error", "HTTP ${it.code}") }
        }
    }

    suspend fun state(): JSONObject = withContext(Dispatchers.IO) {
        http.newCall(req("/api/state").build()).execute().use {
            checkAuth(it)
            if (!it.isSuccessful) throw IOException("HTTP ${it.code}")
            JSONObject(it.body?.string().orEmpty())
        }
    }

    suspend fun preview(width: Int): Bitmap? = withContext(Dispatchers.IO) {
        http.newCall(req("/api/preview.jpg?w=$width").build()).execute().use {
            if (it.code != 200) return@use null
            val bytes = it.body?.bytes() ?: return@use null
            BitmapFactory.decodeByteArray(bytes, 0, bytes.size)
        }
    }

    /** A picture from Pillar (slide or media thumbnail); null if there isn't one (yet). */
    suspend fun image(pathAndQuery: String): Bitmap? = withContext(Dispatchers.IO) {
        http.newCall(req(pathAndQuery).build()).execute().use {
            if (it.code != 200) return@use null
            val bytes = it.body?.bytes() ?: return@use null
            BitmapFactory.decodeByteArray(bytes, 0, bytes.size)
        }
    }

    fun events(onState: (JSONObject) -> Unit, onOpen: () -> Unit, onClosed: (Throwable?, Int?) -> Unit): EventSource {
        val listener = object : EventSourceListener() {
            override fun onOpen(eventSource: EventSource, response: Response) = onOpen()
            override fun onEvent(eventSource: EventSource, id: String?, type: String?, data: String) {
                if (type == "state") try { onState(JSONObject(data)) } catch (_: Exception) {}
            }
            override fun onClosed(eventSource: EventSource) = onClosed(null, null)
            override fun onFailure(eventSource: EventSource, t: Throwable?, response: Response?) {
                val code = response?.code
                response?.close()
                onClosed(t, code)
            }
        }
        return EventSources.createFactory(sseHttp).newEventSource(req("/api/events").header("Accept", "text/event-stream").build(), listener)
    }

    fun close() {
        http.dispatcher.executorService.shutdown()
        http.connectionPool.evictAll()
    }

    companion object {
        private val JSON = "application/json; charset=utf-8".toMediaType()
        const val DISCOVERY_PORT = 1790
        private const val DISCOVER_MSG = "PULPITSHOW_DISCOVER"

        private fun hostForUrl(h: String) = if (h.contains(':') && !h.startsWith("[")) "[$h]" else h

        /** Asks every computer on the Wi-Fi network running Pillar (with Remote on) to answer. */
        suspend fun discover(context: Context, timeoutMs: Long = 1800): List<Found> = withContext(Dispatchers.IO) {
            val wifi = context.applicationContext.getSystemService(Context.WIFI_SERVICE) as? WifiManager
            val lock = wifi?.createMulticastLock("pulpitshow-discovery")?.apply { setReferenceCounted(false); acquire() }
            val found = LinkedHashMap<String, Found>()
            try {
                DatagramSocket().use { sock ->
                    sock.broadcast = true
                    sock.soTimeout = 250
                    val msg = DISCOVER_MSG.toByteArray()
                    val targets = broadcastAddresses(context) + InetAddress.getByName("255.255.255.255")
                    val deadline = System.currentTimeMillis() + timeoutMs
                    var nextSend = 0L
                    val buf = ByteArray(2048)
                    while (System.currentTimeMillis() < deadline) {
                        if (System.currentTimeMillis() >= nextSend) {
                            for (t in targets) try { sock.send(DatagramPacket(msg, msg.size, t, DISCOVERY_PORT)) } catch (_: IOException) {}
                            nextSend = System.currentTimeMillis() + 600
                        }
                        try {
                            val p = DatagramPacket(buf, buf.size)
                            sock.receive(p)
                            val o = JSONObject(String(p.data, 0, p.length))
                            if (o.optString("app") != "Pillar") continue
                            val host = p.address.hostAddress ?: continue
                            val port = o.optInt("port", 1789)
                            found["$host:$port"] = Found(o.optString("name", host), host, port)
                        } catch (_: SocketTimeoutException) {
                        } catch (_: Exception) {
                        }
                    }
                }
            } finally {
                lock?.release()
            }
            found.values.toList()
        }

        private fun broadcastAddresses(context: Context): List<InetAddress> {
            val cm = context.getSystemService(Context.CONNECTIVITY_SERVICE) as? ConnectivityManager ?: return emptyList()
            val out = ArrayList<InetAddress>()
            for (n in cm.allNetworks) {
                val lp = cm.getLinkProperties(n) ?: continue
                for (la in lp.linkAddresses) {
                    val a = la.address as? Inet4Address ?: continue
                    if (a.isLoopbackAddress) continue
                    val prefix = la.prefixLength
                    if (prefix !in 8..30) continue
                    val ip = a.address.fold(0) { acc, b -> (acc shl 8) or (b.toInt() and 0xff) }
                    val mask = -1 shl (32 - prefix)
                    val bc = ip or mask.inv()
                    out.add(InetAddress.getByAddress(byteArrayOf((bc ushr 24).toByte(), (bc ushr 16).toByte(), (bc ushr 8).toByte(), bc.toByte())))
                }
            }
            return out
        }
    }
}
