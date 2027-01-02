// Prüfsummen der mitgelieferten Regeldateien festgenagelt (Regel-Engine-
// Entwurf 4.1, Entscheidung 4).
//
// ACHTUNG: Eine ausgelieferte Regeldatei wird nie geändert. Korrektur oder
// Ergänzung = neue Datei gleicher Kennung mit höherer `revision`; die alte
// Revision bleibt im Programm, damit jede Veranstaltung, die ihre Prüfsumme
// trägt, nachrechenbar bleibt. Bricht dieser Test, wurde eine Regeldatei
// geändert: als neue Revision anlegen, nicht einfach die Summe hier ändern.
//
// Bis zum ersten ausgelieferten Stand (Stichtag in 4.1) werden die Dateien
// noch gepflegt; dann die Summen hier bewusst neu eintragen (die Meldung
// nennt sie) und den Vergleichslauf (tst_vergleichslauf) prüfen.
//
// Geprüft wird auch die zweite Summe über die Rechengrundlage
// (Entscheidung 5): ändert sich nur sie nicht, war es reine Textpflege.

#include "daten/regelwerkdatei.h"

#include <QDir>
#include <QFile>
#include <QtTest>

using namespace tz;

namespace {

struct Festgenagelt {
    const char *datei;
    int revision;
    const char *pruefsumme;
    const char *rechengrundlage;
};

// Stand 2026-12-27 (aus den Dateien in regelwerk/ berechnet).
const Festgenagelt kFestgenagelt[] = {
    // Revision 2 (2026-12-27): Klasse E mit einem Tanz (F I 3.2); alles andere unverändert
    // (tst_eklasse, tst_regelwerkschema2::dtvEinzelUnveraendert).
    // Revision 1: 18a99da43192ce815469938e47e3cc38fcc1e623560175dca7cc5fe607e91945 /
    // Rechengrundlage 3fe3e9efe79e64ca16880dee4d5fffefaf1deb1c282efa74bd4e3b60c57ea3c0.
    // Revision 2: 833268ae699e4cd6c97e1c3c52af5f24d46f89e22d09a57d7f0b40c5b0d108b7 /
    // Rechengrundlage 691d63290147f1a0f82275ff7487a9d5e0769812f71fb7f14bb0f7dc11169198.
    // Revision 3 (2026-12-29): Formation mit eigenem Ablauf (Schema 2), dazu
    // Breitensportwettbewerb; Einzel unverändert (tst_vergleichslauf, tst_formation).
    // Revision 3: 92cf8b9314afea87dac7ed1d9c31c540e3b6068e7bc761b541eb365917b34114 /
    // Rechengrundlage 0fe309c017d7cc3065e50fe2dfa2ee86b90abeac7deaac8ddbc854251cdeeb7c.
    // Revision 4 (2026-12-29): Formationen beginnen immer mit der Vorrunde, bei kleinen Feldern
    // nach Wahl der Turnierleitung; Einzel unverändert (tst_formation::beginn).
    // Revision 4: 9f4f65584039ed23697c863d669277f015a0d463bc92f7844ae8b95a83cd2616 /
    // Rechengrundlage 8c9c2b44c7a0b4900e3d10365d7a1a7524c95a22b0ce3f2653ee539322191c1a.
    // Revision 5 (2026-12-29): An der Endrunde nimmt mindestens die Hälfte der Zwischenrunde teil
    // (G I 15.3.1), vom Präsidium ausgeschriebene Turniere (D 8.3.1); Einzel unverändert (tst_formation).
    // Revision 5: d01c463619cf39c7701448bd5b6faa60c31922e73b230f749468015680548710 /
    // Rechengrundlage fb24c170e445a15684b82d3fc3fda5e660bc6df8befaebebb398864756e96725.
    // Revision 6 (2026-12-31): Mindestzahl ausländischer Wertungsrichter beim Internationalen Turnier
    // (D 8.1.4.1), nur Hinweis; rechnet gleich (tst_vergleichslauf, tst_auswertung::auslaendischeWertungsrichter).
    {"dtv-tso-2026.json", 6, "8eb2d205725383a00193b431951d1bd94bca236a5998aaf218821b2f872daf89",
     "b56b28fb256f91edd6385d1e911563d82d04c4a350018745619cb096182a7c16"},
    // Revision 2 (2026-12-21, Paket 1): regeln.equality (TSO 2027 Anhang 8, Pilot DVET) und
    // regeln.doppelstart (TSO F I 5.3, Anhang 6) und regeln.kombiniert (F I 6.1/6.2, 7.1.10) –
    // alles vor Auslieferung, daher eine Revision.
    // Revision 1: fa89df0ad60c665042c7d83b5eefa08b2ba9d34d5ab934f8e119b02fcdbf62bd /
    // Rechengrundlage 01306fa4aa20c3a2d875fb1f21e3c5cd06357a60964c99d389bcf1011b88c7d3.
    // Revision 2: a0438a7c4464df261a444728c76b4b7bbafce237d48384b0f5cf751840df7f3b /
    // Rechengrundlage 7f2f145b710bae077e6b4c88eb9e12884a1d712442c2d976020d470a07799fab.
    // Revision 3 (2026-12-24): Schema 2, Formation und Solo-Formation (Teil G I/G II); Einzel
    // unverändert (tst_vergleichslauf).
    // Revision 3: 6d450ecdde8c0b365d303cbce4b37f8b796b150178b175b6b9ddc24fb6258ecb /
    // Rechengrundlage fb3ef01dbe14b7a56fd5503ea2021c729ad389b8da464db6a6f68ed0b0efa4cb.
    // Revision 4 (2026-12-26): Turnierablauf JMC (Formation, Small Group, Solo, Duo); alles andere
    // unverändert (tst_vergleichslauf).
    // Revision 4: a7a7ce46bc94bea60832c01a7342481e817e6930a783d15fd0eeb7d419f8abee /
    // Rechengrundlage a8142a694a0dc9fd4a9982337d79a635827f86c43a58f156d930636ddda9c937.
    // Revision 5 (2026-12-27): Einzel als Ablauf in der Datei statt aus den Regeln abgeleitet;
    // rechnet gleich (tst_vergleichslauf, tst_wertungsarten).
    // Revision 5: d28b35bbe45781a2c53573f6e748e2d29d5c34df24df30b2896adc6bf6e08d04 /
    // Rechengrundlage adc4fb962451e64c5f7d0c999981505088ca060de7fb7018ccf4a0d195ee65ed.
    // Revision 6 (2026-12-27): Klasse E mit einem Tanz (F I 3.2, 4.9.2); alles andere unverändert
    // (tst_eklasse, tst_regelwerkschema2::dtvEinzelUnveraendert).
    // Revision 6: 3d25f9d7ac64b96f159dbdbe1e46e3ed7b4b8b2c86ebf7a91b5bf1ee8cf7a031 /
    // Rechengrundlage 826da43be416b34ad4b624c52cef91eef8c59898ebeea3e7f563ccad3f20e379.
    // Revision 7 (2026-12-27): Solo und Synchro Duo Standard/Latein (F Teil III) als eigene
    // Arten mit eigenen Regeln; Mindestanteil deutscher Startender (G I 11.12, G II 61.12) und
    // Trickbegrenzung (G I 8.3) für Formationen; Ligarangliste JMC (I 23.1); vierte Zwischenrunde
    // ab 80 Paaren (F I 6.5.1.1); errechnete Kombination (F I 4.2.2, 6.8.3.2); alles andere unverändert (tst_vergleichslauf).
    // Revision 7: b3be7ed2f5e418b2c0afe564f8433bcda1cc92501ef76ab9dc0f0aa94c9c4fd7 /
    // Rechengrundlage eee3b44179077e778c553f14cb3efc24b3189985dffa0354cdcd715d4158c1e4.
    // Revision 8 (2026-12-29): Breitensportwettbewerb für Formationen (3, 5 oder 7 WR in einer
    // Gruppe); alles andere unverändert (tst_vergleichslauf, tst_formation).
    // Revision 8: c01258fbea4a2bbab05af7f5a5b8a1ac9b2f4005157ddae132466acb0a426af0 /
    // Rechengrundlage 9f88918cfb35370b66a4843dde106a5e91281e9ee5ae4491d6026ade97602d9d.
    // Revision 9 (2026-12-29): Formationen beginnen immer mit der Vorrunde, bei kleinen Feldern
    // nach Wahl der Turnierleitung; Einzel unverändert (tst_formation::beginn).
    // Revision 9: 788c929209c84b19ff2230bd869d2f600b7ff09d18ded5c30a699ab91ada3c3d /
    // Rechengrundlage bfabfb01c59f1b9f4bb772090f154d8420daa7615975d924c9875b0cec0c3d5e.
    // Revision 10 (2026-12-29): An der Endrunde nimmt mindestens die Hälfte der Zwischenrunde teil
    // (G I 15.3.1, G II 65.3.1), Platzierungsrunde zur Qualifikation JMC (I 21.3), vom Präsidium
    // ausgeschriebene Turniere (D 8.3.1); Einzel unverändert (tst_formation, tst_jmc).
    // Revision 10: 88aa25cd9891180adbe86546db78c168fcae93754d95ceba8feea4572e0b31a0 /
    // Rechengrundlage 6f5c52722642898e2ea8c266de0596724046137a866ddc7a22baa2a621e662a5.
    // Revision 11 (2026-12-29): Einzel nach F I 1.4, 1.7, 2.1 und 4.2 bis 4.14 (Startgruppen, Klassen je
    // Turnierform, Einladung mit internationaler Beteiligung, Senioren Gold/Diamond Cup), Kombination
    // höchstens vier Runden (6.5.1.2), Rundenfolge ab 97 Paaren nach Auskunft (tst_einzelzulassung).
    // Revision 11: 6c613e5237407840968bfb473e24f9ca621798152abd8449cfb368de51ffc739 /
    // Rechengrundlage 15a42ed4113d1dec93318792194bf68a51bf46f8743ff622236e8eca0d60b00c.
    // Revision 12 (2026-12-29): Von 97 bis 143 Paaren wieder die gedruckte Kreuzvorgabe 60 (F I 6.5.4.6),
    // ab 97 Paaren fünf Zwischenrunden zulässig (tst_einzelzulassung).
    // Revision 12: 6c09df3102165ae33d67f7c4160b32ad6fa4c230f2f1a0786ce2561cc504a6b3 /
    // Rechengrundlage 99582387530b2a9f4517042064342b5b48d29e35be1599144e793e43a39637d2.
    // Revision 13 (2026-12-29): Formation und JMC: Relegation (I 21.3), Kombination (I 12, I 57), Starterzahlen
    // (I 5, I 54.5.4), Vereinszugehörigkeit der Wertungsrichter (G I 11.13.2), andere Zahl bei der DM (G I 17.4),
    // Platzziffern nur in der Liga (G I 20.1); Einzel unverändert (tst_gruppenregeln).
    // Revision 13: 6606a2a7a730a8bf43075af34d349d91e17026b6636593ed01f8c96633bafe1a /
    // Rechengrundlage 172650295d3189c701cd3523ba6083b02b21a3aae3fa6d8f42663dc9d23d4808.
    // Revision 14 (2026-12-30): nach Rückmeldung zur TSO 97 bis 113 Paare 80, 48 statt der gedruckten 80, 60,
    // 242 bis 288 Paare 192, Senioren I nicht in der Hauptgruppe (Anhang 6), DM Synchro Duo
    // (tst_einzelzulassung, tst_doppelstart, tst_solosynchro).
    // Revision 14: 76f169840b351f8700d97d5863390ad84c70930b9942baed379883a35034af00 /
    // Rechengrundlage d87acd32a26c4f6dee5435e7bf6c2316ef59ab67920c8082a3b3fc545690a78a.
    // Revision 15 (2026-12-31): Mindestzahl ausländischer Wertungsrichter beim Internationalen Turnier
    // (D 8.1.4.1), nur Hinweis; Profi-Turniere (Teil O) als Lücke genannt; rechnet gleich
    // (tst_vergleichslauf, tst_auswertung::auslaendischeWertungsrichter).
    // Revision 15: 7ff3ce0dee1082c0706dc9235204048cb6f8c242b7f5fba446eeb0e6226a22e6 /
    // Rechengrundlage bc89453af36e88a1aea6212060ee1feed5bf1942128759715de6e541acc5dfc1.
    // Revision 16 (2026-12-31): DM Synchro Duo zählt bei den Doppelstartern als Meisterschaft (C 12.4.1,
    // tst_solosynchro::meisterschaftsformenVollstaendig); Ligaranglisten, Teil H und Teil P als Lücken, zwei
    // Regelfragen genannt; rechnet gleich (tst_vergleichslauf).
    // Revision 16: 5d8516caae6d875d3266a3441c4f4cb01e987e0ec37b03744670fe0de86d9f7b /
    // Rechengrundlage ea5bb2500b4afec96f9f83678d3c52969da2ffeb3a317e67678ffa0a89c9ddf2.
    // Revision 17 (2027-01-01): runden.losart, ab der 96er-Runde dieselben Gruppen für alle Tänze als Vorschlag
    // (F I 6.5.3.2, tst_rundenablauf::gemeinsameGruppenAbDer96erRunde); rechnet gleich (tst_vergleichslauf).
    // Revision 17: c4df90987a0a8eb49e6274e65ddeb3e324f52a722543a8ad442aa09f451c197b /
    // Rechengrundlage 1d9a5405d436a1fae455240eb4d8e52cc22ba3b08a3206844b89fc8a89e32866.
    // Revision 18 (2027-01-01): eigener Ablauf des Diamond Cups (F I 4.12.3, 4.13.1.3) für die Startgruppe Senioren
    // Diamond, Kreuze aus zwei Runden; alle anderen Turniere rechnen gleich (tst_vergleichslauf, tst_diamondcup).
    // Revision 18: d0739505b0c3e1955f59441b68375af7a3578510ef082f60b28dbcdfe79ebd4b /
    // Rechengrundlage 96644a783b99d4159b4c734ed60f5c100a451d6f0c22c8bda915155405bb62fd.
    // Revision 19 (2027-01-02): turnierserien, Serienwertung der Senioren-Cups (F I 4.12.5 bis 4.12.7, 4.13.2, 9.1);
    // die Turniere selbst rechnen gleich (tst_vergleichslauf, tst_serienwertung).
    {"dtv-tso-2027.json", 19, "9c8b88bd9d1d44d4a7b9821dfb1460e67f6e9778a8594b86ebb637f10d32278b",
     "fe6cc5f0dbaeada14d1c67f207087c688cdfbd8f3881a7c300ea33c1f73869cd"},
    {"wdsf-2025.json", 1, "c15d143e309fd16d5b5a2618a499306f8786e8bf11590b0c157794565ea002e9",
     "5c4f23cb5c894c9a98e3e23fdcfe004d6dd2498da53d486fe9a3cce105c7771b"},
    // Revision 2 (2026-12-24): runden.wdsfTabelle (Competition Management 2025 V2a) und Ten Dance.
    // Revision 1: 8b3036225364fd5d886a002af7cfb65c4f8614f4f4d1f7b61a56ba64fdbb9841 /
    // Rechengrundlage 244985995dd5df2a59f851ce26698ac7c5065ce51540dd45e813940ac1909fc5.
    {"wdsf-2026.json", 2, "910da8aca5cd64300fbed910407d36984635fa400ea82a0aa34b6974b1e1d9b9",
     "0bdc7ec27bdf4b1b23b07dfc0a113be7f2f7822aaa78456a3c66de10073c6af8"},
    // Revision 2 (2026-12-24): runden.wdsfTabelle (Competition Management 2025 V2a) und Ten Dance.
    // Revision 1: 5f6d6fed3b1ebbb86edb52e3f154c101fc94c4367d7bd97c40933d18dcef2cdf /
    // Rechengrundlage 72edf523310a5944a1da76ed1ab84a37bccfed64f62852151f6b16c9fddb8cfd.
    // Revision 2: 1188d85834f0a8ad29f80252c76741a107a98f137959e819c38bcca62322fa9d /
    // Rechengrundlage 50cee28574e87a7b43d41e5c27c31fbe577dd9cd52b98d85efd9caa9bdb0fa9c.
    // Revision 3 (2026-12-24): Schema 2, Formation (Teil F) mit absoluter Wertung oder Kreuzen und
    // Plätzen; Einzel unverändert (tst_vergleichslauf).
    // Revision 3: 2b1b3798dd46a6caa33c1078230d5629d7b90241290d647d588151fd75011091 /
    // Rechengrundlage dc9c4ebb85586d058b19dfb3fbafe5a120a12eaedbe7ebd279fc7f1abe3e10e1.
    // Revision 4 (2026-12-26): Solo, Synchro, Choreographic, Finale mit Solotänzen, Vorschlag der
    // Rundenfolge über 192 bzw. 280 Paare; Paare und Formation bis dahin unverändert.
    // Revision 4: da1c5a0c9cd1bd91c0a83f7dd36269b40403065b4e52e41658f6599483351b9a /
    // Rechengrundlage 7f2284defbe9d454136acfd0bea7dbde0e9b87013d418db841255c2c12e40c7c.
    // Revision 5 (2026-12-27): Einzel, Solo und Synchro Duo/Trio als Abläufe in der Datei mit den
    // zulässigen Wertungen je Runde; rechnet gleich (tst_vergleichslauf, tst_wertungsarten).
    // Revision 5: efddfb2ee14d4ea9832976d31a4a098a3d9ab6c3021b9f46aca724e0f8ed3f71 /
    // Rechengrundlage 4a6d5f172a4e5250e4d6f309b60a89559b45ee1c38b8601d4a3b0ba80acc3978.
    // Revision 6 (2026-12-28): Formation mit Mindestzahl eigener Staatsangehöriger (F.1.2) und Start
    // in nur einem Team (F.1.1), beides nur Warnungen; rechnet gleich (tst_vergleichslauf).
    // Revision 6: 5f319a7d4bfb3f4fb9d36e846e0ff2e06191f0e751a35156fbf7a52fc2c981fd /
    // Rechengrundlage 303e18cef8709f94049ec270ce6a48005576d24e97f8d2cb34d3de28507f7c3d.
    // Revision 7 (2026-12-29): Synchro- und Choreographic-Teams beginnen mit der Vorrunde statt mit
    // der „Runde vor dem Finale“; rechnet gleich (tst_vergleichslauf, tst_wdsfarten).
    // Revision 7: 4312dd9662a1627f3b7d0c873395c76496c2a28c03a5c52913f55d03cd3d09cf /
    // Rechengrundlage 7eb22b64feceb1b51ba0fc27ed500a2bd2159f90dd99e153eeff37f62fd3ecff.
    // Revision 8 (2026-12-29): World Open als eigener Ablauf, Jahr der Solotanzliste; rechnet
    // gleich (tst_vergleichslauf, tst_wertungsarten).
    // Revision 8: 2b36e454fe5e064b6f775045c26ea7bec979b87fc121b657cda151833fc8b511 /
    // Rechengrundlage 7f9b5fbac07ca7741f561e9683534ea1d9d8fb4a848f135a7098df3b644beacc.
    // Revision 9 (2026-12-29): AJS 24 als Vorgabe der absoluten Wertung im Einzel, AJS 3.0 wählbar in
    // `ajsWeitere` (docs/wdsf-ajs24.md). Sonst unverändert (tst_ajs24, revisionAendertNurAjs).
    // Revision 9: 1484a23be4f9217dac012d87dacdbc138ff5054c5120f8e04c577eabdc49a6b7 /
    // Rechengrundlage eb3c7fc96ed334a5e742bc7d0a6e39e9719d4b269665db8f74a0f034e0f6587c.
    // Revision 10 (2026-12-29): alle übrigen Wettbewerbsarten der WDSF, Altersgruppen und Turnierformen der
    // Paare, Heats, vier Tänze, Losart, Solotänze der Grand Slams, Sperre fremder Disziplinen
    // (docs/wdsf-wettbewerbsarten-pruefung-2027.md). Bisherige Abläufe rechnen gleich (tst_vergleichslauf).
    // Revision 10: 24987f682dc617fefb7bbd89d22c00cf7f6b5f9293789db4ed02775b13566a40 /
    // Rechengrundlage f4fda92577842def1378f984c368963b6d7c15f52efe9408d62474a29e72be00.
    // Revision 11 (2026-12-29): Duell-Finale für den Grand Slam in Schanghai, nur auf Wahl; alles andere
    // unverändert (tst_ajs24::revision10ErgaenztNur, tst_wdsfarten::duellfinale).
    // Revision 11: 60abfe77624141cc8d04782f87a584904026da7d0d8ec8cddff1c14bb06367fb /
    // Rechengrundlage 5ae0aa6b1aca90a7d49691959174e51903baaba26c173a17572cc294c74b974e.
    // Revision 12 (2026-12-30): nur Erläuterungen zu Ten Dance und fünf Tänzen nach Entscheidung des Nutzers.
    // Revision 12: 6e4a782072129033f714373f4e27e20731f767a372a61d6c20534ff1b54eb90a /
    // Rechengrundlage c77f443469977364bd0ca4d58f097a8926de81abc5297769988736a38204e89c.
    // Revision 13 (2026-12-30): Grand Slams losen auch ab 97 Paaren je Tanz (C.2.8.2, tst_wdsfarten).
    // Revision 13: 5adacc286b51870a6844719c341e19169e5549dcabd50e1e9a91955aba378725 /
    // Rechengrundlage 318e71ae01beb8abdd43969d4082fac9c59e78100edadc58cf7bc7e30abf90a1.
    // Revision 14 (2026-12-30): PD Super Grand Prix ab Halbfinale absolut statt nach Ermessen (Entscheidung des
    // Nutzers, tst_ajs24::geltung).
    // Revision 14: 4e08fa92e6318c060c83e2439df8d2ed1576bf6d2adaf97ee7b413297b949e06 /
    // Rechengrundlage 6b20f01de4e37b1fede43471b3d677db48900ce5c2691f657f0376f9d224f3bd.
    // Revision 15 (2026-12-31): weitere Altersgruppen bei Solo, Synchro Duo, Caribbean, Stage und Disco; Losart der
    // PD Master Class; Fundstelle der Pause (tst_wdsfarten::altersgruppenVollstaendig, masterClassTitelturniere).
    {"wdsf-2027.json", 15, "8f8bf6a7863fae1c6b4eb8dbf7b0c97333fbd6197c02fdbf7b51e0be7dab688b",
     "5a534275711e200654431ad58a6e2cf672344414c0cf07931724f3d16a5635a1"},
    // TAF-Reglement 2027 (docs/wettbewerbsarten/taf-discofox.md).
    // Revision 1: 3c29d1d5059fea6d61361e42374ed149491198b34531586591d4857b78f7ab81 /
    // Rechengrundlage 6e703f7fcbdbb427975d1463eebcc7e421b432a718120c268e86754c87d98f21.
    // Revision 2 (2026-12-31): Orientalischer Tanz Duo, Gruppe und Formation in allen Altersklassen (tst_tafarten::altersklassenOrientalisch).
    {"taf-2027.json", 2, "a97f826ef31be4e2d5646533d2fdca2eab5cda4a11f9100ee5382af085d25d2b",
     "be68823db94df45255211c9bc32e374617b6ce5728e64fffa39349352b5698c7"},
};

} // namespace

class TstRegelpruefsummen : public QObject
{
    Q_OBJECT

private slots:
    // Turnierarten der TSO, die das Programm nicht kennt, stehen in der Liste der Lücken. Befund RW-2 vom 2026-12-31.
    void profiturniereAlsLueckeGenannt()
    {
        QFile f(QDir(QStringLiteral(TZ_REGELWERK_ORDNER)).filePath(QStringLiteral("dtv-tso-2027.json")));
        QVERIFY(f.open(QIODevice::ReadOnly));
        Regelwerk r;
        QString fehler;
        QStringList warnungen;
        QVERIFY2(ladeRegelwerk(f.readAll(), r, &fehler, &warnungen), qPrintable(fehler));
        const auto &l = r.regeln.nichtUmgesetzt;
        QVERIFY(std::any_of(l.begin(), l.end(), [](const std::string &s) { return s.starts_with("O: ") && s.find("Profi") != std::string::npos; }));
    }

    // Jeder Teil der TSO 2027 mit Regeln für Wettbewerbe ist als Wettbewerbsart da oder steht in der Liste der Lücken.
    // Befunde RW-5 und RW-8 vom 2026-12-31. (F Teil II, Teacher & Student, ist in der TSO leer.)
    void teileDerTsoVorhandenOderGenannt()
    {
        QFile f(QDir(QStringLiteral(TZ_REGELWERK_ORDNER)).filePath(QStringLiteral("dtv-tso-2027.json")));
        QVERIFY(f.open(QIODevice::ReadOnly));
        Regelwerk r;
        QVERIFY(ladeRegelwerk(f.readAll(), r, nullptr, nullptr));
        const auto &l = r.regeln.nichtUmgesetzt;
        for (const auto &[teil, art, luecke] :
             {std::tuple{"F I", "Einzel", ""}, std::tuple{"F III", "SoloStdLat", ""}, std::tuple{"F III", "Synchro Duo", ""}, std::tuple{"G I", "Formation", ""},
              std::tuple{"G II", "Solo-Formation", ""}, std::tuple{"H", "Mannschaft", "H: "}, std::tuple{"I Teil I", "FormationJMC", ""},
              std::tuple{"I Teil II", "SmallGroup", ""}, std::tuple{"O", "Profi", "O: "}, std::tuple{"P", "Breaking", "P: "}})
            QVERIFY2(r.wettbewerbsart(art) || (*luecke && std::any_of(l.begin(), l.end(), [&](const std::string &s) { return s.starts_with(luecke); })), teil);
        // Ligarangliste: als Ablauf vorhanden oder genannt
        for (const char *liga : {"formation-liga", "solo-formation-liga"}) {
            const auto a = std::find_if(r.ablaeufe.ablaeufe.begin(), r.ablaeufe.ablaeufe.end(), [&](const auto &x) { return x.name == liga; });
            QVERIFY2((a != r.ablaeufe.ablaeufe.end() && a->rangliste.vorhanden)
                         || std::any_of(l.begin(), l.end(), [](const std::string &s) { return s.starts_with("G I 21, G II 71: "); }), liga);
        }
    }

    void mitgelieferteDateienUnveraendert()
    {
        const QDir d(QStringLiteral(TZ_REGELWERK_ORDNER));
        QStringList dateien = d.entryList({QStringLiteral("*.json")}, QDir::Files, QDir::Name);
        dateien.removeIf([](const QString &n) { return n.contains(QLatin1String("aufstieg")); });
        QStringList abweichungen, ist;
        for (const QString &name : dateien) {
            QFile f(d.filePath(name));
            QVERIFY(f.open(QIODevice::ReadOnly));
            Regelwerk r;
            QString fehler;
            QStringList warnungen;
            QVERIFY2(ladeRegelwerk(f.readAll(), r, &fehler, &warnungen), qPrintable(name + u'\n' + fehler));
            // Mitgelieferte Dateien laden ohne Warnung (kein unbekanntes Zusatzfeld).
            QVERIFY2(warnungen.isEmpty(), qPrintable(name + u'\n' + warnungen.join(u'\n')));
            ist << QStringLiteral("    {\"%1\", %2, \"%3\",\n     \"%4\"},")
                       .arg(name)
                       .arg(r.revision)
                       .arg(QString::fromStdString(r.pruefsumme), QString::fromStdString(r.pruefsummeRechengrundlage));
            const Festgenagelt *soll = nullptr;
            for (const auto &x : kFestgenagelt)
                if (name == QLatin1String(x.datei))
                    soll = &x;
            if (!soll) {
                abweichungen << QStringLiteral("%1: neue Datei, Prüfsumme nicht festgenagelt").arg(name);
                continue;
            }
            if (r.pruefsumme != soll->pruefsumme || r.revision != soll->revision)
                abweichungen << QStringLiteral("%1: Revision %2, Prüfsumme %3 (festgenagelt: Revision %4, %5)%6")
                                    .arg(name)
                                    .arg(r.revision)
                                    .arg(QString::fromStdString(r.pruefsumme))
                                    .arg(soll->revision)
                                    .arg(QLatin1String(soll->pruefsumme))
                                    .arg(r.pruefsummeRechengrundlage == soll->rechengrundlage
                                             ? QStringLiteral(" – Rechengrundlage unverändert, nur Texte geändert")
                                             : QString());
            else if (r.pruefsummeRechengrundlage != soll->rechengrundlage)
                abweichungen << QStringLiteral("%1: Rechengrundlage %2 (festgenagelt %3)")
                                    .arg(name, QString::fromStdString(r.pruefsummeRechengrundlage), QLatin1String(soll->rechengrundlage));
        }
        for (const auto &x : kFestgenagelt)
            if (!dateien.contains(QLatin1String(x.datei)))
                abweichungen << QStringLiteral("%1: festgenagelt, aber nicht mehr vorhanden (alte Revisionen bleiben im Programm)")
                                    .arg(QLatin1String(x.datei));
        QVERIFY2(abweichungen.isEmpty(),
                 qPrintable(QStringLiteral("Mitgelieferte Regeldatei geändert. Änderung nur als neue Revision "
                                           "(neue Datei, Feld „revision“), siehe Kopf dieses Tests.\n%1\n\nAktuelle Werte:\n%2")
                                .arg(abweichungen.join(u'\n'), ist.join(u'\n'))));
    }
};

QTEST_GUILESS_MAIN(TstRegelpruefsummen)
#include "tst_regelpruefsummen.moc"
