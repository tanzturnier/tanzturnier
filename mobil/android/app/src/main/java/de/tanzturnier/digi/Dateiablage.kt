package de.tanzturnier.digi

import android.util.AtomicFile
import org.json.JSONArray
import org.json.JSONException
import org.json.JSONObject
import java.io.File
import java.io.IOException
import java.net.URLDecoder
import java.net.URLEncoder

/** Eine Datei je Eintrag, atomar geschrieben und auf den Speicher gezwungen: Absturz oder leerer Akku kosten höchstens den letzten Tipp. */
class Dateiablage(private val wurzel: File) : Ablage {
    // „_“ davor: Leere Namen und „..“ bleiben so gewöhnliche Dateinamen.
    private fun pfad(name: String) = name.split("/").joinToString("/") { "_" + URLEncoder.encode(it, "UTF-8") }
    private fun datei(name: String) = AtomicFile(File(wurzel, pfad(name) + ENDE))

    override fun lies(name: String): Nachricht? = try { jsonKarte(datei(name).readFully().toString(Charsets.UTF_8)) } catch (e: IOException) { null }

    override fun schreib(name: String, inhalt: Nachricht): Boolean {
        val d = datei(name)
        d.baseFile.parentFile?.mkdirs()
        val s = try { d.startWrite() } catch (e: IOException) { return false }
        return try {
            s.write(JSONObject(inhalt).toString().toByteArray())
            d.finishWrite(s)
            true
        } catch (e: IOException) { d.failWrite(s); false }
    }

    override fun weg(name: String) = datei(name).delete()

    override fun namen(praefix: String): List<String> = File(wurzel, pfad(praefix.removeSuffix("/"))).list().orEmpty()
        .filter { it.endsWith(ENDE) }.sorted().map { praefix + URLDecoder.decode(it.removeSuffix(ENDE).drop(1), "UTF-8") }

    /** Liegt noch eine Wertung hier, die kein Turnierrechner hat? */
    fun hatUngesendetes() = wurzel.walk().any { d ->
        d.isFile && d.name.endsWith(ENDE) && d.parentFile?.parentFile?.name == "_bogen" &&
            try { jsonKarte(d.readText())?.let { Bogen.lies(it).offen } == true } catch (e: IOException) { false }
    }

    /** Bögen, die der Turnierrechner längst hat, verschwinden nach einem Monat. Ungesendetes bleibt. */
    fun raeumeAuf(jetzt: Long) {
        for (d in wurzel.walk().filter { it.isFile && it.name.endsWith(ENDE) && it.parentFile?.parentFile?.name == "_bogen" && jetzt - it.lastModified() > MONAT }) {
            val b = try { jsonKarte(d.readText()) } catch (e: IOException) { null }
            if (b != null && !Bogen.lies(b).offen) d.delete()
        }
    }

    private companion object {
        const val ENDE = ".json"
        const val MONAT = 30 * 86_400_000L
    }
}

fun jsonKarte(text: String): Nachricht? = try { jsonKarte(JSONObject(text)) } catch (e: JSONException) { null }
private fun jsonKarte(o: JSONObject): Nachricht = o.keys().asSequence().associateWith { jsonWert(o.get(it)) }
private fun jsonWert(x: Any?): Any? = when (x) {
    JSONObject.NULL -> null
    is JSONObject -> jsonKarte(x)
    is JSONArray -> List(x.length()) { jsonWert(x.get(it)) }
    else -> x
}
