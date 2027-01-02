add_library(kern STATIC
    modell.h
    stammdaten.h
    stammdaten.cpp
    namensform.h
    namensform.cpp
    startnummern.h
    startnummern.cpp
    regelwerk.h
    skating.h
    skating.cpp
    vorrunde.h
    vorrunde.cpp
    rundenablauf.h
    regelfassung.cpp
    fundstellen.h fundstellen.cpp
    rundenablauf.cpp
    auslosung.h
    auslosung.cpp
    qualifikation.cpp gesamtergebnis.cpp sonderfaelle.cpp aufstieg.cpp abschluss.cpp
    annahmen.h ajsregeln.h ajs.h ajs.cpp ajs24.h ajs24.cpp ajsskating.h ajsskating.cpp abweichungshilfen.h ajsabweichung.h ajsabweichung.cpp platzabweichung.h platzabweichung.cpp auswertung.h auswertung.cpp stichrunde.h stichrunde.cpp ablauf.h ablauf_intern.h ablauf.cpp ablaufnachruecken.cpp ablaufgericht.cpp ablaufqualifikation.cpp ablaufrunden.cpp ablaufhinweise.cpp ablaufhindernis.cpp nachtrag.h nachtrag.cpp checkin.h checkin.cpp sha256.h sha256.cpp
    startbuch.h startbuch.cpp startbuchpunkte.h startbuchpunkte.cpp strichcode.h strichcode.cpp begriffe.h begriffe.cpp
    beschluss.h beschluss.cpp
    aufstellung.h aufstellung.cpp
    trickbegrenzung.h trickbegrenzung.cpp
    equality.h equality.cpp
    doppelstart.h doppelstart.cpp
    paarsperre.h paarsperre.cpp
    kombiniert.h kombiniert.cpp
    errechnetekombination.h errechnetekombination.cpp
    vorstellung.h vorstellung.cpp
    startgeld.h startgeld.cpp
    uebersicht.h uebersicht.cpp
    zeitplan.h zeitplan.cpp planregeln.h planregeln.cpp planoptimierung.h planoptimierung.cpp programm.h programm.cpp
    personalplan.h personalplan.cpp
    veranstaltungspruefung.h veranstaltungspruefung.cpp
    layout.h layout.cpp satz.h satz.cpp
    verfahren.h verfahren.cpp
    ablaufdefinition.h ablaufdefinition.cpp
    engine.h engine.cpp
    formation.h formation.cpp
    partnerlosung.h partnerlosung.cpp
    ligatabelle.h ligatabelle.cpp
    serienwertung.h serienwertung.cpp
    solofinale.h solofinale.cpp
    punktzettel.h punktzettel.cpp
    digivergleich.h digivergleich.cpp
    ablaufplan.h ablaufplan.cpp
    schnappschuss.h phasenstand.h phasenstand.cpp
    testmodus.h testmodus.cpp
    eingabemaske.h eingabemaske.cpp
    freigabe.h freigabe.cpp
    gerichtswechsel.h gerichtswechsel.cpp rundenvermerk.h rundenvermerk.cpp
)
tz_vorkompiliert(kern STD)
if(MSVC)
    # sscanf mit reinen Zahlenfeldern schreibt nichts über Grenzen hinaus (C4996).
    target_compile_definitions(kern PRIVATE _CRT_SECURE_NO_WARNINGS)
endif()
target_include_directories(kern PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/..)
