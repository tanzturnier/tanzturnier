package de.tanzturnier.digi

/** Texte der Wertungsmaske aus mobil/gemeinsam/wertung.json: Sprache je Wertungsrichter, unabhängig vom Gerät. */
class Texte(private val alle: Nachricht) {
    fun text(sprache: String, s: Satz): String {
        val werte = s.werte.map { if (it is Satz) text(sprache, it) else "$it" }
        val vorlage = karte(alle[sprache])?.get(s.schluessel) as? String
            // Meldungen, die die App nicht kennt, kommen fertig vom Turnierrechner.
            ?: if (s.schluessel == "roh" || s.schluessel.startsWith("f_")) "{0}" else karte(alle["de"])?.get(s.schluessel) as? String ?: s.schluessel
        val t = Regex("""\{(\d)\}""").replace(vorlage) { werte.getOrElse(it.groupValues[1].toInt()) { "" } }
        return s.tanz?.let { "${name(sprache, it.name, it.nameEn)}: $t" } ?: t
    }
    /** Namen vom Turnierrechner gibt es deutsch und englisch. */
    fun name(sprache: String, de: String, en: String) = if (sprache == "de" || en.isEmpty()) de else en
}
