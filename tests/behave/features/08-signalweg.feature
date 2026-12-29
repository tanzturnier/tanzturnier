# language: de
Funktionalität: Signalweg für professionelle Produktion bis 4K
  Der Bildgeber läuft echt; SDI läuft gegen eine nachgebaute Kartenbibliothek.

  @signal
  Szenario: Key und Fill sind sauber getrennt
    Wenn die Signalprobe „bild“ läuft
    Dann meldet sie „Einblendungen sind ganz deckend oder ganz durchsichtig, auch in Bewegung“
    Und sie meldet „die Matte ist weiß, wo die Grafik deckt“
    Und sie meldet „der Fill ist das Bild auf Schwarz“
    Und sie meldet keinen Fehler

  @signal
  Szenariogrundriss: Fester Bildtakt in <Format>
    Wenn die Signalprobe „takt“ läuft
    Dann hat <Format> höchstens <Prozent> Prozent ausgefallene Bilder
    Und sie meldet „<Format>: Bildnummern steigen, nichts wird doppelt gezählt“

    Beispiele:
      | Format  | Prozent |
      | 1080p50 | 2       |
      | 1080i50 | 2       |
      | 2160p50 | 10      |
      | 2160p60 | 10      |

  @signal
  Szenario: Bei 1080i50 hat jedes Halbbild seinen eigenen Zeitpunkt
    Wenn die Signalprobe „takt“ läuft
    Dann meldet sie „das untere Halbbild ist in der Bewegung weiter als das obere“

  @signal @sdi
  Szenario: SDI sendet Key und Fill und übersteht ein abgezogenes Gerät
    Wenn die Signalprobe „sdi“ läuft
    Dann meldet sie „DeckLink 1080i50 mit Key“
    Und sie meldet „DeckLink 2160p50 mit Key“
    Und sie meldet „SDI-Gerät abgezogen und wieder angesteckt: gemeldet, dann läuft es von selbst weiter“
    Und sie meldet keinen Fehler

  @signal
  Szenario: Die Browserquelle zeigt in OBS und vMix dasselbe Bild mit Alpha
    Wenn die Signalprobe „browser“ läuft
    Dann meldet sie „beim Empfänger steht Bildpunkt für Bildpunkt dasselbe Bild“
    Und sie meldet „spät dazugekommen, sofort das ganze Bild“
    Und sie meldet „belegter Port wird gemeldet“
    Und sie meldet keinen Fehler

  Szenario: Das Testbild hat Schwarz, Weiß, ein Key-Feld und einen laufenden Balken
    Angenommen ein Turnier mit neun Paaren, Vorrunde und gewerteter Endrunde
    Dann enthält das Testbild Schwarz, Weiß und ein durchsichtiges Feld
    Und zwei Bilder des Testbilds nacheinander sind verschieden
