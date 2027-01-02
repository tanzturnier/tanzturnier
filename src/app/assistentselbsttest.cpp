// Selbsttest-Schritt KI-Assistent (ADR-37): Rechte, jedes Werkzeug mit richtigen und falschen
// Eingaben, Vorschlag bis Übernahme und Rücknahme, feste Sperre, Personendaten, Einrichtung.
// Dazu der Prüfstand für echte MCP-Clients (docs/assistent.md, Abschnitt Prüfen).
#include "assistentanbindung.h"
#include "assistentdialog.h"
#include "assistenteinrichtung.h"
#include "assistentschutz.h"
#include "assistentsperre.h"
#include "assistenthilfe.h"
#include "demo.h"
#include "demoturnier.h"
#include "hauptfenster.h"
#include "videoausgabe.h"
#include "videoeditor.h"
#include "videoformat.h"
#include "vorlagenprobe.h"

#include "assistent/ort.h"
#include "assistent/schema.h"
#include "daten/speicher.h"
#include "kern/begriffe.h"
#include "kern/verfahren.h"
#include "texte/kernsaetze.h"

#include <QApplication>
#include <QCheckBox>
#include <QDir>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QFileInfo>
#include <QJsonDocument>
#include <QLabel>
#include <QLocalSocket>
#include <QMessageBox>
#include <QPushButton>
#include <QRegularExpression>
#include <QSettings>
#include <QTemporaryDir>
#include <QPointer>
#include <QTimer>
#include <QToolButton>

#include <cmath>
#include <filesystem>
#include <functional>

namespace tz {

// assistentvorbereitungselbsttest.cpp
void vorbereitungTest(Hauptfenster &f, const std::function<void(QWidget *, const char *)> &bild, const QString &zeichen, const std::function<void(bool, const QString &)> &sage);

namespace {

const QString kZeichen = QStringLiteral("Zzqx"); // steht in jedem Kunstnamen und sonst nirgends

void lasseLaufen(int ms)
{
    QEventLoop l;
    QTimer::singleShot(ms, &l, &QEventLoop::quit);
    l.exec();
}

// Ersetzt jeden Namen, Verein, Ort und freien Text durch einen auffälligen Kunstnamen.
QJsonValue verkleide(const QJsonValue &w, const QString &feld, int &n)
{
    static const QStringList namen = {QStringLiteral("vorname"), QStringLiteral("nachname"), QStringLiteral("name"), QStringLiteral("titel"), QStringLiteral("ort"),
                                      QStringLiteral("teamname"), QStringLiteral("kurzname"), QStringLiteral("strasse"), QStringLiteral("trainer"), QStringLiteral("musikthema"), QStringLiteral("text"),
                                      QStringLiteral("lizenz"), QStringLiteral("paarId"), QStringLiteral("wdsfKennung"), QStringLiteral("idNummer"), QStringLiteral("bemerkung"), QStringLiteral("zusatz"),
                                      QStringLiteral("begruendung"), QStringLiteral("grund"), QStringLiteral("entschiedenVon"), QStringLiteral("genehmigtVon"), QStringLiteral("ltv"),
                                      QStringLiteral("staat"), QStringLiteral("angesetztDurch")};
    if (w.isObject()) {
        QJsonObject o = w.toObject();
        for (auto it = o.begin(); it != o.end(); ++it)
            if (!it.key().contains(QLatin1String("regelwerk"), Qt::CaseInsensitive)) // eingebettete Fassung bleibt gültig
                it.value() = verkleide(it.value(), it.key(), n);
        return o;
    }
    if (w.isArray()) {
        QJsonArray a;
        for (const QJsonValue &x : w.toArray())
            a.append(verkleide(x, feld, n));
        return a;
    }
    if (w.isString() && namen.contains(feld) && !w.toString().isEmpty()) {
        QString nr; // nur Buchstaben, damit ein Wort ein Wort bleibt
        for (int i = ++n; i; i /= 26)
            nr += QChar('a' + i % 26);
        return kZeichen + nr;
    }
    return w;
}

QString text(const Assistentwerkzeuge::Ergebnis &e)
{
    for (const QJsonValue &x : e.ergebnis["content"].toArray())
        if (x["type"].toString() == QLatin1String("text"))
            return x["text"].toString();
    return {};
}
QJsonObject json(const Assistentwerkzeuge::Ergebnis &e) { return QJsonDocument::fromJson(text(e).toUtf8()).object(); }
bool gut(const Assistentwerkzeuge::Ergebnis &e) { return !e.unbekannt && !e.ergebnis["isError"].toBool(); }

QJsonObject aktionen(const QString &v, const QJsonArray &a) { return {{"vorschlag", v}, {"aktionen", a}}; }

int elementMit(const Vorlagenlayout &l, const std::function<bool(const Vorlagenelement &)> &p)
{
    for (qsizetype i = 0; i < l.elemente.size(); ++i)
        if (p(l.elemente.at(i)))
            return static_cast<int>(i);
    return -1;
}

// Startnummern ab 701: In einer Antwort fielen sie auf, denn so große Zahlen gibt es dort sonst nicht.
void hebeStartnummern(Veranstaltung &v)
{
    const auto hebe = [](int &x) {
        if (x > 0)
            x += 700;
    };
    for (Starter &s : v.starter)
        hebe(s.globaleNummer);
    int wr = 0;
    for (Wertungsrichter &w : v.wertungsrichter)
        w.kennung = (kZeichen + QString::number(++wr)).toStdString();
    for (Turnier &t : v.turniere) {
        for (Meldung &m : t.meldungen)
            hebe(m.startnummer);
        for (Runde &r : t.runden) {
            for (int &x : r.startnummern)
                hebe(x);
            for (auto &tanz : r.auslosung.gruppen)
                for (auto &g : tanz)
                    for (int &x : g)
                        hebe(x);
            for (Rundenausfall &x : r.ausfaelle)
                hebe(x.startnummer);
            for (Liftwertung &x : r.lifts)
                hebe(x.startnummer);
        }
    }
}

// Stufe 2 (ADR-37): Hilfe und Diagnose. Der Kern ist die Probe, dass keine Meldung Personen nennt.
void hilfeUndDiagnoseTest(Hauptfenster &f, Assistentwerkzeuge &w, const std::function<void(bool, const QString &)> &sage)
{
    Assistentrechte r;
    r.an = true;
    sage(!r.erlaubt(Assistentbereich::Hilfe, Assistentstufe::Lesen), QStringLiteral("nach dem Einschalten ist Hilfe und Diagnose noch nicht frei"));
    r.video = Assistentstufe::Aus;
    r.hilfe = Assistentstufe::Lesen;
    const QStringList namen = {QStringLiteral("hilfe_suchen"), QStringLiteral("hilfe_lesen"), QStringLiteral("diagnose_veranstaltung"), QStringLiteral("diagnose_turnier"),
                               QStringLiteral("diagnose_verbindung")};
    QStringList l;
    bool nurLesend = true;
    for (const QJsonValue &x : w.liste(r)) {
        l << x["name"].toString();
        nurLesend &= x["annotations"]["readOnlyHint"].toBool();
    }
    sage(l == namen && nurLesend, QStringLiteral("Bereich Hilfe allein: fünf Werkzeuge, alle nur lesend"));
    Assistentrechte aus = r;
    aus.hilfe = Assistentstufe::Aus;
    bool unsichtbar = w.liste(aus).isEmpty();
    for (const QString &x : namen)
        unsichtbar &= w.rufe(aus, x, {}).unbekannt;
    r.hilfe = Assistentstufe::Aendern;
    sage(unsichtbar && !r.erlaubt(Assistentbereich::Hilfe, Assistentstufe::Vorschlagen) && !r.erlaubt(Assistentbereich::Hilfe, Assistentstufe::Aendern),
         QStringLiteral("Bereich Hilfe aus: Werkzeuge wie unbekannt; mehr als lesen gibt es dort nie"));
    r.hilfe = Assistentstufe::Lesen;
    { // Ein Update schaltet nichts still frei.
        QSettings s;
        s.beginGroup(QStringLiteral("assistent"));
        QMap<QString, QVariant> vorher;
        for (const char *k : {"an", "hilfe"})
            if (s.contains(QLatin1String(k)))
                vorher[QLatin1String(k)] = s.value(QLatin1String(k));
        s.setValue(QStringLiteral("an"), true);
        s.remove(QStringLiteral("hilfe"));
        s.sync();
        const bool still = Assistentrechte::laden().hilfe == Assistentstufe::Aus;
        s.setValue(QStringLiteral("hilfe"), 3);
        s.sync();
        const bool begrenzt = Assistentrechte::laden().hilfe == Assistentstufe::Lesen;
        s.remove(QStringLiteral("an"));
        s.remove(QStringLiteral("hilfe"));
        for (auto it = vorher.cbegin(); it != vorher.cend(); ++it)
            s.setValue(it.key(), it.value());
        s.sync();
        sage(still && begrenzt, QStringLiteral("vor dem Update eingeschaltet: Hilfe bleibt aus, bis der Anwender sie freigibt"));
    }

    // --- Falsche Eingaben ---
    int falsch = 0;
    for (const auto &[name, e] : {std::pair{"hilfe_suchen", QJsonObject{}}, std::pair{"hilfe_suchen", QJsonObject{{"stichwoerter", 3}}}, std::pair{"hilfe_suchen", QJsonObject{{"stichwoerter", ""}}},
                                  std::pair{"hilfe_suchen", QJsonObject{{"stichwoerter", QString(500, QLatin1Char('a'))}}}, std::pair{"hilfe_lesen", QJsonObject{{"abschnitt", "gibtsnicht#1"}}},
                                  std::pair{"hilfe_lesen", QJsonObject{{"abschnitt", "../../etc/passwd"}}}, std::pair{"hilfe_lesen", QJsonObject{{"datei", "x"}}},
                                  std::pair{"diagnose_veranstaltung", QJsonObject{{"alles", true}}}, std::pair{"diagnose_turnier", QJsonObject{}}, std::pair{"diagnose_turnier", QJsonObject{{"nummer", 0}}},
                                  std::pair{"diagnose_turnier", QJsonObject{{"nummer", -1}}}, std::pair{"diagnose_turnier", QJsonObject{{"nummer", 999}}},
                                  std::pair{"diagnose_turnier", QJsonObject{{"nummer", "1"}}}, std::pair{"diagnose_turnier", QJsonObject{{"nummer", 1}, {"paar", 7}}},
                                  std::pair{"diagnose_verbindung", QJsonObject{{"rechner", "10.0.0.1"}}}}) {
        ++falsch;
        const auto x = w.rufe(r, QLatin1String(name), e);
        if (x.unbekannt || x.messen || !x.ergebnis["isError"].toBool() || text(x).isEmpty())
            sage(false, QStringLiteral("%1 nimmt falsche Eingabe %2").arg(QLatin1String(name), QString::fromUtf8(QJsonDocument(e).toJson(QJsonDocument::Compact))));
    }
    sage(falsch == 15, QStringLiteral("Hilfe und Diagnose: %1 falsche Eingaben abgelehnt").arg(falsch));

    // --- Anleitung ---
    sage(fehlendeHilfeabschnitte().isEmpty() && hilfeabschnitte().size() > 50,
         QStringLiteral("Anleitung mit %1 Abschnitten, es fehlt: %2").arg(hilfeabschnitte().size()).arg(fehlendeHilfeabschnitte().join(QStringLiteral(" | "))));
    QStringList schlecht;
    // Interna, die in den Dateien neben der Bedienung stehen.
    static const QRegularExpression intern(QStringLiteral("FREIGABE_PIN|QSettings|localStorage|SHA-256|QSaveFile|Klartext in|-----BEGIN"));
    for (const Hilfeabschnitt &a : hilfeabschnitte())
        if (!gut(w.rufe(r, QStringLiteral("hilfe_lesen"), {{"abschnitt", a.kennung}})) || a.text.size() > 20000 || a.text.contains(intern))
            schlecht << a.kennung + u' ' + a.titel;
    sage(schlecht.isEmpty(), QStringLiteral("jeder Abschnitt lesbar, ohne Interna %1").arg(schlecht.join(QStringLiteral(" | "))));
    const auto inhalt = json(w.rufe(r, QStringLiteral("hilfe_lesen"), {}))["abschnitte"].toArray();
    sage(inhalt.size() == hilfeabschnitte().size(), QStringLiteral("Inhaltsverzeichnis vollständig"));
    // Typische Fragen: Der richtige Abschnitt muss unter den ersten drei stehen.
    QStringList verfehlt;
    for (const auto &[frage, titel] : {std::pair{"Warum kann ich die Runde nicht starten?", "Warum kann ich die Runde nicht starten?"}, std::pair{"Turnier beginnen geht nicht", "Warum lässt sich das Turnier nicht beginnen?"},
                                       std::pair{"Genehmigung Wertungsrichterzahl", "Warum lässt sich das Turnier nicht beginnen?"}, std::pair{"Runde öffnet sich nicht auf den Digis", "Digis: PINs freigeben und Probleme lösen"},
                                       std::pair{"Nur Ansicht Bearbeiten übernehmen", "Mehrere Rechner"}, std::pair{"Wo finde ich alte Stände, Sicherung", "Speichern und Sicherungen"},
                                       std::pair{"abgeschlossenes Turnier wieder öffnen", "Abgeschlossenes Turnier korrigieren"}, std::pair{"Kreuzzahl stimmt nicht", "Prüfungen und Anzeige"}, std::pair{"Zettel Kreuze eingeben", "Wertungen erfassen"}, std::pair{"Paar zu spät gekommen, Runde schon angelegt", "Ein Paar kommt zu spät"}, std::pair{"Runde starten gesperrt", "Warum kann ich die Runde nicht starten?"},
                                       std::pair{"Turnier abgeschlossen Wertung korrigieren", "Abgeschlossenes Turnier korrigieren"}, std::pair{"Startnummer Paar suchen", "Startnummer oder Paar nachsehen"},
                                       std::pair{"Paar zieht zurück", "Paar oder Wertungsrichter fällt aus"}, std::pair{"Tablet Turnierleitung koppeln", "Koppeln"},
                                       std::pair{"geteilter Platz Stichrunde", "Nächste Runde und geteilte Plätze"}, std::pair{"Flagge im Videobild", "Flaggen"}, std::pair{"Listen drucken", "Drucken und Ergebnisse veröffentlichen"}}) {
        const QJsonArray t = json(w.rufe(r, QStringLiteral("hilfe_suchen"), {{"stichwoerter", frage}}))["treffer"].toArray();
        QStringList da;
        for (qsizetype i = 0; i < std::min<qsizetype>(3, t.size()); ++i)
            da << t[i]["titel"].toString();
        if (!da.contains(QString::fromUtf8(titel)))
            verfehlt << QStringLiteral("„%1“ findet %2").arg(QString::fromUtf8(frage), da.join(QStringLiteral(", ")));
    }
    sage(verfehlt.isEmpty(), QStringLiteral("Suche beantwortet typische Fragen %1").arg(verfehlt.join(QStringLiteral("\n    "))));
    sage(text(w.rufe(r, QStringLiteral("hilfe_suchen"), {{"stichwoerter", "xyzzy"}})).contains(QStringLiteral("steht nichts")), QStringLiteral("Suche ohne Treffer sagt es und rät nicht"));

    // --- Kernmeldungen: jede Vorlage mit Kunstnamen und Startnummern an allen Stellen ---
    const QStringList vorlagen = kernvorlagen();
    QStringList unbekannt, leck;
    for (const QString &x : freigegebeneKernvorlagen())
        if (!vorlagen.contains(x))
            unbekannt << x;
    sage(unbekannt.isEmpty(), QStringLiteral("jede freigegebene Vorlage gibt es im Kern %1").arg(unbekannt.join(QStringLiteral(" | "))));
    static const QRegularExpression stelle(QStringLiteral("%(\\d{1,2})")), nummer(QStringLiteral("(Startnummern?|Nr\\.|Paar|Zettel) 7\\d\\d"));
    for (const QString &x : vorlagen)
        for (const QString &wert : {kZeichen + QStringLiteral("a Müller"), QStringLiteral("712"), QStringLiteral("Nr. 12 ") + kZeichen, QStringLiteral("TSC ") + kZeichen + QStringLiteral(" e. V."), QStringLiteral("3 Paare: ") + kZeichen,
                                    QStringLiteral("3 · ") + kZeichen, kZeichen + QStringLiteral(": Endrunde")}) {
            QString m = x;
            m.replace(stelle, wert);
            if (const QString y = kernmeldungOhnePersonen(m); y.contains(kZeichen) || nummer.match(y).hasMatch() )
                leck << m + QStringLiteral(" → ") + y;
        }
    for (const char *x : {"Kai Meier fehlt", "Kai Meier", "701", "7 Müller", "Endrunde: Kai Meier", "", " "})
        if (const QString y = kernmeldungOhnePersonen(QString::fromUtf8(x)); y.contains(QLatin1String("Meier")) || y.contains(QStringLiteral("Müller")) || y.contains(QLatin1String("701")))
            leck << QString::fromUtf8(x) + QStringLiteral(" → ") + y;
    sage(vorlagen.size() > 300 && leck.isEmpty(), QStringLiteral("%1 Meldungen des Kerns mit Kunstnamen an jeder Stelle: nichts geht hinaus %2").arg(vorlagen.size()).arg(leck.mid(0, 12).join(QStringLiteral("\n    "))));
    { // Auch fester Text geht nur freigegeben hinaus: Er kann allein schon etwas über ein Paar sagen.
        QStringList offen;
        const QStringList frei = freigegebeneKernvorlagen();
        int gesperrt = 0;
        for (const QString &x : vorlagen) {
            if (frei.contains(x) || x.contains(QLatin1String("%")) || !englischerBegriff(x.toStdString()).empty())
                continue;
            ++gesperrt;
            for (const QString &m : {x, QStringLiteral("1 ") + x, QStringLiteral("Endrunde: ") + x})
                if (const QString y = kernmeldungOhnePersonen(m); !y.contains(QStringLiteral("ausgeblendet")))
                    offen << m + QStringLiteral(" → ") + y;
        }
        for (const char *x : {"Equality-Paar Nr. 12: Mindestalter 18 Jahre beider Personen am 13.03.2027 bestätigen (TSO Anhang 8, Pilot DVET)", "Equality-Paar: Mindestalter 18 Jahre", "Platz 1 bleibt geteilt.",
                              "Platz 1 bleibt auch nach der Stichrunde geteilt.", "Zwei Wertungsrichter aus TSC Blau, obwohl ein Paar dieses Vereins startet"})
            if (kernmeldungOhnePersonen(QString::fromUtf8(x)) != QStringLiteral("[Meldung ausgeblendet, sie steht auf dem Bildschirm]"))
                offen << QString::fromUtf8(x) + QStringLiteral(" → ") + kernmeldungOhnePersonen(QString::fromUtf8(x));
        sage(gesperrt > 200 && offen.isEmpty(), QStringLiteral("%1 nicht freigegebene feste Sätze bleiben ganz hier %2").arg(gesperrt).arg(offen.mid(0, 12).join(QStringLiteral("\n    "))));
        const auto o = [](const char *x) { return kernmeldungOhnePersonen(QString::fromUtf8(x)); };
        sage(!o("0 von 2 Paaren anwesend – mindestens zwei anwesende Paare nötig.").contains(QRegularExpression(QStringLiteral("\\d"))) && !o("4 von 5 Paaren anwesend, 1 offen").contains(QRegularExpression(QStringLiteral("\\d")))
                 && o("5 von 6 Paaren anwesend, 1 offen") == QLatin1String("5 von 6 Paaren anwesend, 1 offen"),
             QStringLiteral("kleines Feld: keine Zahl der Anwesenden"));
        const QString p = o("Platz 3 ist geteilt: Stichrunde noch nicht entschieden."), d = o("1 Disqualifikation(en) ohne Begründung (TSO C 19.2)");
        sage(p.contains(QLatin1String("Stichrunde")) && !p.contains(u'3') && !p.contains(QLatin1String("geteilt")) && d.contains(QLatin1String("Turnierbericht")) && !d.contains(QLatin1String("Disq")) && !d.contains(u'1'),
             QStringLiteral("geteilter Platz und Disqualifikation: nur, was zu tun ist (%1 | %2)").arg(p, d));
    }
    sage(kernmeldungOhnePersonen(QStringLiteral("3 von 7 Zetteln")) == QLatin1String("3 von 7 Zetteln"), QStringLiteral("unbedenkliche Zahlen bleiben lesbar"));

    // --- Alle Schritte und Störungen zweier Veranstaltungen ---
    QStringList verraten;
    QSet<QString> meldungen, verdeckte;
    int antworten = 0;
    static const QRegularExpression grosseZahl(QStringLiteral("(?<![0-9:.])7\\d\\d(?![0-9:])"));
    const Veranstaltung *quelle = nullptr;
    Vorschlagspeicher leer;
    Programmlage lage;
    lage.regelwerk = &f.regelwerk();
    Assistentwerkzeuge probe([&] { return Assistentwerkzeuge::Umgebung{quelle, false, false, lage}; }, leer);
    const auto rufe = [&](const QString &name, const QJsonObject &e) {
        const auto x = probe.rufe(r, name, e);
        ++antworten;
        const QString t = text(x);
        if (!gut(x) || t.contains(kZeichen) || t.contains(QLatin1String("Equality")) || t.contains(QLatin1String("isqualif")) || t.contains(QLatin1String("geteilt")) || grosseZahl.match(t).hasMatch())
            verraten << name + u' ' + t.left(400);
        for (const char *feld : {"startwarnungen", "offen_vor_dem_abschluss", "hinweise"})
            for (const QJsonValue &y : json(x)[QLatin1String(feld)].toArray())
                (y.isString() ? y.toString() : y["text"].toString()).contains(QStringLiteral("ausgeblendet, sie")) ? verdeckte << QLatin1String(feld) : meldungen << (y.isString() ? y.toString() : y["text"].toString());
        const QJsonValue weiter = json(x)["weiter"];
        for (const char *feld : {"grund", "fortschritt"})
            if (const QString g = weiter[QLatin1String(feld)].toString(); !g.isEmpty())
                meldungen << g;
        return x;
    };
    for (const Veranstaltung &muster : {demoVeranstaltung(), laufendeDemoVeranstaltung(QDateTime(QDate(2027, 3, 13), QTime(14, 30)))}) {
        int n = 0;
        Veranstaltung v;
        if (!ausJson(verkleide(nachJson(muster), {}, n).toObject(), v)) {
            sage(false, QStringLiteral("Probe für die Diagnose lädt"));
            continue;
        }
        hebeStartnummern(v);
        for (Turnier &t : v.turniere)
            if (!t.meldungen.empty())
                t.meldungen.front().gesetztFuerRunde = 2;
        for (size_t i = 0; i < v.starter.size(); i += 3)
            v.starter[i].zulassung = Startzulassung::DvetEquality;
        const QJsonObject vorher = nachJson(v);
        quelle = &v;
        rufe(QStringLiteral("diagnose_veranstaltung"), {});
        for (size_t i = 0; i < v.turniere.size(); ++i)
            rufe(QStringLiteral("diagnose_turnier"), {{"nummer", static_cast<int>(i) + 1}});
        sage(nachJson(v) == vorher, QStringLiteral("Diagnose verändert nichts"));
        for (size_t i = 0; i < v.turniere.size(); ++i) {
            const Turnier heil = v.turniere[i];
            const QList<std::function<void(Turnier &)>> stoerungen = {
                [](Turnier &) {},
                [](Turnier &t) { t.rollen = {}; },
                [](Turnier &t) { t.wertungsrichterIds.resize(std::min<size_t>(2, t.wertungsrichterIds.size())); },
                [](Turnier &t) { t.taenze.clear(); },
                [](Turnier &t) { t.startklasse = kZeichen.toStdString(); t.turnierform = kZeichen.toStdString(); t.startgruppe = "Hgr. " + kZeichen.toStdString(); },
                [](Turnier &t) { for (Meldung &m : t.meldungen) m.anwesenheit = Anwesenheit::Offen; },
                [](Turnier &t) { for (Meldung &m : t.meldungen) m.anwesenheit = Anwesenheit::FehltUnentschuldigt; },
                [](Turnier &t) { for (Runde &x : t.runden) { x.auslosung = {}; x.zuQualifizieren = 0; x.schnitt = 0; } },
                [](Turnier &t) { for (Runde &x : t.runden) { x.erfassteZettel.clear(); x.wertungen.clear(); } },
                [](Turnier &t) { // Disqualifikation ohne und Ausfall mit Begründung
                    for (Runde &x : t.runden)
                        for (size_t k = 0; k < std::min<size_t>(2, x.startnummern.size()); ++k) {
                            Rundenausfall a;
                            a.startnummer = x.startnummern[k];
                            a.art = k ? Ausfallart::NichtAngetreten : Ausfallart::Disqualifikation;
                            a.begruendung = k ? kZeichen.toStdString() : std::string();
                            x.ausfaelle.push_back(a);
                        }
                },
                [](Turnier &t) { // angesetzte, nicht gewertete Stichrunde
                    if (t.runden.empty() || t.runden.back().startnummern.size() < 2)
                        return;
                    Stichrunde s;
                    s.nachRunde = static_cast<int>(t.runden.size()) - 1;
                    s.startnummern = {t.runden.back().startnummern[0], t.runden.back().startnummern[1]};
                    s.zweck = Stichrundenzweck::PlatzEins;
                    s.platzVon = 1;
                    s.platzBis = 2;
                    s.angesetztDurch = kZeichen.toStdString();
                    t.stichrunden.push_back(s);
                },
                [](Turnier &t) { for (Runde &x : t.runden) for (auto &tanz : x.wertungen) for (auto &p : tanz) std::fill(p.begin(), p.end(), 1); },
            };
            for (const auto &stoere : stoerungen)
                for (int s = 0; s <= static_cast<int>(Ablaufschritt::Turnierende); ++s)
                    for (int runde = 0; runde < std::max<int>(1, static_cast<int>(heil.runden.size())); ++runde) {
                        Turnier &t = v.turniere[i];
                        t = heil;
                        stoere(t);
                        t.ablauf.zustand = Ablaufzustand::Laeuft;
                        t.ablauf.schritt = static_cast<Ablaufschritt>(s);
                        t.ablauf.runde = t.runden.empty() ? -1 : runde;
                        rufe(QStringLiteral("diagnose_turnier"), {{"nummer", static_cast<int>(i) + 1}});
                    }
            v.turniere[i] = heil;
        }
    }
    sage(verraten.isEmpty(), QStringLiteral("%1 Diagnosen durch alle Schritte und Störungen: kein Name, keine Startnummer %2").arg(antworten).arg(verraten.mid(0, 6).join(QStringLiteral("\n    "))));
    qsizetype ganz = 0;
    for (const QString &m : std::as_const(meldungen))
        ganz += !m.contains(QStringLiteral("ausgeblendet"));
    sage(ganz > 40 && ganz * 10 > meldungen.size() * 6, QStringLiteral("%1 verschiedene Meldungen, %2 davon vollständig lesbar").arg(meldungen.size()).arg(ganz));
    if (qEnvironmentVariableIsSet("TANZTURNIER_ASSISTENT_MELDUNGEN"))
        for (const QString &m : std::as_const(meldungen))
            qInfo("MELDUNG %s", qPrintable(m));

    // --- Frage aus dem Auftrag: „Warum kann ich die Runde nicht starten?“ ---
    {
        Veranstaltung v = demoVeranstaltung();
        const auto i = std::find_if(v.turniere.begin(), v.turniere.end(), [](const Turnier &t) { return !t.runden.empty() && istAuswahlrunde(t.runden[0]); });
        if (i != v.turniere.end()) {
            i->ablauf.zustand = Ablaufzustand::Laeuft;
            i->ablauf.schritt = Ablaufschritt::Rundenermittlung;
            i->ablauf.runde = 0;
            i->runden[0].auslosung = {};
            for (auto &tanz : i->runden[0].wertungen) // noch nicht getanzt: Danach hält die fehlende Auslosung nicht mehr auf
                for (auto &paar : tanz)
                    std::fill(paar.begin(), paar.end(), 0);
            quelle = &v;
            const QJsonObject d = json(probe.rufe(r, QStringLiteral("diagnose_turnier"), {{"nummer", static_cast<int>(i - v.turniere.begin()) + 1}}));
            sage(d["weiter"]["stand"].toString() != QLatin1String("frei") && d["weiter"]["grund"].toString().contains(QStringLiteral("losung")) && d["weiter"]["knopf"].toString().contains(QStringLiteral("Wertungen erfassen")),
                 QStringLiteral("„Warum kann ich die Runde nicht starten?“: %1").arg(d["weiter"]["grund"].toString()));
            const auto partner = std::find_if(v.turniere.begin(), v.turniere.end(), [&](const Turnier &t) { return &t != &*i; });
            const Turnier heil = *partner;
            i->kombination.mitTurnierIds = {partner->id};
            sage(json(probe.rufe(r, QStringLiteral("diagnose_turnier"), {{"nummer", static_cast<int>(partner - v.turniere.begin()) + 1}}))["getanzt_wird_in_nummer"].toInt() == i - v.turniere.begin() + 1,
                 QStringLiteral("kombiniert: Diagnose nennt das führende Turnier"));
            i->kombination.mitTurnierIds.clear();
            *partner = heil;
            lage.woandersBearbeitet = {i->id};
            sage(json(probe.rufe(r, QStringLiteral("diagnose_turnier"), {{"nummer", static_cast<int>(i - v.turniere.begin()) + 1}}))["gesperrt"].toString().contains(QStringLiteral("anderen Rechner")),
                 QStringLiteral("an anderem Rechner bearbeitet: Diagnose nennt es, den Rechner nicht"));
        } else {
            sage(false, QStringLiteral("Demo hat eine Vorrunde"));
        }
        quelle = nullptr;
        bool offen = gut(probe.rufe(r, QStringLiteral("hilfe_suchen"), {{"stichwoerter", "Runde"}})) && gut(probe.rufe(r, QStringLiteral("hilfe_lesen"), {}));
        for (const char *x : {"diagnose_veranstaltung", "diagnose_verbindung"})
            offen &= text(probe.rufe(r, QLatin1String(x), {})).contains(QStringLiteral("keine Veranstaltung offen"));
        sage(offen && text(probe.rufe(r, QStringLiteral("diagnose_turnier"), {{"nummer", 1}})).contains(QStringLiteral("keine Veranstaltung offen")), QStringLiteral("ohne Veranstaltung: Anleitung ja, Diagnose nein"));
    }

    // --- Verbindung: messen, dann noch einmal durch die Prüfung der Rechte ---
    {
        const auto m = w.rufe(r, QStringLiteral("diagnose_verbindung"), {});
        Verbindungslage x;
        x.port = 8080;
        x.adressen = {QStringLiteral("192.168.7.33")};
        x.arbeitsplatz = true;
        x.hauptrechner = kZeichen;
        x.konflikt = kZeichen;
        Digilage digi;
        digi.name = kZeichen;
        digi.verbunden = true;
        digi.sekunden = 2;
        digi.signal = 20;
        digi.akku = 9;
        digi.wlan = kZeichen + QStringLiteral(" Gast");
        Digilage zweites = digi;
        zweites.wlan = kZeichen + QStringLiteral(" Halle");
        zweites.verbunden = false;
        zweites.sekunden = 400;
        x.digis = {digi, zweites};
        QList<Befund> b = Verbindungsbefund::werteAus(Verbindungsbefund::ohneNamen(x));
        const QString t = text(w.rufe(r, QStringLiteral("diagnose_verbindung"), {}, &b));
        sage(m.messen && t.contains(QStringLiteral("befunde")) && !t.contains(kZeichen) && !t.contains(QStringLiteral("192.168")) && w.rufe(aus, QStringLiteral("diagnose_verbindung"), {}, &b).unbekannt,
             QStringLiteral("Verbindung: ohne Geräte, Namen und Adressen; Recht zählt auch nach der Messung"));
    }
}

} // namespace

void assistentTest(Hauptfenster &f, const QString &bildPfad, const std::function<void(bool, const QString &)> &pruefe)
{
    const auto bild = [&](QWidget *w, const char *name) {
        if (!bildPfad.isEmpty())
            w->grab().save(QFileInfo(bildPfad).dir().filePath(QStringLiteral("oberflaeche-") + QLatin1String(name) + QStringLiteral(".png")));
    };
    const auto sage = [&pruefe](bool ok, const QString &was) { pruefe(ok, QStringLiteral("Assistent: ") + was); };
    QTemporaryDir ort;
    // Ein modaler Dialog hielte den Test für immer an. Rückfragen, die der Test selbst beantwortet, stehen nur kurz:
    // Gemeldet wird erst, was zwei Takte lang offen ist.
    QTimer wache;
    QPointer<QDialog> zuletzt;
    QObject::connect(&wache, &QTimer::timeout, [&sage, &zuletzt] {
        auto *m = qobject_cast<QDialog *>(QApplication::activeModalWidget());
        if (m != std::exchange(zuletzt, m))
            return;
        if (m) {
            auto *box = qobject_cast<QMessageBox *>(m);
            sage(false, QStringLiteral("unerwarteter Dialog „%1“ %2").arg(m->windowTitle(), box ? box->text() : QString()));
            m->reject();
        }
    });
    wache.start(1000);
    // Eigener Treffpunkt und eigene Einstellungen von Claude und ChatGPT: Der Test berührt nichts von diesem Rechner.
    qputenv("TANZTURNIER_ASSISTENT_ORT", ort.filePath(QStringLiteral("s")).toLocal8Bit());
    const QString claude = ort.filePath(QStringLiteral("claude"));
    QDir().mkpath(claude);
    qputenv("TANZTURNIER_ASSISTENT_CLAUDE", claude.toLocal8Bit());
    const QString chatgpt = ort.filePath(QStringLiteral("codex"));
    qputenv("TANZTURNIER_ASSISTENT_CHATGPT", chatgpt.toLocal8Bit());
    AssistentAnbindung &a = *f.assistent();

    // --- Veranstaltung voller Kunstnamen, mit Runden, Auslosung und Ergebnissen ---------
    int n = 0;
    Veranstaltung v;
    QString fehler;
    if (!ausJson(verkleide(nachJson(demoVeranstaltung()), {}, n).toObject(), v, &fehler))
        return sage(false, QStringLiteral("Probe lädt: %1").arg(fehler));
    const QString starter = QString::fromStdString(v.starter.at(0).partner.nachname), verein = QString::fromStdString(v.starter.at(0).verein.name);
    Videovorlage mitNamen;
    mitNamen.kennung = QStringLiteral("alt1");
    mitNamen.name = QStringLiteral("Pokal ") + verein;
    mitNamen.stil.akzent = QColor(10, 200, 30);
    {
        Vorlagenlayout l = elementlayout(Videobild::Paar);
        Vorlagenelement e = neuesElement(Elementart::Text);
        e.text = QStringLiteral("Es moderiert ") + starter;
        e.name = QStringLiteral("Gruß an ") + starter;
        e.gruppe = verein;
        e.feld = QRectF(200, 100, 800, 80);
        e.schrift = kZeichen + QStringLiteral(" Sans");
        l.elemente << e;
        e.schrift.clear();
        // Was kein Vergleich mit der Meldeliste fände: Name in Klammern, Nummer, Platzhalter daneben, fremder Name.
        for (const QString &t : {QStringLiteral("{") + starter + QStringLiteral("}"), QStringLiteral("10100137"), QStringLiteral("Nr. {kennung} · Kais M."), QStringLiteral("K a i")}) {
            e.text = t;
            l.elemente << e;
        }
        mitNamen.layouts[static_cast<int>(Videobild::Paar)] = l;
    }
    v.videovorlagen = {{mitNamen.kennung.toStdString(), mitNamen.name.toStdString(), vorlageAlsText(mitNamen).toStdString()}};
    v.videovorlage = "alt1";
    const QString datei = ort.filePath(QStringLiteral("probe.json"));
    f.schliesseDatei();
    if (!speichere(v, datei, &fehler) || !f.oeffneVeranstaltungsdatei(datei, &fehler))
        return sage(false, QStringLiteral("Probe öffnen: %1").arg(fehler));
    f.speichereJetzt(); // vergibt die Kennung
    const auto stand = [&f] { return QJsonDocument(nachJson(f.veranstaltung())).toJson(QJsonDocument::Compact); };
    const QByteArray anfang = stand();
    bool runden = false;
    for (const Turnier &t : f.veranstaltung().turniere)
        runden |= !t.runden.empty();
    sage(runden && n > 50, QStringLiteral("Probe hat Runden und %1 Kunstnamen").arg(n));

    hilfeUndDiagnoseTest(f, a.werkzeuge(), sage);
    sage(stand() == anfang, QStringLiteral("Hilfe und Diagnose lassen die Veranstaltung unverändert"));

    // --- Aus: nichts da --------------------------------------------------------------
    sage(!a.zugang().laeuft() && !QDir(ort.filePath(QStringLiteral("s"))).exists() && !QFile::exists(ort.filePath(QStringLiteral("probe.assistent"))),
         QStringLiteral("aus: kein Sockel, kein Ordner, keine Datei"));
    sage(!Assistentrechte().an && !Assistentrechte().erlaubt(Assistentbereich::Video, Assistentstufe::Lesen), QStringLiteral("ab Werk aus"));

    // --- Rechte je Stufe -------------------------------------------------------------
    Assistentwerkzeuge &w = a.werkzeuge();
    const auto namen = [&w](const Assistentrechte &r) {
        QStringList l;
        for (const QJsonValue &x : w.liste(r))
            l << x["name"].toString();
        return l;
    };
    Assistentrechte r; // Hilfe ist aus: ab hier nur Stufe 1
    const QStringList lesend = {QStringLiteral("video_vorlagen_auflisten"), QStringLiteral("video_vorlage_lesen"), QStringLiteral("video_format"), QStringLiteral("video_pruefen"),
                                QStringLiteral("video_vorschau")};
    const QStringList schreibend = {QStringLiteral("video_vorschlag_anlegen"), QStringLiteral("video_vorschlag_aendern"), QStringLiteral("vorschlag_verwerfen")};
    sage(namen(r).isEmpty(), QStringLiteral("ausgeschaltet: kein Werkzeug sichtbar"));
    bool alleUnbekannt = true;
    for (const QString &x : lesend + schreibend)
        alleUnbekannt &= w.rufe(r, x, {}).unbekannt;
    r.an = true;
    r.video = Assistentstufe::Aus;
    sage(namen(r).isEmpty() && gut(w.rufe(r, QStringLiteral("tanzturnier_status"), {})), QStringLiteral("Bereich aus: nur der Status antwortet"));
    r.video = Assistentstufe::Lesen;
    QStringList l1 = namen(r), l2 = lesend;
    l1.sort();
    l2.sort();
    for (const QString &x : schreibend)
        alleUnbekannt &= w.rufe(r, x, {}).unbekannt;
    sage(l1 == l2 && alleUnbekannt, QStringLiteral("Stufe lesen: genau die lesenden Werkzeuge, alle anderen wie unbekannt"));
    r.video = Assistentstufe::Vorschlagen;
    sage(namen(r).size() == lesend.size() + schreibend.size() && w.rufe(r, QStringLiteral("turnier_loeschen"), {}).unbekannt, QStringLiteral("Stufe vorschlagen: acht Werkzeuge"));
    {
        QSettings s;
        const QVariant vorher = s.value(QStringLiteral("assistent/video"));
        s.setValue(QStringLiteral("assistent/video"), 3);
        sage(Assistentrechte::laden().video == Assistentstufe::Vorschlagen, QStringLiteral("„ändern“ lässt sich auch über die Einstellungen nicht freischalten"));
        vorher.isValid() ? s.setValue(QStringLiteral("assistent/video"), vorher) : s.remove(QStringLiteral("assistent/video"));
    }

    // Jede Antwort läuft hier durch: kein Kunstname darf hinaus.
    QStringList verraten;
    int antworten = 0;
    const auto rufe = [&](const QString &name, const QJsonObject &e) {
        const auto x = w.rufe(r, name, e);
        ++antworten;
        if (QJsonDocument(x.ergebnis).toJson().contains(kZeichen.toUtf8()))
            verraten << name + QLatin1Char(' ') + text(x).left(300);
        return x;
    };

    // --- Falsche Eingaben ----------------------------------------------------------------
    int falsch = 0, abgelehnt = 0;
    const auto falschRufe = [&](const char *name, const QJsonObject &e) {
        ++falsch;
        const auto x = rufe(QLatin1String(name), e);
        if (!x.unbekannt && x.ergebnis["isError"].toBool() && !text(x).isEmpty())
            ++abgelehnt;
        else
            sage(false, QStringLiteral("%1 nimmt falsche Eingabe %2").arg(QLatin1String(name), QString::fromUtf8(QJsonDocument(e).toJson(QJsonDocument::Compact))));
    };
    falschRufe("tanzturnier_status", {{"x", 1}});
    falschRufe("video_vorlagen_auflisten", {{"filter", "a"}});
    falschRufe("video_vorlage_lesen", {});
    falschRufe("video_vorlage_lesen", {{"vorlage", 5}});
    falschRufe("video_vorlage_lesen", {{"vorlage", "gibtsnicht"}});
    falschRufe("video_vorlage_lesen", {{"vorlage", "../probe.json"}});
    falschRufe("video_vorlage_lesen", {{"vorlage", "mitgeliefert"}, {"einblendung", "quatsch"}});
    falschRufe("video_vorlage_lesen", {{"vorlage", "mitgeliefert"}, {"pfad", "/etc/passwd"}});
    falschRufe("video_format", {{"einblendung", 3}});
    falschRufe("video_pruefen", {{"vorlage", "gibtsnicht"}});
    falschRufe("video_pruefen", {{"vorlage", starter}});
    falschRufe("video_vorschau", {{"vorlage", "mitgeliefert"}});
    falschRufe("video_vorschau", {{"vorlage", "mitgeliefert"}, {"einblendung", "paar"}, {"breite", 4000}});
    falschRufe("video_vorschau", {{"vorlage", "mitgeliefert"}, {"einblendung", "paar"}, {"zeitpunkt", -5}});
    falschRufe("video_vorschau", {{"vorlage", "mitgeliefert"}, {"einblendung", "paar"}, {"lange_namen", "ja"}});
    falschRufe("video_vorschlag_anlegen", {{"grundlage", "mitgeliefert"}});
    falschRufe("video_vorschlag_anlegen", {{"grundlage", "mitgeliefert"}, {"name", ""}});
    falschRufe("video_vorschlag_anlegen", {{"grundlage", "mitgeliefert"}, {"name", "\u0007\u202E"}});
    falschRufe("video_vorschlag_anlegen", {{"grundlage", "v99"}, {"name", "x"}});
    falschRufe("video_vorschlag_aendern", {{"vorschlag", "v99"}, {"aktionen", QJsonArray{QJsonObject{{"aktion", "stil"}, {"werte", QJsonObject{}}}}}});
    falschRufe("vorschlag_verwerfen", {{"vorschlag", "v99"}});
    falschRufe("vorschlag_verwerfen", {{"vorschlag", "alt1"}}); // eine Vorlage ist kein Vorschlag

    // --- Lesen ---------------------------------------------------------------------------
    const QJsonObject liste = json(rufe(QStringLiteral("video_vorlagen_auflisten"), {}));
    sage(liste["vorlagen"][0]["kennung"].toString() == QLatin1String("alt1") && liste["vorlagen"][0]["name"].toString() == QLatin1String("[ausgeblendet]")
             && liste["vorlagen"][0]["gewaehlt"].toBool(),
         QStringLiteral("Liste nennt die Vorlage, ihren Namen aber nicht"));
    const QJsonObject gelesen = json(rufe(QStringLiteral("video_vorlage_lesen"), {{"vorlage", "alt1"}, {"einblendung", "paar"}}));
    const QJsonObject letztes = gelesen["elemente"].toArray().last().toObject();
    sage(gelesen["eigenesLayout"].toBool() && letztes["text"].toString().startsWith(QLatin1String("[Text ")) && gelesen["stil"]["akzent"].toString() == QLatin1String("#0ac81e"),
         QStringLiteral("Lesen zeigt Stil und Elemente, freien Text nur als Marke"));

    sage(!json(rufe(QStringLiteral("video_format"), {}))["element"].toObject().isEmpty(), QStringLiteral("Format beschreibt die Elemente"));
    for (const Videobild b : vorlagenEinblendungen()) {
        const QString k = videobildKennung(b);
        const auto x = rufe(QStringLiteral("video_vorlage_lesen"), {{"vorlage", "mitgeliefert"}, {"einblendung", k}});
        if (!gut(x) || json(x)["elemente"].toArray().isEmpty() || !gut(rufe(QStringLiteral("video_format"), {{"einblendung", k}})))
            sage(false, QStringLiteral("Einblendung %1 lässt sich nicht lesen").arg(k));
    }

    // --- Vorschlag anlegen und ändern -------------------------------------------------------
    const auto angelegt = rufe(QStringLiteral("video_vorschlag_anlegen"), {{"name", "Rot-Weiß"}, {"grundlage", "mitgeliefert"}, {"notiz", "Rot und Weiß,\nLogo rechts"}});
    const QString k = json(angelegt)["vorschlag"].toString();
    sage(gut(angelegt) && a.vorschlaege().finde(k) && angelegt.geaendert == k && QFile::exists(ort.filePath(QStringLiteral("probe.assistent"))), QStringLiteral("Vorschlag angelegt und gespeichert"));
    const auto aendere = [&](const QJsonArray &x) { return rufe(QStringLiteral("video_vorschlag_aendern"), aktionen(k, x)); };
    sage(gut(aendere({QJsonObject{{"aktion", "stil"}, {"werte", QJsonObject{{"balkenVon", "#8b0000"}, {"balkenBis", "#c8102e"}, {"akzent", "#ffffff"}}}},
                      QJsonObject{{"aktion", "zerlegen"}, {"einblendung", "paar"}}})),
         QStringLiteral("Stil gesetzt und Bauchbinde zerlegt"));
    const auto jetzt = [&] { return *a.vorschlaege().finde(k); };
    const int paar = static_cast<int>(Videobild::Paar);
    Vorlagenlayout l = jetzt().vorlage.layouts.value(paar);
    const int name = elementMit(l, [](const Vorlagenelement &e) { return e.art == Elementart::Text && !e.fassung.isEmpty(); });
    const int ersterText = elementMit(l, [](const Vorlagenelement &e) { return e.art == Elementart::Text; });
    const QByteArray vorAtomar = vorlageAlsText(jetzt().vorlage);
    for (const QJsonObject &x : {
             QJsonObject{{"aktion", "stil"}},
             QJsonObject{{"aktion", "stil"}, {"werte", QJsonObject{{"akzent", "rot"}}}},
             QJsonObject{{"aktion", "stil"}, {"werte", QJsonObject{{"farbe9", "#ffffff"}}}},
             QJsonObject{{"aktion", "stil"}, {"werte", QJsonObject{{"schrift", "Gibt Es Nicht"}}}},
             QJsonObject{{"aktion", "stil"}, {"werte", QJsonObject{{"logo", "abc"}}}},
             QJsonObject{{"aktion", "stil"}, {"einblendung", "paar"}, {"werte", QJsonObject{{"akzent", "#ffffff"}}}},
             QJsonObject{{"aktion", "zerlegen"}, {"einblendung", "paar"}},
             QJsonObject{{"aktion", "element_aendern"}, {"einblendung", "ergebnis"}, {"element", 0}, {"werte", QJsonObject{{"x", 1}}}},
             QJsonObject{{"aktion", "element_aendern"}, {"einblendung", "paar"}, {"element", 119}, {"werte", QJsonObject{{"x", 1}}}},
             QJsonObject{{"aktion", "element_aendern"}, {"einblendung", "paar"}, {"element", ersterText}, {"werte", QJsonObject{}}},
             QJsonObject{{"aktion", "element_aendern"}, {"einblendung", "paar"}, {"element", ersterText}, {"werte", QJsonObject{{"groesse", 9999}}}},
             QJsonObject{{"aktion", "element_aendern"}, {"einblendung", "paar"}, {"element", ersterText}, {"werte", QJsonObject{{"groesse", "gross"}}}},
             QJsonObject{{"aktion", "element_aendern"}, {"einblendung", "paar"}, {"element", ersterText}, {"werte", QJsonObject{{"text", "{gibtsnicht}"}}}},
             QJsonObject{{"aktion", "element_aendern"}, {"einblendung", "paar"}, {"element", ersterText}, {"werte", QJsonObject{{"groesse", 20}, {"kleinste", 40}}}},
             QJsonObject{{"aktion", "element_aendern"}, {"einblendung", "paar"}, {"element", ersterText}, {"werte", QJsonObject{{"radius", 4}}}},
             QJsonObject{{"aktion", "element_neu"}, {"einblendung", "paar"}, {"art", "bild"}, {"werte", QJsonObject{{"bild", "/etc/passwd"}}}},
             QJsonObject{{"aktion", "element_neu"}, {"einblendung", "paar"}, {"werte", QJsonObject{}}},
             QJsonObject{{"aktion", "element_loeschen"}, {"einblendung", "paar"}},
             QJsonObject{{"aktion", "layout"}, {"einblendung", "paar"}, {"werte", QJsonObject{{"zeileDy", 99999}}}},
             QJsonObject{{"aktion", "umbenennen"}},
             QJsonObject{{"aktion", "senden"}},
         }) {
        // Davor eine gültige Aktion: Auch sie darf nicht stehen bleiben.
        ++falsch;
        const auto e = aendere({QJsonObject{{"aktion", "umbenennen"}, {"name", "Halb"}}, QJsonObject{{"aktion", "stil"}, {"werte", QJsonObject{{"text", "#101010"}}}}, x});
        if (e.ergebnis["isError"].toBool())
            ++abgelehnt;
        else
            sage(false, QStringLiteral("nimmt falsche Aktion %1").arg(QString::fromUtf8(QJsonDocument(x).toJson(QJsonDocument::Compact))));
    }
    sage(falsch == abgelehnt, QStringLiteral("%1 falsche Eingaben, alle mit Begründung abgelehnt").arg(falsch));
    sage(vorlageAlsText(jetzt().vorlage) == vorAtomar && jetzt().name == QStringLiteral("Rot-Weiß"), QStringLiteral("eine falsche Aktion verwirft alle"));

    if (name >= 0) {
        const double x = l.elemente.at(name).feld.x();
        aendere({QJsonObject{{"aktion", "element_aendern"}, {"einblendung", "paar"}, {"element", name}, {"werte", QJsonObject{{"groesse", 71}, {"x", x + 7}}}}});
        const Vorlagenlayout n2 = jetzt().vorlage.layouts.value(paar);
        const QList<int> alle = mitFassungen(n2, {name});
        bool mit = alle.size() > 1;
        for (const int i : alle)
            mit &= n2.elemente.at(i).groesse == 71 && (i == name || n2.elemente.at(i).feld == l.elemente.at(i).feld);
        sage(mit, QStringLiteral("die andere Fassung zieht bei der Größe mit, bei der Lage nicht"));
    } else {
        sage(false, QStringLiteral("mitgelieferte Bauchbinde hat keine Fassungen"));
    }
    const qsizetype vorher = jetzt().vorlage.layouts.value(paar).elemente.size();
    sage(gut(aendere({QJsonObject{{"aktion", "element_neu"}, {"einblendung", "paar"}, {"art", "flaeche"}, {"element", 0}, {"werte", QJsonObject{{"x", 100}, {"y", 100}, {"b", 50}, {"h", 50}, {"farbe", "@akzent"}}}}}))
             && jetzt().vorlage.layouts.value(paar).elemente.size() == vorher + 1
             && gut(aendere({QJsonObject{{"aktion", "element_loeschen"}, {"einblendung", "paar"}, {"element", 0}}})) && jetzt().vorlage.layouts.value(paar).elemente.size() == vorher,
         QStringLiteral("Element eingefügt und gelöscht"));
    sage(gut(aendere({QJsonObject{{"aktion", "zerlegen"}, {"einblendung", "ergebnis"}}, QJsonObject{{"aktion", "layout"}, {"einblendung", "ergebnis"}, {"werte", QJsonObject{{"zeileDy", 84}}}}}))
             && jetzt().vorlage.layouts.value(static_cast<int>(Videobild::Ergebnis)).zeileDy == 84
             && gut(aendere({QJsonObject{{"aktion", "zuruecksetzen"}, {"einblendung", "ergebnis"}}, QJsonObject{{"aktion", "notiz"}, {"text", "Fertig"}}}))
             && !jetzt().vorlage.layouts.contains(static_cast<int>(Videobild::Ergebnis)) && jetzt().notiz == QLatin1String("Fertig"),
         QStringLiteral("Zeilenabstand, Zurücksetzen und Notiz"));

    // --- Prüfen und Vorschau ----------------------------------------------------------------
    QElapsedTimer uhr;
    uhr.start();
    const QJsonObject geprueft = json(rufe(QStringLiteral("video_pruefen"), {{"vorlage", k}}));
    sage(geprueft.contains(QLatin1String("maengel")) && !geprueft["logo"].toString().isEmpty(), QStringLiteral("Prüfen in %1 ms, nennt fehlendes Logo").arg(uhr.elapsed()));
    {
        Videovorschlag schlecht = jetzt();
        Vorlagenlayout &s = schlecht.vorlage.layouts[paar];
        for (Vorlagenelement &e : s.elemente)
            if (e.art == Elementart::Text)
                e.groesse = e.kleinste = 9;
        const auto b = pruefeDarstellung(std::make_shared<const Videovorlage>(schlecht.vorlage), Videobild::Paar);
        sage(std::any_of(b.begin(), b.end(), [](const Probebefund &x) { return x.schwer; }), QStringLiteral("Prüfen findet unlesbar kleine Schrift"));
    }
    const auto png = [&](const QJsonObject &e) { return QByteArray::fromBase64(rufe(QStringLiteral("video_vorschau"), e).ergebnis["content"][0]["data"].toString().toLatin1()); };
    const QImage kurz = QImage::fromData(png({{"vorlage", k}, {"einblendung", "paar"}})), lang = QImage::fromData(png({{"vorlage", k}, {"einblendung", "paar"}, {"lange_namen", true}, {"breite", 1280}}));
    sage(kurz.size() == QSize(960, 540) && lang.size() == QSize(1280, 720) && !(kurz == lang.scaled(960, 540)), QStringLiteral("Vorschau als PNG, auch mit langen Namen"));
    // Die Vorschau einer Vorlage mit Namen zeigt die Marke: dasselbe Bild wie mit der Marke im Text.
    Videovorlage ersatz = mitNamen;
    QStringList originale;
    verdecke(ersatz, originale);
    deckeSchriftenAuf(ersatz, originale);
    Vorschauwunsch pw;
    pw.einblendung = Videobild::Paar;
    pw.bilderZeigen = false;
    const QImage verdeckt = QImage::fromData(png({{"vorlage", "alt1"}, {"einblendung", "paar"}}));
    sage(verdeckt.convertToFormat(QImage::Format_RGB32) == vorlagenvorschau(std::make_shared<const Videovorlage>(ersatz), pw)
             && !(verdeckt.convertToFormat(QImage::Format_RGB32) == vorlagenvorschau(std::make_shared<const Videovorlage>(mitNamen), pw)),
         QStringLiteral("Vorschau zeigt keinen Namen aus der Vorlage"));

    // Kein Orakel: Gemeldet oder nicht, jeder fremde Text sieht gleich aus, und Aufbau und Platzhalter bleiben lesbar.
    {
        const QJsonArray e = gelesen["elemente"].toArray();
        static const QRegularExpression nurMarken(QStringLiteral("^(\\[Text \\d+\\]|\\{kennung\\}| · )+$"));
        bool zu = true;
        for (qsizetype i = e.size() - 5; i < e.size(); ++i)
            zu &= nurMarken.match(e.at(i)["text"].toString()).hasMatch() && nurMarken.match(e.at(i)["name"].toString()).hasMatch();
        const QString misch = e.at(e.size() - 2)["text"].toString();
        sage(zu && misch.contains(QLatin1String("{kennung}")) && e.at(e.size() - 5)["schrift"].toString().startsWith(QLatin1String("[Text ")),
             QStringLiteral("jeder fremde Text ist eine Marke, ob gemeldet oder nicht: %1").arg(misch));
        const QString roh = QString::fromUtf8(QJsonDocument(gelesen).toJson());
        sage(!roh.contains(QLatin1String("Kais")) && !roh.contains(QLatin1String("10100137")) && !roh.contains(QLatin1String("K a i")), QStringLiteral("auch Nummern und unbekannte Namen gehen nicht hinaus"));
    }

    // --- Kopie einer Vorlage mit Namen: Marke hin, Text zurück ----------------------------------
    const QString k2 = json(rufe(QStringLiteral("video_vorschlag_anlegen"), {{"name", "Kopie"}, {"grundlage", "alt1"}}))["vorschlag"].toString();
    rufe(QStringLiteral("video_vorlage_lesen"), {{"vorlage", k2}, {"einblendung", "paar"}});
    rufe(QStringLiteral("video_vorlage_lesen"), {{"vorlage", k2}});
    // Was der Assistent selbst schreibt, wird nicht verglichen, sonst könnte er Namen erraten.
    w.rufe(r, QStringLiteral("video_vorschlag_aendern"), aktionen(k2, {QJsonObject{{"aktion", "element_aendern"}, {"einblendung", "paar"}, {"element", 1}, {"werte", QJsonObject{{"name", verein}}}}}));
    sage(json(w.rufe(r, QStringLiteral("video_vorlage_lesen"), {{"vorlage", k2}, {"einblendung", "paar"}}))["elemente"][1]["name"].toString() == verein,
         QStringLiteral("eigene Texte des Assistenten kommen unverändert zurück"));
    if (const Videovorschlag *p = a.vorschlaege().finde(k2))
        sage([&] { auto x = p->fertigVorher(); x.kennung = mitNamen.kennung; return x == mitNamen; }(), QStringLiteral("der Mensch sieht den ursprünglichen Text"));
    sage(verraten.isEmpty(), QStringLiteral("%1 Antworten ohne einen einzigen Kunstnamen %2").arg(antworten).arg(verraten.join(QStringLiteral(" | "))));
    sage(stand() == anfang, QStringLiteral("nach allen Aufrufen ist die Veranstaltung unverändert"));

    // --- Übernehmen und Rückgängig ---------------------------------------------------------------
    a.zeigeVorschlaege(k);
    VorschlagDialog *d = a.vorschlagfenster();
    lasseLaufen(1500);
    bild(d, "assistent-vorschlag");
    d->findChild<QPushButton *>(QStringLiteral("vorschlagUebernehmen"))->click();
    const auto vorlagen = [&f] { return f.veranstaltung().videovorlagen.size(); };
    sage(vorlagen() == 2 && f.veranstaltung().videovorlage == "alt1" && f.veranstaltung().assistentProtokoll.size() == 1 && jetzt().stand == Videovorschlag::Stand::Uebernommen,
         QStringLiteral("Übernehmen: neue Vorlage, die gewählte bleibt, Eintrag im Protokoll"));
    lasseLaufen(300);
    bild(d, "assistent-uebernommen");
    sage(rufe(QStringLiteral("video_vorschlag_aendern"), aktionen(k, {QJsonObject{{"aktion", "umbenennen"}, {"name", "x"}}})).ergebnis["isError"].toBool()
             && rufe(QStringLiteral("vorschlag_verwerfen"), {{"vorschlag", k}}).ergebnis["isError"].toBool() && !a.uebernimm(k, false, &fehler),
         QStringLiteral("Übernommenes kann der Assistent nicht mehr ändern oder löschen"));
    Videovorlage uebernommen = videovorlagenDer(f.veranstaltung()).last();
    sage(uebernommen.name == QStringLiteral("Rot-Weiß") && uebernommen.stil.balkenVon == QColor(QStringLiteral("#8b0000")), QStringLiteral("übernommene Vorlage lädt wie jede andere"));
    {
        QJsonObject vorherJson = QJsonDocument::fromJson(anfang).object(), nachherJson = nachJson(f.veranstaltung());
        for (const char *feld : {"videovorlagen", "assistentProtokoll"}) {
            vorherJson.remove(QLatin1String(feld));
            nachherJson.remove(QLatin1String(feld));
        }
        sage(vorherJson == nachherJson, QStringLiteral("alles andere Byte für Byte gleich, auch Runden und Ergebnisse"));
        Veranstaltung rund;
        sage(ausJson(nachJson(f.veranstaltung()), rund) && rund.assistentProtokoll == f.veranstaltung().assistentProtokoll, QStringLiteral("Protokoll übersteht Speichern und Laden"));
    }
    d->findChild<QPushButton *>(QStringLiteral("vorschlagRueckgaengig"))->click();
    sage(vorlagen() == 1 && jetzt().stand == Videovorschlag::Stand::Offen && f.veranstaltung().assistentProtokoll.size() == 2, QStringLiteral("Rückgängig entfernt die Vorlage und steht im Protokoll"));
    // Gewählt oder bearbeitet: kein Rückgängig.
    Veranstaltung probe = f.veranstaltung();
    Videovorschlag p = jetzt();
    p.uebernommenAls = uebernimmVideovorschlag(probe, p, &fehler);
    p.stand = Videovorschlag::Stand::Uebernommen;
    probe.videovorlage = p.uebernommenAls.toStdString();
    const bool gewaehltGesperrt = !nimmVideovorschlagZurueck(probe, p, &fehler);
    probe.videovorlage.clear();
    Videovorlage bearbeitet = videovorlagenDer(probe).last();
    bearbeitet.stil.akzent = Qt::green;
    const std::string alterInhalt = probe.videovorlagen.back().inhalt;
    probe.videovorlagen.back().inhalt = vorlageAlsText(bearbeitet).toStdString();
    const bool bearbeitetGesperrt = !nimmVideovorschlagZurueck(probe, p, &fehler);
    probe.videovorlagen.back().inhalt = alterInhalt;
    sage(gewaehltGesperrt && bearbeitetGesperrt && nimmVideovorschlagZurueck(probe, p, &fehler), QStringLiteral("Rückgängig nur, solange niemand die Vorlage gewählt oder bearbeitet hat"));

    // --- Feste Sperre: jedes andere Feld ----------------------------------------------------------
    {
        const Veranstaltung &jetztV = f.veranstaltung();
        const QJsonObject o = nachJson(jetztV);
        int felder = 0, gehalten = 0;
        const std::function<void(const QJsonValue &, const std::function<void(QJsonValue)> &, int)> gehe = [&](const QJsonValue &x, const std::function<void(QJsonValue)> &setze, int tiefe) {
            if (x.isObject()) {
                const QJsonObject q = x.toObject();
                for (auto it = q.constBegin(); it != q.constEnd(); ++it) {
                    if (tiefe == 0 && (it.key() == QLatin1String("videovorlagen") || it.key() == QLatin1String("assistentProtokoll")))
                        continue;
                    gehe(it.value(), [&, key = it.key()](QJsonValue neu) { QJsonObject c = q; c[key] = neu; setze(c); }, tiefe + 1);
                }
            } else if (x.isArray()) {
                const QJsonArray q = x.toArray();
                if (!q.isEmpty()) // je Liste das erste Element: gleiche Bauart
                    gehe(q.at(0), [&](QJsonValue neu) { QJsonArray c = q; c[0] = neu; setze(c); }, tiefe + 1);
            } else {
                setze(x.isBool() ? QJsonValue(!x.toBool()) : x.isDouble() ? QJsonValue(x.toDouble() + 1) : QJsonValue(x.toString() + QLatin1Char('1')));
            }
        };
        gehe(o, [&](const QJsonValue &c) {
            Veranstaltung x;
            if (!ausJson(c.toObject(), x) || nachJson(x) == o) // der Lader nimmt den Wert nicht an oder er bedeutet dasselbe
                return;
            ++felder;
            gehalten += !gesperrteAenderung(jetztV, x, Assistentbereich::Video).isEmpty();
        }, 0);
        Veranstaltung x = jetztV;
        x.videovorlagen.front().name = "anders";
        const bool alte = !gesperrteAenderung(jetztV, x, Assistentbereich::Video).isEmpty();
        x = jetztV;
        x.videovorlagen.clear();
        const bool geloescht = !gesperrteAenderung(jetztV, x, Assistentbereich::Video).isEmpty() && !gesperrteAenderung(jetztV, x, Assistentbereich::Video, "fremd").isEmpty();
        x = jetztV;
        x.assistentProtokoll.clear();
        const bool protokoll = !gesperrteAenderung(jetztV, x, Assistentbereich::Video).isEmpty();
        x = jetztV;
        x.turniere.front().runden.clear();
        const bool rundenweg = !gesperrteAenderung(jetztV, x, Assistentbereich::Video).isEmpty();
        sage(felder > 100 && felder == gehalten && alte && geloescht && protokoll && rundenweg,
             QStringLiteral("Sperre hält %1 von %2 Feldern, dazu vorhandene Vorlagen und das Protokoll").arg(gehalten).arg(felder));
    }

    // --- Editor, Neustart, Umzug ---------------------------------------------------------------------
    sage(a.uebernimm(k, true, &fehler) && f.video() && f.video()->editorOffen(), QStringLiteral("„Übernehmen und im Editor öffnen“ %1").arg(fehler));
    if (auto *e = f.video() ? f.video()->findChild<VideoEditor *>() : nullptr) {
        sage(e->aktuell() && e->aktuell()->name == QStringLiteral("Rot-Weiß") && f.veranstaltung().videovorlage == "alt1", QStringLiteral("der Editor zeigt die neue Vorlage, die Auswahl bleibt"));
        lasseLaufen(300);
        bild(e, "assistent-editor");
        e->reject();
        lasseLaufen(50);
    }
    if (f.video())
        f.video()->close();
    d->close();
    lasseLaufen(50);
    f.speichereJetzt();
    const qsizetype anzahl = a.vorschlaege().alle().size();
    f.schliesseDatei();
    f.setzeVeranstaltung(Veranstaltung{});
    sage(a.vorschlaege().alle().isEmpty(), QStringLiteral("eine andere Veranstaltung sieht die Vorschläge nicht"));
    f.oeffneVeranstaltungsdatei(datei, &fehler);
    sage(a.vorschlaege().alle().size() == anzahl && a.vorschlaege().finde(k) && a.vorschlaege().finde(k)->stand == Videovorschlag::Stand::Uebernommen,
         QStringLiteral("Vorschläge überstehen einen Neustart"));
    {
        Vorschlagspeicher s;
        s.oeffne(datei, QStringLiteral("andere-kennung"));
        sage(s.alle().isEmpty(), QStringLiteral("eine kopierte Veranstaltung übernimmt fremde Vorschläge nicht"));
        Vorschlagspeicher voll;
        voll.oeffne({}, {});
        Videovorschlag x;
        bool ok = true;
        for (int i = 0; i < Vorschlagspeicher::kOffenHoechstens; ++i)
            ok &= voll.legeAn(x, nullptr);
        sage(ok && !voll.legeAn(x, &fehler), QStringLiteral("höchstens zwanzig offene Vorschläge"));
    }

    vorbereitungTest(f, bild, kZeichen, sage);

    // --- Arbeitsplatz „nur Ansicht“ und keine Veranstaltung --------------------------------------------
    {
        Vorschlagspeicher leer;
        Assistentwerkzeuge nur([&f] { return Assistentwerkzeuge::Umgebung{&f.veranstaltung(), true, false}; }, leer), ohne([] { return Assistentwerkzeuge::Umgebung{}; }, leer);
        sage(nur.liste(r).size() == lesend.size() && nur.rufe(r, schreibend.at(0), {{"name", "x"}, {"grundlage", "mitgeliefert"}}).unbekannt, QStringLiteral("nur Ansicht: nur lesen"));
        bool alle = gut(ohne.rufe(r, QStringLiteral("tanzturnier_status"), {})) && gut(ohne.rufe(r, QStringLiteral("video_format"), {}));
        for (const auto &[x, e] : {std::pair{"video_vorlagen_auflisten", QJsonObject{}}, std::pair{"video_vorlage_lesen", QJsonObject{{"vorlage", "mitgeliefert"}}},
                                   std::pair{"video_pruefen", QJsonObject{{"vorlage", "mitgeliefert"}}}, std::pair{"video_vorschau", QJsonObject{{"vorlage", "mitgeliefert"}, {"einblendung", "paar"}}},
                                   std::pair{"video_vorschlag_anlegen", QJsonObject{{"name", "x"}, {"grundlage", "mitgeliefert"}}},
                                   std::pair{"video_vorschlag_aendern", aktionen(QStringLiteral("v1"), {QJsonObject{{"aktion", "stil"}, {"werte", QJsonObject{}}}})},
                                   std::pair{"vorschlag_verwerfen", QJsonObject{{"vorschlag", "v1"}}}})
            alle &= text(ohne.rufe(r, QLatin1String(x), e)).contains(QStringLiteral("keine Veranstaltung offen"));
        sage(alle, QStringLiteral("ohne offene Veranstaltung sagt jedes Werkzeug, was zu tun ist"));
    }
    sage(gut(rufe(QStringLiteral("vorschlag_verwerfen"), {{"vorschlag", k2}})) && !a.vorschlaege().finde(k2), QStringLiteral("Verwerfen löscht einen offenen Vorschlag"));

    // --- Format: Tabelle und Lader sagen dasselbe ----------------------------------------------------------
    {
        QStringList abweichend;
        int grenzen = 0;
        for (const Formatgrenze &g : elementgrenzen())
            for (const double x : {g.von, g.bis}) {
                QJsonObject e = elementNachJson(neuesElement(g.art));
                e[g.schluessel] = x;
                if (g.schluessel == QLatin1String("groesse"))
                    e.remove(QStringLiteral("kleinste"));
                if (g.schluessel == QLatin1String("kleinste"))
                    e["groesse"] = 600;
                const QJsonObject zurueck = elementNachJson(elementAusJson(e));
                ++grenzen;
                // Fehlt der Schlüssel danach, war es die Vorgabe.
                if (zurueck.contains(g.schluessel) && std::abs(zurueck[g.schluessel].toDouble() - x) > 1e-6)
                    abweichend << QStringLiteral("%1 %2 wird %3").arg(g.schluessel).arg(x).arg(zurueck[g.schluessel].toDouble());
            }
        sage(grenzen > 10 && abweichend.isEmpty(), QStringLiteral("%1 Grenzen des Formats übersteht der Lader unverändert %2").arg(grenzen).arg(abweichend.join(QStringLiteral(", "))));
        QStringList streng, befunde;
        for (const Videobild b : vorlagenEinblendungen()) {
            Videovorlage x;
            x.layouts[static_cast<int>(b)] = elementlayout(b);
            for (const QString &s : vorlagenlayoutfehler(x.layouts.value(static_cast<int>(b)), formatkontext(x, b)))
                streng << videobildKennung(b) + QStringLiteral(": ") + s;
            for (const Probebefund &s : pruefeDarstellung(std::make_shared<const Videovorlage>(x), b))
                befunde << videobildKennung(b) + (s.schwer ? QStringLiteral(" MANGEL: ") : QStringLiteral(": ")) + s.text;
        }
        sage(streng.isEmpty(), QStringLiteral("alle mitgelieferten Layouts bestehen die strenge Prüfung %1").arg(streng.mid(0, 12).join(QStringLiteral("\n    "))));
        sage(!std::any_of(befunde.begin(), befunde.end(), [](const QString &s) { return s.contains(QLatin1String("MANGEL")); }),
             QStringLiteral("kein Mangel an mitgelieferten Layouts, %1 Hinweise\n    %2").arg(befunde.size()).arg(befunde.join(QStringLiteral("\n    "))));
    }

    // --- Einrichtung ------------------------------------------------------------------------------------------
    {
        const QString konfig = claude + QStringLiteral("/claude_desktop_config.json"), programm = QStringLiteral("/Programme/Tanz turnier");
        const auto schreibe = [&](const QByteArray &x) { QFile q(konfig); return q.open(QIODevice::WriteOnly) && q.write(x) == x.size(); };
        const auto lies = [](const QString &x) { QFile q(x); return q.open(QIODevice::ReadOnly) ? q.readAll() : QByteArray(); };
        QString kopie;
        const bool neu = einrichtung::claudeDateien() == QStringList{konfig} && einrichtung::trageEin(konfig, programm, &kopie, &fehler) && kopie.isEmpty()
            && einrichtung::eintrag(konfig, programm) == einrichtung::Eintrag::Vorhanden && einrichtung::eintrag(konfig, QStringLiteral("/anderswo")) == einrichtung::Eintrag::AndererOrt;
        const QByteArray fremd = R"({"theme":"dark","mcpServers":{"wetter":{"command":"x","env":{"KEY":"1"}}}})";
        schreibe(fremd);
        const bool dazu = einrichtung::trageEin(konfig, programm, &kopie, &fehler) && lies(kopie) == fremd;
        const QJsonObject o = QJsonDocument::fromJson(lies(konfig)).object();
        const bool bleibt = o["theme"].toString() == QLatin1String("dark") && o["mcpServers"]["wetter"]["env"]["KEY"].toString() == QLatin1String("1")
            && o["mcpServers"]["tanzturnier"]["args"][0].toString() == QLatin1String("--assistent");
        const bool weg = einrichtung::entferne(konfig, &fehler) && QJsonDocument::fromJson(lies(konfig)).object() == QJsonDocument::fromJson(fremd).object()
            && !QFile::exists(konfig + QStringLiteral(".vor-tanzturnier")) && !QFile::exists(konfig + QStringLiteral(".vorher"));
        const QByteArray kaputt = "{ \"mcpServers\": { // Kommentar\n";
        schreibe(kaputt);
        const bool unberuehrt = !einrichtung::trageEin(konfig, programm, &kopie, &fehler) && !einrichtung::entferne(konfig, &fehler) && lies(konfig) == kaputt
            && einrichtung::eintrag(konfig, programm) == einrichtung::Eintrag::Unlesbar;
        sage(neu && dazu && bleibt && weg && unberuehrt, QStringLiteral("Claude Desktop: eintragen, andere Einträge behalten, entfernen, unlesbare Datei nicht anfassen"));
        QFile::remove(konfig);
        sage(einrichtung::claudeCodeBefehl(QStringLiteral("/a b/t")).contains(QLatin1String("-- '/a b/t' --assistent"))
#ifdef Q_OS_WIN
                 || true
#endif
             , QStringLiteral("Befehl für Claude Code"));
    }
    { // ChatGPT: Umgang mit der Datei; was darin geschieht, prüft tst_assistent.
        const QString konfig = chatgpt + QStringLiteral("/config.toml"), programm = QStringLiteral("/Programme/Tanz turnier");
        const auto schreibe = [&](const QByteArray &x) { QFile q(konfig); return q.open(QIODevice::WriteOnly) && q.write(x) == x.size(); };
        const auto lies = [](const QString &x) { QFile q(x); return q.open(QIODevice::ReadOnly) ? q.readAll() : QByteArray(); };
        const auto inhalt = [&] { return QDir(chatgpt).entryList(QDir::Files | QDir::Hidden | QDir::System); };
        const auto ein = [&](QString *kopie = nullptr) { fehler.clear(); return einrichtung::trageEinChatgpt(konfig, programm, kopie, &fehler); };
        const auto aus = [&] { fehler.clear(); return einrichtung::entferneChatgpt(konfig, &fehler); };
        const auto stand = [&] { return einrichtung::chatgptEintrag(konfig, programm); };
        using enum einrichtung::Eintrag;
        QString kopie;
        sage(einrichtung::chatgptDateien().isEmpty() && !ein() && !fehler.isEmpty() && aus() && !QDir(chatgpt).exists(), QStringLiteral("ChatGPT: ohne Ordner nichts anlegen"));
        QDir().mkpath(chatgpt);
        sage(einrichtung::chatgptDateien() == QStringList{konfig} && stand() == Fehlt && ein(&kopie) && kopie.isEmpty() && stand() == Vorhanden
                 && einrichtung::chatgptEintrag(konfig, QStringLiteral("/anderswo")) == AndererOrt && einrichtung::trageEinChatgpt(konfig, QStringLiteral("/anderswo"), &kopie, &fehler)
                 && kopie.isEmpty() && aus() && inhalt().isEmpty(),
             QStringLiteral("ChatGPT: ohne Datei anlegen und wieder löschen"));
        const QByteArray fremd = "# von Hand\r\nmodel = \"x\"\r\n\r\n[mcp_servers.wetter]\r\ncommand = \"w\"\r\nenv = { KEY = \"1\" }";
        schreibe(fremd);
        const auto nurIch = QFileDevice::ReadOwner | QFileDevice::WriteOwner;
        QFile::setPermissions(konfig, nurIch);
        const auto rechte = QFile::permissions(konfig);
        const bool dazu = ein(&kopie) && kopie == konfig + QStringLiteral(".vor-tanzturnier") && lies(kopie) == fremd && QFile::permissions(kopie) == rechte && lies(konfig).startsWith(fremd)
            && stand() == Vorhanden && QFile::permissions(konfig) == rechte;
        const bool nochmal = ein(&kopie) && kopie.isEmpty() && inhalt().size() == 2;
        const bool umzug = einrichtung::trageEinChatgpt(konfig, QStringLiteral("/anderswo"), &kopie, &fehler) && kopie.endsWith(QLatin1String(".vorher")) && lies(konfig + QStringLiteral(".vor-tanzturnier")) == fremd;
        sage(dazu && nochmal && umzug && aus() && lies(konfig) == fremd && inhalt() == QStringList{QStringLiteral("config.toml")},
             QStringLiteral("ChatGPT: eintragen und entfernen lässt die Datei Byte für Byte, wie sie war"));
        schreibe({});
        sage(ein() && aus() && QFile::exists(konfig) && lies(konfig).isEmpty(), QStringLiteral("ChatGPT: eine leere Datei bleibt da"));
        bool unberuehrt = true;
        for (const auto &[b, erwartet] : {std::pair<QByteArray, einrichtung::Eintrag>{"[mcp_servers.x\n", Unlesbar}, {"mcp_servers = { tanzturnier = {} }\n", Fremdform}}) {
            schreibe(b);
            unberuehrt &= stand() == erwartet && !ein() && !fehler.isEmpty() && !aus() && !fehler.isEmpty() && lies(konfig) == b && inhalt().size() == 1;
        }
        sage(unberuehrt, QStringLiteral("ChatGPT: eine unlesbare oder anders geschriebene Datei bleibt unberührt"));
        const QByteArray mit = "[mcp_servers.tanzturnier]\ncommand = 'x'\n";
        schreibe(mit);
        QFile::setPermissions(konfig, QFileDevice::ReadOwner);
        sage(!ein() && fehler.contains(QStringLiteral("schreibgeschützt")) && !aus() && fehler.contains(QStringLiteral("schreibgeschützt")) && lies(konfig) == mit && inhalt().size() == 1,
             QStringLiteral("ChatGPT: eine schreibgeschützte Datei bleibt unberührt"));
        QFile::setPermissions(konfig, nurIch);
        QFile::remove(konfig);
        QDir().mkpath(konfig);
        sage(stand() == Unlesbar && !ein() && !aus() && QDir(konfig).exists(), QStringLiteral("ChatGPT: ein Ordner an Stelle der Datei"));
        QDir().rmdir(konfig);
#ifndef Q_OS_WIN // dort legt QFile::link eine .lnk-Datei an
        const QString echt = ort.filePath(QStringLiteral("echt.toml"));
        QFile::link(echt, konfig);
        const bool insLeere = stand() == Unlesbar && !ein() && !aus() && !QFile::exists(echt);
        QFile(echt).open(QIODevice::WriteOnly | QIODevice::NewOnly);
        const bool leer = ein() && QFileInfo(konfig).isSymLink() && stand() == Vorhanden && aus() && QFileInfo(konfig).isSymLink() && QFile::exists(echt) && lies(echt).isEmpty();
        {
            QFile q(echt);
            q.open(QIODevice::WriteOnly);
            q.write(fremd);
        }
        const bool verknuepft = ein() && QFileInfo(konfig).isSymLink() && lies(echt).startsWith(fremd) && lies(echt).size() > fremd.size() && aus() && QFileInfo(konfig).isSymLink() && lies(echt) == fremd;
        QFile::remove(konfig);
        std::error_code e;
        std::filesystem::create_hard_link(echt.toStdString(), konfig.toStdString(), e);
        const bool fest = !e && !ein() && !fehler.isEmpty() && lies(konfig) == fremd && inhalt().size() == 1;
        sage(insLeere && leer && verknuepft && fest, QStringLiteral("ChatGPT: Verknüpfungen bleiben, das Ziel wird geändert; ins Leere und fest verknüpft wird nichts angefasst"));
        QFile::remove(konfig);
#endif
        // CODEX_HOME und der Ordner in einem erfundenen Benutzerordner.
        const QByteArray heim = qgetenv("HOME"), codex = qgetenv("CODEX_HOME");
        const QString h = ort.filePath(QStringLiteral("heim"));
        QDir().mkpath(h + QStringLiteral("/.codex"));
        QDir().mkpath(h + QStringLiteral("/anders"));
        qunsetenv("TANZTURNIER_ASSISTENT_CHATGPT");
#ifndef Q_OS_WIN // dort kommt der Benutzerordner nicht aus HOME
        qputenv("HOME", h.toLocal8Bit());
        qunsetenv("CODEX_HOME");
        const bool ueblich = einrichtung::chatgptDateien() == QStringList{h + QStringLiteral("/.codex/config.toml")};
        qputenv("CODEX_HOME", (h + QStringLiteral("/anders/")).toLocal8Bit());
        const bool beide = einrichtung::chatgptDateien() == QStringList{h + QStringLiteral("/anders/config.toml"), h + QStringLiteral("/.codex/config.toml")};
        qputenv("CODEX_HOME", (h + QStringLiteral("/.codex")).toLocal8Bit());
        const bool einmal = einrichtung::chatgptDateien().size() == 1;
        qputenv("CODEX_HOME", (h + QStringLiteral("/fehlt")).toLocal8Bit());
        const bool fehlt = einrichtung::chatgptDateien().size() == 1;
        sage(ueblich && beide && einmal && fehlt, QStringLiteral("ChatGPT: Lage der Datei mit und ohne CODEX_HOME"));
        qputenv("HOME", heim);
#endif
        codex.isNull() ? qunsetenv("CODEX_HOME") : qputenv("CODEX_HOME", codex);
        qputenv("TANZTURNIER_ASSISTENT_CHATGPT", chatgpt.toLocal8Bit());
    }
    a.zeigeEinrichtung();
    AssistentDialog *e = a.einrichtung();
    lasseLaufen(50);
    bild(e, "assistent-aus");
    sage(!a.zugang().laeuft(), QStringLiteral("Fenster öffnen schaltet nichts ein"));
    Assistentrechte an;
    an.an = true;
    const auto haken = [e](const char *n) { return e->findChild<QCheckBox *>(QLatin1String(n)); };
    QCheckBox *hilfe = haken("assistentHilfe"), *vorb = haken("assistentVorbereitung"), *video = haken("assistentVideo");
    const bool schonDa = hilfe->isVisible();
    a.setzeRechte(an, false, &fehler);
    lasseLaufen(50);
    bild(e, "assistent-vorgabe");
    sage(!schonDa && hilfe->isVisible() && !hilfe->isChecked() && !vorb->isChecked() && video->isChecked(), QStringLiteral("Dialog zeigt die Aufgaben erst nach dem Einschalten, nur Video angehakt"));
    an.hilfe = Assistentstufe::Lesen;
    sage(a.setzeRechte(an, false, &fehler) && a.zugang().laeuft(), QStringLiteral("einschalten öffnet den Zugang %1").arg(fehler));
    lasseLaufen(50);
    bild(e, "assistent-an");
    {
        QSettings q; // Klicks speichern: danach wie vorher
        q.beginGroup(QStringLiteral("assistent"));
        QMap<QString, QVariant> vorher;
        for (const QString &k : q.childKeys())
            vorher[k] = q.value(k);
        Assistentrechte nurLesen = an;
        nurLesen.video = Assistentstufe::Lesen;
        a.setzeRechte(nurLesen, false);
        vorb->click();
        const bool einzeln = a.rechte().vorbereitung == Assistentstufe::Vorschlagen && a.rechte().video == Assistentstufe::Lesen && a.rechte().hilfe == Assistentstufe::Lesen;
        hilfe->click();
        video->click();
        const bool beide = a.rechte().hilfe == Assistentstufe::Aus && a.rechte().video == Assistentstufe::Vorschlagen;
        nurLesen.speichern();
        const bool alt = Assistentrechte::laden().video == Assistentstufe::Aus;
        q.remove(QString());
        for (auto it = vorher.cbegin(); it != vorher.cend(); ++it)
            q.setValue(it.key(), it.value());
        q.sync();
        sage(einzeln && beide && alt, QStringLiteral("jeder Haken ändert nur sein Recht, altes „nur ansehen“ wird aus"));
        auto *mehr = e->findChild<QToolButton *>(QStringLiteral("assistentMehr"));
        mehr->click();
        lasseLaufen(50);
        bild(e, "assistent-genauer");
        mehr->click();
        a.setzeRechte(an, false);
    }
    einrichtung::trageEin(claude + QStringLiteral("/claude_desktop_config.json"), einrichtung::programmort().pfad, nullptr, &fehler);
    a.setzeRechte(an, false);
    lasseLaufen(50);
    bild(e, "assistent-eingetragen");
    { // Knöpfe für ChatGPT: erst fragen, dann eintragen
        const QString konfig = chatgpt + QStringLiteral("/config.toml");
        auto *verbinden = e->findChild<QPushButton *>(QStringLiteral("assistentVerbindenChatgpt")), *entfernen = e->findChild<QPushButton *>(QStringLiteral("assistentEntfernenChatgpt"));
        auto *text = e->findChild<QLabel *>(QStringLiteral("assistentChatgptText"));
        QString frage;
        const auto druecke = [&](bool ja) {
            frage.clear();
            QTimer::singleShot(100, e, [&frage, ja] {
                auto *b = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
                if (!b)
                    return;
                frage = b->text() + b->informativeText();
                for (QAbstractButton *k : b->buttons())
                    if ((b->buttonRole(k) == QMessageBox::RejectRole) != ja)
                        return k->click();
            });
            verbinden->click();
            lasseLaufen(150);
        };
        const bool bereit = verbinden->isEnabled() && !entfernen->isVisible() && text->text().contains(QLatin1String("Browser"));
        druecke(false);
        const bool gefragt = frage.contains(QLatin1String("Browser")) && frage.contains(QLatin1String("ganz")) && frage.contains(QDir::toNativeSeparators(konfig)) && !QFile::exists(konfig);
        druecke(true);
        const bool drin = einrichtung::chatgptEintrag(konfig, einrichtung::programmort().pfad) == einrichtung::Eintrag::Vorhanden && !verbinden->isEnabled() && entfernen->isVisible();
        lasseLaufen(50);
        bild(e, "assistent-chatgpt");
        entfernen->click();
        sage(bereit && gefragt && drin && !QFile::exists(konfig) && verbinden->isEnabled() && !entfernen->isVisible(), QStringLiteral("Knöpfe für ChatGPT: fragen, eintragen, entfernen %1").arg(frage));
        QFile q(konfig);
        q.open(QIODevice::WriteOnly);
        q.write("mcp_servers = {}\n");
        q.close();
        a.setzeRechte(an, false);
        lasseLaufen(50);
        bild(e, "assistent-chatgpt-fremd");
        sage(!verbinden->isEnabled() && !entfernen->isVisible() && text->text().contains(QLatin1String("Add server")), QStringLiteral("ChatGPT: anders geschriebene Datei sagt, was zu tun ist"));
        QFile::remove(konfig);
        a.setzeRechte(an, false);
        lasseLaufen(50);
    }

    // --- Verbindung über den echten Sockel: Rückfrage, Freigabe, Abbruch ------------------------------------
    {
        QLocalSocket s;
        QByteArray puffer;
        QList<QJsonObject> da;
        QObject::connect(&s, &QLocalSocket::readyRead, &s, [&] {
            puffer += s.readAll();
            for (qsizetype i; (i = puffer.indexOf('\n')) >= 0; puffer.remove(0, i + 1))
                da << QJsonDocument::fromJson(puffer.left(i)).object();
        });
        // Auf einem ausgelasteten Rechner kommt die Antwort später oder gar nicht: abwarten und dann Fehler melden statt abstürzen.
        const auto letzte = [&da] { return da.isEmpty() ? QJsonObject() : da.last(); };
        const auto warteAuf = [](const std::function<bool()> &fertig) {
            for (int i = 0; i < 100 && !fertig(); ++i)
                lasseLaufen(50);
        };
        const auto sende = [&s](const QJsonObject &o) { s.write(QJsonDocument(o).toJson(QJsonDocument::Compact) + '\n'); };
        const auto frage = [&f]() -> QMessageBox * { // die beantwortete wird erst nach dem Test gelöscht
            for (QMessageBox *b : f.findChildren<QMessageBox *>(QStringLiteral("assistentfrage")))
                if (b->isVisible())
                    return b;
            return nullptr;
        };
        s.connectToServer(assistent::sockelname());
        lasseLaufen(100);
        sende({{"m", "hallo"}, {"protokoll", assistent::kZwischenprotokoll}, {"client", "Claude <b>x</b>\u202E"}});
        sende({{"m", "aufruf"}, {"id", "1"}, {"name", "video_vorlagen_auflisten"}, {"eingabe", QJsonObject{}}});
        lasseLaufen(200);
        warteAuf([&] { return !da.isEmpty() && frage(); });
        const bool vorher = !da.isEmpty() && da.first()["zustand"].toString() == QLatin1String("wartet") && da.first()["werkzeuge"].toArray().isEmpty()
            && std::none_of(da.begin(), da.end(), [](const QJsonObject &o) { return o.contains(QLatin1String("ergebnis")) && !o["ergebnis"]["isError"].toBool(); });
        sage(frage() && !frage()->isModal() && vorher, QStringLiteral("neue Verbindung fragt nach und bekommt vorher nichts"));
        if (frage()) {
            bild(frage(), "assistent-frage");
            frage()->findChild<QPushButton *>(QStringLiteral("assistentZulassen"))->click();
        }
        lasseLaufen(100);
        warteAuf([&] { return letzte()["zustand"].toString() == QLatin1String("verbunden"); });
        sage(letzte()["zustand"].toString() == QLatin1String("verbunden") && letzte()["werkzeuge"].toArray().size() == 13 && a.zugang().verbundene() == QStringList{QStringLiteral("Claude bx/b")},
             QStringLiteral("zugelassen: dreizehn Werkzeuge"));
        auto *status = f.findChild<QPushButton *>(QStringLiteral("assistentstatus"));
        sage(status && !status->isHidden() && status->text().contains(QStringLiteral("verbunden")), QStringLiteral("Statuszeile zeigt die Verbindung"));
        bild(e, "assistent-verbunden");
        bild(&f, "assistent-hauptfenster");
        Assistentrechte weniger = an;
        weniger.video = Assistentstufe::Lesen;
        a.setzeRechte(weniger, false);
        lasseLaufen(50);
        warteAuf([&] { return letzte()["werkzeuge"].toArray().size() == 10; });
        sage(letzte()["werkzeuge"].toArray().size() == 10, QStringLiteral("weniger Rechte wirken sofort"));
        a.setzeRechte(an, false);
        // Abbruch mitten im Aufruf: Ein fertiger Vorschlag bleibt, sonst geschieht nichts.
        const qsizetype vorschlaege = a.vorschlaege().alle().size();
        sende({{"m", "aufruf"}, {"id", "2"}, {"name", "video_vorschlag_anlegen"}, {"eingabe", QJsonObject{{"name", "Abbruch"}, {"grundlage", "mitgeliefert"}}}});
        sende({{"m", "aufruf"}, {"id", "3"}, {"name", "video_pruefen"}, {"eingabe", QJsonObject{{"vorlage", "mitgeliefert"}}}});
        sende({{"m", "aufruf"}, {"id", "4"}, {"name", "diagnose_verbindung"}, {"eingabe", QJsonObject{}}}); // antwortet erst nach dem Abbruch
        s.flush();
        s.disconnectFromServer();
        lasseLaufen(300);
        const auto &alle = a.vorschlaege().alle();
        sage(a.zugang().verbundene().isEmpty() && status->text().indexOf(QStringLiteral("verbunden")) < 0
                 && (alle.size() == vorschlaege || alle.last().vorlage.layouts.isEmpty()),
             QStringLiteral("Verbindungsabbruch: Anzeige aus, kein halber Vorschlag"));
        da.clear();
        s.connectToServer(assistent::sockelname());
        lasseLaufen(100);
        sende({{"m", "hallo"}, {"protokoll", assistent::kZwischenprotokoll}, {"client", "Zweites"}});
        lasseLaufen(100);
        if (frage())
            frage()->reject();
        lasseLaufen(100);
        sage(!da.isEmpty() && da.last()["zustand"].toString() == QLatin1String("abgelehnt") && a.zugang().gesperrt(), QStringLiteral("Esc lehnt ab, weitere Rückfragen kommen nicht"));
        bild(e, "assistent-abgelehnt");
    }
    a.setzeRechte({}, false);
    sage(!a.zugang().laeuft(), QStringLiteral("ausschalten schließt ihn"));
    e->close();
    f.schliesseDatei();
    f.setzeVeranstaltung(Veranstaltung{});
    qunsetenv("TANZTURNIER_ASSISTENT_ORT");
    qunsetenv("TANZTURNIER_ASSISTENT_CLAUDE");
    qunsetenv("TANZTURNIER_ASSISTENT_CHATGPT");
}

// `--assistent-pruefstand ORDNER`: das Programm ohne Bildschirm mit der Demo-Veranstaltung, der
// Zugang offen und jede Verbindung zugelassen. Nur mit eigenem Treffpunkt, nie am echten.
int assistentPruefstand(Hauptfenster &f, const QString &ordner)
{
    // Der echte Treffpunkt ließe jedes KI-Programm dieses Rechners ohne Rückfrage herein.
    if (qEnvironmentVariableIsEmpty("TANZTURNIER_ASSISTENT_ORT")
        || QDir(assistent::ordner()).canonicalPath() == QDir(assistent::standardordner()).canonicalPath()) {
        qWarning("TANZTURNIER_ASSISTENT_ORT fehlt oder zeigt auf den echten Ordner");
        return 2;
    }
    QString fehler;
    const QString datei = QDir(ordner).filePath(QStringLiteral("pruefstand.json"));
    if (!QFile::exists(datei) && !speichere(demoVeranstaltung(), datei, &fehler)) {
        qWarning("%s", qPrintable(fehler));
        return 2;
    }
    if (!f.oeffneVeranstaltungsdatei(datei, &fehler)) {
        qWarning("%s", qPrintable(fehler));
        return 2;
    }
    AssistentAnbindung &a = *f.assistent();
    if (!qEnvironmentVariableIsSet("TANZTURNIER_ASSISTENT_FRAGEN"))
        QObject::connect(&a.zugang(), &assistent::Zugang::geaendert, &a, [&a] {
            QTimer::singleShot(0, &a, [&a] {
                for (const auto &x : a.zugang().anfragen())
                    a.zugang().lasseZu(x.nr);
            });
        });
    Assistentrechte r;
    r.an = true;
    r.hilfe = Assistentstufe::Lesen;
    r.vorbereitung = Assistentstufe::Vorschlagen;
    if (!a.setzeRechte(r, false, &fehler)) {
        qWarning("%s", qPrintable(fehler));
        return 2;
    }
    qInfo("bereit");
    return QApplication::exec();
}

} // namespace tz
