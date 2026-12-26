plugins {
    id("com.android.application") version "9.5.3" apply false
    // Kotlin baut das Android-Plugin seit Version 9 selbst; diese Zeile legt nur die Kotlin-Version fest.
    // CodeQL (codeql.yml) kann derzeit nur Kotlin unter 2.4.30, siehe auch .github/dependabot.yml.
    id("org.jetbrains.kotlin.android") version "2.4.21" apply false
}
