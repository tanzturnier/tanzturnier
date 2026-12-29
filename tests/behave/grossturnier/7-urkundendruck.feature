# language: de
Funktionalität: G7 Der Drucker streikt beim Urkundendruck

  Szenario: Der Drucker nimmt nichts an, der zweite druckt alles
    Angenommen ein Turnier mit feststehendem Ergebnis
    Wenn die Urkunden auf einen ausgefallenen Drucker gehen
    Dann meldet das Programm den Fehler und nennt keine gedruckten Seiten
    Wenn die Urkunden auf den anderen Drucker gehen
    Dann kommt dort eine Urkunde je platziertem Paar heraus

  Szenario: Nach Papierstau fehlen nur einzelne Plätze
    Angenommen ein Turnier mit feststehendem Ergebnis
    Wenn die Urkunden der Plätze 4 bis 6 nachgedruckt werden
    Dann kommen dort 3 Urkunden heraus

  Szenario: Ein anderer Rechner mit eigenem Drucker springt ein
    Angenommen ein Turnier mit feststehendem Ergebnis, ein Arbeitsplatz ist im Netz
    Wenn die Urkunden am Arbeitsplatz gedruckt werden
    Dann kommt dort eine Urkunde je platziertem Paar heraus

  @vor_ort
  Szenario: Papierstau und leerer Toner am echten Drucker
    Ob das Betriebssystem den Stau meldet, zeigt nur ein echter Drucker (Drehbuch, Störfall S10).
    Angenommen ein echter Drucker, dem mitten im Urkundendruck das Papier fehlt
    Dann lässt sich der Auftrag an einem anderen Drucker wiederholen
