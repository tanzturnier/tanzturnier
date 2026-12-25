package de.tanzturnier.digi

import android.annotation.SuppressLint
import android.content.Context
import android.webkit.WebView
import android.webkit.WebViewClient
import java.io.File
import org.json.JSONArray
import org.json.JSONTokener

/**
 * Bis Fassung 1 zeigte die App die Webseite des Turnierrechners; Wertungen lagen in deren Speicher.
 * Was dort noch nicht übertragen war, zieht beim ersten Öffnen desselben Rechners einmal um. Gegenstück: mobil/ios/Digi/Altbestand.swift.
 */
object Altbestand {
    private const val WARTEN_MS = 20_000L // alte Geräte brauchen für den ersten Start der WebView über 5 s; danach beginnt die Wertung ohne den Altbestand

    /** Nur Ungesendetes; was die Dateiablage schon kennt, bleibt. Dazu die Sitzung, damit keine neue PIN nötig ist. */
    fun uebernimm(alt: Map<String, String>, ablage: Ablage, rechner: String): Int {
        var n = 0
        for ((k, text) in alt) {
            val teile = k.split(":")
            if (teile.size != 3 || teile[0] != "tz-digi-bogen") continue
            val b = jsonKarte(text) ?: continue
            val zu = karte(b["runde"]) ?: continue
            val kennung = zu["veranstaltung"] as? String ?: continue // ohne Veranstaltung nicht zuzuordnen: Startnummern beginnen überall bei 1
            val bogen = Bogen.lies(b)
            if (!bogen.offen) continue
            bogen.turnierId = zahl(zu["turnierId"]) ?: continue
            bogen.runde = zahl(zu["runde"]) ?: continue
            bogen.tanz = zahl(zu["tanz"])
            bogen.abdruck = abdruck(wort(zu["abdruck"])) ?: continue
            val ort = "$rechner/${teile[1]}/bogen/$kennung/${teile[2]}"
            if (ablage.lies(ort) == null && ablage.schreib(ort, bogen.alsJson())) n++
        }
        val wr = alt["tz-digi-wr"]?.let { jsonKarte(it) }
        fun wert(k: String) = alt[k]?.let { try { JSONTokener(it).nextValue() as? String } catch (e: org.json.JSONException) { null } }
        val sitzung = wert("tz-digi-sitzung")
        if (wr != null && sitzung != null && ablage.lies("$rechner/sitzung") == null)
            ablage.schreib("$rechner/sitzung", mapOf("sitzung" to sitzung, "wr" to wr, "aktiv" to wert("tz-digi-aktiv")))
        return n
    }
    /** Die Webseite beschrieb die Runde als JSON-Feld [art, startnummern, tänze]. */
    private fun abdruck(alt: String): String? = try {
        fun feld(a: JSONArray) = (0 until a.length()).joinToString(",") { a.get(it).toString() }
        JSONArray(alt).let { "${it.getString(0)}|${feld(it.getJSONArray(1))}|${feld(it.getJSONArray(2))}" }
    } catch (e: org.json.JSONException) { null }

    /** Liest den Speicher der Webseite unter [ursprung], ohne sie zu laden, und ruft danach in jedem Fall [weiter]. */
    @SuppressLint("SetJavaScriptEnabled") // läuft nur über die eigene leere Seite
    fun hole(k: Context, ursprung: String, ablage: Ablage, rechner: String, weiter: () -> Unit) {
        val marke = "$rechner/altbestand"
        if (!File(k.dataDir, "app_webview").exists() || ablage.lies(marke) != null) return weiter()
        val web = try { WebView(k) } catch (e: RuntimeException) { return weiter() } // Android-System-WebView fehlt oder wird gerade aktualisiert
        var fertig = false
        fun ende() { if (!fertig) { fertig = true; web.destroy(); weiter() } }
        web.settings.javaScriptEnabled = true
        web.settings.domStorageEnabled = true
        web.settings.blockNetworkLoads = true
        web.webViewClient = object : WebViewClient() {
            override fun onPageFinished(v: WebView, url: String?) = v.evaluateJavascript("(function(){var o={};for(var i=0;i<localStorage.length;i++){var k=localStorage.key(i);o[k]=localStorage.getItem(k)}return o})()") { r ->
                if (fertig) return@evaluateJavascript
                jsonKarte(r)?.let { alt ->
                    uebernimm(alt.mapNotNull { (n, x) -> (x as? String)?.let { n to it } }.toMap(), ablage, rechner)
                    ablage.schreib(marke, mapOf("erledigt" to true))
                }
                ende()
            }
        }
        android.os.Handler(android.os.Looper.getMainLooper()).postDelayed({ ende() }, WARTEN_MS) // View.postDelayed läuft erst nach dem Einhängen
        web.loadDataWithBaseURL("$ursprung/", "<!doctype html><title></title>", "text/html", "utf-8", null)
    }
}
