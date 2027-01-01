package de.tanzturnier.digi

import android.annotation.SuppressLint
import android.content.Context
import android.net.ConnectivityManager
import android.net.LinkProperties
import android.net.Network
import android.net.NetworkCapabilities
import android.net.NetworkRequest
import android.net.nsd.NsdManager
import android.net.nsd.NsdServiceInfo
import android.net.wifi.WifiManager
import android.os.Handler
import okhttp3.Call
import okhttp3.Callback
import okhttp3.MediaType.Companion.toMediaType
import okhttp3.OkHttpClient
import okhttp3.Request
import okhttp3.RequestBody.Companion.toRequestBody
import okhttp3.Response
import okhttp3.WebSocket
import okhttp3.WebSocketListener
import org.json.JSONObject
import java.io.IOException
import java.net.Inet4Address
import java.net.InetSocketAddress
import java.security.cert.CertificateException
import java.security.cert.X509Certificate
import java.util.concurrent.TimeUnit
import javax.net.ssl.SSLContext
import javax.net.ssl.SSLSocket
import javax.net.ssl.X509TrustManager

private const val DIENST = "_tanzdigi._tcp."

/** WLAN, Suche und WebSocket-Verbindungen. Alle Meldungen kommen über [takt] auf dem Hauptthread an. */
class Netz(kontext: Context, private val takt: Handler, private val e: Ereignisse) {
    interface Ereignisse {
        fun gefunden(r: Rechner)
        fun verschwunden(r: Rechner)
        fun offen(r: Rechner)
        fun getrennt(r: Rechner)
        fun nachricht(r: Rechner, n: Nachricht)
    }

    private val app = kontext.applicationContext
    private val cm = app.getSystemService(Context.CONNECTIVITY_SERVICE) as ConnectivityManager
    private val wlan = app.getSystemService(Context.WIFI_SERVICE) as WifiManager
    private val nsd = app.getSystemService(Context.NSD_SERVICE) as? NsdManager
    private val mehrfach = wlan.createMulticastLock("digi").apply { setReferenceCounted(false) }

    // --- WLAN --------------------------------------------------------------------------
    var ip = ""; private set
    private var netz: Network? = null

    private val netzwaechter = object : ConnectivityManager.NetworkCallback() {
        // Hallen-WLANs haben oft kein Internet; ohne feste Wahl schickte Android alles über das Mobilfunknetz.
        override fun onAvailable(n: Network) { takt.post { netz = n; cm.bindProcessToNetwork(n); sucheNeu() } }
        override fun onLinkPropertiesChanged(n: Network, l: LinkProperties) {
            val a = l.linkAddresses.map { it.address }.firstOrNull { it is Inet4Address }?.hostAddress.orEmpty()
            takt.post { ip = a }
        }
        override fun onLost(n: Network) { takt.post { if (netz == n) { netz = null; ip = ""; cm.bindProcessToNetwork(null) } } }
    }

    @Suppress("DEPRECATION") // der Nachfolger meldet die Stärke nur über den Netzwächter und nur mit Standortfreigabe den Namen
    fun wlanStand(): Pair<String, Int> {
        val i = wlan.connectionInfo
        if (netz == null || i == null) return "" to -1
        val name = i.ssid.orEmpty().removeSurrounding("\"").takeIf { it != WifiManager.UNKNOWN_SSID && it != "0x" }.orEmpty()
        return name to signalProzent(i.rssi)
    }

    fun starte() {
        cm.registerNetworkCallback(
            NetworkRequest.Builder().addTransportType(NetworkCapabilities.TRANSPORT_WIFI)
                .removeCapability(NetworkCapabilities.NET_CAPABILITY_INTERNET).build(), netzwaechter,
        )
        mehrfach.acquire()
        sucheNeu()
    }

    fun stoppe() {
        cm.unregisterNetworkCallback(netzwaechter)
        cm.bindProcessToNetwork(null)
        beendeSuche()
        if (mehrfach.isHeld) mehrfach.release()
        sockets.values.forEach { it.cancel() }
        sockets.clear()
    }

    // --- Suche ---------------------------------------------------------------------------
    private var suche: NsdManager.DiscoveryListener? = null
    private val namen = HashMap<String, Rechner>()
    private val warten = ArrayDeque<NsdServiceInfo>()
    private var loestAuf = false

    /** Von vorn suchen: bei neuem WLAN und wenn lange nichts zu finden war. */
    fun sucheNeu() {
        beendeSuche()
        val s = object : NsdManager.DiscoveryListener {
            override fun onDiscoveryStarted(t: String) {}
            override fun onDiscoveryStopped(t: String) {}
            override fun onStartDiscoveryFailed(t: String, code: Int) { takt.post { if (suche === this) suche = null } }
            override fun onStopDiscoveryFailed(t: String, code: Int) {}
            override fun onServiceFound(i: NsdServiceInfo) { takt.post { if (suche === this) { warten += i; loeseAuf() } } }
            override fun onServiceLost(i: NsdServiceInfo) {
                takt.post { if (suche === this) namen.remove(i.serviceName)?.let { e.verschwunden(it) } }
            }
        }
        suche = s
        try { nsd?.discoverServices(DIENST, NsdManager.PROTOCOL_DNS_SD, s) } catch (x: RuntimeException) { suche = null }
    }

    private fun beendeSuche() {
        warten.clear()
        suche?.let { try { nsd?.stopServiceDiscovery(it) } catch (x: IllegalArgumentException) { /* nie angelaufen */ } }
        suche = null
    }

    /** Android löst vor Fassung 14 nur einen Dienst gleichzeitig auf. */
    @Suppress("DEPRECATION")
    private fun loeseAuf() {
        if (loestAuf) return
        val i = warten.removeFirstOrNull() ?: return
        loestAuf = true
        nsd?.resolveService(i, object : NsdManager.ResolveListener {
            override fun onResolveFailed(x: NsdServiceInfo, code: Int) { takt.post { loestAuf = false; loeseAuf() } }
            override fun onServiceResolved(x: NsdServiceInfo) {
                fun feld(n: String) = x.attributes[n]?.toString(Charsets.UTF_8).orEmpty()
                val r = Rechner.lies(feld("k"), feld("p").toIntOrNull() ?: 0, feld("a"))
                takt.post {
                    loestAuf = false
                    if (r != null) { namen[i.serviceName] = r; e.gefunden(r) }
                    loeseAuf()
                }
            }
        })
    }

    // --- Verbindungen -----------------------------------------------------------------------
    private val kunde = OkHttpClient.Builder().connectTimeout(4, TimeUnit.SECONDS).build()
    private val sockets = HashMap<Rechner, WebSocket>()

    fun verbinde(r: Rechner) {
        lateinit var s: WebSocket
        fun wenn(w: WebSocket, tu: () -> Unit) { takt.post { if (sockets[r] === w) tu() } }
        s = kunde(r).newWebSocket(
            Request.Builder().url("wss://${r.adresse}:${r.p + 1}/").build(),
            object : WebSocketListener() {
                override fun onOpen(w: WebSocket, a: Response) = wenn(w) { e.offen(r) }
                override fun onMessage(w: WebSocket, text: String) {
                    val n = jsonKarte(text) ?: return
                    wenn(w) { e.nachricht(r, n) }
                }
                private fun ende(w: WebSocket) = wenn(w) { sockets.remove(r); e.getrennt(r) }
                override fun onClosing(w: WebSocket, code: Int, grund: String) { w.close(1000, null); ende(w) }
                override fun onFailure(w: WebSocket, f: Throwable, a: Response?) = ende(w)
            },
        )
        sockets[r] = s // vor jeder Meldung: die kommen über [takt]
    }

    fun trenne(r: Rechner) {
        val s = sockets.remove(r) ?: return
        s.close(1000, null) // schickt noch ab, was davor kam
        takt.postDelayed({ s.cancel() }, 1_000)
    }

    fun sende(r: Rechner, n: Nachricht) { sockets[r]?.send(JSONObject(n).toString()) }

    /** Notlösung ohne Suche: Fingerabdruck bei der ersten Verbindung übernehmen; null = nichts erreichbar. */
    fun frage(a: Adresse, fertig: (Rechner?) -> Unit) = Thread {
        val r = try {
            val alles = Fingerabdruck(null)
            val tls = SSLContext.getInstance("TLS").apply { init(null, arrayOf(alles), null) }
            (tls.socketFactory.createSocket() as SSLSocket).use { s ->
                s.connect(InetSocketAddress(a.host, a.port), 4_000)
                s.soTimeout = 4_000
                s.startHandshake()
                Rechner.lies(sha256(s.session.peerCertificates[0].encoded), a.port, a.host)
            }
        } catch (x: Exception) { null }
        takt.post { fertig(r) }
    }.start()

    // --- Anfragen an die Schnittstelle der digitalen Wertung --------------------------------------
    fun anfrage(r: Rechner, methode: String, pfad: String, koerper: Nachricht?, sitzung: String?, fertig: (Antwort) -> Unit) {
        val a = Request.Builder().url("${r.ursprung}/api/digi/v$SCHNITTSTELLE/$pfad")
        if (sitzung != null) a.header("Authorization", "Bearer $sitzung")
        a.method(methode, if (methode == "GET") null else JSONObject(koerper.orEmpty()).toString().toRequestBody("application/json".toMediaType()))
        // Umleitungen führen nur zu fremden Seiten, etwa der Anmeldung eines Gast-WLANs.
        kunde(r).newBuilder().followRedirects(false).callTimeout(6, TimeUnit.SECONDS).build().newCall(a.build()).enqueue(object : Callback {
            private fun melde(x: Antwort) { takt.post { fertig(x) } }
            override fun onFailure(c: Call, e: IOException) = melde(Antwort(0, fremd = generateSequence<Throwable>(e) { it.cause }.any { it is FremderRechner }))
            override fun onResponse(c: Call, a: Response) = melde(
                try { a.use { Antwort(it.code, jsonKarte(it.body?.string().orEmpty()).orEmpty()) } } catch (e: IOException) { Antwort(0) },
            )
        })
    }

    /** Rohe Antwort für das Update der App; Status 0 = keine. */
    fun hole(r: Rechner, pfad: String, fertig: (Int, ByteArray) -> Unit) {
        val a = Request.Builder().url("${r.ursprung}/api/digi/v$SCHNITTSTELLE/$pfad").build()
        kunde(r).newBuilder().followRedirects(false).callTimeout(20, TimeUnit.SECONDS).build().newCall(a).enqueue(object : Callback {
            private fun melde(status: Int, inhalt: ByteArray) { takt.post { fertig(status, inhalt) } }
            override fun onFailure(c: Call, e: IOException) = melde(0, ByteArray(0))
            override fun onResponse(c: Call, a: Response) {
                // Nie mehr als ein Stück in den Speicher, gleich was die Gegenstelle schickt.
                val (status, inhalt) = try {
                    a.use { x -> x.body.source().let { q -> q.request(Updateholer.STUECK + 1); x.code to q.buffer.readByteArray(minOf(q.buffer.size, Updateholer.STUECK + 1)) } }
                } catch (e: IOException) { 0 to ByteArray(0) }
                melde(status, inhalt)
            }
        })
    }

    /** Ein Client je Fingerabdruck: hält die Verbindung offen, statt für jeden Tipp neu zu verschlüsseln. */
    private val kunden = HashMap<String, OkHttpClient>()
    private fun kunde(r: Rechner) = kunden.getOrPut(r.k) {
        val pruefer = Fingerabdruck(r.k)
        val tls = SSLContext.getInstance("TLS").apply { init(null, arrayOf(pruefer), null) }
        kunde.newBuilder().sslSocketFactory(tls.socketFactory, pruefer)
            .hostnameVerifier { _, _ -> true } // der Fingerabdruck sagt mehr als der Name im selbst ausgestellten Zertifikat
            .build()
    }
}

private class FremderRechner : CertificateException("fremder Rechner")

/** Kein Zertifikat des Turnierrechners ist öffentlich beglaubigt; es zählt allein der Fingerabdruck. null nur beim ersten Kontakt von Hand. */
@SuppressLint("CustomX509TrustManager")
private class Fingerabdruck(private val k: String?) : X509TrustManager {
    override fun checkClientTrusted(kette: Array<X509Certificate>, art: String) = throw CertificateException()
    override fun checkServerTrusted(kette: Array<X509Certificate>, art: String) {
        if (kette.isEmpty() || (k != null && sha256(kette[0].encoded) != k)) throw FremderRechner()
    }
    override fun getAcceptedIssuers(): Array<X509Certificate> = emptyArray()
}
