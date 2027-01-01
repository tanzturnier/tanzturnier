// QR-Codes zeigen und mit der Kamera lesen. Was darin steht, weiß nur Film.kt.
package de.tanzturnier.digi

import android.annotation.SuppressLint
import android.content.Context
import android.graphics.Canvas
import android.graphics.Color
import android.graphics.ImageFormat
import android.graphics.Paint
import android.graphics.Rect
import android.hardware.camera2.CameraCaptureSession
import android.hardware.camera2.CameraCharacteristics
import android.hardware.camera2.CameraDevice
import android.hardware.camera2.CameraManager
import android.hardware.camera2.CameraMetadata
import android.hardware.camera2.CaptureRequest
import android.media.Image
import android.media.ImageReader
import android.os.Handler
import android.os.HandlerThread
import android.util.Size
import android.view.Surface
import android.view.SurfaceHolder
import android.view.SurfaceView
import android.view.View
import com.google.zxing.BarcodeFormat
import com.google.zxing.BinaryBitmap
import com.google.zxing.DecodeHintType
import com.google.zxing.EncodeHintType
import com.google.zxing.LuminanceSource
import com.google.zxing.PlanarYUVLuminanceSource
import com.google.zxing.ReaderException
import com.google.zxing.common.BitMatrix
import com.google.zxing.common.HybridBinarizer
import com.google.zxing.qrcode.QRCodeReader
import com.google.zxing.qrcode.QRCodeWriter
import com.google.zxing.qrcode.decoder.ErrorCorrectionLevel

object Qr {
    const val RUHEZONE = 4
    /** Ein Punkt je Modul, samt Ruhezone. */
    fun code(text: String): BitMatrix = QRCodeWriter().encode(text, BarcodeFormat.QR_CODE, 0, 0, mapOf(EncodeHintType.ERROR_CORRECTION to ErrorCorrectionLevel.M, EncodeHintType.MARGIN to RUHEZONE))
    fun lies(bild: LuminanceSource): String? = try {
        QRCodeReader().decode(BinaryBitmap(HybridBinarizer(bild)), mapOf(DecodeHintType.TRY_HARDER to true, DecodeHintType.CHARACTER_SET to "ISO-8859-1")).text
    } catch (e: ReaderException) { null }
}

/** QR-Film, fünf Bilder je Sekunde, immer schwarz auf weiß; ganze Pixel je Modul, damit keine Kante verschwimmt. */
@SuppressLint("ViewConstructor")
class Filmbild(kontext: Context, bilder: List<String>, private val nummer: (Int) -> Unit) : View(kontext) {
    private val codes = bilder.map { Qr.code(it) }
    private var i = 0
    private val stift = Paint().apply { isAntiAlias = false; color = Color.BLACK }
    private val takt = object : Runnable { override fun run() { i = (i + 1) % codes.size; nummer(i + 1); invalidate(); postDelayed(this, BILD_MS) } }

    override fun onAttachedToWindow() { super.onAttachedToWindow(); nummer(i + 1); if (codes.size > 1) postDelayed(takt, BILD_MS) }
    override fun onDetachedFromWindow() { removeCallbacks(takt); super.onDetachedFromWindow() }
    override fun onDraw(c: Canvas) {
        c.drawColor(Color.WHITE)
        val m = codes[i]
        val modul = maxOf(1, minOf(width, height) / m.width)
        val x0 = (width - modul * m.width) / 2
        val y0 = (height - modul * m.height) / 2
        for (y in 0 until m.height) for (x in 0 until m.width) if (m[x, y]) c.drawRect(Rect(x0 + x * modul, y0 + y * modul, x0 + (x + 1) * modul, y0 + (y + 1) * modul), stift)
    }

    companion object { const val BILD_MS = 200L }
}

/** Die Helligkeitsebene; die letzte Zeile darf kürzer sein als der Zeilenabstand. */
fun helligkeit(puffer: java.nio.ByteBuffer, zeilenabstand: Int, breite: Int, hoehe: Int): LuminanceSource {
    val daten = ByteArray(zeilenabstand * hoehe)
    puffer.get(daten, 0, minOf(puffer.remaining(), daten.size))
    return PlanarYUVLuminanceSource(daten, zeilenabstand, hoehe, 0, 0, breite, hoehe, false)
}

/**
 * Kamerabild, aus dem laufend QR-Codes gelesen werden. Die Kamera ist nur offen, solange die Fläche zu sehen ist: Beim Schließen
 * der Seite und im Hintergrund nimmt Android die Fläche weg. [gelesen] und [fehlt] kommen auf dem Hauptthread an.
 */
@SuppressLint("ViewConstructor", "MissingPermission") // geöffnet wird erst nach der Erlaubnis (MainActivity.erbitteKamera)
class Kamera(kontext: Context, private val gelesen: (String) -> Unit, private val fehlt: () -> Unit) : SurfaceView(kontext), SurfaceHolder.Callback {
    private val dienst = kontext.getSystemService(Context.CAMERA_SERVICE) as CameraManager
    private val wahl: Triple<String, Size, Int>? = try { waehle() } catch (e: Exception) { null } // Kennung, Bildgröße, Drehung; manche Geräte melden sich gar nicht
    private var lauf: Lauf? = null

    init { holder.addCallback(this); wahl?.let { holder.setFixedSize(it.second.width, it.second.height) } }

    private fun waehle(): Triple<String, Size, Int>? {
        val alle = dienst.cameraIdList.map { it to dienst.getCameraCharacteristics(it) }
        val (id, k) = alle.find { it.second[CameraCharacteristics.LENS_FACING] == CameraMetadata.LENS_FACING_BACK } ?: alle.firstOrNull() ?: return null
        val moeglich = k[CameraCharacteristics.SCALER_STREAM_CONFIGURATION_MAP] ?: return null
        val lesbar = moeglich.getOutputSizes(ImageFormat.YUV_420_888).orEmpty().toList()
        val zeigbar = moeglich.getOutputSizes(SurfaceHolder::class.java).orEmpty().toSet()
        val groessen = lesbar.filter { it in zeigbar }.ifEmpty { lesbar }
        val groesse = groessen.filter { it.width <= 1280 && it.height <= 960 }.maxByOrNull { it.width * it.height } ?: groessen.minByOrNull { it.width * it.height } ?: return null
        return Triple(id, groesse, k[CameraCharacteristics.SENSOR_ORIENTATION] ?: 0)
    }

    /** Das Bild bleibt unverzerrt; gedreht wird es von Android. */
    override fun onMeasure(b: Int, h: Int) {
        val breit = MeasureSpec.getSize(b)
        val hoch = MeasureSpec.getSize(h)
        val (_, g, sensor) = wahl ?: return setMeasuredDimension(breit, hoch)
        val quer = (sensor - (display?.rotation ?: Surface.ROTATION_0) * 90) % 180 == 0
        val x = if (quer) g.width else g.height
        val y = if (quer) g.height else g.width
        val mass = minOf(breit.toFloat() / x, hoch.toFloat() / y)
        setMeasuredDimension((x * mass).toInt(), (y * mass).toInt())
    }

    override fun surfaceCreated(h: SurfaceHolder) {}
    override fun surfaceChanged(h: SurfaceHolder, format: Int, b: Int, hoch: Int) {
        if (lauf != null) return
        val w = wahl ?: run { post { fehlt() }; return }
        lauf = Lauf(w.first, w.second, h.surface).also { it.starte() }
    }
    override fun surfaceDestroyed(h: SurfaceHolder) { lauf?.beende(); lauf = null }

    /** Einmal öffnen bis schließen, alles auf dem eigenen Thread. */
    private inner class Lauf(private val id: String, groesse: Size, private val flaeche: Surface) {
        private val thread = HandlerThread("kamera").apply { start() }
        private val h = Handler(thread.looper)
        private val leser = ImageReader.newInstance(groesse.width, groesse.height, ImageFormat.YUV_420_888, 2)
        private var geraet: CameraDevice? = null
        private var oeffnet = false // bis die Antwort da ist, muss der Thread leben, sonst bliebe die Kamera offen
        @Volatile private var zu = false

        private fun scheitere() { this@Kamera.post { if (!zu) fehlt() } }
        private fun versuche(tu: () -> Unit) = try { tu() } catch (e: Exception) { oeffnet = false; scheitere() } // Kamera belegt, abgeschaltet oder abgezogen

        private fun weg(g: CameraDevice?) { g?.close(); geraet = null; if (zu && !oeffnet) thread.quitSafely() }

        fun starte() = h.post {
            leser.setOnImageAvailableListener({ l ->
                // Nur das jüngste Bild: Was während des Lesens kam, verfällt.
                val text = try { l.acquireLatestImage()?.use { lies(it) } } catch (e: IllegalStateException) { null }
                if (text != null) this@Kamera.post { if (!zu) gelesen(text) }
            }, h)
            versuche {
                oeffnet = true
                dienst.openCamera(id, object : CameraDevice.StateCallback() {
                    override fun onOpened(g: CameraDevice) { oeffnet = false; if (zu) weg(g) else { geraet = g; versuche { zeige(g) } } }
                    override fun onDisconnected(g: CameraDevice) { oeffnet = false; weg(g); scheitere() }
                    override fun onError(g: CameraDevice, fehler: Int) { oeffnet = false; weg(g); scheitere() }
                }, h)
            }
        }
        private fun lies(b: Image) = b.planes[0].let { Qr.lies(helligkeit(it.buffer, it.rowStride, b.width, b.height)) }

        @Suppress("DEPRECATION") // der Nachfolger braucht Android 9
        private fun zeige(g: CameraDevice) = g.createCaptureSession(listOf(flaeche, leser.surface), object : CameraCaptureSession.StateCallback() {
            override fun onConfigured(s: CameraCaptureSession) {
                if (zu) return
                versuche {
                    s.setRepeatingRequest(g.createCaptureRequest(CameraDevice.TEMPLATE_PREVIEW).apply {
                        addTarget(flaeche)
                        addTarget(leser.surface)
                        set(CaptureRequest.CONTROL_AF_MODE, CaptureRequest.CONTROL_AF_MODE_CONTINUOUS_PICTURE)
                    }.build(), null, h)
                }
            }
            override fun onConfigureFailed(s: CameraCaptureSession) = scheitere()
        }, h)

        fun beende() {
            zu = true
            h.post { weg(geraet); leser.close() }
        }
    }
}
