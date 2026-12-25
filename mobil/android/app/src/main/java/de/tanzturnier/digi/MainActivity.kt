package de.tanzturnier.digi

import android.Manifest
import android.annotation.SuppressLint
import android.app.AlertDialog
import android.content.BroadcastReceiver
import android.content.Context
import android.content.Intent
import android.content.IntentFilter
import android.content.pm.PackageManager
import android.content.res.Configuration
import android.graphics.Color
import android.graphics.Typeface
import android.net.http.SslCertificate
import android.net.http.SslError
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
import android.webkit.JavascriptInterface
import android.webkit.JsResult
import android.webkit.RenderProcessGoneDetail
import android.webkit.SslErrorHandler
import android.webkit.WebChromeClient
import android.webkit.WebResourceError
import android.webkit.WebResourceRequest
import android.webkit.WebResourceResponse
import android.webkit.WebView
import android.webkit.WebViewClient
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

/** Startseite und Hülle um die Digi-Seite des Turnierrechners: verbinden, festhalten, wach halten. Gewertet wird in der Seite selbst. */
class MainActivity : ComponentActivity(), Umgebung, Netz.Ereignisse {
    private lateinit var einstellungen: Einstellungen
    private lateinit var sperre: Sperre
    private lateinit var wurzel: FrameLayout
    private var web: WebView? = null
    private var decke: View? = null            // liegt über der Webseite: Startseite oder Verbindungsfehler
    private var dialog: AlertDialog? = null
    private lateinit var netz: Netz
    internal lateinit var zentrale: Zentrale
    private var schein: String? = null         // für die nächste Anmeldung der Seite, danach verbraucht
    private var gezeigt: Startbild? = null     // steht gerade auf der Startseite
    private lateinit var pinfeld: EditText     // bleibt beim Neuzeichnen erhalten: Es wird gerade getippt
    private lateinit var meldung: TextView
    private lateinit var fuss: TextView
    private var sucheAb = 0L
    private var freigegeben = false            // Turnierleitung hat die PIN eingegeben, bis „Zurück zur Wertung“
    private var ladefehler = false
    private var geladen = false
    private var imVordergrund = false
    private var akku: Pair<Double, Boolean>? = null
    private val bremse = Versuchsbremse()
    private val geste = Eckgeste()
    private val takt = Handler(Looper.getMainLooper())
    private val nochmal = Runnable { lade() }
    private val frist = Runnable { zentrale.wertung?.let { if (!geladen && !ladefehler) meldeFehler(getString(R.string.nicht_erreichbar_text, zentrale.rechnername(it))) } }
    private val puls = object : Runnable {
        override fun run() {
            takt.postDelayed(this, PULS_MS)
            // Manche Geräte suchen nach einer Weile still nicht mehr weiter.
            if (zentrale.verbunden) sucheAb = jetzt() else if (jetzt() - sucheAb > 30_000) { sucheAb = jetzt(); netz.sucheNeu() }
            zentrale.takt(jetzt())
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
            meldeAkku()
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
        wurzel.setBackgroundColor(if (nacht()) Color.BLACK else Color.WHITE) // auch hinter Status- und Navigationsleiste
        setContentView(wurzel)
        WindowCompat.getInsetsController(window, wurzel).isAppearanceLightStatusBars = !nacht()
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
        if (zentrale.wertung == null) zeigeStart() else lade()
        netz.starte()
        einstellungen.vonHand?.let { zentrale.gefunden(it, jetzt()) }
        sucheAb = jetzt()
        puls.run()
    }

    override fun onResume() {
        super.onResume()
        imVordergrund = true
        web?.onResume()
        haltFest()
    }

    override fun onPause() {
        imVordergrund = false
        web?.onPause()
        super.onPause()
    }

    override fun onDestroy() {
        netz.stoppe()
        takt.removeCallbacksAndMessages(null)
        dialog?.dismiss()
        unregisterReceiver(akkuEmpfaenger)
        web?.destroy()
        super.onDestroy()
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
            // Erst nach dem Loslassen öffnen, sonst bekäme die Seite kein Ende des Tipps.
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
                add(R.string.m_neuladen to { zurueckZurWertung(); lade() })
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
            .setPositiveButton(R.string.verlassen) { _, _ -> zurueckZurWertung(); verlasseSeite("") }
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
    override fun holeAuftrag() { if (geladen) web?.evaluateJavascript("if (typeof abgleich === 'function') { abgleich(); }", null) }

    override fun geraet(): Nachricht {
        val (wlan, signal) = netz.wlanStand()
        return mapOf(
            "system" to "Android ${Build.VERSION.RELEASE}, ${Build.MODEL}", "app" to BuildConfig.VERSION_NAME, "ip" to netz.ip,
            "wlan" to wlan, "signal" to signal, "akku" to (akku?.let { (it.first * 100).toInt() } ?: -1), "laedt" to (akku?.second == true),
        )
    }

    override fun oeffneSeite(r: Rechner, schein: String?) {
        pinfeld.text.clear()
        meldung.text = ""
        (getSystemService(INPUT_METHOD_SERVICE) as InputMethodManager).hideSoftInputFromWindow(wurzel.windowToken, 0)
        this.schein = schein
        entferneDecke()
        lade()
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

    private fun verlasseSeite(text: String) {
        if (zentrale.wertung == null) return
        takt.removeCallbacks(nochmal)
        takt.removeCallbacks(frist)
        geladen = false
        ladefehler = false
        schein = null
        gezeigt = null
        web?.loadUrl("about:blank")
        meldung.text = text
        zentrale.zurueck(jetzt())
    }

    /** Ruft die Digi-Seite auf, sobald sie niemanden mehr angemeldet hat (digi.js, appBruecke). */
    private inner class Bruecke {
        @JavascriptInterface fun zurStartseite(text: String?) { takt.post { if (geladen) verlasseSeite(text.orEmpty()) } }
    }

    // --- Webseite --------------------------------------------------------------------
    private fun lade() {
        takt.removeCallbacks(nochmal)
        val a = zentrale.wertung ?: return
        ladefehler = false
        geladen = false
        if (decke == null || web == null) zeigeDecke(text(getString(R.string.verbinde, zentrale.rechnername(a)), 18f))
        (web ?: baueWeb()).loadUrl(a.seite(System.currentTimeMillis(), schein))
        takt.removeCallbacks(frist)
        takt.postDelayed(frist, 12_000) // auch wenn das WebView gar nichts meldet, etwa bei blockierter Umleitung
    }

    private fun meldeFehler(text: String) {
        if (zentrale.wertung == null) return
        ladefehler = true
        zeigeDecke(
            text(getString(R.string.nicht_erreichbar), 24f, true),
            text(text, 17f),
            knopf(R.string.erneut) { lade() },
            text(getString(R.string.menue_hinweis), 14f),
        )
        takt.removeCallbacks(nochmal)
        takt.postDelayed(nochmal, 3000)
    }

    @SuppressLint("SetJavaScriptEnabled") // die Digi-Seite ist die App; fremde Adressen lädt das WebView nicht
    private fun baueWeb(): WebView {
        val w = WebView(this)
        w.settings.apply {
            javaScriptEnabled = true
            domStorageEnabled = true // Entwürfe und Sitzung überstehen Netzausfall und Neustart
            allowFileAccess = false
            allowContentAccess = false
            setSupportZoom(false)
            textZoom = 100 // die Seite hat eigene Schriftstufen
            userAgentString = "$userAgentString TanzturnierDigi/${BuildConfig.VERSION_NAME} (Android)"
        }
        w.addJavascriptInterface(Bruecke(), "TanzturnierApp") // geladen wird nur der Turnierrechner mit dem erwarteten Zertifikat
        w.isLongClickable = false
        w.setOnLongClickListener { true }
        w.webViewClient = object : WebViewClient() {
            override fun shouldOverrideUrlLoading(v: WebView, r: WebResourceRequest) = zentrale.wertung?.gehoertDazu(r.url.toString()) != true

            override fun onReceivedError(v: WebView, r: WebResourceRequest, f: WebResourceError) {
                val a = zentrale.wertung ?: return
                if (r.isForMainFrame) meldeFehler(getString(R.string.nicht_erreichbar_text, zentrale.rechnername(a)))
            }

            /** Das Zertifikat hat der Rechner selbst ausgestellt: nur weiter, wenn es genau das erwartete ist. */
            @SuppressLint("WebViewClientOnReceivedSslError")
            override fun onReceivedSslError(v: WebView, h: SslErrorHandler, f: SslError) {
                val a = zentrale.wertung
                val roh = if (Build.VERSION.SDK_INT >= 29) f.certificate.x509Certificate?.encoded
                else SslCertificate.saveState(f.certificate)?.getByteArray("x509-certificate")
                if (a != null && a.gehoertDazu(f.url) && roh != null && sha256(roh) == a.k) { h.proceed(); return }
                h.cancel()
                if (a != null) meldeFehler(getString(R.string.fremd, zentrale.rechnername(a)))
            }

            override fun onReceivedHttpError(v: WebView, r: WebResourceRequest, antwort: WebResourceResponse) {
                val a = zentrale.wertung ?: return
                if (r.isForMainFrame) meldeFehler(getString(R.string.kein_digi, zentrale.rechnername(a)))
            }

            override fun onPageFinished(v: WebView, url: String) {
                val a = zentrale.wertung ?: return
                if (ladefehler || geladen || !a.gehoertDazu(url)) return
                // Kein Fehler, aber eine fremde Seite (z. B. Anmeldung eines Gast-WLANs)?
                v.evaluateJavascript(PRUEFUNG) { digi ->
                    if (ladefehler || zentrale.wertung != a) return@evaluateJavascript
                    if (digi != "1") {
                        meldeFehler(if (digi == "0") getString(R.string.webview_alt) else getString(R.string.kein_digi, zentrale.rechnername(a)))
                        return@evaluateJavascript
                    }
                    geladen = true
                    schein = null // verbraucht
                    entferneDecke()
                    meldeAkku()
                }
            }

            override fun onRenderProcessGone(v: WebView, d: RenderProcessGoneDetail): Boolean {
                // Speicher knapp oder Absturz der Seite: neu aufbauen, die App selbst läuft weiter.
                wurzel.removeView(v)
                v.destroy()
                web = null
                takt.post { lade() }
                return true
            }
        }
        w.webChromeClient = object : WebChromeClient() {
            // Neuladen ist hier immer gewollt, Entwürfe liegen im Speicher der Seite.
            override fun onJsBeforeUnload(v: WebView, url: String, text: String, r: JsResult): Boolean { r.confirm(); return true }
        }
        web = w
        wurzel.addView(w, 0, FrameLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.MATCH_PARENT))
        return w
    }

    private fun meldeAkku() {
        val (stand, laedt) = akku ?: return
        if (geladen) web?.evaluateJavascript("if (typeof setzeAkku === 'function') setzeAkku($stand, $laedt)", null)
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
            setBackgroundColor(if (nacht()) Color.BLACK else Color.WHITE)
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

    private companion object {
        /** 1 = Digi-Seite, 0 = Digi-Seite, aber WebView zu alt (vor Chrome 86 bliebe sie leer), sonst fremde Seite. */
        const val PRUEFUNG = "typeof abgleich === 'function' && document.getElementById('wurzel') ? (Element.prototype.replaceChildren ? 1 : 0) : -1"
    }
}
