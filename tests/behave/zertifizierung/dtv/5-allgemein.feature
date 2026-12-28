# language: de
@dtv
Funktionalität: DTV 5 – Nachmeldungen und Adresse der ESV
  Zertifizierungsanforderungen Turniersoftware des DTV, Kapitel 5.

  @dtv-5.1
  Szenario: Nachmeldung, wo die ESV sie erlaubt, mit Abgleich gegen die Starterliste
    Angenommen eine Veranstaltung aus der ESV
    Wenn ich das Paar „Nirgends“ mit seinen DTV-Nummern zu „Hauptgruppe D Standard“ nachmelde
    Dann ist „Nirgends“ im Turnier „Hauptgruppe D Standard“ nachgemeldet
    Und sein Startbuch kommt aus der Starterliste der ESV

  @dtv-5.1
  Szenario: Die Starterliste kennt das nachgemeldete Paar nicht
    Angenommen eine Veranstaltung aus der ESV
    Wenn ich ein Paar ohne DTV-Nummern zu „Hauptgruppe D Standard“ nachmelde
    Dann meldet der Abgleich, dass die ESV dieses Paar nicht führt

  @dtv-5.1
  Szenario: Keine Nachmeldung ohne Kennzeichen der ESV
    Angenommen eine Veranstaltung aus der ESV
    Wenn ich ein Paar ohne DTV-Nummern zu „Hauptgruppe C Latein“ nachmelde
    Dann lehnt das Programm die Nachmeldung ab

  @dtv-5.2
  Szenario: Die Adresse der ESV ist frei wählbar
    Angenommen der Zugang zur ESV ist eingerichtet
    Und eine zweite ESV unter einer anderen Adresse
    Wenn ich die Adresse der zweiten ESV eintrage und den Zugang prüfe
    Dann ist nur die zweite ESV gefragt worden

  @dtv-5.2
  Szenario: Eine fremde Adresse ohne Verschlüsselung wird nicht angefragt
    Wenn ich die Adresse „http://esv.example“ eintrage und den Zugang prüfe
    Dann nimmt das Programm die Adresse nicht an
