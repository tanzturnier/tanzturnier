# language: de
Funktionalität: G1 Das Turnier mit mehr als 190 Paaren

  Szenario: Mehrere Paare treten nicht an, die Rundenfolge richtet sich nach den Anwesenden
    Angenommen das World Open Latein mit 194 gemeldeten Paaren am Hauptrechner
    Wenn 9 Paare unentschuldigt fehlen und die erste Runde angelegt wird
    Dann tanzen 185 Paare die erste Runde
    Und die Fehlenden stehen in keiner Gruppe und auf keinem Wertungsrichterzettel

  Szenario: Paare fehlen erst nach der Auslosung
    Angenommen das World Open Latein mit 194 gemeldeten Paaren am Hauptrechner
    Und die erste Runde ist in 17 Gruppen ausgelost
    Wenn 4 Paare nach der Auslosung nicht zu ihrer Gruppe erscheinen
    Dann bleiben die Gruppen der anderen Paare, wie sie ausgehängt sind
    Und die 4 Paare kommen nicht in die nächste Runde

  Szenario: Das ganze Turnier läuft bis zur Endrunde
    Angenommen das World Open Latein mit 194 gemeldeten Paaren am Hauptrechner
    Wenn das Turnier im Testmodus bis zur Endrunde durchläuft
    Dann werden die Felder von Runde zu Runde kleiner und die Endrunde hat höchstens 8 Paare

  Szenario: Die Chairperson lässt in der Vorrunde einen Tanz weg
    Angenommen das World Open Latein mit 194 gemeldeten Paaren am Hauptrechner
    Wenn die Chairperson für die erste Runde den Paso Doble streicht
    Dann hat die erste Runde 4 Tänze und jeder Wertungsrichterzettel ebenso
    Und der Turnierbericht nennt den gestrichenen Tanz und wer es entschieden hat

  Szenario: Der gestrichene Tanz fehlt auch auf den Digis, die nächste Runde lässt einen anderen weg
    Angenommen das World Open Latein mit 194 gemeldeten Paaren am Hauptrechner
    Und die erste Runde ist in 17 Gruppen ausgelost
    Wenn die Chairperson für die erste Runde den Paso Doble streicht
    Dann bleiben die Gruppen, wie sie für alle Tänze ausgelost sind
    Und ein Digi zeigt 4 Tänze ohne den Paso Doble und nimmt den Bogen an
    Und in den nächsten Runden fällt je ein anderer Tanz weg, ab der Runde mit 48 Paaren sind es alle 5

  Szenario: Ohne Entscheidung steht der Vorschlag als offen im Bericht
    Angenommen das World Open Latein mit 194 gemeldeten Paaren am Hauptrechner
    Wenn die erste Runde ohne Entscheidung der Chairperson angelegt wird
    Dann fehlt ein Tanz und der Turnierbericht sagt, dass die Entscheidung nicht eingetragen ist

  Szenario: Derselbe Tanz zweimal hintereinander
    Angenommen das World Open Latein mit 194 gemeldeten Paaren am Hauptrechner
    Wenn die Chairperson den Paso Doble in der ersten und in der zweiten Runde streicht
    Dann weist das Programm nur beim zweiten Mal darauf hin, dass der Tanz wechseln soll
