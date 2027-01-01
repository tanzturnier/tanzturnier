package de.tanzturnier.digi

import android.Manifest
import android.app.Activity
import android.app.ActivityManager
import android.app.admin.DeviceAdminReceiver
import android.app.admin.DevicePolicyManager
import android.content.ComponentName
import android.content.Context
import android.content.Intent
import android.content.IntentFilter
import android.content.pm.PackageManager
import android.os.Build
import android.os.UserManager

/** Empfänger für `adb shell dpm set-device-owner de.tanzturnier.digi/.Geraeteverwaltung`. */
class Geraeteverwaltung : DeviceAdminReceiver()

/**
 * Hält die App fest.
 * Vereinsgerät (App ist Geräteinhaber): Sperrmodus ohne Home, Übersicht, Benachrichtigungen und Ausschaltmenü.
 * Sonst: Bildschirm anheften, Android fragt nach und lässt das Lösen per Tastenkombination immer zu.
 */
class Sperre(private val a: Activity) {
    private val dpm = a.getSystemService(Context.DEVICE_POLICY_SERVICE) as DevicePolicyManager
    private val am = a.getSystemService(Context.ACTIVITY_SERVICE) as ActivityManager
    private val admin = ComponentName(a, Geraeteverwaltung::class.java)
    private val start = ComponentName(a.packageName, "de.tanzturnier.digi.Startbildschirm")

    val vereinsgeraet: Boolean get() = dpm.isDeviceOwnerApp(a.packageName)
    val aktiv: Boolean get() = am.lockTaskModeState != ActivityManager.LOCK_TASK_MODE_NONE

    fun sperren() {
        if (vereinsgeraet) richteEin()
        if (!aktiv) try { a.startLockTask() } catch (e: IllegalStateException) { /* nicht im Vordergrund: onResume versucht es wieder */ }
    }

    fun loesen() {
        if (aktiv) try { a.stopLockTask() } catch (e: RuntimeException) { /* schon gelöst */ }
        if (vereinsgeraet) {
            dpm.clearPackagePersistentPreferredActivities(admin, a.packageName)
            dpm.clearUserRestriction(admin, UserManager.DISALLOW_SAFE_BOOT)
            schalteStartbildschirm(false)
        }
    }

    /** Gibt das Gerät ganz frei; danach ist die App eine gewöhnliche App. */
    @Suppress("DEPRECATION") // einziger Weg ohne Zurücksetzen des Geräts
    fun entferneEinrichtung() {
        loesen()
        dpm.setLockTaskPackages(admin, emptyArray())
        dpm.clearDeviceOwnerApp(a.packageName)
    }

    private fun richteEin() {
        dpm.setLockTaskPackages(admin, arrayOf(a.packageName))
        // Uhr und Akku bleiben sichtbar, sonst nichts: auch das Ausschaltmenü ist zu.
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.P)
            dpm.setLockTaskFeatures(admin, DevicePolicyManager.LOCK_TASK_FEATURE_SYSTEM_INFO)
        dpm.addUserRestriction(admin, UserManager.DISALLOW_SAFE_BOOT) // im abgesicherten Modus liefe die App nicht
        // Standort für den WLAN-Namen, Kamera für den QR-Film
        for (r in listOf(Manifest.permission.ACCESS_COARSE_LOCATION, Manifest.permission.ACCESS_FINE_LOCATION, Manifest.permission.CAMERA))
            dpm.setPermissionGrantState(admin, a.packageName, r, DevicePolicyManager.PERMISSION_GRANT_STATE_GRANTED)
        schalteStartbildschirm(true)
        val filter = IntentFilter(Intent.ACTION_MAIN).apply {
            addCategory(Intent.CATEGORY_HOME)
            addCategory(Intent.CATEGORY_DEFAULT)
        }
        dpm.clearPackagePersistentPreferredActivities(admin, a.packageName) // sonst sammeln sich gleiche Einträge
        dpm.addPersistentPreferredActivity(admin, filter, start)
    }

    private fun schalteStartbildschirm(an: Boolean) = a.packageManager.setComponentEnabledSetting(
        start,
        if (an) PackageManager.COMPONENT_ENABLED_STATE_ENABLED else PackageManager.COMPONENT_ENABLED_STATE_DISABLED,
        PackageManager.DONT_KILL_APP,
    )
}
