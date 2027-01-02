// Die Lagen des Prüfstands (videolagen.h): Was jede an der Beispielveranstaltung ändert, steht in
// tests/daten/videolagen.txt. Nach einer gewollten Änderung neu schreiben mit TANZTURNIER_VIDEOLAGEN_NEU=1.
#include "videolagen.h"

#include "daten/regelwerkdatei.h"
#include "daten/speicher.h"
#include "demodaten.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMap>
#include <QSet>
#include <QtTest>

#include <algorithm>

using namespace tz;

namespace {

const QDateTime kJetzt(QDate(2027, 3, 13), QTime(12, 0));

// Jeder Wert der Datei unter seinem Pfad; Listen aus einfachen Werten bleiben in einer Zeile.
void sammle(const QJsonValue &w, const QString &pfad, QMap<QString, QString> *aus)
{
    if (w.isObject()) {
        const QJsonObject o = w.toObject();
        for (auto it = o.begin(); it != o.end(); ++it)
            sammle(it.value(), pfad + QLatin1Char('/') + it.key(), aus);
        return;
    }
    const QJsonArray a = w.toArray();
    if (std::any_of(a.begin(), a.end(), [](const QJsonValue &x) { return x.isObject() || (x.isArray() && !x.toArray().isEmpty() && x.toArray().first().isArray()); })) {
        for (qsizetype i = 0; i < a.size(); ++i)
            sammle(a.at(i), pfad + QStringLiteral("/%1").arg(i, 2, 10, QLatin1Char('0')), aus);
        return;
    }
    const QByteArray text = QJsonDocument(QJsonArray{w}).toJson(QJsonDocument::Compact);
    aus->insert(pfad, QString::fromUtf8(text.mid(1, text.size() - 2)));
}

QMap<QString, QString> werte(const Veranstaltung &v)
{
    QMap<QString, QString> aus;
    sammle(nachJson(v), QString(), &aus);
    // Die mitgespeicherten Regelwerke ändern sich unabhängig von den Lagen.
    aus.removeIf([](const auto &x) { return x.key().startsWith(QLatin1String("/regelwerk/"))
                           && (x.key().contains(QLatin1String("Inhalt")) || x.key().contains(QLatin1String("Pruefsumme"))); });
    return aus;
}

QStringList unterschied(const QMap<QString, QString> &alt, const QMap<QString, QString> &neu)
{
    QStringList aus;
    for (auto it = neu.begin(); it != neu.end(); ++it)
        if (!alt.contains(it.key()) || alt.value(it.key()) != it.value())
            aus << it.key() + QStringLiteral(" = ") + it.value();
    for (auto it = alt.begin(); it != alt.end(); ++it)
        if (!neu.contains(it.key()))
            aus << it.key() + QStringLiteral(" entfällt");
    return aus;
}

// Lagen nacheinander, wie in den Szenarien unter tests/behave/features.
const QList<QStringList> &folgen()
{
    static const QList<QStringList> l = {
        {"letzter Tanz offen", "Wertung nachgetragen"},
        {"eine Wertung fehlt"},
        {"nur Vorrunde"},
        {"nur Vorrunde, Schnitt vorbelegt"},
        {"nur Hoffnungsrunde angelegt"},
        {"Runde nach der Hoffnungsrunde angelegt"},
        {"Platz 1 geteilt", "Platz 1 geteilt"},
        {"Stichrunde offen", "Stichrunde gewertet"},
        {"Disqualifikation in der Endrunde"},
        {"Ergebnis korrigiert"},
        {"Vereinsname korrigiert"},
        {"Startnummern getauscht"},
        {"Vorrunde neu ausgelost"},
        {"Kleines Finale"},
        {"zehn Tänze"},
        {"lange Namen"},
        {"sehr lange Namen", "eigene Kurznamen"},
        {"WDSF-Turnier"},
        {"DTV-Turnier mit Landesverbänden"},
        {"unbekannte Nation"},
        {"3 von 5 Paaren weiter"},
        {"Vorrunde in zwei Gruppen"},
        {"alle Rollen besetzt"},
        {"Turnier läuft in der Vorrunde"},
        {"Turnier läuft in der Endrunde"},
        {"Ablauf: Check-in"},
        {"Ablauf: Vorrunde wird gewertet"},
        {"Ablauf: zurück an der Vorrunde"},
        {"Ablauf: Qualifikation der Vorrunde"},
        {"Ablauf: Endrunde angelegt"},
        {"Ablauf: Endrunde wird gewertet", "Ablauf: Endrunde ausgewertet", "Ablauf: Turnier abgeschlossen", "Ablauf: wieder geöffnet"},
        {"Ablauf: vor einer Stunde abgeschlossen", "Ablauf: nach Korrektur neu abgeschlossen"},
        {"Ablauf: Turnier abgeschlossen", "Ablauf: nächstes Turnier wird gewertet"},
        {"Ablauf: gibt es nicht"},
        {"Zeitplan im Entwurf", "Zeitplan veröffentlicht"},
        {"absolute Wertung", "absolute Wertung vollständig", "Punkte korrigiert"},
        {"absolute Wertung über zehn Tänze"},
        {"AJS 24"},
        {"Formation Vorrunde", "Formation Finals", "Formation Großes Finale begonnen"},
        {"Formation Vorrunde", "Formation Finals", "Formation Kleines Finale gewertet", "Formation gewertet", "Formation lange Namen", "eigene Kurznamen"},
        {"Formation Vorrunde", "Formation mit Musik und Trainer"},
        {"Formation Vorrunde", "Formation mit Musik und Trainer, langer Text"},
        {"WDSF-Formation", "WDSF-Formation gewertet", "WDSF-Formation lange Namen"},
        {"gibt es nicht"},
    };
    return l;
}

} // namespace

class TestVideolagen : public QObject
{
    Q_OBJECT
private slots:
    void initTestCase() { QVERIFY(meldeMitgelieferteRegelwerkeAn(nullptr, QStringLiteral(TZ_REGELWERK_ORDNER)) > 0); }

    void solldatei()
    {
        QStringList zeilen{QStringLiteral("## Ausgang")};
        zeilen << unterschied({}, werte(druckDemo())) << QString() << QStringLiteral("## Ausgang ohne Auslosung und Panel")
               << unterschied(werte(druckDemo()), werte(demoVeranstaltung())) << QString();
        QSet<QString> bekannt;
        for (const QStringList &folge : folgen()) {
            Veranstaltung v = druckDemo();
            QMap<QString, QString> vorher = werte(v);
            QString titel;
            for (const QString &name : folge) {
                titel += (titel.isEmpty() ? QString() : QStringLiteral(" → ")) + name;
                QString grund;
                const bool ok = stelleVideolage(v, name, kJetzt, &grund);
                const QMap<QString, QString> jetzt = werte(v);
                if (!bekannt.contains(titel)) {
                    bekannt.insert(titel);
                    zeilen << QStringLiteral("## ") + titel << (ok ? QStringList() : QStringList{QStringLiteral("abgelehnt: ") + grund})
                           << unterschied(vorher, jetzt) << QString();
                }
                vorher = jetzt;
            }
        }
        vergleiche(zeilen.join(u'\n').toUtf8());
    }

private:
    static void vergleiche(const QByteArray &ist)
    {
        QFile datei(QStringLiteral(TZ_TESTDATEN "/videolagen.txt"));
        if (qEnvironmentVariableIsSet("TANZTURNIER_VIDEOLAGEN_NEU")) {
            QVERIFY(datei.open(QIODevice::WriteOnly));
            datei.write(ist);
            return;
        }
        QVERIFY2(datei.open(QIODevice::ReadOnly), "tests/daten/videolagen.txt fehlt");
        const QList<QByteArray> a = datei.readAll().replace("\r\n", "\n").split('\n'), b = ist.split('\n');
        QByteArray lage;
        for (qsizetype i = 0; i < std::max(a.size(), b.size()); ++i) {
            if (i < a.size() && i < b.size() && a[i] == b[i]) {
                if (a[i].startsWith("## "))
                    lage = a[i];
                continue;
            }
            QFAIL(qPrintable(QStringLiteral("Zeile %1, %2\n  Soll: %3\n  Ist:  %4").arg(i + 1)
                                 .arg(QString::fromUtf8(lage), QString::fromUtf8(a.value(i)), QString::fromUtf8(b.value(i)))));
        }
    }
};

QTEST_GUILESS_MAIN(TestVideolagen)
#include "tst_videolagen.moc"
