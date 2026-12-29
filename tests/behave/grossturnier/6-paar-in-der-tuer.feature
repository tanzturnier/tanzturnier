# language: de
Funktionalität: G6 Ein Paar steht in der Tür, aber nicht auf der Startliste

  Szenario: Vor dem Start entscheidet der Veranstalter: Die dürfen mittanzen
    Angenommen ein Turnier des Turniertags vor dem Start
    Wenn ein unbekanntes Paar beim Check-in nachgemeldet wird
    Dann steht es mit eigener Startnummer als nachgemeldet und anwesend in der Startliste
    Und es tanzt die erste Runde mit

  Szenario: Die Auslosung hängt schon, die Turnierleitung geht zurück und lost neu
    Angenommen ein Turnier des Turniertags, dessen erste Runde ausgelost ist
    Wenn ein unbekanntes Paar beim Check-in nachgemeldet wird
    Und die Turnierleitung zum Check-in zurückgeht und die Runde neu anlegt
    Dann tanzt das nachgemeldete Paar die erste Runde

  Szenario: Die Auslosung hängt schon, das Programm weist auf die fehlende Gruppe hin
    Angenommen ein Turnier des Turniertags, dessen erste Runde ausgelost ist
    Wenn ein unbekanntes Paar beim Check-in nachgemeldet wird
    Dann sagt das Programm, was mit der ausgelosten Runde ist, statt das Paar stillschweigend auszulassen
    Und Check-in und Ablauf nennen die Startnummer und den nächsten Schritt

  Szenario: Die Auslosung hängt schon, das Paar tanzt in jedem Tanz in der letzten Gruppe mit
    Angenommen ein Turnier des Turniertags, dessen erste Runde ausgelost ist
    Wenn ein unbekanntes Paar beim Check-in nachgemeldet wird
    Und die Turnierleitung es in die ausgeloste Runde aufnimmt
    Dann tanzt das nachgemeldete Paar die erste Runde
    Und es tanzt in jedem Tanz in der letzten Gruppe
    Und alle anderen Paare tanzen in ihren bisherigen Gruppen
    Und der Ablauf vermisst kein Paar mehr

  @offen
  Szenario: Wer die Nachmeldung erlaubt hat, steht im Turnierbericht
    Der Check-in fragt nicht, wer entschieden hat, und der Turnierbericht nennt es nicht.
    Angenommen ein Turnier des Turniertags vor dem Start
    Wenn ein unbekanntes Paar auf Entscheidung des Bundessportwarts nachgemeldet wird
    Dann nennt der Turnierbericht das Paar und den Bundessportwart
