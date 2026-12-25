import java.time.LocalDateTime
import java.time.ZoneOffset
import java.time.format.DateTimeFormatter

plugins {
    id("com.android.application")
    id("org.jetbrains.kotlin.android")
}

// Fassung wie beim Hauptprogramm (JJ.MMTT.HHMM, immer UTC+1, cmake/Version.cmake): paket.sh übergibt die Nummer
// des Commits, sonst zählt die Uhrzeit. Der versionCode zählt Minuten und steigt damit immer.
val schema: DateTimeFormatter = DateTimeFormatter.ofPattern("yy.MMdd.HHmm")
val bauzeit: LocalDateTime = (findProperty("digiVersion") as String?)?.let { LocalDateTime.parse(it, schema) }
    ?: LocalDateTime.now(ZoneOffset.ofHours(1))
val schluesseldatei: String? = System.getenv("DIGI_KEYSTORE")

android {
    namespace = "de.tanzturnier.digi"
    compileSdk = 35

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
    kotlinOptions { jvmTarget = "17" }
    sourceSets["main"].assets.srcDir("../../gemeinsam") // Texte der Wertungsmaske, beide Apps
    testOptions { unitTests.isIncludeAndroidResources = true }
}

dependencies {
    implementation("androidx.activity:activity-ktx:1.9.3")
    implementation("com.squareup.okhttp3:okhttp:4.12.0")
    testImplementation("junit:junit:4.13.2")
    testImplementation("org.robolectric:robolectric:4.14.1")
    testImplementation("androidx.test:core:1.6.1")
}
