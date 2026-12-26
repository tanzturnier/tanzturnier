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
import android.text.InputFilter
import android.text.InputType
import android.view.Gravity
import android.view.MotionEvent
import android.view.View
import android.view.ViewGroup
import android.view.WindowManager
import android.view.inputmethod.EditorInfo
import android.view.inputmethod.InputMethodManager
import android.widget.Button
import android.widget.EditText
import android.widget.FrameLayout
import android.widget.ImageView
import android.widget.LinearLayout
import android.widget.ScrollView
import android.widget.TextView
import androidx.activity.ComponentActivity
import androidx.activity.OnBackPressedCallback
import androidx.activity.result.contract.ActivityResultContracts
import androidx.core.view.ViewCompat
import androidx.core.view.WindowCompat
import androidx.core.view.WindowInsetsCompat
import java.io.File
import kotlin.math.roundToInt

/** Startseite, Sperre und Menü der Turnierleitung; verbindet Netz, [Zentrale], [Wertung] und [Maske]. */
class MainActivity : ComponentActivity(), Umgebung, Netz.Ereignisse {
    private lateinit var einstellungen: Einstellungen
    private lateinit var sperre: Sperre
    private lateinit var wurzel: FrameLayout
    private var decke: View? = null            // die Startseite
    internal var wertung: Wertung? = null; private set
    private var maske: Maske? = null
    private lateinit var ablage: Dateiablage
    private lateinit var texte: Texte
    private var dialog: AlertDialog? = null
    private lateinit var netz: Netz
    internal lateinit var zentrale: Zentrale
    private var gezeigt: Startbild? = null     // steht gerade auf der Startseite
    private lateinit var pinfeld: EditText     // bleibt beim Neuzeichnen erhalten: Es wird gerade getippt
    private lateinit var meldung: TextView
    private lateinit var fuss: TextView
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
            wertung?.takt()
        }
    }
    private fun jetzt() = SystemClock.elapsedRealtime()

    private val standort = registerForActivityResult(ActivityResultContracts.RequestMultiplePermissions()) { zurueckZurWertung() }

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
        einstellungen = Einstellungen(this)
        sperre = Sperre(this)
        window.addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON)
        wurzel = FrameLayout(this)
        // Statusleiste, Kerbe und Tastatur aussparen (ab Android 15 zeichnet die App sonst darunter).
        ViewCompat.setOnApplyWindowInsetsListener(wurzel) { v, i ->
            val r = i.getInsets(WindowInsetsCompat.Type.systemBars() or WindowInsetsCompat.Type.displayCutout() or WindowInsetsCompat.Type.ime())
            v.setPadding(r.left, r.top, r.right, r.bottom)
            WindowInsetsCompat.CONSUMED
        }
        setContentView(wurzel)
        faerbeRaender()
        // „Zurück“ verlässt die App nie; hinaus geht es nur über das Menü.
        onBackPressedDispatcher.addCallback(this, object : OnBackPressedCallback(true) {
            override fun handleOnBackPressed() {}
        })
        registerReceiver(akkuEmpfaenger, IntentFilter(Intent.ACTION_BATTERY_CHANGED))

        pinfeld = pinFeld().apply {
            gravity = Gravity.CENTER
            imeOptions = EditorInfo.IME_ACTION_GO
            setOnEditorActionListener { _, _, _ -> gibPin(); true }
        }
        meldung = text("", 17f)
        fuss = text("", 14f)
        netz = Netz(this, takt, this)
        zentrale = Zentrale(this, einstellungen.geheimnis, einstellungen.name, einstellungen.besitzer, einstellungen.geloest, einstellungen.wertung, jetzt())
        texte = Texte(jsonKarte(assets.open("wertung.json").use { it.readBytes().toString(Charsets.UTF_8) }).orEmpty())
        ablage = Dateiablage(File(filesDir, "wertung"))
        ablage.raeumeAuf(System.currentTimeMillis())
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
            add((if (zentrale.wertung == null) R.string.m_zu else R.string.m_weiter) to { zurueckZurWertung() })
            if (zentrale.wertung != null) {
                add(R.string.m_verlassen to { frageVerlassen() })
            }
            if (zentrale.bindung.besitzer != null) add(R.string.m_loesen to { zentrale.loeseBindung(jetzt()); zurueckZurWertung() })
            add(R.string.m_adresse to { frageAdresse() })
            if (!darfStandort()) add(R.string.m_wlan to {
                sperre.loesen() // die Nachfrage von Android erscheint nicht über einer gesperrten App
                standort.launch(arrayOf(Manifest.permission.ACCESS_COARSE_LOCATION, Manifest.permission.ACCESS_FINE_LOCATION))
            })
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
        pinfeld.text.clear()
        meldung.text = ""
        gezeigt = null
        (getSystemService(INPUT_METHOD_SERVICE) as InputMethodManager).hideSoftInputFromWindow(wurzel.windowToken, 0)
        entferneDecke()
        val geraetesprache = resources.configuration.locales[0].language
        val w = Wertung(object : Wertungsumgebung {
            override fun jetzt() = this@MainActivity.jetzt()
            override fun anfrage(methode: String, pfad: String, koerper: Nachricht?, sitzung: String?, fertig: (Antwort) -> Unit) =
                netz.anfrage(zentrale.aktuell(r), methode, pfad, koerper, sitzung, fertig)
            override fun zeichne() { maske?.zeichne() }
            override fun frage(f: Rueckfrage) { maske?.frage(f) }
            override fun zurStartseite(text: Satz?) {
                val t = text?.let { texte.text(if (geraetesprache == "de") "de" else "en", it) }.orEmpty()
                takt.post { verlasseWertung(t) } // die Wertung ist noch mitten in ihrer Arbeit
            }
        }, ablage, r.k, geraetename(einstellungen.geheimnis, r.k), geraetesprache)
        wertung = w
        w.akku = akku?.let { (it.first * 100).roundToInt() to it.second }
        maske = Maske(this, w, texte, einstellungen).also { wurzel.addView(it, FrameLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.MATCH_PARENT)) }
        Altbestand.hole(this, zentrale.aktuell(r).ursprung, ablage, r.k) { if (wertung === w) w.starte(schein) }
    }

    override fun pinErgebnis(e: PinErgebnis) {
        pinfeld.text.clear()
        meldung.text = when (e) {
            is PinErgebnis.Warten -> getString(R.string.pin_warten, e.sekunden)
            is PinErgebnis.Niemand -> getString(R.string.pin_niemand)
            is PinErgebnis.Falsch -> getString(R.string.pin_unbekannt)
            else -> ""
        }
        if (e is PinErgebnis.Mehrere) zeige(
            AlertDialog.Builder(this).setTitle(R.string.wo_werten)
                .setItems(e.t.map { (listOf(it.name) + it.turniere).joinToString("\n") }.toTypedArray()) { _, i -> zentrale.beginne(e.t[i], jetzt()) }
                .setNegativeButton(R.string.abbrechen, null).create(),
        )
    }

    private fun gibPin() {
        val pin = pinfeld.text.toString().trim()
        if (pin.isEmpty()) return
        meldung.setText(R.string.pin_prueft)
        zentrale.pin(pin, jetzt())
    }

    // --- Startseite ----------------------------------------------------------------------
    override fun zeigeStart() {
        if (zentrale.wertung != null) return
        val (wlan, signal) = netz.wlanStand()
        val strich = getString(R.string.unbekannt)
        fuss.text = getString(
            R.string.fuss, zentrale.digi, netz.ip.ifEmpty { strich }, wlan.ifEmpty { strich }, if (signal < 0) strich else "$signal %",
        ) + "\n" + getString(R.string.menue_hinweis)
        val b = zentrale.startbild(jetzt())
        if (b == gezeigt && decke != null) return
        val tippt = pinfeld.hasFocus()
        gezeigt = b
        val teile = mutableListOf<View>()
        if (b.wr != null) {
            teile += text(getString(R.string.digi_von), 17f)
            teile += text(b.wr, 34f, true)
        }
        if (b.turniere.isEmpty()) {
            teile += ImageView(this).apply {
                setImageResource(R.drawable.logo)
                if (nacht()) setBackgroundColor(Color.WHITE) // dunkelblau, sonst im Dunkelmodus nicht zu sehen
                adjustViewBounds = true
                maxHeight = dp(260)
                contentDescription = getString(R.string.app_name)
            }
            teile += text(getString(if (b.rechner.isEmpty()) R.string.sucht else R.string.wartet), 20f, true)
        } else {
            for (t in b.turniere) teile += text(listOf(t.name, listOf(t.flaeche, t.rechner).filter { it.isNotEmpty() }.joinToString(", ")).joinToString("\n"), 19f)
            if (b.wr == null) {
                teile += text(getString(R.string.pin_wr), 17f, true)
                teile += pinfeld
                teile += knopf(R.string.weiter) { gibPin() }
            } else teile += text(getString(R.string.wartet_wr), 17f)
        }
        teile += meldung
        if (b.rechner.isNotEmpty()) teile += text(getString(R.string.verbunden, b.rechner.joinToString(", ")), 15f)
        if (b.fest != null) teile += text(getString(R.string.fest_bei, b.fest), 15f)
        if (b.name.isNotEmpty()) teile += text(b.name, 22f, true)
        teile += fuss
        zeigeDecke(*teile.toTypedArray())
        if (tippt && pinfeld.parent != null) pinfeld.requestFocus()
    }

    private fun verlasseWertung(text: String) {
        val w = wertung ?: return
        w.schliesse()
        wertung = null
        maske?.let { wurzel.removeView(it) }
        maske = null
        faerbeRaender()
        gezeigt = null
        meldung.text = text
        zentrale.zurueck(jetzt())
    }

    // --- Bausteine ---------------------------------------------------------------------
    private fun dp(n: Int) = (n * resources.displayMetrics.density).toInt()

    private fun text(t: String, groesse: Float, fett: Boolean = false) = TextView(this).apply {
        text = t
        textSize = groesse
        gravity = Gravity.CENTER
        setTextColor(if (nacht()) Color.WHITE else Color.BLACK) // die Vorgabe des Systems ist zu blass
        if (fett) setTypeface(typeface, Typeface.BOLD)
    }

    /** Dunkle Darstellung? Vor Android 10 gibt es nur die helle (values/stil.xml). */
    private fun nacht() = Build.VERSION.SDK_INT >= 29 &&
        resources.configuration.uiMode and Configuration.UI_MODE_NIGHT_MASK == Configuration.UI_MODE_NIGHT_YES

    /** Grund hinter Status- und Navigationsleiste samt Farbe ihrer Zeichen; die Wertungsmaske setzt ihre eigenen. */
    private fun faerbeRaender() {
        wurzel.setBackgroundColor(if (nacht()) NACHT else Color.WHITE)
        WindowCompat.getInsetsController(window, wurzel).run { isAppearanceLightStatusBars = !nacht(); isAppearanceLightNavigationBars = !nacht() }
    }

    private fun knopf(t: Int, tu: () -> Unit) = Button(this).apply {
        setText(t)
        isAllCaps = false
        textSize = 18f
        minHeight = dp(56)
        setOnClickListener { tu() }
    }

    private fun pinFeld() = EditText(this).apply {
        setHint(R.string.pin)
        inputType = InputType.TYPE_CLASS_NUMBER or InputType.TYPE_NUMBER_VARIATION_PASSWORD
        filters = arrayOf(InputFilter.LengthFilter(8))
        textSize = 22f
    }

    private fun spalte(vararg v: View) = LinearLayout(this).apply {
        orientation = LinearLayout.VERTICAL
        setPadding(dp(24), dp(8), dp(24), 0)
        v.forEach { addView(it, LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT)) }
    }

    private fun zeigeDecke(vararg v: View) {
        entferneDecke()
        val s = spalte(*v)
        s.gravity = Gravity.CENTER
        for (i in 0 until s.childCount) (s.getChildAt(i).layoutParams as LinearLayout.LayoutParams).setMargins(0, dp(8), 0, dp(8))
        decke = ScrollView(this).apply {
            isFillViewport = true
            isClickable = true
            setBackgroundColor(if (nacht()) NACHT else Color.WHITE)
            addView(s)
        }
        wurzel.addView(decke, FrameLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.MATCH_PARENT))
    }

    private fun entferneDecke() {
        for (x in listOf(pinfeld, meldung, fuss)) (x.parent as? ViewGroup)?.removeView(x)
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
}
