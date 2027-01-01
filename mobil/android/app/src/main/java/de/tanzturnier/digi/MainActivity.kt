package de.tanzturnier.digi

import android.Manifest
import android.app.AlertDialog
import android.content.BroadcastReceiver
import android.content.Context
import android.content.Intent
import android.content.IntentFilter
import android.content.pm.PackageManager
import android.content.res.Configuration
import android.graphics.Color
import android.graphics.Typeface
import android.os.BatteryManager
import android.os.Build
import android.os.Bundle
import android.os.Handler
import android.os.Looper
import android.os.SystemClock
import android.text.Editable
import android.text.InputFilter
import android.text.InputType
import android.text.TextWatcher
import android.view.Gravity
import android.view.MotionEvent
import android.view.View
import android.view.ViewGroup
import android.view.WindowManager
import android.view.inputmethod.EditorInfo
import android.view.inputmethod.InputMethodManager
import android.widget.EditText
import android.widget.FrameLayout
import android.widget.LinearLayout
import android.widget.TextView
import androidx.activity.ComponentActivity
import androidx.activity.OnBackPressedCallback
import androidx.activity.result.contract.ActivityResultContracts
import androidx.core.view.ViewCompat
import androidx.core.view.WindowCompat
import androidx.core.view.WindowInsetsCompat
import java.io.File
import java.io.IOException
import java.text.SimpleDateFormat
import java.util.Date
import java.util.Locale
import kotlin.math.roundToInt

/** Startseite, Sperre und Menü der Turnierleitung; verbindet Netz, [Zentrale], [Wertung] und [Maske]. */
class MainActivity : ComponentActivity(), Umgebung, Netz.Ereignisse {
    private lateinit var einstellungen: Einstellungen
    private lateinit var sperre: Sperre
    private lateinit var wurzel: FrameLayout
    private lateinit var buehne: Buehne        // hinter allem, bis unter die Leisten
    private var decke: View? = null            // die Startseite
    internal var wertung: Wertung? = null; private set
    internal var maske: Maske? = null; private set
    private lateinit var ablage: Dateiablage
    private lateinit var texte: Texte
    private var dialog: AlertDialog? = null
    private lateinit var netz: Netz
    internal lateinit var zentrale: Zentrale
    private data class Anzeige(val b: Startbild, val ip: String, val vergeblich: Boolean, val update: String?)
    private var gezeigt: Any? = null           // steht gerade auf der Startseite: Anzeige oder UEBUNGEN
    private lateinit var uebungen: List<Uebung>
    private var training = false               // statt der Startseite die Übersicht der Übungen
    private var schonFrei = emptySet<Turnier>() // beim Öffnen des Trainings freigegeben und seither ohne Pause: schließt es nicht
    private val uebt get() = wertung != null && zentrale.wertung == null
    var geduld = 3_000L                         // Millisekunden, dann heißt es „Kein Turnierrechner gefunden“
    private lateinit var einspieler: Einspieler
    internal lateinit var updates: Updateholer; private set
    internal var pruefePaket: (File) -> Boolean = { einspieler.pruefe(it) } // in Tests ersetzt
    internal var spieleEin: (File) -> Unit = { einspieler.installiere(it) }
    private var kontaktGemerkt = 0L            // Uhrzeit, höchstens jede Minute gespeichert
    private var ohneRechnerAb: Long? = null    // seit wann kein Turnierrechner verbunden ist
    private lateinit var pinfeld: EditText     // bleibt beim Neuzeichnen erhalten: Es wird gerade getippt
    private lateinit var meldung: TextView
    private var tastaturFaellig = false        // das PIN-Feld ist neu da, die Tastatur noch nicht
    private var meldungstext = ""
    private var meldungFehler = false
    private var sucheAb = 0L
    private var freigegeben = false            // Turnierleitung hat die PIN eingegeben, bis „Zurück zur Wertung“
    private var imVordergrund = false
    private var akku: Pair<Double, Boolean>? = null
    private val bremse = Versuchsbremse()
    private val geste = Eckgeste()
    private val takt = Handler(Looper.getMainLooper())
    private val puls = object : Runnable {
        override fun run() {
            takt.postDelayed(this, PULS_MS)
            // Manche Geräte suchen nach einer Weile still nicht mehr weiter.
            if (zentrale.verbunden) sucheAb = jetzt() else if (jetzt() - sucheAb > 30_000) { sucheAb = jetzt(); netz.sucheNeu() }
            zentrale.takt(jetzt())
            sichereProtokoll()
            wertung?.takt()
            if (zentrale.verbunden) merkeKontakt()
            updates.takt(if (wertung == null) zentrale.fuerUpdate() else emptyList(), jetzt())
        }
    }
    private fun jetzt() = SystemClock.elapsedRealtime()

    private fun merkeKontakt() {
        val uhr = System.currentTimeMillis()
        if (uhr - kontaktGemerkt in 0 until 60_000) return
        kontaktGemerkt = uhr
        einstellungen.letzterKontakt = uhr
    }

    // --- Eigenes Protokoll (docs/diagnose.md) ---------------------------------------------
    private lateinit var protokoll: Geraeteprotokoll
    private var protokollStand = 0
    private var letzteAntwort = 200            // denselben Fehler nicht bei jedem Versuch vermerken
    private val protokolldatei get() = File(filesDir, "protokoll.txt")

    private fun beginneProtokoll() {
        val alt = try { protokolldatei.readLines() } catch (e: IOException) { emptyList() }
        val form = SimpleDateFormat("yyyy-MM-dd HH:mm:ss", Locale.ROOT)
        protokoll = Geraeteprotokoll(System.currentTimeMillis() / 10, alt) { form.format(Date()) }
        protokoll.vermerke("App ${BuildConfig.VERSION_NAME} gestartet, Android ${Build.VERSION.RELEASE}, ${Build.MODEL}")
        // Vor dem Absturzdialog von Android festhalten; der Turnierrechner bekommt es nach dem Neustart.
        val vorher = Thread.getDefaultUncaughtExceptionHandler()
        Thread.setDefaultUncaughtExceptionHandler { faden, fehler ->
            try {
                generateSequence(fehler) { it.cause }.take(3).forEach { f ->
                    protokoll.vermerke("ABSTURZ $f")
                    f.stackTrace.take(12).forEach { protokoll.vermerke("  $it") }
                }
                sichereProtokoll()
            } catch (e: Exception) { /* der Absturz selbst muss Android trotzdem erreichen */ }
            vorher?.uncaughtException(faden, fehler)
        }
    }

    private fun sichereProtokoll() {
        if (protokoll.stand == protokollStand) return
        protokollStand = protokoll.stand
        try { protokolldatei.writeText(protokoll.ungesendet().joinToString("\n")) } catch (e: IOException) { /* voll: geht auch ohne */ }
    }

    private val standort = registerForActivityResult(ActivityResultContracts.RequestMultiplePermissions()) { zurueckZurWertung() }

    /** Kamera für den QR-Film: gefragt wird erst beim Tippen auf „Wertung vom anderen Digi holen“. */
    private var nachKamera: ((Boolean) -> Unit)? = null
    private val kamera = registerForActivityResult(ActivityResultContracts.RequestPermission()) { ja ->
        haltFest()
        nachKamera?.invoke(ja)
        nachKamera = null
    }
    internal fun erbitteKamera(fertig: (Boolean) -> Unit) {
        if (!packageManager.hasSystemFeature(PackageManager.FEATURE_CAMERA_ANY)) return fertig(false)
        if (checkSelfPermission(Manifest.permission.CAMERA) == PackageManager.PERMISSION_GRANTED) return fertig(true)
        sperre.loesen() // die Nachfrage von Android erscheint nicht über einer gesperrten App
        nachKamera = fertig
        kamera.launch(Manifest.permission.CAMERA)
    }

    private val akkuEmpfaenger = object : BroadcastReceiver() {
        override fun onReceive(k: Context, i: Intent) {
            val stand = i.getIntExtra(BatteryManager.EXTRA_LEVEL, -1)
            val voll = i.getIntExtra(BatteryManager.EXTRA_SCALE, 0)
            if (stand < 0 || voll <= 0) return
            akku = stand.toDouble() / voll to (i.getIntExtra(BatteryManager.EXTRA_PLUGGED, 0) != 0)
            wertung?.akku = akku?.let { (it.first * 100).roundToInt() to it.second }
        }
    }

    override fun onCreate(zustand: Bundle?) {
        super.onCreate(zustand)
        beginneProtokoll()
        einstellungen = Einstellungen(this)
        sperre = Sperre(this)
        window.addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON)
        buehne = Buehne(this)
        wurzel = FrameLayout(this)
        // Statusleiste, Kerbe und Tastatur aussparen (ab Android 15 zeichnet die App sonst darunter).
        ViewCompat.setOnApplyWindowInsetsListener(wurzel) { v, i ->
            val r = i.getInsets(WindowInsetsCompat.Type.systemBars() or WindowInsetsCompat.Type.displayCutout() or WindowInsetsCompat.Type.ime())
            v.setPadding(r.left, r.top, r.right, r.bottom)
            buehne.rand = r.top
            WindowInsetsCompat.CONSUMED
        }
        setContentView(FrameLayout(this).apply { addView(buehne); addView(wurzel) })
        faerbeRaender()
        // „Zurück“ verlässt die App nie; hinaus geht es nur über das Menü.
        onBackPressedDispatcher.addCallback(this, object : OnBackPressedCallback(true) {
            override fun handleOnBackPressed() {}
        })
        registerReceiver(akkuEmpfaenger, IntentFilter(Intent.ACTION_BATTERY_CHANGED))

        pinfeld = pinFeld().apply {
            id = View.generateViewId()
            hint = null
            gravity = Gravity.CENTER
            textSize = 30f
            minHeight = dp(80)
            setPadding(dp(16), 0, dp(16), 0)
            addTextChangedListener(object : TextWatcher {
                override fun beforeTextChanged(t: CharSequence?, a: Int, n: Int, m: Int) {}
                override fun onTextChanged(t: CharSequence?, a: Int, n: Int, m: Int) {}
                override fun afterTextChanged(t: Editable?) { if (meldungFehler && !t.isNullOrEmpty()) setzeMeldung("") }
            })
            imeOptions = EditorInfo.IME_ACTION_GO or EditorInfo.IME_FLAG_NO_EXTRACT_UI // quer sonst ein Eingabefeld über den ganzen Schirm
            setOnEditorActionListener { _, _, _ -> gibPin(); true }
        }
        meldung = TextView(this).apply { textSize = 17f; accessibilityLiveRegion = View.ACCESSIBILITY_LIVE_REGION_POLITE }
        netz = Netz(this, takt, this)
        zentrale = Zentrale(this, einstellungen.geheimnis, einstellungen.name, einstellungen.besitzer, einstellungen.geloest, einstellungen.wertung, jetzt(), protokoll)
        texte = Texte(jsonKarte(assets.open("wertung.json").use { it.readBytes().toString(Charsets.UTF_8) }).orEmpty())
        uebungen = Uebung.lies(jsonKarte(assets.open("training.json").use { it.readBytes().toString(Charsets.UTF_8) }))
        ablage = Dateiablage(File(filesDir, "wertung"))
        ablage.raeumeAuf(System.currentTimeMillis())
        einspieler = Einspieler(this) {
            haltFest()
            setzeMeldung(getString(R.string.update_fehler), true)
        }
        updates = Updateholer(File(filesDir, "update"), BuildConfig.VERSION_NAME, { pruefePaket(it) }, netz::hole)
        zentrale.wertung.let { if (it == null) zeigeStart() else oeffneWertung(it, null) }
        netz.starte()
        einstellungen.vonHand?.let { zentrale.gefunden(it, jetzt()) }
        sucheAb = jetzt()
        puls.run()
    }

    override fun onResume() {
        super.onResume()
        imVordergrund = true
        haltFest()
    }

    override fun onPause() {
        imVordergrund = false
        super.onPause()
    }

    override fun onDestroy() {
        netz.stoppe()
        einspieler.schliesse()
        takt.removeCallbacksAndMessages(null)
        dialog?.dismiss()
        unregisterReceiver(akkuEmpfaenger)
        wertung?.schliesse()
        super.onDestroy()
    }

    override fun onConfigurationChanged(neu: Configuration) {
        super.onConfigurationChanged(neu)
        faerbeRaender()
        maske?.zeichne()
        gezeigt = null // Farben und Anordnung hängen am Gerät
        zeigeStart()
    }

    /** Sperrt ab der ersten geglückten Verbindung, danach bei jedem Start der App. */
    private fun haltFest() {
        if (imVordergrund && !freigegeben && einstellungen.eingerichtet && einstellungen.sperren) sperre.sperren()
    }

    // --- Geste ------------------------------------------------------------------
    override fun dispatchTouchEvent(e: MotionEvent): Boolean {
        if (e.actionMasked == MotionEvent.ACTION_DOWN) {
            val ecke = Eckgeste.ECKE_DP * resources.displayMetrics.density
            val drin = e.x < wurzel.paddingLeft + ecke && e.y < wurzel.paddingTop + ecke
            // Erst nach dem Loslassen öffnen, sonst bekäme die Maske kein Ende des Tipps.
            if (geste.tipp(drin, SystemClock.elapsedRealtime())) takt.post { oeffneMenue() }
        }
        return super.dispatchTouchEvent(e)
    }

    private fun oeffneMenue() {
        if (dialog?.isShowing == true) return
        if (freigegeben) zeigeMenue() else fragePin()
    }

    private fun fragePin() {
        val feld = pinFeld()
        val meldung = TextView(this)
        val d = AlertDialog.Builder(this).setTitle(R.string.pin_eingeben).setView(spalte(feld, meldung))
            .setPositiveButton(R.string.weiter, null).setNegativeButton(R.string.abbrechen, null).create()
        zeige(d)
        val pruefe = {
            val jetzt = SystemClock.elapsedRealtime()
            val warten = bremse.wartezeit(jetzt)
            when {
                warten > 0 -> meldung.text = getString(R.string.pin_warten, warten)
                feld.text.toString() == FREIGABE_PIN -> {
                    bremse.richtig()
                    d.dismiss()
                    freigegeben = true
                    zeigeMenue()
                }
                else -> {
                    bremse.falsch(jetzt)
                    val pause = bremse.wartezeit(jetzt)
                    meldung.text = if (pause > 0) getString(R.string.pin_warten, pause) else getString(R.string.pin_falsch)
                }
            }
            feld.text.clear()
        }
        d.getButton(AlertDialog.BUTTON_POSITIVE).setOnClickListener { pruefe() }
        feld.setOnEditorActionListener { _, _, _ -> pruefe(); true }
        tastatur(d, feld)
    }

    private fun zeigeMenue() {
        val punkte = buildList<Pair<Int, () -> Unit>> {
            add((if (wertung == null) R.string.m_zu else R.string.m_weiter) to { zurueckZurWertung() })
            if (zentrale.wertung != null) {
                add(R.string.m_verlassen to { frageVerlassen() })
            }
            if (uebt) add(R.string.m_training_ende to { zurueckZurWertung(); verlasseWertung("") })
            if (zentrale.bindung.besitzer != null) add(R.string.m_loesen to { zentrale.loeseBindung(jetzt()); zurueckZurWertung() })
            add(R.string.m_adresse to { frageAdresse() })
            if (!darfStandort()) add(R.string.m_wlan to {
                sperre.loesen() // die Nachfrage von Android erscheint nicht über einer gesperrten App
                standort.launch(arrayOf(Manifest.permission.ACCESS_COARSE_LOCATION, Manifest.permission.ACCESS_FINE_LOCATION))
            })
            // Die Turnierleitung darf jederzeit, auch verbunden; nur nicht mitten in einer Wertung.
            if (wertung == null && updates.bereit != null) add(R.string.m_update to { freigegeben = false; aktualisiere() })
            if (einstellungen.sperren) add(R.string.m_ohne to { sperre.loesen(); einstellungen.sperren = false; zurueckZurWertung() })
            else add(R.string.m_mit to { einstellungen.sperren = true; zurueckZurWertung() })
            if (sperre.vereinsgeraet) add(R.string.m_entfernen to { frageEntfernen() })
            add(R.string.m_beenden to { sperre.loesen(); finishAndRemoveTask() })
        }
        zeige(
            AlertDialog.Builder(this).setTitle(R.string.menue)
                .setItems(punkte.map { getString(it.first) }.toTypedArray()) { _, i -> punkte[i].second() }.create(),
        )
    }

    private fun zurueckZurWertung() {
        freigegeben = false
        haltFest()
    }

    private fun frageEntfernen() = zeige(
        AlertDialog.Builder(this).setTitle(R.string.m_entfernen).setMessage(R.string.entfernen_frage)
            .setPositiveButton(R.string.entfernen) { _, _ -> sperre.entferneEinrichtung(); zurueckZurWertung() }
            .setNegativeButton(R.string.abbrechen) { _, _ -> zurueckZurWertung() }.create(),
    )

    private fun frageVerlassen() = zeige(
        AlertDialog.Builder(this).setTitle(R.string.m_verlassen).setMessage(R.string.verlassen_frage)
            .setPositiveButton(R.string.verlassen) { _, _ -> zurueckZurWertung(); verlasseWertung("") }
            .setNegativeButton(R.string.abbrechen) { _, _ -> zurueckZurWertung() }.create(),
    )

    private fun frageAdresse() {
        val feld = EditText(this).apply {
            setHint(R.string.adresse_beispiel)
            inputType = InputType.TYPE_CLASS_TEXT or InputType.TYPE_TEXT_VARIATION_URI
            isSingleLine = true
            setText(einstellungen.vonHand?.let { "${it.adresse}:${it.p}" }.orEmpty())
        }
        val hinweis = TextView(this).apply { setText(R.string.adresse_text) }
        val d = AlertDialog.Builder(this).setTitle(R.string.m_adresse).setView(spalte(hinweis, feld))
            .setPositiveButton(R.string.verbinden, null).setNegativeButton(R.string.abbrechen) { _, _ -> zurueckZurWertung() }.create()
        zeige(d)
        d.getButton(AlertDialog.BUTTON_POSITIVE).setOnClickListener {
            if (feld.text.isBlank()) { einstellungen.vonHand = null; d.dismiss(); zurueckZurWertung(); return@setOnClickListener }
            val a = Adresse.lies(feld.text.toString())
            if (a == null) { hinweis.setText(R.string.adresse_ungueltig); return@setOnClickListener }
            hinweis.text = getString(R.string.verbinde, "${a.host}:${a.port}")
            netz.frage(a) { r ->
                if (!d.isShowing) return@frage
                if (r == null) { hinweis.text = getString(R.string.nicht_erreichbar_text, "${a.host}:${a.port}"); return@frage }
                einstellungen.vonHand = r
                zentrale.gefunden(r, jetzt())
                d.dismiss()
                zurueckZurWertung()
            }
        }
        tastatur(d, feld)
    }

    private fun darfStandort() = checkSelfPermission(Manifest.permission.ACCESS_FINE_LOCATION) == PackageManager.PERMISSION_GRANTED

    // --- Netz -> Zentrale ----------------------------------------------------------------
    override fun gefunden(r: Rechner) = zentrale.gefunden(r, jetzt())
    override fun verschwunden(r: Rechner) = zentrale.verschwunden(r)
    override fun getrennt(r: Rechner) = zentrale.getrennt(r, jetzt())
    override fun nachricht(r: Rechner, n: Nachricht) = zentrale.nachricht(r, n, jetzt())
    override fun offen(r: Rechner) {
        zentrale.offen(r, jetzt())
        merkeKontakt() // auch wenn sie vor dem nächsten Takt wieder abreißt
        if (!einstellungen.eingerichtet) { einstellungen.eingerichtet = true; haltFest() }
    }

    // --- Zentrale -> Netz, Speicher, Bildschirm --------------------------------------------
    override fun verbinde(r: Rechner) = netz.verbinde(r)
    override fun trenne(r: Rechner) = netz.trenne(r)
    override fun sende(r: Rechner, n: Nachricht) = netz.sende(r, n)
    override fun merkeBindung(b: Besitzer?, geloest: Set<String>) { einstellungen.besitzer = b; einstellungen.geloest = geloest }
    override fun merkeName(name: String) { einstellungen.name = name }
    override fun merkeWertung(r: Rechner?) { einstellungen.wertung = r }
    override fun holeAuftrag() { wertung?.gleicheAb() }

    override fun geraet(): Nachricht {
        val (wlan, signal) = netz.wlanStand()
        return mapOf(
            "system" to "Android ${Build.VERSION.RELEASE}, ${Build.MODEL}", "app" to BuildConfig.VERSION_NAME, "ip" to netz.ip,
            "wlan" to wlan, "signal" to signal, "akku" to (akku?.let { (it.first * 100).toInt() } ?: -1), "laedt" to (akku?.second == true),
        )
    }

    override fun oeffneWertung(r: Rechner, schein: String?) {
        val w = oeffneMaske(ablage, r.k, geraetename(einstellungen.geheimnis, r.k), false) { methode, pfad, koerper, sitzung, fertig ->
            netz.anfrage(zentrale.aktuell(r), methode, pfad, koerper, sitzung) { a ->
                if (a.status != 200 && a.status != letzteAntwort) protokoll.vermerke("$methode ${pfad.substringBefore('?')}: ${a.status}${if (a.fremd) ", fremder Rechner" else ""}")
                letzteAntwort = a.status
                fertig(a)
            }
        }
        Altbestand.hole(this, zentrale.aktuell(r).ursprung, ablage, r.k) { if (wertung === w) w.starte(schein) }
    }

    private fun oeffneUebung(x: Uebung) {
        if (wertung != null) return
        val rechner = Uebungsrechner(x)
        oeffneMaske(Uebungsablage(), "training", "training", true) { _, pfad, koerper, _, fertig ->
            takt.post { fertig(rechner.antworte(pfad, koerper, jetzt())) }
        }.starte("training")
    }

    private fun oeffneMaske(ablage: Ablage, rechner: String, geraet: String, uebung: Boolean, sende: (String, String, Nachricht?, String?, (Antwort) -> Unit) -> Unit): Wertung {
        raeumeMaske() // eine Übung weicht der echten Wertung
        pinfeld.text.clear()
        setzeMeldung("")
        gezeigt = null
        versteckeTastatur()
        entferneDecke()
        val geraetesprache = resources.configuration.locales[0].language
        lateinit var w: Wertung
        w = Wertung(object : Wertungsumgebung {
            override fun jetzt() = this@MainActivity.jetzt()
            override fun anfrage(methode: String, pfad: String, koerper: Nachricht?, sitzung: String?, fertig: (Antwort) -> Unit) =
                sende(methode, pfad, koerper, sitzung, fertig)
            override fun zeichne() { maske?.zeichne() }
            override fun frage(f: Rueckfrage) { maske?.frage(f) }
            override fun zurStartseite(text: Satz?) {
                val t = text?.let { texte.text(if (geraetesprache == "de") "de" else "en", it) }.orEmpty()
                takt.post { if (wertung === w) verlasseWertung(t) } // die Wertung ist noch mitten in ihrer Arbeit
            }
        }, ablage, rechner, geraet, geraetesprache, uebung)
        wertung = w
        w.akku = akku?.let { (it.first * 100).roundToInt() to it.second }
        maske = Maske(this, w, texte, einstellungen, buehne, ::erbitteKamera).also { wurzel.addView(it, FrameLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.MATCH_PARENT)) }
        return w
    }

    override fun pinErgebnis(e: PinErgebnis) {
        pinfeld.text.clear()
        setzeMeldung(when (e) {
            is PinErgebnis.Warten -> getString(R.string.pin_warten, e.sekunden)
            is PinErgebnis.Niemand -> getString(R.string.pin_niemand)
            is PinErgebnis.Falsch -> getString(R.string.pin_unbekannt)
            else -> ""
        }, e !is PinErgebnis.Einer && e !is PinErgebnis.Mehrere)
        if (e is PinErgebnis.Mehrere) zeige(
            AlertDialog.Builder(this).setTitle(R.string.wo_werten)
                .setItems(e.t.map { (listOf(it.name) + it.turniere).joinToString("\n") }.toTypedArray()) { _, i -> zentrale.beginne(e.t[i], jetzt()) }
                .setNegativeButton(R.string.abbrechen, null).create(),
        )
    }

    private fun gibPin() {
        val pin = pinfeld.text.toString().trim()
        if (pin.isEmpty()) return
        setzeMeldung(getString(R.string.pin_prueft))
        zentrale.pin(pin, jetzt())
    }

    // --- Startseite ----------------------------------------------------------------------
    override fun zeigeStart() {
        if (zentrale.wertung != null) return
        val b = zentrale.startbild(jetzt())
        if (b.turniere.any { it !in schonFrei }) training = false // neu freigegeben: jetzt wird ernsthaft gewertet
        schonFrei = schonFrei intersect b.turniere.toSet()
        if (wertung != null) return // eine Übung läuft zu Ende
        if (b.rechner.isNotEmpty()) ohneRechnerAb = null else if (ohneRechnerAb == null) ohneRechnerAb = jetzt()
        val vergeblich = ohneRechnerAb?.let { jetzt() - it >= geduld } == true
        val update = updates.bereit?.first?.takeIf {
            updateAnbieten(einstellungen.letzterKontakt, System.currentTimeMillis(), ohneRechnerAb?.let { jetzt() - it }) && !ablage.hatUngesendetes()
        }
        val neu: Any = if (training) UEBUNGEN else Anzeige(b, netz.ip, vergeblich, update)
        if (neu == gezeigt && decke != null) { zeigeTastatur(); return }
        val hatteFeld = pinfeld.parent != null
        val tippt = pinfeld.hasFocus()
        val tastatur = tippt && ViewCompat.getRootWindowInsets(wurzel)?.isVisible(WindowInsetsCompat.Type.ime()) == true
        gezeigt = neu
        entferneDecke()
        if (training) { zeigeUebersicht(); return }
        val s = stil()
        // Das Paar steht frei im Saal, solange es nichts zu lesen oder einzugeben gibt, auch wenn kein Turnierrechner gefunden wird.
        // Das Licht sagt dasselbe wie der Text: kühl sucht, aus heißt nichts gefunden, warm verbunden.
        val seite = Startseite(this, s, b.wr == null && b.turniere.isEmpty(), buehne, if (b.rechner.isNotEmpty()) Licht.WARM else if (vergeblich) Licht.AUS else Licht.KALT,
            (b.rechner + BuildConfig.VERSION_NAME).joinToString("\n"))
        val satz = getString(if (b.rechner.isNotEmpty()) R.string.wartet else if (vergeblich) R.string.kein_rechner else R.string.sucht)
        fun titel(x: String, farbe: Int = s.tinte) = seite.text(x, GRAD_GROSS, farbe, true).apply { ViewCompat.setAccessibilityHeading(this, true) }
        fun erklaere(x: String) = seite.dazu(seite.text(x, GRAD_TEXT, s.leise), 1.0)
        if (b.wr != null) {
            seite.dazu(seite.text(getString(R.string.digi_von), GRAD_KLEIN, s.leise))
            seite.dazu(titel(b.wr))
            if (b.rechner.isNotEmpty()) erklaere(getString(R.string.wartet_wr))
            else seite.dazu(seite.text(satz, GRAD_TEXT, if (vergeblich) s.warn else s.tinte, true), 1.0)
        } else if (b.turniere.isEmpty()) {
            seite.dazu(titel(satz, if (vergeblich) s.warn else s.tinte))
            if (b.rechner.isNotEmpty()) erklaere(getString(R.string.wartet_hinweis))
        }
        if (b.turniere.isEmpty() && b.rechner.isEmpty()) {
            if (vergeblich) erklaere(getString(R.string.suche_weiter))
            seite.dazu(Laufstreifen(this, s), 2.0)
        }
        if (b.turniere.isNotEmpty() && b.wr == null) {
            seite.dazu(titel(getString(R.string.pin_wr)).apply { labelFor = pinfeld.id })
            pinfeld.setTextColor(s.tinte)
            seite.dazu(pinfeld, 2.0)
            seite.dazu(meldung, 1.0)
            seite.dazu(Taste(this, s, RUND, GRAD_TEXT, 3.1).apply {
                setText(R.string.weiter)
                faerbe(s.aktion, s.aktion, s.aufAktion)
                setOnClickListener { gibPin() }
            }, 2.0)
        }
        // Immer erreichbar; neben der PIN-Eingabe klein und weit weg von „Weiter“.
        if (b.turniere.isEmpty()) seite.dazu(randtaste(s, getString(R.string.training)) { oeffneTraining(b) }, 2.0)
        if (update != null) {
            seite.dazu(randtaste(s, getString(R.string.update_taste, update)) { aktualisiere() }, 2.0)
            seite.dazu(seite.text(getString(R.string.update_text), GRAD_KLEIN, s.leise), 1.0)
        }
        for (t in b.turniere) seite.turnier(t.name, listOf(t.flaeche, t.rechner).filter { it.isNotEmpty() }.joinToString(", "))
        if (b.turniere.isNotEmpty()) seite.unterListe(Taste(this, s, RUND, GRAD_KLEIN, 2.7).apply {
            setText(R.string.training)
            faerbe(Color.TRANSPARENT, Color.TRANSPARENT, s.aktion)
            setOnClickListener { oeffneTraining(b) }
        })
        if (pinfeld.parent == null && meldungFehler) setzeMeldung("") // galt der PIN
        if (meldung.parent == null) seite.dazu(meldung, 1.0)
        setzeMeldung(meldungstext, meldungFehler)

        val rechner = b.rechner.map { if (it == b.fest) getString(R.string.fest_an, it) else it }.toMutableList()
        if (b.fest != null && b.fest !in b.rechner) rechner.add(0, getString(R.string.fest_weg, b.fest))
        when {
            rechner.isNotEmpty() -> seite.angabe(R.string.z_rechner, rechner.joinToString("\n"), punkt = b.rechner.isNotEmpty())
            vergeblich -> seite.angabe(R.string.z_rechner, getString(R.string.nicht_gefunden), s.warn)
            else -> seite.angabe(R.string.z_rechner, getString(R.string.noch_keiner))
        }
        seite.angabe(R.string.z_version, BuildConfig.VERSION_NAME)
        seite.angabe(R.string.z_ip, netz.ip.ifEmpty { "–" })
        seite.angabe(R.string.z_digi, if (b.name.isEmpty()) zentrale.digi else "${b.name} (${zentrale.digi})")
        ViewCompat.setAccessibilityPaneTitle(seite, if (b.turniere.isEmpty()) satz else getString(R.string.pin_wr))
        decke = seite
        wurzel.addView(seite, FrameLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.MATCH_PARENT))
        if (pinfeld.parent == null) {
            tastaturFaellig = false
            if (hatteFeld) versteckeTastatur()
        } else {
            if (tippt) pinfeld.requestFocus()
            if (!hatteFeld || tastatur) tastaturFaellig = true
            zeigeTastatur()
        }
    }

    /** Das Vereinsgerät bleibt gesperrt. Auf einem privaten erschiene die Nachfrage von Android nicht über der gesperrten App. */
    private fun aktualisiere() {
        val paket = updates.bereit?.second ?: return
        setzeMeldung(getString(R.string.update_laeuft))
        if (!sperre.vereinsgeraet) sperre.loesen()
        protokoll.vermerke("Update auf ${updates.bereit?.first}")
        sichereProtokoll()
        spieleEin(paket)
    }

    private fun oeffneTraining(b: Startbild) {
        training = true
        schonFrei = b.turniere.toSet()
        pinfeld.text.clear()
        setzeMeldung("")
        versteckeTastatur()
        zeigeStart()
    }

    /** Trainingsmodus: je Wertungsmodus eine Übung. Nach der Unterschrift geht es hierher zurück. */
    private fun zeigeUebersicht() {
        val s = stil()
        val sprache = if (resources.configuration.locales[0].language == "en") "en" else "de"
        val seite = Startseite(this, s, false, buehne, Licht.WARM, "", mitDaten = false)
        seite.dazu(randtaste(s, "‹ " + getString(R.string.training_zurueck)) { training = false; zeigeStart() })
        seite.dazu(seite.text(getString(R.string.training), GRAD_GROSS, s.tinte, true).apply { ViewCompat.setAccessibilityHeading(this, true) }, 2.0)
        seite.dazu(seite.text(getString(R.string.training_text), GRAD_TEXT, s.leise), 1.0)
        uebungen.forEachIndexed { i, x ->
            seite.dazu(Taste(this, s, RUND, GRAD_TEXT, 3.5).apply {
                kleiner = 0.8f
                beschrifte(texte.name(sprache, x.name, x.nameEn), texte.name(sprache, x.hinweis, x.hinweisEn))
                faerbe(s.aktion, s.aktion, s.aufAktion)
                setOnClickListener { oeffneUebung(x) }
            }, if (i == 0) 2.0 else 1.0)
        }
        ViewCompat.setAccessibilityPaneTitle(seite, getString(R.string.training))
        decke = seite
        wurzel.addView(seite, FrameLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.MATCH_PARENT))
    }

    private fun randtaste(s: Stil, aufschrift: String, tu: () -> Unit) = Taste(this, s, RUND, GRAD_TEXT, 3.1).apply {
        text = aufschrift
        faerbe(Color.TRANSPARENT, s.aktion, s.aktion)
        setOnClickListener { tu() }
    }

    /** Mit dem PIN-Feld geht die Tastatur auf, aber nicht über einem Dialog. Wer sie schließt, bekommt sie erst mit dem nächsten Feld wieder. */
    private fun zeigeTastatur() {
        if (!tastaturFaellig || pinfeld.parent == null || !hasWindowFocus()) return
        tastaturFaellig = false
        pinfeld.requestFocus()
        pinfeld.post { if (pinfeld.isAttachedToWindow) (getSystemService(INPUT_METHOD_SERVICE) as InputMethodManager).showSoftInput(pinfeld, 0) }
    }
    private fun versteckeTastatur() { (getSystemService(INPUT_METHOD_SERVICE) as InputMethodManager).hideSoftInputFromWindow(wurzel.windowToken, 0) }

    override fun onWindowFocusChanged(da: Boolean) {
        super.onWindowFocusChanged(da)
        if (da) zeigeTastatur()
    }

    /** Rückmeldung zur PIN oder aus der Wertung; ohne sie steht unter dem PIN-Feld, woher die PIN kommt. */
    private fun setzeMeldung(t: String, fehler: Boolean = false) {
        meldungstext = t
        meldungFehler = fehler
        val s = stil()
        val beiPin = pinfeld.parent != null
        meldung.text = t.ifEmpty { if (beiPin) getString(R.string.pin_hinweis) else "" }
        meldung.setTextColor(if (fehler) s.warn else if (t.isEmpty()) s.leise else s.tinte)
        meldung.visibility = if (meldung.text.isEmpty()) View.GONE else View.VISIBLE
        pinfeld.background = s.flaeche(s.eingabe, if (fehler) s.warn else s.aktion, RUND, 2f)
    }

    private fun verlasseWertung(text: String) {
        if (wertung == null) return
        val uebung = uebt
        raeumeMaske()
        faerbeRaender()
        gezeigt = null
        setzeMeldung(text)
        if (uebung) zeigeStart() else zentrale.zurueck(jetzt())
    }

    private fun raeumeMaske() {
        wertung?.schliesse()
        wertung = null
        maske?.let { wurzel.removeView(it) }
        maske = null
    }

    // --- Bausteine ---------------------------------------------------------------------
    private fun dp(n: Int) = (n * resources.displayMetrics.density).toInt()

    /** Farben und Maß der Startseite; die Maske hat ihren eigenen Stil („Aa“). */
    private fun stil() = resources.displayMetrics.density.let { Stil(nacht(), 18 * resources.configuration.fontScale.coerceIn(1f, 1.3f) * it, it) }

    /** Dunkle Darstellung? Vor Android 10 gibt es nur die helle (values/stil.xml). */
    private fun nacht() = Build.VERSION.SDK_INT >= 29 &&
        resources.configuration.uiMode and Configuration.UI_MODE_NIGHT_MASK == Configuration.UI_MODE_NIGHT_YES

    /** Grund hinter Status- und Navigationsleiste samt Farbe ihrer Zeichen; die Wertungsmaske setzt ihre eigenen. */
    private fun faerbeRaender() {
        WindowCompat.getInsetsController(window, wurzel).run { isAppearanceLightStatusBars = !nacht(); isAppearanceLightNavigationBars = !nacht() }
    }

    private fun pinFeld() = EditText(this).apply {
        setHint(R.string.pin)
        inputType = InputType.TYPE_CLASS_NUMBER or InputType.TYPE_NUMBER_VARIATION_PASSWORD
        typeface = Typeface.DEFAULT // Kennwortfelder hätten sonst Schreibmaschinenschrift
        filters = arrayOf(InputFilter.LengthFilter(8))
        textSize = 22f
    }

    private fun spalte(vararg v: View) = LinearLayout(this).apply {
        orientation = LinearLayout.VERTICAL
        setPadding(dp(24), dp(8), dp(24), 0)
        v.forEach { addView(it, LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT)) }
    }

    private fun entferneDecke() {
        for (x in listOf(pinfeld, meldung)) (x.parent as? ViewGroup)?.removeView(x)
        decke?.let { wurzel.removeView(it) }
        decke = null
    }

    private fun zeige(d: AlertDialog) {
        dialog?.dismiss()
        dialog = d
        d.setCanceledOnTouchOutside(false)
        d.setCancelable(false)
        d.show()
    }

    private fun tastatur(d: AlertDialog, feld: EditText) {
        feld.requestFocus()
        d.window?.setSoftInputMode(WindowManager.LayoutParams.SOFT_INPUT_STATE_VISIBLE)
    }

    private companion object { const val UEBUNGEN = "uebungen" }
}
