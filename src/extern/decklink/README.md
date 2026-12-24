# DeckLink-Schnittstelle

Unveränderte Kopfdateien aus dem DeckLink SDK 10.11.2 von Blackmagic Design, entnommen dem
npm-Paket `@rezonant/macadam` (Ordner `decklink`). Lizenz: `LIZENZ.txt` (steht auch im Kopf der
Dateien; `win/` ist daraus mit MIDL erzeugt).

Es liegt keine Bibliothek bei. Das Programm lädt die Schnittstelle erst zur Laufzeit aus dem Treiber
„Desktop Video“; fehlt er, gibt es nur diesen Ausgabeweg nicht. Die ältere Fassung ist Absicht: Neuere
Treiber sollen die alten Schnittstellenkennungen weiter anbieten (vom Hersteller nicht nachgelesen,
an einer echten Karte noch zu prüfen).
