import java.time.LocalDateTime
import java.time.ZoneOffset
import java.time.format.DateTimeFormatter

plugins {
    id("com.android.application")
}

// Fassung wie beim Hauptprogramm (JJ.MMTT.HHMM, immer UTC+1, cmake/Version.cmake): paket.sh übergibt die Nummer
// des Commits, sonst zählt die Uhrzeit. Der versionCode zählt Minuten und steigt damit immer.
val schema: DateTimeFormatter = DateTimeFormatter.ofPattern("yy.MMdd.HHmm")
val bauzeit: LocalDateTime = (findProperty("digiVersion") as String?)?.let { LocalDateTime.parse(it, schema) }
    ?: LocalDateTime.now(ZoneOffset.ofHours(1))
val schluesseldatei: String? = System.getenv("DIGI_KEYSTORE")

android {
    namespace = "de.tanzturnier.digi"
    compileSdk = 37 // verlangt OkHttp 5; das Verhalten auf dem Gerät bestimmt targetSdk

    defaultConfig {
        applicationId = "de.tanzturnier.digi"
        minSdk = 26
        targetSdk = 35
        versionCode = (bauzeit.toEpochSecond(ZoneOffset.UTC) / 60).toInt()
        versionName = bauzeit.format(schema)
    }

    buildFeatures { buildConfig = true }

    signingConfigs {
        if (schluesseldatei != null) create("verteilung") {
            storeFile = file(schluesseldatei)
            storePassword = System.getenv("DIGI_KEYSTORE_PASSWORT")
            keyAlias = System.getenv("DIGI_KEYSTORE_ALIAS") ?: "digi"
            keyPassword = System.getenv("DIGI_KEY_PASSWORT") ?: System.getenv("DIGI_KEYSTORE_PASSWORT")
        }
    }
    buildTypes {
        release {
            isMinifyEnabled = false
            signingConfig = signingConfigs.findByName("verteilung")
        }
    }
    compileOptions {
        sourceCompatibility = JavaVersion.VERSION_17
        targetCompatibility = JavaVersion.VERSION_17
    }
    sourceSets["main"].assets.srcDir("../../gemeinsam") // Texte der Wertungsmaske, beide Apps
    testOptions { unitTests.isIncludeAndroidResources = true }
}

dependencies {
    implementation("androidx.activity:activity-ktx:1.9.3")
    implementation("com.squareup.okhttp3:okhttp:5.5.1")
    implementation("com.google.zxing:core:3.5.3") // QR-Film erzeugen und lesen
    testImplementation("junit:junit:4.13.2")
    testImplementation("org.robolectric:robolectric:4.18.1")
    testImplementation("androidx.test:core:1.6.1")
}
