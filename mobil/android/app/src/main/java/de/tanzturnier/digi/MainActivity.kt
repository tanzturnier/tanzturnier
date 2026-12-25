package de.tanzturnier.digi

import android.annotation.SuppressLint
import android.app.AlertDialog
import android.content.BroadcastReceiver
import android.content.Context
import android.content.Intent
import android.content.IntentFilter
import android.graphics.Typeface
import android.os.BatteryManager
import android.os.Bundle
import android.os.Handler
import android.os.Looper
import android.os.SystemClock
import android.text.InputFilter
import android.text.InputType
import android.util.TypedValue
import android.view.Gravity
import android.view.MotionEvent
import android.view.View
import android.view.ViewGroup
import android.view.WindowManager
import android.view.inputmethod.EditorInfo
import android.webkit.JsResult
import android.webkit.RenderProcessGoneDetail
import android.webkit.WebChromeClient
import android.webkit.WebResourceError
import android.webkit.WebResourceRequest
import android.webkit.WebResourceResponse
import android.webkit.WebView
import android.webkit.WebViewClient
import android.widget.Button
import android.widget.EditText
import android.widget.FrameLayout
import android.widget.LinearLayout
import android.widget.ScrollView
import android.widget.TextView
import androidx.activity.ComponentActivity
import androidx.activity.OnBackPressedCallback
import androidx.core.view.ViewCompat
import androidx.core.view.WindowInsetsCompat
import com.journeyapps.barcodescanner.ScanContract
import com.journeyapps.barcodescanner.ScanOptions

/** Hülle um die Digi-Seite des Turnierrechners: verbinden, festhalten, wach halten. Gewertet wird in der Seite selbst. */
class MainActivity : ComponentActivity() {
    private lateinit var einstellungen: Einstellungen
    private lateinit var sperre: Sperre
    private lateinit var wurzel: FrameLayout
    private var web: WebView? = null
    private var decke: View? = null            // liegt über der Webseite: Einrichtung oder Verbindungsfehler
    private var dialog: AlertDialog? = null
    private var adresse: Adresse? = null
    private var freigegeben = false            // Turnierleitung hat die PIN eingegeben, bis „Zurück zur Wertung“
    private var ladefehler = false
    private var geladen = false
    private var imVordergrund = false
    private var akku: Pair<Double, Boolean>? = null
    private val bremse = Versuchsbremse()
    private val geste = Eckgeste()
    private val takt = Handler(Looper.getMainLooper())
    private val nochmal = Runnable { lade() }
    private val frist = Runnable { adresse?.let { if (!geladen && !ladefehler) meldeFehler(getString(R.string.nicht_erreichbar_text, it.anzeige)) } }

    private val scanner = registerForActivityResult(ScanContract()) { r ->
        r.contents?.let { verbinde(it) }
    }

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
        setContentView(wurzel)
        // „Zurück“ verlässt die App nie; hinaus geht es nur über das Menü.
        onBackPressedDispatcher.addCallback(this, object : OnBackPressedCallback(true) {
            override fun handleOnBackPressed() {}
        })
        registerReceiver(akkuEmpfaenger, IntentFilter(Intent.ACTION_BATTERY_CHANGED))

        adresse = einstellungen.ursprung?.let { Adresse(it) }
        if (adresse == null) zeigeEinrichtung() else lade()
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
        takt.removeCallbacksAndMessages(null)
        dialog?.dismiss()
        unregisterReceiver(akkuEmpfaenger)
        web?.destroy()
        super.onDestroy()
    }

    /** Sperrt, sobald eine PIN gesetzt und ein Turnierrechner gewählt ist, also auch bei jedem Neustart der App. */
    private fun haltFest() {
        if (imVordergrund && !freigegeben && adresse != null && einstellungen.hatPin) sperre.sperren()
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
        if (adresse == null || dialog?.isShowing == true) return
        if (freigegeben || !einstellungen.hatPin) zeigeMenue() else fragePin()
    }

    private fun fragePin() {
        val feld = pinFeld(R.string.pin)
        val meldung = TextView(this)
        val d = AlertDialog.Builder(this).setTitle(R.string.pin_eingeben).setView(spalte(feld, meldung))
            .setPositiveButton(R.string.weiter, null).setNegativeButton(R.string.abbrechen, null).create()
        zeige(d)
        val pruefe = {
            val jetzt = SystemClock.elapsedRealtime()
            val warten = bremse.wartezeit(jetzt)
            when {
                warten > 0 -> meldung.text = getString(R.string.pin_warten, warten)
                einstellungen.stimmtPin(feld.text.toString()) -> {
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
        val hatPin = einstellungen.hatPin
        val punkte = buildList<Pair<Int, () -> Unit>> {
            add(R.string.m_weiter to { zurueckZurWertung() })
            add(R.string.m_neuladen to { freigegeben = false; haltFest(); lade() })
            add(R.string.m_rechner to { sperre.loesen(); zeigeEinrichtung() })
            add((if (hatPin) R.string.m_pin else R.string.m_pin_setzen) to { legePinFest { zurueckZurWertung() } })
            if (hatPin) add(R.string.m_ohne to { sperre.loesen(); einstellungen.loeschePin(); zurueckZurWertung() })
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

    // --- PIN festlegen ------------------------------------------------------------
    private fun frageSperre() = zeige(
        AlertDialog.Builder(this).setTitle(R.string.sperre_frage)
            .setMessage(if (sperre.vereinsgeraet) R.string.sperre_frage_voll else R.string.sperre_frage_einfach)
            .setPositiveButton(R.string.pin_festlegen) { _, _ -> legePinFest { zurueckZurWertung() } }
            .setNegativeButton(R.string.ohne_sperre) { _, _ -> einstellungen.ohneSperre = true }.create(),
    )

    private fun legePinFest(danach: () -> Unit) {
        val eins = pinFeld(R.string.pin)
        val zwei = pinFeld(R.string.pin_wiederholen)
        val meldung = TextView(this)
        val d = AlertDialog.Builder(this).setTitle(R.string.pin_neu).setMessage(R.string.pin_neu_text).setView(spalte(eins, zwei, meldung))
            .setPositiveButton(R.string.speichern, null).setNegativeButton(R.string.abbrechen) { _, _ -> danach() }.create()
        zeige(d)
        d.getButton(AlertDialog.BUTTON_POSITIVE).setOnClickListener {
            val pin = eins.text.toString()
            when {
                !Pin.formGueltig(pin) -> meldung.setText(R.string.pin_form)
                pin != zwei.text.toString() -> meldung.setText(R.string.pin_ungleich)
                else -> { einstellungen.setzePin(pin); d.dismiss(); danach() }
            }
        }
        tastatur(d, eins)
    }

    // --- Einrichtung ---------------------------------------------------------------
    private fun zeigeEinrichtung() {
        takt.removeCallbacks(nochmal)
        takt.removeCallbacks(frist)
        freigegeben = false
        // Ohne Adresse sperrt haltFest() nicht. Gespeichert bleibt die alte, bis eine neue Verbindung sie ersetzt.
        adresse = null
        web?.loadUrl("about:blank")
        val feld = EditText(this).apply {
            setHint(R.string.adresse_beispiel)
            inputType = InputType.TYPE_CLASS_TEXT or InputType.TYPE_TEXT_VARIATION_URI
            imeOptions = EditorInfo.IME_ACTION_GO
            isSingleLine = true
            setText(einstellungen.ursprung?.let { Adresse(it).anzeige } ?: "")
            setOnEditorActionListener { _, _, _ -> verbinde(text.toString()); true }
        }
        zeigeDecke(
            text(getString(R.string.einrichten_titel), 24f, true),
            text(getString(R.string.einrichten_text), 17f),
            knopf(R.string.qr_scannen) {
                scanner.launch(
                    ScanOptions().setDesiredBarcodeFormats(ScanOptions.QR_CODE).setPrompt(getString(R.string.scan_text))
                        .setBeepEnabled(false).setOrientationLocked(false),
                )
            },
            text(getString(R.string.oder_adresse), 15f),
            feld,
            knopf(R.string.verbinden) { verbinde(feld.text.toString()) },
        )
    }

    private fun verbinde(eingabe: String) {
        val neu = Adresse.lies(eingabe)
        if (neu == null) {
            zeige(AlertDialog.Builder(this).setMessage(R.string.adresse_ungueltig).setPositiveButton(R.string.weiter, null).create())
            return
        }
        adresse = neu
        einstellungen.ursprung = neu.ursprung
        lade()
        if (einstellungen.hatPin) haltFest() else if (!einstellungen.ohneSperre) frageSperre()
    }

    // --- Webseite --------------------------------------------------------------------
    private fun lade() {
        takt.removeCallbacks(nochmal)
        val a = adresse ?: return
        ladefehler = false
        geladen = false
        if (decke == null || web == null) zeigeDecke(text(getString(R.string.verbinde, a.anzeige), 18f))
        (web ?: baueWeb()).loadUrl(a.seite(System.currentTimeMillis()))
        takt.removeCallbacks(frist)
        takt.postDelayed(frist, 12_000) // auch wenn das WebView gar nichts meldet, etwa bei blockierter Umleitung
    }

    private fun meldeFehler(text: String) {
        if (adresse == null) return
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
        w.isLongClickable = false
        w.setOnLongClickListener { true }
        w.webViewClient = object : WebViewClient() {
            override fun shouldOverrideUrlLoading(v: WebView, r: WebResourceRequest) = adresse?.gehoertDazu(r.url.toString()) != true

            override fun onReceivedError(v: WebView, r: WebResourceRequest, f: WebResourceError) {
                val a = adresse ?: return
                if (r.isForMainFrame) meldeFehler(getString(R.string.nicht_erreichbar_text, a.anzeige))
            }

            override fun onReceivedHttpError(v: WebView, r: WebResourceRequest, antwort: WebResourceResponse) {
                val a = adresse ?: return
                if (r.isForMainFrame) meldeFehler(getString(R.string.kein_digi, a.anzeige))
            }

            override fun onPageFinished(v: WebView, url: String) {
                val a = adresse ?: return
                if (ladefehler || geladen || !a.gehoertDazu(url)) return
                // Kein Fehler, aber eine fremde Seite (z. B. Anmeldung eines Gast-WLANs)?
                v.evaluateJavascript("typeof abgleich === 'function' && !!document.getElementById('wurzel')") { digi ->
                    if (ladefehler || adresse != a) return@evaluateJavascript
                    if (digi != "true") { meldeFehler(getString(R.string.kein_digi, a.anzeige)); return@evaluateJavascript }
                    geladen = true
                    adresse = Adresse(a.ursprung) // Einmal-Token ist verbraucht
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
        if (fett) setTypeface(typeface, Typeface.BOLD)
    }

    private fun knopf(t: Int, tu: () -> Unit) = Button(this).apply {
        setText(t)
        isAllCaps = false
        textSize = 18f
        minHeight = dp(56)
        setOnClickListener { tu() }
    }

    private fun pinFeld(hinweis: Int) = EditText(this).apply {
        setHint(hinweis)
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
            val farbe = TypedValue()
            theme.resolveAttribute(android.R.attr.colorBackground, farbe, true)
            setBackgroundColor(farbe.data)
            addView(s)
        }
        wurzel.addView(decke, FrameLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.MATCH_PARENT))
    }

    private fun entferneDecke() {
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
