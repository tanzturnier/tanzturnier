// Sprache der Oberfläche: Laden, Formate, Platzhalter der Übersetzungen.
#include "anzeigenamen.h"
#include "texte/kernsaetze.h"
#include "sprache.h"

#include "kern/satz.h"
#include "kern/startgeld.h"

#include "kern/ablauf.h"

#include <QCoreApplication>
#include <QDate>
#include <QDirIterator>
#include <QFile>
#include <QRegularExpression>
#include <QSet>
#include <QTest>
#include <QXmlStreamReader>

using namespace tz;

class TstSprache : public QObject {
    Q_OBJECT
private slots:
    void init() { qunsetenv("TANZTURNIER_SPRACHE"); }
    void cleanup() { richteSpracheEin(Oberflaechensprache::Deutsch); }

    void umgebungGehtVor()
    {
        qputenv("TANZTURNIER_SPRACHE", "en");
        QCOMPARE(gewaehlteSprache(), Oberflaechensprache::Englisch);
        qputenv("TANZTURNIER_SPRACHE", "de");
        QCOMPARE(gewaehlteSprache(), Oberflaechensprache::Deutsch);
    }

    void texteUndFormate()
    {
        const auto datei = [] { return QCoreApplication::translate("tz::Hauptfenster", "&Datei"); };
        const QDate d(2027, 3, 6);
        richteSpracheEin(Oberflaechensprache::Deutsch);
        QCOMPARE(datei(), QStringLiteral("&Datei"));
        QCOMPARE(datumsmuster(QStringLiteral("dd.MM.yyyy HH:mm")), QStringLiteral("dd.MM.yyyy HH:mm"));
        QCOMPARE(QLocale().language(), QLocale::German);
        QCOMPARE(anzeigeLocale().toString(1.5, 'f', 1), QStringLiteral("1,5"));

        QVERIFY(englischVerfuegbar());
        richteSpracheEin(Oberflaechensprache::Englisch);
        QCOMPARE(aktiveSprache(), Oberflaechensprache::Englisch);
        QCOMPARE(datei(), QStringLiteral("&File"));
        QCOMPARE(QLocale().language(), QLocale::English);
        QCOMPARE(anzeigeLocale().toString(1.5, 'f', 1), QStringLiteral("1.5"));
        QCOMPARE(anzeigeLocale().toString(d, datumsmuster(QStringLiteral("dddd, dd.MM."))), QStringLiteral("Saturday, 6 Mar"));
        QCOMPARE(datumsmuster(QStringLiteral("dd.MM.yyyy HH:mm")), QStringLiteral("d MMM yyyy HH:mm"));
        // Noch nicht übersetzt: der deutsche Text bleibt stehen.
        QCOMPARE(QCoreApplication::translate("tz::Hauptfenster", "gibt es nicht"), QStringLiteral("gibt es nicht"));
    }

    // Einblendungen eines WDSF-Turniers: englisch, ohne dass die Oberfläche wechselt.
    void englischbereich()
    {
        struct Zaehler : QObject {
            int wechsel = 0;
            bool eventFilter(QObject *, QEvent *e) override
            {
                wechsel += e->type() == QEvent::LanguageChange;
                return false;
            }
        } zaehler;
        const auto datei = [] { return QCoreApplication::translate("tz::Hauptfenster", "&Datei"); };
        richteSpracheEin(Oberflaechensprache::Deutsch);
        qApp->installEventFilter(&zaehler);
        {
            const Englischbereich bereich;
            QCOMPARE(datei(), QStringLiteral("&File"));
            QCOMPARE(aktiveSprache(), Oberflaechensprache::Englisch);
            QCOMPARE(anzeigeTanz("Langsamer Walzer"), QStringLiteral("Waltz"));
            QCOMPARE(datumsmuster(QStringLiteral("dd.MM.")), QStringLiteral("d MMM"));
            {
                const Englischbereich innen(false); // hebt den äußeren nicht auf
                QCOMPARE(datei(), QStringLiteral("&File"));
            }
            QCOMPARE(datei(), QStringLiteral("&File"));
        }
        QCOMPARE(datei(), QStringLiteral("&Datei"));
        QCOMPARE(aktiveSprache(), Oberflaechensprache::Deutsch);
        QCOMPARE(anzeigeTanz("Langsamer Walzer"), QStringLiteral("Langsamer Walzer"));
        QCOMPARE(zaehler.wechsel, 0);
    }

    // Namen aus dem Kern: englisch nur in der Anzeige, auf Deutsch unverändert.
    void kernnamen()
    {
        richteSpracheEin(Oberflaechensprache::Deutsch);
        QCOMPARE(kernText("läuft"), QStringLiteral("läuft"));
        QCOMPARE(anzeigeBezeichnung(QStringLiteral("Hauptgruppe C Latein")), QStringLiteral("Hauptgruppe C Latein"));
        QCOMPARE(anzeigeTanz("Slowfox"), QStringLiteral("Slowfox"));
        QCOMPARE(anzeigeTanzkuerzel("Langsamer Walzer"), QStringLiteral("LW"));
        QCOMPARE(anzeigeKurzstand("1. ZwR: 12"), QStringLiteral("1. ZwR: 12"));

        richteSpracheEin(Oberflaechensprache::Englisch);
        QCOMPARE(kernText("läuft"), QStringLiteral("in progress"));
        QCOMPARE(kernText("Unbekannt"), QStringLiteral("Unbekannt"));
        QCOMPARE(anzeigeBezeichnung(QStringLiteral("Hauptgruppe C Latein")), QStringLiteral("Adult C Latin"));
        QCOMPARE(anzeigeTanz("Slowfox"), QStringLiteral("Slow Foxtrot"));
        QCOMPARE(anzeigeTanz("Eigener Tanz"), QStringLiteral("Eigener Tanz"));
        QCOMPARE(anzeigeTanzspalte("Langsamer Walzer"), QStringLiteral("W"));
        QCOMPARE(anzeigeTanzspalte("Eigener Tanz"), QStringLiteral("Eigener Tanz"));
        QCOMPARE(anzeigeTanzkuerzel("Langsamer Walzer"), QStringLiteral("W"));
        QCOMPARE(anzeigeRundenname(QStringLiteral("2. Zwischenrunde")), QStringLiteral("Intermediate round 2"));
        QCOMPARE(anzeigeRundenname(QStringLiteral("Halbfinale")), QStringLiteral("Semi-final"));
        QCOMPARE(anzeigeRundeMitArtikel("Viertelfinale"), QStringLiteral("the Quarter-final"));
        QCOMPARE(kernText(satz("%1: Wertungen unvollständig", "Halbfinale")), QStringLiteral("Semi-final: marks incomplete"));
        QCOMPARE(kernText(satz("Qualifiziert für %1", "das Halbfinale")), QStringLiteral("Qualified for the Semi-final"));
        QCOMPARE(anzeigeKurzstand("HF: 12"), QStringLiteral("SF: 12"));
        QCOMPARE(anzeigeRundenname(QStringLiteral("1. Runde")), QStringLiteral("Round 1"));
        QCOMPARE(anzeigeRundenname(QStringLiteral("Finale")), QStringLiteral("Final"));
        QCOMPARE(anzeigeRundeMitArtikel("2. Runde"), QStringLiteral("Round 2"));
        QCOMPARE(anzeigeRundeMitArtikel("Endrunde"), QStringLiteral("the Final"));
        QCOMPARE(anzeigePlanrunde("endrunde"), QStringLiteral("Final"));
        QCOMPARE(anzeigeBlocktitel("Pause"), QStringLiteral("Break"));
        QCOMPARE(anzeigeKurzstand("1. ZwR: 12"), QStringLiteral("IR 1: 12"));
        QCOMPARE(anzeigeKurzstand("VR: 36"), QStringLiteral("R1: 36"));
        QCOMPARE(anzeigeKurzstand("20 von 21 anw."), QStringLiteral("20 of 21 present"));
        QCOMPARE(anzeigeZahl("2.610,00 €"), QStringLiteral("2,610.00 €"));
        QCOMPARE(betragFuerEingabe("2.610,00 €"), QStringLiteral("2610.00"));
        QCOMPARE(leseBetrag(betragFuerEingabe("2.610,00 €").toStdString()), std::optional<Cent>(261000));
        QCOMPARE(datumsmuster(QStringLiteral("dddd, d. MMMM yyyy")), QStringLiteral("dddd, d MMMM yyyy"));
    }

    // Prüfrunde 2026-12-31, AA-4: letzte Zwischenrunde in der Oberfläche wie in Druck und Webseite.
    void letzteZwischenrunde()
    {
        Veranstaltung v;
        Turnier t;
        t.id = 1;
        for (const auto &[art, n] : {std::pair{Rundenart::Vorrunde, 24}, {Rundenart::Zwischenrunde, 12}, {Rundenart::Endrunde, 6}}) {
            Runde r;
            r.art = art;
            for (int i = 1; i <= n; ++i)
                r.startnummern.push_back(i);
            t.runden.push_back(r);
        }
        v.turniere = {t};
        QCOMPARE(anzeigeRunde(v, t, 1), QStringLiteral("1. Zwischenrunde"));
        richteSpracheEin(Oberflaechensprache::Englisch);
        QCOMPARE(anzeigeRunde(v, t, 1), QStringLiteral("Semi-final"));
        QCOMPARE(anzeigeRundeMitArtikel(v, t, 1), QStringLiteral("the Semi-final"));
        QCOMPARE(anzeigePlanrunde(v, 1, "zwischenrunde-1"), QStringLiteral("Semi-final"));
        QCOMPARE(anzeigeRundenname(QStringLiteral("1. Zwischenrunde"), true), QStringLiteral("Semi-final"));
    }

    // Prüfrunde 2026-12-31, WC-3: „Places 3.–4.“ mit deutschen Ordnungspunkten in englischen Sätzen.
    void geteiltePlaetzeOhnePunkte()
    {
        richteSpracheEin(Oberflaechensprache::Englisch);
        const QString s = kernText(satz("Die Stichrunde um Platz %1 ist schon angesetzt.", "3.–4."));
        QVERIFY2(s.contains(QStringLiteral("3–4")) && !s.contains(QStringLiteral(".–")), qPrintable(s));
        QCOMPARE(uebersetzeKernsatz(QStringLiteral("12.–13.03.2027")), QStringLiteral("12.–13.03.2027")); // kein Platz, sondern Datum
    }

    // Prüfrunde 2026-12-31, UX-12: Wörter, die im Saal niemand sagt, oder die ohne Erklärung nicht zu verstehen sind.
    // Rückmeldung aus der Praxis (2027-01-01): Die benannten Gruppen der Stammdaten heißen „Wertungspanels“. „Wertungsgericht“ bleibt
    // der Begriff der TSO für die Besetzung eines Turniers, in der Mehrzahl kommt er in der Oberfläche nicht vor.
    void verstaendlicheWoerter()
    {
        QFile f(QStringLiteral(TZ_TS));
        QVERIFY(f.open(QIODevice::ReadOnly));
        static const QRegularExpression unklar(QStringLiteral("\\bPanels?\\b|Wertungsgerichte\\b|Wertungsgericht übernehmen|Neues Wertungsgericht|ohne ✕|DTV oder WDSF$"));
        QXmlStreamReader x(&f);
        QStringList treffer;
        int n = 0;
        while (!x.atEnd())
            if (x.readNext() == QXmlStreamReader::StartElement && x.name() == QLatin1String("source")) {
                const QString s = x.readElementText();
                ++n;
                if (s.contains(unklar))
                    treffer << s.left(80);
            }
        QVERIFY(n > 1000);
        QVERIFY2(treffer.isEmpty(), qPrintable(treffer.join(u'\n')));
    }

    // Jede fertige Übersetzung nennt dieselben Platzhalter (%1 …) wie das Original.
    // Ganze Meldungen: der Kern liefert deutsch, die Oberfläche setzt neu zusammen.
    void kernsaetze()
    {
        const std::string wartet = satz("%1 erfasst – %2 %3 noch.", satz("%1 von %2 Zetteln", 4, 7), 3, satz("fehlen"));
        QCOMPARE(kernText(wartet), QStringLiteral("4 von 7 Zetteln erfasst – 3 fehlen noch."));
        richteSpracheEin(Oberflaechensprache::Englisch);
        QCOMPARE(kernText(wartet), QStringLiteral("4 of 7 sheets entered – 3 still missing."));
        // Endrunde mit fehlerhaften Plätzen (zettelmaengelText)
        QCOMPARE(kernText("4 von 5 Zetteln erfasst. Zettel C, Langsamer Walzer – Platz 3 doppelt, Platz 4 fehlt."),
                 QStringLiteral("4 of 5 sheets entered. Sheet C, Waltz – place 3 duplicated, place 4 missing."));
        QCOMPARE(kernText("3 von 5 Zetteln erfasst. Plätze doppelt oder fehlend auf Zettel C (Langsamer Walzer, Tango), E (Tango)."),
                 QStringLiteral("3 of 5 sheets entered. Places duplicated or missing on sheet C (Waltz, Tango), E (Tango)."));
        QCOMPARE(kernText("5 von 5 Zetteln erfasst · 2 davon mit abweichender Kreuzzahl"),
                 QStringLiteral("5 of 5 sheets entered · 2 of them with a different number of marks"));
        // Vier geteilte Nummern hintereinander: Auch der letzte Eintrag ist übersetzt.
        const QString nummern = kernText(satz("Startnummern passen am Turniertag nicht zusammen: %1. In der Startliste des Turniers ändern oder unter „Starter“ alle neu vergeben.",
                                              "Nr. 101 tragen A Muster; B Muster · Nr. 102 tragen C Muster; D Muster · Nr. 103 tragen E Muster; F Muster · Nr. 104 tragen G Muster; H Muster · …"));
        QVERIFY2(!nummern.contains(QStringLiteral("tragen")) && nummern.contains(QStringLiteral("No. 104 is worn by G Muster; H Muster")), qPrintable(nummern));
        // Runde und Tanz als Wert, Anführungszeichen, Bruchstücke davor und dahinter.
        QCOMPARE(kernText(satz("%1: Wertungen unvollständig", "2. Zwischenrunde")),
                 QStringLiteral("Intermediate round 2: marks incomplete"));
        QCOMPARE(kernText(satz("%1: Gruppe %2 ist leer.", "Langsamer Walzer", 3)), QStringLiteral("Waltz: heat 3 is empty."));
        QCOMPARE(kernText(satz("Nr. %1: ", 12) + satz("%1 zulässig %2", satz("Doppelstart %1 → %2", "Hgr.", "Sen. I"), "(TSO F I 5.3)")),
                 QStringLiteral("No. 12: Double entry Adult → Senior I allowed (TSO F I 5.3)"));
        QCOMPARE(kernText(satz("Hinweis: %1", satz("Teiler %1 ohne Platzgleichheit (TSO F I 6.5.4.6, 6.7.3)", 12))),
                 QStringLiteral("Note: Divisor 12 without a tie (TSO F I 6.5.4.6, 6.7.3)"));
        // Offene AJS-Zettel: Tänze mit und ohne Wertungsrichter.
        QCOMPARE(kernText(satz("%1: %2 erfasst. Offen: %3.", "2. Zwischenrunde", satz("%1 von %2 Zetteln", 23, 60),
                               "Langsamer Walzer (C, F), Tango, Wiener Walzer")),
                 QStringLiteral("Intermediate round 2: 23 of 60 sheets entered. Open: Waltz (C, F), Tango, Viennese Waltz."));
        // Aufzählung mehrerer Meldungen.
        QCOMPARE(kernText(satz("Keine Endrunde.") + "\n" + satz("Kein Beisitzer benannt.")),
                 QStringLiteral("No final.\nNo Assessor named."));
        // Stichwort davor, Aufzählung in Klammern, Startgruppen ohne Punkt.
        QCOMPARE(kernText(satz("Wertungsgericht: ") + satz("Wertungsrichter ohne Kennung")),
                 QStringLiteral("Panel of adjudicators: Adjudicator without a code letter"));
        QCOMPARE(kernText("zulässig (" + satz("%1 und %2 aufeinanderfolgend, gleiche Startklasse (%3)", "Jug", "Jun II", "TSO F I 6.2.4") + ")."),
                 QStringLiteral("allowed (Youth and Junior II adjacent, same class (TSO F I 6.2.4))."));
        // Benachbarte Werte: die Grenze liegt hinter „Pause mindestens“.
        QVERIFY(kernText(satz("Frühestens ab %1 Uhr (%2 %3 Minuten, %4).", "14:05",
                              satz("Pause mindestens"), 10, "TSO F I 6.5.1.4"))
                    .contains(QStringLiteral("(break of at least 10 minutes")));
        QCOMPARE(kernText("1 " + satz("Ausfall-Vermerk(e) unvollständig")), QStringLiteral("1 Withdrawal note(s) incomplete"));
        // Runde im Satz (rundeMitArtikel) und Vermerke des Turnierberichts.
        QCOMPARE(kernText(satz("Qualifiziert für %1", "die Endrunde")), QStringLiteral("Qualified for the Final"));
        QCOMPARE(kernText(satz("Qualifiziert für %1", "das Große Finale")), QStringLiteral("Qualified for the A final"));
        QCOMPARE(kernText(satz("Entscheidung der Chairperson %1 (%2): %3", "Kim Muster", "TSO D 8",
                               satz("Ersatzwertungsrichter %1 für %2 ab der nächsten Runde", "F Alex Probe", "C Robin Test"))
                          + satz(". Begründung: %1", "krank")),
                 QStringLiteral("Decision of Chairperson Kim Muster (TSO D 8): Substitute adjudicator F Alex Probe for C Robin Test "
                                "from the next round. Reason: krank"));
        // Ausfall eines Wertungsrichters: Hinter der freien Begründung bleibt kein deutscher Satz stehen (Prüfrunde 31.12.2026).
        const std::string ausfall = satz("Wertungsrichter %1 fällt aus (%2)", "E Alex Probe", "Endrunde") + ": taken ill; doctor called. Went home";
        const QString kopf = QStringLiteral("Adjudicator E Alex Probe is unavailable (Final): taken ill; doctor called. Went home");
        const std::string wdsf = satz(" Ohne Ersatz bleibt er bei der WDSF gemeldet, ohne Wertung.");
        QCOMPARE(kernText(ausfall + satz(". Vorerst nur vermerkt.")), kopf + QStringLiteral(". Only recorded for now."));
        const QString rest = QStringLiteral(" Without a substitute, the adjudicator stays registered with the WDSF, without scores.");
        for (const std::string &x : {satz(". Ab dieser Runde wird mit den verbliebenen %1 Wertungsrichtern weitergewertet.", 6),
                                     satz(". Ab der nächsten Runde wird mit den verbliebenen %1 Wertungsrichtern weitergewertet.", 6),
                                     satz(". Seine Wertungen in dieser Runde (%1) sind gestrichen; sie wird mit den verbliebenen %2 Wertungsrichtern zu Ende gewertet "
                                          "(Entscheidung der Turnierleitung).", "Endrunde", 6)}) {
            const QString allein = kernText(x);
            QVERIFY2(allein.startsWith(QStringLiteral(". ")) && !allein.contains(QStringLiteral("Runde")), qPrintable(allein));
            QCOMPARE(kernText(ausfall + x), kopf + allein);
            QCOMPARE(kernText(ausfall + x + wdsf), kopf + allein + rest);
        }
        const std::string summen = satz(". Seine Wertungen in dieser Runde (%1) sind gestrichen; sie wird mit den verbliebenen %2 Wertungsrichtern zu Ende gewertet "
                                        "(Entscheidung der Turnierleitung).", "Endrunde", 6)
                                   + satz(" Die Kreuzsummen dieser Runde wurden geleert und ohne seinen Zettel neu eingegeben.");
        QVERIFY2(!kernText(ausfall + summen).contains(QStringLiteral("Runde")), qPrintable(kernText(ausfall + summen)));
        QCOMPARE(kernText(satz("Einsatz nach Turnierbeginn (%1), keine Chairperson benannt (%2). Ersatz entschieden von %3: %4", "TSO D 8.2", "D 6.2", "Kim Muster",
                               satz("Ersatzwertungsrichter %1 für %2 ab der nächsten Runde", "F Alex Probe", "C Robin Test"))),
                 QStringLiteral("Appointment after the start of the competition (TSO D 8.2), no Chairperson named (D 6.2). Substitution decided by Kim Muster: "
                                "Substitute adjudicator F Alex Probe for C Robin Test from the next round"));
        // Wertungsrichtergruppe der AJS, keine Startgruppe; Dezimalzeichen.
        QCOMPARE(kernText(satz("Gruppe %1: %2", "TQ+PS", "A C E")), QStringLiteral("Group TQ+PS: A C E"));
        QCOMPARE(kernText(satz("Toleranz: %1", "1,5")), QStringLiteral("Tolerance: 1.5"));
        // Namen bleiben, auch wenn sie wie eine Aufzählung aussehen.
        QCOMPARE(kernText("Anna und Bernd Muster"), QStringLiteral("Anna und Bernd Muster"));
        QCOMPARE(kernText(satz("„%1“ führt selbst eine Kombination.", "Pokal und Ball")),
                 QStringLiteral("“Pokal und Ball” leads a combination itself."));
    }

    // Der Vermerk nach „Trotzdem abschließen“ ist ein ganzer englischer Satz, auch mit mehreren Punkten. Befund R2-WC-5.
    void abschlussTrotzOffenerPunkte()
    {
        tz::Turnier t;
        const std::vector<std::string> offen{"Chairperson nicht benannt", "Endrunde: Wertungen unvollständig", "Ergebnisliste nicht erstellt",
                                             "Datensicherung des Turniers fehlt (Betrieb, keine TSO-Vorgabe)"};
        QVERIFY(tz::schliesseTurnierTrotzdemAb(t, "2027-01-10T18:00:00", "Storm", offen));
        const QString mehrere = tz::uebersetzeKernsatz(QString::fromStdString(t.ablauf.vermerke.back().text));
        QCOMPARE(mehrere, QStringLiteral("Competition completed despite 4 open items (%1; %2; %3; %4). Reason: Storm")
                              .arg(tz::uebersetzeKernsatz(QString::fromStdString(offen[0])), tz::uebersetzeKernsatz(QString::fromStdString(offen[1])),
                                   tz::uebersetzeKernsatz(QString::fromStdString(offen[2])), tz::uebersetzeKernsatz(QString::fromStdString(offen[3]))));
        QVERIFY(tz::schliesseTurnierTrotzdemAb(t, "2027-01-10T18:00:00", "Storm", {offen[3]}));
        QCOMPARE(tz::uebersetzeKernsatz(QString::fromStdString(t.ablauf.vermerke.back().text)),
                 QStringLiteral("Competition completed despite 1 open item (%1). Reason: Storm").arg(tz::uebersetzeKernsatz(QString::fromStdString(offen[3]))));
    }

    // Jede Vorlage aus den Quellen steht in kernvorlagen.inc und ist übersetzt.
    void alleVorlagen()
    {
        static const QRegularExpression aufruf(QStringLiteral("\\b(?:satz|QSATZ|SATZTEXT)\\(\\s*((?:\"(?:[^\"\\\\]|\\\\.)*\"\\s*)+)"));
        static const QRegularExpression stueck(QStringLiteral("\"((?:[^\"\\\\]|\\\\.)*)\""));
        QSet<QString> quellen;
        QDirIterator it(QStringLiteral(TZ_QUELLEN), {QStringLiteral("*.cpp")}, QDir::Files, QDirIterator::Subdirectories);
        while (it.hasNext()) {
            QFile f(it.next());
            if (f.fileName().contains(QLatin1String("tst_")))
                continue;
            QVERIFY(f.open(QIODevice::ReadOnly));
            const QString text = QString::fromUtf8(f.readAll());
            for (auto m = aufruf.globalMatch(text); m.hasNext();) {
                QString vorlage;
                const QString liste = m.next().captured(1);
                for (auto x = stueck.globalMatch(liste); x.hasNext();)
                    vorlage += x.next().captured(1);
                quellen.insert(vorlage);
            }
        }
        const QStringList l = kernvorlagen();
        const QSet<QString> liste(l.begin(), l.end());
        QStringList fehlt, zuViel;
        for (const QString &v : quellen)
            if (!liste.contains(v))
                fehlt << QStringLiteral("QT_TRANSLATE_NOOP(\"Kern\", \"%1\"),").arg(v);
        for (const QString &v : liste)
            if (!quellen.contains(v))
                zuViel << v;
        QVERIFY2(fehlt.isEmpty(), qPrintable(QStringLiteral("In kernvorlagen.inc ergänzen:\n") + fehlt.join(u'\n')));
        QVERIFY2(zuViel.isEmpty(), qPrintable(QStringLiteral("In kernvorlagen.inc streichen:\n") + zuViel.join(u'\n')));
        QVERIFY(quellen.size() > 700);
    }

    void platzhalter()
    {
        QFile f(QStringLiteral(TZ_TS));
        QVERIFY(f.open(QIODevice::ReadOnly));
        const auto marken = [](const QString &t) {
            static const QRegularExpression re(QStringLiteral("%(L?\\d+|n)"));
            QStringList l;
            for (auto it = re.globalMatch(t); it.hasNext();)
                l << it.next().captured();
            l.sort();
            l.removeDuplicates();
            return l;
        };
        QXmlStreamReader x(&f);
        QString quelle;
        int fertig = 0;
        while (!x.atEnd()) {
            x.readNext();
            if (x.isStartElement() && x.name() == QLatin1String("source")) {
                quelle = x.readElementText();
            } else if (x.isStartElement() && x.name() == QLatin1String("translation")
                       && !x.attributes().hasAttribute(QStringLiteral("type"))) {
                const QString ziel = x.readElementText(QXmlStreamReader::IncludeChildElements);
                QVERIFY2(!ziel.trimmed().isEmpty(), qPrintable(quelle));
                QVERIFY2(marken(quelle) == marken(ziel), qPrintable(quelle + QStringLiteral(" → ") + ziel));
                ++fertig;
            }
        }
        QVERIFY2(!x.hasError(), qPrintable(x.errorString()));
        QVERIFY(fertig > 0);
    }

    // lupdate aus Qt 6.8 (Linux-Bau) hält „template <class X>“ in einer Klasse für den Beginn der Klasse X und findet die
    // folgenden Klassen der Datei nicht mehr. Neuere Fassungen können das, auf dem Mac fiele es deshalb nicht auf.
    void vorlagenMitTypename()
    {
        static const QRegularExpression muster(QStringLiteral("template\\s*<[^>]*\\bclass\\b"));
        int n = 0;
        for (QDirIterator it(QStringLiteral(TZ_QUELLEN) + QStringLiteral("/app"), {QStringLiteral("*.h")}, QDir::Files, QDirIterator::Subdirectories); it.hasNext(); ++n) {
            QFile f(it.next());
            QVERIFY(f.open(QIODevice::ReadOnly));
            QVERIFY2(!QString::fromUtf8(f.readAll()).contains(muster), qPrintable(f.fileName()));
        }
        QVERIFY(n > 50);
    }

    // Die mitgelieferten Tasten der Videoausgabe: 20 Stück, jede nur einmal, in beiden Sprachen.
    void videotasten()
    {
        QFile f(QStringLiteral(TZ_QUELLEN) + QStringLiteral("/app/videotasten.cpp"));
        QVERIFY(f.open(QIODevice::ReadOnly));
        static const QRegularExpression muster(QStringLiteral("Videotastendialog::tr\\(\"([^\"]+)\", \"(Taste für [^\"]+)\"\\)"));
        QSet<QString> deutsch, englisch;
        int n = 0;
        richteSpracheEin(Oberflaechensprache::Englisch);
        for (auto it = muster.globalMatch(QString::fromUtf8(f.readAll())); it.hasNext(); ++n) {
            const auto m = it.next();
            deutsch << m.captured(1);
            englisch << QCoreApplication::translate("tz::Videotastendialog", m.captured(1).toUtf8().constData(),
                                                    m.captured(2).toUtf8().constData());
        }
        QCOMPARE(n, 20);
        QCOMPARE(deutsch.size(), n);
        QCOMPARE(englisch.size(), n);
        QVERIFY(englisch.contains(QStringLiteral("Shift+D"))); // wirklich übersetzt
    }
};

QTEST_MAIN(TstSprache)
#include "tst_sprache.moc"
