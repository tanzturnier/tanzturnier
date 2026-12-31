#include "zertifizierungspruefstand.h"

#include "ablaufseite.h"
#include "ajsdialog.h"
#include "aufstellungsdialog.h"
#include "chairfreigabe.h"
#include "checkin.h"
#include "digiseite.h"
#include "druckoptionen.h"
#include "entscheidungsdialog.h"
#include "esvausfaelle.h"
#include "esvlizenzen.h"
#include "esvranglistendialog.h"
#include "esvveranstaltung.h"
#include "esvzugang.h"
#include "exportdialoge.h"
#include "feeddialog.h"
#include "hauptfenster.h"
#include "netzbetrieb.h"
#include "netzdialoge.h"
#include "pruefliste.h"
#include "ordner.h"
#include "pruefungsfenster.h"
#include "runden.h"
#include "seiten.h"
#include "sprache.h"
#include "stammseiten.h"
#include "turnierfenster.h"
#include "vorschau.h"
#include "wdsfdialog.h"
#include "wdsfhochladen.h"
#include "wdsfoffiziellehochladen.h"
#include "wdsfrangliste.h"
#include "wdsfveranstaltung.h"

#include "daten/chairkennwort.h"
#include "daten/sicherung.h"
#include "daten/speicher.h"
#include "daten/wdsfpruefsumme.h"
#include "druck/druck.h"
#include "esv/esv.h"
#include "esv/esvbestand.h"
#include "esv/esvimport.h"
#include "html/htmlexport.h"
#include "kern/ablauf.h"
#include "kern/aufstellung.h"
#include "kern/auswertung.h"
#include "kern/kombiniert.h"
#include "kern/regelfassung.h"
#include "kern/stammdaten.h"
#include "kern/startbuch.h"
#include "kern/stichrunde.h"
#include "netz/ankuendigung.h"
#include "server/webserver.h"
#include "upload/zugangsdaten.h"
#include "wdsf/wdsfupload.h"

#include <QAbstractButton>
#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QHeaderView>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QRadioButton>
#include <QRandomGenerator>
#include <QSettings>
#include <QTableWidget>
#include <QTemporaryDir>
#include <QScopeGuard>
#include <QTimer>
#include <QTreeWidget>
#include <QUuid>

#include <functional>
#include <iostream>
#include <map>
#include <memory>
#include <stdexcept>
#include <string>
#include <thread>

namespace tz {

namespace {

QString q(const std::string &s) { return QString::fromStdString(s); }

QJsonArray liste(const QStringList &l) { return QJsonArray::fromStringList(l); }

template <class T> QJsonArray zahlen(const T &l)
{
    QJsonArray a;
    for (const auto &x : l)
        a << static_cast<int>(x);
    return a;
}


std::vector<std::string> folge(const QJsonValue &w)
{
    std::vector<std::string> a;
    for (const QJsonValue &x : w.toArray())
        a.push_back(x.toString().toStdString());
    return a;
}

struct Ablehnung : std::runtime_error {
    explicit Ablehnung(const QString &t) : std::runtime_error(t.toStdString()) {}
};

bool warte(const std::function<bool()> &fertig, int ms = 15000)
{
    QElapsedTimer uhr;
    uhr.start();
    while (!fertig() && uhr.elapsed() < ms)
        QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
    return fertig();
}

// Ein Druckstück als Daten: was auf dem Papier steht, ohne PDF zu lesen.
QJsonObject json(const Dokument &d)
{
    const auto paare = [](const QList<QPair<QString, QString>> &l) {
        QJsonArray a;
        for (const auto &p : l)
            a << QJsonArray{p.first, p.second};
        return a;
    };
    const auto tabelle = [](const QList<QStringList> &l) {
        QJsonArray a;
        for (const QStringList &z : l)
            a << liste(z);
        return a;
    };
    QJsonArray abschnitte, zettel;
    for (const Abschnitt &a : d.abschnitte) {
        QStringList spalten;
        for (const Spalte &s : a.spalten)
            spalten << s.titel;
        QList<QStringList> zeilen;
        for (const Zeile &z : a.zeilen)
            zeilen << z.zellen;
        abschnitte << QJsonObject{{"ueberschrift", a.ueberschrift}, {"kopfzeilen", liste(a.kopfzeilen)}, {"spalten", liste(spalten)},
                                  {"zeilen", tabelle(zeilen)}, {"hinweise", liste(a.hinweise)}, {"unterschriften", liste(a.unterschriften)},
                                  {"unterschriebeneStriche", static_cast<int>(a.unterschriftStriche.size())}, {"neueSeite", a.neueSeite}};
    }
    for (const WrZettel &z : d.zettel)
        zettel << QJsonObject{{"kennzeile", z.kennzeile}, {"runde", z.runde}, {"nummern", liste(z.nummern)}, {"taenze", liste(z.taenze)},
                              {"kuerzel", z.kuerzel}, {"name", z.name}, {"vorgabe", z.vorgabe},
                              {"eintraege", tabelle(z.eintraege)}, {"summenzeile", z.summenzeile}, {"summen", liste(z.summen)}, {"hinweis", z.hinweis}};
    return {{"liste", d.liste}, {"titel", d.titel}, {"turnier", d.turnier}, {"runde", d.runde}, {"druckfehler", d.fehler},
            {"angaben", paare(d.angabenLinks + d.angabenRechts)}, {"abschnitte", abschnitte}, {"zettel", zettel}, {"zettelJeBlatt", d.zettelJeBlatt}};
}

// Drückt den Knopf oder wählt den Menüpunkt; `fuelle` bedient den Dialog und sagt, ob er übernommen wird.
template <typename Ausloeser>
bool mitDialog(Ausloeser *was, const std::function<bool(QDialog &)> &fuelle)
{
    const auto sonst = druckoptionenAbfangen();
    const auto zurueck = qScopeGuard([&] { druckoptionenAbfangen() = sonst; });
    bool ja = false;
    druckoptionenAbfangen() = [&](QDialog &d) { return ja = fuelle(d); };
    if constexpr (std::is_same_v<Ausloeser, QAction>)
        was->trigger();
    else
        was->click();
    return ja;
}

class Zertifizierungspruefstand : public QObject {
public:
    Zertifizierungspruefstand()
    {
        setzeGeheimspeicher(std::make_unique<SitzungsGeheimspeicher>());
        QDir().mkpath(m_ordner.filePath(QStringLiteral("veranstaltungen")));
        setzeEsvBestandDatei(m_ordner.filePath(QStringLiteral("bestand.tze")));
        const auto frage = [this](const QString &titel, const QString &text) { return antworte(titel, text); };
        exportErsatz().rueckfrage = frage;
        // Echte Lizenzprüfung, nur mit einem Geheimnis, das es allein in diesem Lauf gibt: Der Bau braucht dafür keins.
        QRandomGenerator::system()->generate(m_geheimnis.begin(), m_geheimnis.end());
        exportErsatz().lizenz = [this](const QDate &tag) { return pruefeLizenz(kLizenzinhaber, m_schluessel, {geheimnis()}, tag); };
        exportErsatz().lizenzwahl = [this](const QString &t) {
            merke(QStringLiteral("Programmlizenz fehlt"), t);
            return Lizenzwahl::Abbrechen;
        };
        leitungslizenzErsatz() = [this](const QString &t) { merke(QStringLiteral("Lizenz"), t); };
        chairKennwortErsatz() = [this](const QString &t) {
            merke(QStringLiteral("Kennwort"), t);
            return m_kennwoerter.isEmpty() ? QString() : m_kennwoerter.takeFirst();
        };
        druckoptionenAbfangen() = [this](QDialog &d) {
            // Absolute Wertung: Aus dem Ergebnis der Runde entsteht die nächste mit der vorgeschlagenen Zahl der Paare.
            if (antworte(QStringLiteral("Dialog"), d.windowTitle()) && qobject_cast<AjsRundenDialog *>(&d))
                for (auto *k : d.findChildren<QPushButton *>())
                    if (k->text().startsWith(QStringLiteral("Folgerunde anlegen")) && k->isEnabled()) {
                        k->click();
                        return true;
                    }
            return false;
        };
        qApp->installEventFilter(this);
        m_fenster.show();
        m_fenster.setzeVeranstaltungsordner(m_ordner.filePath(QStringLiteral("veranstaltungen")), false);
        befehle();
    }

    QJsonObject fuehreAus(const QJsonObject &o)
    {
        const QString name = o["befehl"].toString();
        const auto b = m_befehle.find(name);
        if (b == m_befehle.end())
            return {{"fehler", QStringLiteral("unbekannter Befehl „%1“").arg(name)}};
        m_fragen = {};
        try {
            QJsonObject aus = b->second(o);
            QCoreApplication::processEvents();
            aus["fragen"] = m_fragen;
            return aus;
        } catch (const Ablehnung &e) {
            return {{"fehler", QString::fromStdString(e.what())}, {"fragen", m_fragen}};
        }
    }

protected:
    // Kein Meldungsfenster hält den Prüfstand an: Text merken, dann wie angesagt antworten.
    bool eventFilter(QObject *ziel, QEvent *e) override
    {
        if (e->type() == QEvent::Show)
            if (auto *box = qobject_cast<QMessageBox *>(ziel); box && !box->property("gesehen").toBool()) {
                box->setProperty("gesehen", true);
                QTimer::singleShot(0, box, [this, box] {
                    const bool ja = antworte(box->windowTitle(), box->text() + QLatin1Char(' ') + box->informativeText());
                    QAbstractButton *knopf = nullptr;
                    for (QAbstractButton *k : box->buttons()) {
                        const auto rolle = box->buttonRole(k);
                        const bool zustimmend = rolle == QMessageBox::YesRole || rolle == QMessageBox::AcceptRole || rolle == QMessageBox::DestructiveRole;
                        if (zustimmend == ja)
                            knopf = k;
                    }
                    knopf ? knopf->click() : box->reject();
                });
            }
        // Alle anderen Fragen: wie Eingabetaste, sonst Abbrechen. Kein Dialog darf den Prüfstand anhalten.
        if (auto *d = qobject_cast<QDialog *>(ziel); d && e->type() == QEvent::Show && !m_fuelltSelbst && !qobject_cast<QMessageBox *>(ziel) && !d->property("gesehen").toBool()) {
            d->setProperty("gesehen", true);
            QTimer::singleShot(0, d, [this, d] {
                if (!d->isModal())
                    return;
                if (auto *a = qobject_cast<EsvAusfallDialog *>(d)) {
                    merke(QStringLiteral("Dialog"), d->windowTitle());
                    a->sendeKnopf()->click();
                    warte([&] { return !a->laeuft(); });
                    return a->reject();
                }
                if (auto *f = qobject_cast<FeedDialog *>(d)) {
                    for (const FeedZugang z : {FeedZugang::Oeffentlich, FeedZugang::Regie}) {
                        const QString o = m_feedEingabe[feedZugangName(z)].toString();
                        f->setzeEingaben(z, !o.isEmpty(), o.isEmpty() ? QDir::toNativeSeparators(ladeFeedEinstellung(v(), z).ordner) : o);
                    }
                    f->accept();
                    m_feedAngenommen = !f->isVisible();
                    if (!m_feedAngenommen) {
                        merke(QStringLiteral("Dialog"), f->meldung()->text());
                        f->reject();
                    }
                    return;
                }
                const bool ja = antworte(QStringLiteral("Dialog"), d->windowTitle());
                auto *knoepfe = d->findChild<QDialogButtonBox *>();
                QPushButton *ok = knoepfe ? knoepfe->button(QDialogButtonBox::Ok) : nullptr;
                ja && ok && ok->isEnabled() ? ok->click() : d->reject();
            });
        }
        return QObject::eventFilter(ziel, e);
    }

private:
    using Befehl = std::function<QJsonObject(const QJsonObject &)>;

    void merke(const QString &titel, const QString &text) { m_fragen << QString(titel + QStringLiteral(": ") + text); }
    bool antworte(const QString &titel, const QString &text)
    {
        merke(titel, text);
        return m_antworten.isEmpty() ? m_vorgabe : m_antworten.takeFirst().toBool();
    }
    static void verlange(bool ok, const QString &sonst)
    {
        if (!ok)
            throw Ablehnung(sonst);
    }

    Veranstaltung &v() { return m_fenster.bearbeitbareVeranstaltung(); }
    int index(const QJsonObject &o)
    {
        const int i = o["turnier"].toInt();
        verlange(i >= 0 && i < static_cast<int>(v().turniere.size()), QStringLiteral("kein Turnier %1").arg(i));
        return i;
    }
    Turnier &turnier(const QJsonObject &o) { return v().turniere[static_cast<std::size_t>(index(o))]; }
    int runde(const QJsonObject &o)
    {
        const int r = o["runde"].toInt();
        verlange(r >= 0 && r < static_cast<int>(turnier(o).runden.size()), QStringLiteral("keine Runde %1").arg(r));
        return r;
    }

    TurnierFenster &fenster(const QJsonObject &o)
    {
        TurnierFenster *f = m_fenster.oeffneTurnierfenster(index(o));
        verlange(f, QStringLiteral("Turnierfenster öffnet nicht"));
        if (m_fenster.nurAnsicht()) { // Arbeitsplatz: erst mit der Sperre vom Hauptrechner
            Netzbetrieb *b = m_fenster.netz()->betrieb();
            verlange(warte([&] { return b->haeltSperre(f->turnierId()); }, 10000), sperrhinweis(f));
        }
        AblaufSeite *a = f->ablauf();
        a->setzeRueckfrage([this](const QString &t, const QString &x) { return antworte(t, x); });
        a->setzeMeldung([this](const QString &t, const QString &x) { merke(t, x); });
        a->setzeTexteingabe([this](const QString &t, const QString &x) {
            merke(t, x);
            return m_eingaben.isEmpty() ? QStringLiteral("Prüfstand") : m_eingaben.takeFirst();
        });
        f->runden()->setzeRueckfrage([this](const QString &t, const QString &x) { return antworte(t, x); });
        return *f;
    }
    static QString sperrhinweis(const TurnierFenster *f)
    {
        const auto *h = f->findChild<QLabel *>(QStringLiteral("sperrhinweis"));
        return h && h->isVisibleTo(f) ? h->text() : QString();
    }
    QJsonObject ablaufstand(const QJsonObject &o, bool ok)
    {
        const Turnier &t = turnier(o);
        AblaufSeite *a = fenster(o).ablauf();
        QStringList unterlagen, wahl;
        for (const auto &u : a->unterlagen())
            unterlagen << u.name;
        for (int i = 0; i < a->eingabeart()->count(); ++i)
            wahl << a->eingabeart()->itemText(i);
        QJsonArray vermerke;
        for (const auto &x : t.ablauf.vermerke)
            vermerke << QJsonObject{{"art", q(x.art)}, {"text", q(x.text)}};
        return {{"ok", ok}, {"schritt", QString::fromUtf8(schrittName(t.ablauf.schritt))}, {"runde", t.ablauf.runde},
                {"gesperrt", a->statusZeile()->toolTip()}, {"hinweise", a->hinweise()->text()}, {"warnung", a->startwarnung()->text()},
                {"unterlagen", liste(unterlagen)}, {"eingabearten", liste(wahl)}, {"vermerke", vermerke},
                {"stornoKnopf", a->stornoKnopf()->isVisibleTo(a)}};
    }

    void setzeVeranstaltung(const Veranstaltung &neu)
    {
        m_fenster.schliesseTurnierfenster();
        m_fenster.schliesseDatei();
        sperreChairFreigaben();
        m_fenster.setzeVeranstaltung(neu);
    }

    void befehle()
    {
        befehleGrund();
        befehleAblauf();
        befehleEsv();
        befehleWdsf();
        befehleDigi();
        befehleGrossturnier();
    }

    void befehleGrund()
    {
        m_befehle["stand"] = [this](const QJsonObject &) { return QJsonObject{{"veranstaltung", nachJson(v())}}; };
        m_befehle["laden"] = [this](const QJsonObject &o) {
            Veranstaltung neu;
            QString fehler;
            verlange(ausJson(o["veranstaltung"].toObject(), neu, &fehler), fehler);
            setzeVeranstaltung(neu);
            return QJsonObject{};
        };
        // Vorab: „antworten“ auf die nächsten Rückfragen (danach gilt „vorgabe“), „eingaben“ und „kennwoerter“ für die nächsten Eingaben.
        m_befehle["antworten"] = [this](const QJsonObject &o) {
            m_antworten = o["antworten"].toArray().toVariantList();
            m_vorgabe = o["vorgabe"].toBool();
            m_eingaben = o["eingaben"].toVariant().toStringList();
            m_kennwoerter = o["kennwoerter"].toVariant().toStringList();
            return QJsonObject{};
        };
        // „Veranstaltung prüfen“ öffnen und lesen; „klick“ klickt den ersten Befund an, der diesen Text enthält.
        m_befehle["pruefung"] = [this](const QJsonObject &o) {
            Pruefungsfenster *p = m_fenster.zeigePruefung();
            verlange(p, QStringLiteral("keine Veranstaltung geöffnet"));
            QJsonArray befunde, umfang;
            QTreeWidgetItem *ziel = nullptr;
            for (int i = 0; i < p->befunde()->topLevelItemCount(); ++i) {
                QTreeWidgetItem *gruppe = p->befunde()->topLevelItem(i);
                for (int k = 0; k < gruppe->childCount(); ++k) {
                    QTreeWidgetItem *z = gruppe->child(k);
                    befunde << QJsonObject{{"turnier", gruppe->text(0)}, {"text", z->text(0)}, {"art", z->text(1)}, {"stelle", z->text(2)}};
                    if (!ziel && o.contains("klick") && z->text(0).contains(o["klick"].toString()))
                        ziel = z;
                }
            }
            for (int i = 0; i < p->umfang()->topLevelItemCount(); ++i) {
                const QTreeWidgetItem *z = p->umfang()->topLevelItem(i);
                umfang << QJsonObject{{"was", z->text(0)}, {"umfang", z->text(1)}, {"ergebnis", z->text(2)}};
            }
            QString offen;
            if (o.contains("klick")) {
                verlange(ziel, QStringLiteral("kein Befund „%1“").arg(o["klick"].toString()));
                emit p->befunde()->itemClicked(ziel, 0);
                QCoreApplication::processEvents();
                const auto *seite = m_fenster.findChild<TurnierSeite *>();
                const auto fenster = m_fenster.turnierfenster();
                if (!fenster.isEmpty() && fenster.last()->startliste()->isVisible())
                    offen = QStringLiteral("Startliste");
                else if (seite && seite->isVisible())
                    offen = QStringLiteral("Turnier, %1").arg(seite->reiter()->tabText(seite->reiter()->currentIndex()));
            }
            return QJsonObject{{"stand", p->stand()->text()}, {"befunde", befunde}, {"umfang", umfang}, {"offen", offen}, {"sichtbar", p->isVisible()}};
        };
        // Zeitweilige Programmlizenz ausstellen; ohne „module“ keine, mit „fremd“ von einem anderen Aussteller.
        m_befehle["programmlizenz"] = [this](const QJsonObject &o) {
            m_schluessel.clear();
            const QStringList module = o["module"].toVariant().toStringList();
            if (module.isEmpty())
                return QJsonObject{};
            const Lizenz l{kLizenzinhaber, module, QDate::fromString(o["ab"].toString(QStringLiteral("2026-01-01")), Qt::ISODate),
                           QDate::fromString(o["bis"].toString(), Qt::ISODate)};
            m_schluessel = lizenzschluessel(l, o["fremd"].toBool() ? QByteArray(kLizenzGeheimnisBytes, 'x') : geheimnis());
            verlange(!m_schluessel.isEmpty(), QStringLiteral("unzulässige Angaben zur Lizenz"));
            return QJsonObject{};
        };
        m_befehle["druck"] = [this](const QJsonObject &o) {
            Druckauftrag a;
            const auto &katalog = listenkatalog();
            const auto e = std::find_if(katalog.begin(), katalog.end(), [&](const Listeneintrag &x) { return x.kennung == o["liste"].toString(); });
            if (e == katalog.end()) {
                QStringList alle;
                for (const Listeneintrag &x : katalog)
                    alle << x.kennung;
                throw Ablehnung(QStringLiteral("keine Liste „%1“: %2").arg(o["liste"].toString(), alle.join(QStringLiteral(", "))));
            }
            a.liste = e->liste;
            a.turnierIndex = o["turnier"].toInt();
            a.rundenIndex = o["runde"].toInt(-1);
            a.nachGruppen = o["nachGruppen"].toBool();
            a.sprache = o["sprache"].toString() == QLatin1String("en") ? DruckSprache::Englisch : DruckSprache::Deutsch;
            if (a.liste == Liste::DigiAbgleich)
                a.digi = m_fenster.digiVergleichsdaten(a.turnierIndex);
            return json(erzeuge(v(), a));
        };
        m_befehle["listen"] = [](const QJsonObject &) {
            QJsonArray a;
            for (const Listeneintrag &x : listenkatalog())
                a << QJsonObject{{"kennung", x.kennung}, {"name", x.name}, {"ebene", static_cast<int>(x.ebene)}};
            return QJsonObject{{"listen", a}};
        };
        m_befehle["html"] = [this](const QJsonObject &o) {
            HtmlExportOptionen w;
            w.sprache = o["sprache"].toString() == QLatin1String("en") ? HtmlSprache::Englisch : HtmlSprache::Deutsch;
            const HtmlExportErgebnis e = exportiereHtml(v(), o["ordner"].toString(), w);
            verlange(e.ok, e.fehler.join(QLatin1Char('\n')));
            return QJsonObject{{"dateien", liste(e.dateien)}};
        };
        // Ergebnisdaten für Grafik und Medien: Dialog aus dem Menü ausfüllen, „public“ und „director“ nennen die Ordner, leer = aus.
        m_befehle["ergebnisdaten"] = [this](const QJsonObject &o) {
            m_feedEingabe = o;
            m_feedAngenommen = false;
            for (QAction *a : m_fenster.findChildren<QAction *>())
                if (a->text().remove(QLatin1Char('&')).startsWith(QStringLiteral("Ergebnisdaten für Grafik")))
                    a->trigger();
            return QJsonObject{{"angenommen", m_feedAngenommen}};
        };
        // Eine Änderung melden und ohne die übliche Ruhezeit warten, bis alles geschrieben ist.
        m_befehle["ergebnisdatenGeschrieben"] = [this](const QJsonObject &) {
            emit m_fenster.standGeaendert();
            for (FeedAusgabe *f : m_fenster.findChildren<FeedAusgabe *>()) {
                f->schliesseAb();
                verlange(warte([&] { return f->untaetig(); }), QStringLiteral("Ergebnisdaten werden nicht fertig"));
                verlange(f->fehler().isEmpty(), f->fehler());
            }
            return QJsonObject{};
        };
        m_befehle["sprache"] = [this](const QJsonObject &o) {
            verlange(englischVerfuegbar(), QStringLiteral("Englisch nicht verfügbar"));
            const Oberflaechensprache vorher = aktiveSprache();
            richteSpracheEin(o["wert"].toString() == QLatin1String("en") ? Oberflaechensprache::Englisch : Oberflaechensprache::Deutsch);
            Hauptfenster neu; // die Oberfläche übersetzt sich beim Aufbau, wie nach dem Wechsel im Programm
            neu.setzeVeranstaltung(v());
            QStringList t;
            for (const QAction *a : neu.findChildren<QAction *>())
                t << a->text().remove(QLatin1Char('&'));
            for (const QAbstractButton *b : neu.findChildren<QAbstractButton *>())
                t << b->text().remove(QLatin1Char('&'));
            TurnierFenster *f = neu.oeffneTurnierfenster(0);
            for (const QLabel *l : f->findChildren<QLabel *>())
                t << l->text();
            for (const QAbstractButton *b : f->findChildren<QAbstractButton *>())
                t << b->text().remove(QLatin1Char('&'));
            neu.schliesseTurnierfenster();
            richteSpracheEin(vorher);
            t.removeAll(QString());
            t.removeDuplicates();
            return QJsonObject{{"texte", liste(t)}};
        };
        m_befehle["ergebnis"] = [this](const QJsonObject &o) {
            const Turnier &t = turnier(o);
            QJsonArray zeilen;
            for (const Ergebniszeile &z : gesamtergebnisImTurnier(t, regelnDesTurniers(v(), t)).zeilen)
                zeilen << QJsonObject{{"startnummer", z.startnummer}, {"platz", q(platzText(z.platz))}, {"von", z.platz.von}, {"bis", z.platz.bis},
                                      {"disqualifiziert", z.status == Ergebnisstatus::Disqualifiziert}, {"letzteRunde", z.letzteRunde}};
            return QJsonObject{{"zeilen", zeilen}};
        };
        m_befehle["kennwort"] = [this](const QJsonObject &o) {
            const QString tun = o["tun"].toString(), w = o["wert"].toString();
            if (tun == QLatin1String("setzen")) {
                sperreChairFreigaben();
                return QJsonObject{{"ok", setzeChairKennwort(v(), w)}};
            }
            return QJsonObject{{"ok", pruefeChairKennwort(v(), w)}, {"gesetzt", hatChairKennwort(v())}};
        };
        m_befehle["speichern"] = [this](const QJsonObject &o) {
            QString fehler;
            verlange(tz::speichere(v(), o["pfad"].toString(), &fehler), fehler);
            return QJsonObject{};
        };
        m_befehle["oeffnen"] = [this](const QJsonObject &o) {
            QString fehler;
            m_fenster.schliesseTurnierfenster();
            m_fenster.schliesseDatei();
            verlange(m_fenster.oeffneVeranstaltungsdatei(o["pfad"].toString(), &fehler), fehler);
            return QJsonObject{{"pfad", m_fenster.pfad()}};
        };
        m_befehle["sicherungen"] = [this](const QJsonObject &) {
            QJsonArray a;
            for (const Sicherungseintrag &e : sicherungen(m_fenster.pfad()))
                a << QJsonObject{{"pfad", e.pfad}, {"anlass", anlassKennung(e.anlass)}, {"lesbar", e.lesbar}, {"runden", e.runden}};
            return QJsonObject{{"sicherungen", a}};
        };
        m_befehle["sichern"] = [this](const QJsonObject &o) {
            Sicherungseinstellungen e;
            e.zweitesZiel = o["zweitesZiel"].toString();
            const Sicherungsergebnis r = legeSicherungAn(v(), m_fenster.pfad(), Sicherungsanlass::VonHand, e);
            verlange(r.ok, r.fehler);
            return QJsonObject{{"pfad", r.pfad}, {"zweitFehler", r.zweitFehler}};
        };
        m_befehle["wiederherstellen"] = [this](const QJsonObject &o) {
            Veranstaltung neu;
            QString vor, fehler;
            verlange(stelleSicherungWiederHer(o["pfad"].toString(), m_fenster.pfad(), v(), {}, &neu, &vor, &fehler), fehler);
            return QJsonObject{{"vorSicherung", vor}, {"veranstaltung", nachJson(neu)}};
        };
        m_befehle["ablegen"] = [this](const QJsonObject &o) { // in den Veranstaltungsordner
            const QString pfad = ordner::freierPfadFuer(m_fenster.veranstaltungsordner(), o["name"].toString());
            QString fehler;
            verlange(ordner::speichereNeu(v(), pfad, &fehler), fehler);
            return QJsonObject{{"pfad", pfad}};
        };
        m_befehle["nachbartage"] = [this](const QJsonObject &o) {
            const auto tag = [&](const char *k) { return QDate::fromString(o[QLatin1String(k)].toString(), Qt::ISODate); };
            return QJsonObject{{"warnung", liste(ordner::anNachbartagen(ordner::liste(m_fenster.veranstaltungsordner()), tag("von"), tag("bis")))}};
        };
        // Mehrplatz: ein zweites Hauptfenster als Arbeitsplatz, gefunden über das In-Speicher-Netz, verbunden über TLS auf localhost.
        m_befehle["arbeitsplatz"] = [this](const QJsonObject &o) {
            if (o["tun"].toString() == QLatin1String("trennen")) {
                m_arbeitsplatz.reset();
                m_fenster.netz()->beenden(false);
                m_fenster.netz()->setzeBetrieb(nullptr);
                m_netz.reset();
                return QJsonObject{};
            }
            if (!m_arbeitsplatz) {
                m_netz = std::make_unique<netz::Speichernetz>();
                m_arbeitsplatz = std::make_unique<Hauptfenster>();
                for (Hauptfenster *f : {&m_fenster, m_arbeitsplatz.get()}) {
                    Netzeinstellungen e = Netzeinstellungen::laden(m_ordner.filePath(f == &m_fenster ? QStringLiteral("hr") : QStringLiteral("ap")));
                    e.rechnerName = f == &m_fenster ? QStringLiteral("Hauptrechner") : QStringLiteral("Arbeitsplatz");
                    e.dienstPort = 0;
                    auto *b = new Netzbetrieb(e, f->netz());
                    b->setzeKanal(m_netz->neuerKanal(b));
                    b->setzeDienstAdresse(QHostAddress::LocalHost);
                    b->setzeFluechtig(true);
                    f->netz()->rueckfrage = [](const QString &, const QString &) { return true; };
                    f->netz()->hinweis = [this](const QString &t, const QString &x) { merke(t, x); };
                    f->netz()->setzeBetrieb(b);
                }
                QString fehler;
                verlange(m_fenster.netz()->bereitstellen(&fehler), fehler);
                Netzbetrieb *b = m_arbeitsplatz->netz()->betrieb();
                b->starte();
                verlange(warte([&] { return !b->gefunden().isEmpty(); }), QStringLiteral("Arbeitsplatz findet die Veranstaltung nicht"));
                verlange(m_arbeitsplatz->netz()->verbindeMit(b->gefunden().first()), QStringLiteral("Arbeitsplatz verbindet nicht"));
                verlange(warte([&] { return m_arbeitsplatz->veranstaltung().titel == v().titel; }), QStringLiteral("Arbeitsplatz bekommt den Stand nicht"));
            }
            // Der Arbeitsplatz soll denselben Stand zeigen wie der Hauptrechner.
            const auto starter = [](const Veranstaltung &x) -> QJsonValue { return nachJson(x)["starter"]; };
            const bool gleich = warte([&] { return starter(m_arbeitsplatz->veranstaltung()) == starter(v()); }, 8000);
            return QJsonObject{{"gleich", gleich}, {"veranstaltung", nachJson(m_arbeitsplatz->veranstaltung())}};
        };
        m_befehle["startbuch"] = [this](const QJsonObject &o) {
            Starter *s = findeStarter(v(), o["starter"].toInt());
            verlange(s, QStringLiteral("kein solcher Starter"));
            Startbuchstand b;
            b.turnierart = "Standard";
            b.startklasse = "D";
            b.punkte = o["punkte"].toInt();
            b.verwarnungSchritt = true;
            s->startbuch = {b};
            m_fenster.meldeBearbeitet();
            if (m_arbeitsplatz)
                m_fenster.netz()->betrieb()->standGeaendert();
            return QJsonObject{};
        };
        m_befehle["kombinieren"] = [this](const QJsonObject &o) {
            const int zweites = o["mit"].toInt();
            const std::string f = kombiniere(v(), turnier(o).id, v().turniere.at(static_cast<std::size_t>(zweites)).id, "Lena Sportwart", "2027-03-13 09:30");
            verlange(f.empty(), q(f));
            m_fenster.meldeBearbeitet();
            return QJsonObject{};
        };
        m_befehle["duplizieren"] = [this](const QJsonObject &o) {
            return QJsonObject{{"turnier", dupliziereTurnier(v(), index(o), true)}};
        };
    }

    void befehleAblauf()
    {
        const auto ablauf = [this](const QString &name, std::function<bool(AblaufSeite &, const QJsonObject &)> tun) {
            m_befehle[name] = [this, tun](const QJsonObject &o) {
                const bool ok = tun(*fenster(o).ablauf(), o);
                QCoreApplication::processEvents();
                return ablaufstand(o, ok);
            };
        };
        ablauf(QStringLiteral("ablauf"), [](AblaufSeite &, const QJsonObject &) { return true; });
        ablauf(QStringLiteral("weiter"), [](AblaufSeite &a, const QJsonObject &) { return a.weiter(); });
        ablauf(QStringLiteral("zurueck"), [](AblaufSeite &a, const QJsonObject &) { a.zurueck(); return true; });
        // Spalte „Unterlagen“: „wahl“ stellt das Feld darüber, „drucken“ klickt den Knopf dieser Liste. Zurück kommt, was zu sehen ist.
        m_befehle["unterlagen"] = [this](const QJsonObject &o) {
            AblaufSeite &a = *fenster(o).ablauf();
            QComboBox *k = a.unterlagenWahl();
            if (o.contains("wahl")) {
                const int i = k->findText(o["wahl"].toString());
                verlange(i >= 0, QStringLiteral("„%1“ steht nicht zur Wahl").arg(o["wahl"].toString()));
                k->setCurrentIndex(i);
                emit k->activated(i);
            }
            QJsonArray blaetter;
            if (o.contains("drucken")) {
                vorschauAbfangen() = [&](const QList<Dokument> &d) {
                    for (const Dokument &x : d)
                        blaetter << json(x);
                };
                const auto zurueck = qScopeGuard([] { vorschauAbfangen() = nullptr; });
                const auto &u = a.unterlagen();
                const auto z = std::find_if(u.begin(), u.end(), [&](const auto &x) { return x.name == o["drucken"].toString(); });
                verlange(z != u.end(), QStringLiteral("keine Unterlage „%1“").arg(o["drucken"].toString()));
                a.unterlagenKnoepfe().at(z - u.begin())->click();
                QCoreApplication::processEvents();
            }
            if (o["bericht"].toBool()) { // der feste Knopf unter den Listen
                vorschauAbfangen() = [&](const QList<Dokument> &d) {
                    for (const Dokument &x : d)
                        blaetter << json(x);
                };
                const auto zurueck = qScopeGuard([] { vorschauAbfangen() = nullptr; });
                verlange(a.berichtKnopf()->isVisibleTo(&a) && a.berichtKnopf()->isEnabled(), QStringLiteral("Knopf „Turnierbericht …“ fehlt"));
                a.berichtKnopf()->click();
                QCoreApplication::processEvents();
            }
            QStringList wahl, namen;
            for (int i = 0; i < k->count(); ++i)
                wahl << k->itemText(i);
            for (const auto &x : a.unterlagen())
                namen << x.name;
            return QJsonObject{{"auswahl", liste(wahl)}, {"gewaehlt", k->currentText()}, {"listen", liste(namen)}, {"vorschau", blaetter}};
        };
        // „Druckeinstellungen …“ öffnen und die Zettel je Blatt wählen.
        m_befehle["druckeinstellungen"] = [this](const QJsonObject &o) {
            const auto sonst = druckoptionenAbfangen();
            druckoptionenAbfangen() = [&](QDialog &d) {
                if (auto *e = qobject_cast<DruckeinstellungenDialog *>(&d)) {
                    e->zettelJeBlatt()->setCurrentIndex(e->zettelJeBlatt()->findData(o["zettelJeBlatt"].toInt()));
                    emit e->zettelJeBlatt()->activated(e->zettelJeBlatt()->currentIndex());
                }
                return false;
            };
            const auto zurueck = qScopeGuard([&] { druckoptionenAbfangen() = sonst; });
            fenster(o).ablauf()->druckeinstellungenKnopf()->click();
            return QJsonObject{};
        };
        ablauf(QStringLiteral("storniere"), [](AblaufSeite &a, const QJsonObject &) { return a.storniere(); });
        // Antwort auf „Womit soll das Turnier beginnen?“: Name der Runde, leer = Regelfall. „angebot“ nennt, was zuletzt zur Wahl stand.
        m_befehle["entscheide"] = [this](const QJsonObject &o) {
            m_angebot.clear();
            setzeEntscheidungsersatz([this, wahl = o["wahl"].toString()](const Ablaufentscheidung &e) -> std::optional<Entscheidungsantwort> {
                m_angebot.clear();
                std::optional<Entscheidungsantwort> antwort;
                for (const auto &[id, name] : e.optionen) {
                    m_angebot << q(name);
                    if (!antwort && (wahl.isEmpty() || wahl == q(name)))
                        antwort = Entscheidungsantwort{id, "Prüfstand"};
                }
                return antwort;
            });
            return QJsonObject{};
        };
        m_befehle["angebot"] = [this](const QJsonObject &) { return QJsonObject{{"angebot", liste(m_angebot)}}; };
        // Kasten „Genehmigung“ in der Prüfung vor dem Start: ausfüllen und bestätigen, soweit er zu sehen ist.
        ablauf(QStringLiteral("genehmigung"), [](AblaufSeite &a, const QJsonObject &o) {
            auto *kasten = a.findChild<QWidget *>(QStringLiteral("genehmigungWrZahl"));
            if (!kasten || !kasten->isVisibleTo(&a))
                return false;
            kasten->findChild<QLineEdit *>()->setText(o["durch"].toString());
            kasten->findChild<QPushButton *>()->click();
            return true;
        });
        ablauf(QStringLiteral("alleAnwesend"), [](AblaufSeite &a, const QJsonObject &) { a.alleAnwesend(); return true; });
        ablauf(QStringLiteral("anwesenheit"), [](AblaufSeite &a, const QJsonObject &o) {
            const QString w = o["wert"].toString();
            a.setzeAnwesenheit(o["nummer"].toInt(), w == QLatin1String("anwesend") ? Anwesenheit::Anwesend
                                                    : w == QLatin1String("entschuldigt") ? Anwesenheit::FehltEntschuldigt : Anwesenheit::FehltUnentschuldigt);
            return true;
        });
        ablauf(QStringLiteral("losart"), [](AblaufSeite &a, const QJsonObject &o) {
            auto *k = a.findChild<QComboBox *>(QStringLiteral("losart"));
            const int i = k ? k->findText(o["wert"].toString()) : -1;
            verlange(i >= 0, QStringLiteral("keine Auslosungsart „%1“").arg(o["wert"].toString()));
            k->setCurrentIndex(i);
            emit k->activated(i);
            return true;
        });
        ablauf(QStringLiteral("lose"), [](AblaufSeite &a, const QJsonObject &o) {
            if (o.contains("startwert"))
                a.setzeStartwert(static_cast<unsigned>(o["startwert"].toInt()));
            return a.lose(o["gruppen"].toInt(1));
        });
        // „Startfolge festlegen …“ öffnen, einen Sortierknopf drücken („ordnung“) oder die Folge von Hand legen („folge“).
        ablauf(QStringLiteral("startfolge"), [](AblaufSeite &a, const QJsonObject &o) {
            verlange(a.folgeKnopf()->isVisibleTo(&a), QStringLiteral("kein „Startfolge festlegen …“"));
            return mitDialog(a.folgeKnopf(), [&](QDialog &d) {
                auto *l = d.findChild<QListWidget *>(QStringLiteral("startfolge"));
                if (!l)
                    return false;
                for (QPushButton *k : d.findChildren<QPushButton *>())
                    if (k->text() == o["ordnung"].toString())
                        k->click();
                const QJsonArray folge = o["folge"].toArray();
                for (int ziel = 0; ziel < folge.size(); ++ziel)
                    for (int i = ziel; i < l->count(); ++i)
                        if (l->item(i)->data(Qt::UserRole).toInt() == folge[ziel].toInt()) {
                            l->insertItem(ziel, l->takeItem(i));
                            break;
                        }
                return true;
            });
        });
        // „Nicht angetreten …“ nach der Runde: die genannten Startnummern ankreuzen und übernehmen.
        ablauf(QStringLiteral("nichtAngetreten"), [](AblaufSeite &a, const QJsonObject &o) {
            verlange(a.nichtAngetretenAktion()->isVisible(), QStringLiteral("kein „Nicht angetreten …“"));
            return mitDialog(a.nichtAngetretenAktion(), [&](QDialog &d) {
                auto *l = d.findChild<QTableWidget *>(QStringLiteral("nichtAngetretenListe"));
                for (int z = 0; l && z < l->rowCount(); ++z)
                    if (o["nummern"].toArray().contains(l->item(z, 0)->text().toInt()))
                        l->item(z, 0)->setCheckState(Qt::Checked);
                return l != nullptr;
            });
        });
        ablauf(QStringLiteral("nachtrag"), [](AblaufSeite &a, const QJsonObject &) { // „In die Runde aufnehmen …“
            if (a.nachtragKnopf()->isHidden())
                return false;
            return a.nimmNachtragAuf();
        });
        ablauf(QStringLiteral("solofolge"), [](AblaufSeite &a, const QJsonObject &o) { // je Solotanz die Startnummern
            std::vector<std::vector<int>> folgen;
            for (const QJsonValue &tanz : o["folgen"].toArray()) {
                folgen.emplace_back();
                for (const QJsonValue &nr : tanz.toArray())
                    folgen.back().push_back(nr.toInt());
            }
            return a.legeSolofolgenFest(folgen);
        });
        // „Solotänze …“ öffnen und mit der Vorauswahl nach dem Ort der Veranstaltung bestätigen.
        ablauf(QStringLiteral("solotaenzeVorschlag"), [](AblaufSeite &a, const QJsonObject &) {
            auto *k = a.findChild<QPushButton *>(QStringLiteral("solotaenze"));
            if (!k || !k->isVisibleTo(&a))
                return false;
            const auto sonst = druckoptionenAbfangen();
            const auto zurueck = qScopeGuard([&] { druckoptionenAbfangen() = sonst; });
            bool gewaehlt = false;
            druckoptionenAbfangen() = [&](QDialog &d) {
                const auto *ort = d.findChild<QComboBox *>(QStringLiteral("solofolgeOrt"));
                return gewaehlt = ort && ort->currentIndex() > 0;
            };
            k->click();
            return gewaehlt;
        });
        ablauf(QStringLiteral("tanzfolge"), [](AblaufSeite &a, const QJsonObject &o) { return a.setzeTanzfolgeDerRunde(folge(o["taenze"])); });
        // „Tanz weglassen …“ öffnen, ausfüllen und bestätigen; „tanz“ leer = wieder alle.
        m_befehle["tanzWeglassen"] = [this](const QJsonObject &o) {
            AblaufSeite *a = fenster(o).ablauf();
            verlange(!a->tanzWeglassenKnopf()->isHidden(), QStringLiteral("„Tanz weglassen“ steht in dieser Runde nicht zur Wahl"));
            QJsonObject antwort;
            QString mangel = QStringLiteral("der Dialog öffnet nicht");
            const auto sonst = druckoptionenAbfangen();
            const auto zurueck = qScopeGuard([&] { druckoptionenAbfangen() = sonst; });
            druckoptionenAbfangen() = [&](QDialog &d) {
                auto *wahl = d.findChild<QComboBox *>(QStringLiteral("tanzWeglassenWahl"));
                auto *von = d.findChild<QLineEdit *>(QStringLiteral("tanzWeglassenVon"));
                if (!wahl || !von)
                    return sonst(d);
                antwort["vorgeschlagen"] = von->text();
                const int zeile = wahl->findData(o["tanz"].toString());
                mangel = zeile < 0 ? QStringLiteral("der Tanz steht nicht zur Wahl") : QString();
                if (zeile < 0)
                    return false;
                wahl->setCurrentIndex(zeile);
                if (o.contains("entschieden"))
                    von->setText(o["entschieden"].toString());
                antwort["hinweis"] = d.findChild<QLabel *>(QStringLiteral("tanzWeglassenHinweis"))->text();
                auto *ok = d.findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok);
                antwort["bestaetigbar"] = ok->isEnabled();
                ok->click(); // gesperrt: bewirkt nichts
                return d.result() == QDialog::Accepted;
            };
            a->tanzWeglassenKnopf()->click();
            verlange(mangel.isEmpty(), mangel);
            return antwort;
        };
        ablauf(QStringLiteral("ausfall"), [](AblaufSeite &a, const QJsonObject &o) {
            Rundenausfall x;
            x.startnummer = o["nummer"].toInt();
            x.abTanz = o["abTanz"].toInt();
            x.art = o["art"].toString() == QLatin1String("Disqualifikation") ? Ausfallart::Disqualifikation
                    : o["art"].toString() == QLatin1String("Aufgabe") ? Ausfallart::Aufgabe : Ausfallart::NichtAngetreten;
            x.entschuldigt = o["entschuldigt"].toBool();
            x.begruendung = "Prüfstand";
            a.trageAusfallEin(x);
            return true;
        });
        ablauf(QStringLiteral("schrittbegrenzung"), [](AblaufSeite &a, const QJsonObject &o) {
            return a.vermerkeSchrittbegrenzung(o["nummer"].toInt(), o["disqualifikation"].toBool());
        });
        ablauf(QStringLiteral("schnitt"), [](AblaufSeite &a, const QJsonObject &o) { a.waehleSchnitt(o["paare"].toInt()); return true; });
        ablauf(QStringLiteral("stichrunde"), [](AblaufSeite &a, const QJsonObject &) { a.stichrunde(true); return true; });
        // „Wertungsrichter: Ausfall / Tausch …“ ausfüllen und bestätigen; ohne „ersatz“ wird ohne ihn weitergewertet.
        m_befehle["wrAusfall"] = [this](const QJsonObject &o) {
            AblaufSeite *a = fenster(o).ablauf();
            const auto id = [this](const QString &kennung) {
                for (const Wertungsrichter &w : v().wertungsrichter)
                    if (q(w.kennung) == kennung)
                        return w.id;
                throw Ablehnung(QStringLiteral("kein Wertungsrichter „%1“").arg(kennung));
            };
            const int wer = id(o["wer"].toString()), neu = o.contains("ersatz") ? id(o["ersatz"].toString()) : 0;
            verlange(a->wrAusfallAktion()->isEnabled(), QStringLiteral("„Ausfall / Tausch“ ist hier nicht wählbar"));
            QJsonObject antwort;
            QString mangel = QStringLiteral("der Dialog öffnet nicht");
            m_fuelltSelbst = true;
            const auto ende = qScopeGuard([this] { m_fuelltSelbst = false; });
            QTimer::singleShot(0, a, [&] {
                auto *d = qobject_cast<QDialog *>(QApplication::activeModalWidget());
                if (!d)
                    return;
                const auto text = [d](const char *name) {
                    auto *l = d->findChild<QLabel *>(QLatin1String(name));
                    return l && l->isVisibleTo(d) ? l->text() : QString();
                };
                auto *werWahl = d->findChild<QComboBox *>(QStringLiteral("wrAusfallWer"));
                auto *kandidat = d->findChild<QComboBox *>(QStringLiteral("wrAusfallKandidat"));
                werWahl->setCurrentIndex(werWahl->findData(wer));
                antwort["ersatzVorgewaehlt"] = d->findChild<QRadioButton *>(QStringLiteral("wrAusfallErsatz"))->isChecked();
                d->findChild<QRadioButton *>(neu ? QStringLiteral("wrAusfallErsatz") : QStringLiteral("wrAusfallWeiter"))->setChecked(true);
                if (neu)
                    kandidat->setCurrentIndex(kandidat->findData(neu));
                for (QCheckBox *b : d->findChildren<QCheckBox *>())
                    if (b->isVisibleTo(d) && b->objectName() != QLatin1String("wrAusfallStreichen"))
                        b->setChecked(true); // Entscheidung der Chairperson
                d->findChild<QLineEdit *>(QStringLiteral("wrAusfallEntschieden"))->setText(o["entschieden"].toString());
                d->findChild<QLineEdit *>(QStringLiteral("wrAusfallGrund"))->setText(QStringLiteral("Prüfstand"));
                antwort["warnung"] = text("wrAusfallWarnung");
                antwort["zahlWarnung"] = text("wrAusfallZahlWarnung");
                auto *ok = d->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok);
                mangel = werWahl->currentIndex() < 0 ? QStringLiteral("steht nicht zur Wahl")
                         : ok->isEnabled()           ? QString()
                                                     : QStringLiteral("„%1“ ist gesperrt").arg(ok->text());
                ok->click();
                antwort["angenommen"] = !d->isVisible();
                if (d->isVisible())
                    d->reject();
            });
            a->wrAusfallAktion()->trigger();
            verlange(mangel.isEmpty(), mangel);
            return antwort;
        };
        // Kreuz auf einem Feld der Wertungstabelle umkehren, mit der Taste, die der Auswerter dafür drückt.
        m_befehle["tippe"] = [this](const QJsonObject &o) {
            const int r = runde(o), tanz = o["tanz"].toInt();
            TurnierFenster &f = fenster(o);
            f.zeigeRunde(r);
            f.runden()->zeigeRunde(index(o), r);
            KreuzTabelle *k = f.runden()->kreuzTabelle(tanz);
            verlange(k, QStringLiteral("keine Kreuztabelle"));
            if (auto *frei = f.runden()->findChild<QPushButton *>(QStringLiteral("rundeKorrigieren")); frei && o["korrigieren"].toBool()) {
                verlange(!frei->isHidden(), QStringLiteral("kein „Korrigieren …“"));
                frei->click(); // die Runde ist beendet
                k = f.runden()->kreuzTabelle(tanz);
            }
            k->setCurrentCell(o["zeile"].toInt(), o["wr"].toInt());
            const bool an = k->kreuz(o["zeile"].toInt(), o["wr"].toInt());
            QKeyEvent e(QEvent::KeyPress, an ? Qt::Key_Minus : Qt::Key_Space, Qt::NoModifier, an ? QStringLiteral("-") : QStringLiteral(" "));
            QCoreApplication::sendEvent(k, &e);
            return QJsonObject{};
        };
        m_befehle["pruefsumme"] = [this](const QJsonObject &o) {
            return QJsonObject{{"pruefsumme", wdsfPruefsummeDerRunde(turnier(o), runde(o), o["wr"].toInt())}, {"runde", q(wdsfRundenkuerzel(turnier(o), runde(o)))}};
        };
        m_befehle["abschliessen"] = [this](const QJsonObject &o) {
            schliesseTurnierAb(turnier(o), QDateTime::currentDateTime().toString(Qt::ISODate).toStdString());
            m_fenster.meldeBearbeitet();
            return QJsonObject{};
        };
        m_befehle["aufstellung"] = [this](const QJsonObject &o) {
            Turnier &t = turnier(o);
            AufstellungsDialog d(v(), t.id, o["runde"].toInt());
            const QJsonArray an = o["aktive"].toArray();
            QStringList vorher;
            for (int i = 0; i < d.aktive()->rowCount(); ++i)
                vorher << d.aktive()->item(i, 0)->text();
            const QString befundVorher = d.befund()->text();
            if (o.contains("aktive"))
                for (int i = 0; i < d.aktive()->rowCount(); ++i)
                    d.aktive()->item(i, 0)->setCheckState(an.contains(d.aktive()->item(i, 0)->text().section(QLatin1Char(','), 0, 0)) ? Qt::Checked : Qt::Unchecked);
            for (const auto &x : d.geaendert())
                berichtigeStartende(v(), t, x.runde, x.starterId, x.aktive);
            for (const auto &x : d.ersatzmeldungen())
                if (const Starter *s = findeStarter(v(), x.starterId))
                    meldeErsatz(t, *s, x.aktive);
            const QString befund = d.befund()->text();
            m_fenster.meldeBearbeitet();
            return QJsonObject{{"aktive", liste(vorher)}, {"befundVorher", befundVorher}, {"befund", befund}};
        };
        m_befehle["eingesetzt"] = [this](const QJsonObject &o) {
            QStringList namen;
            const Turnier &t = turnier(o);
            const Starter *s = nullptr;
            for (const Meldung &m : t.meldungen)
                if (m.startnummer == o["nummer"].toInt())
                    s = findeStarter(v(), m.starterId);
            verlange(s, QStringLiteral("keine solche Startnummer"));
            for (const Aktiver *a : eingesetzteAktive(t, *s, o["nummer"].toInt()))
                namen << q(aktiverText(*a));
            return QJsonObject{{"aktive", liste(namen)}};
        };
    }

    // Nur die Nachbauten auf diesem Rechner; „.example“ ist für Beispiele reserviert und führt nirgendwohin (RFC 2606).
    static void verlangeNachbau(const QUrl &basis)
    {
        const QString host = basis.host();
        verlange(host == QLatin1String("127.0.0.1") || host == QLatin1String("localhost") || host.endsWith(QLatin1String(".example")),
                 QStringLiteral("Der Prüfstand spricht nur mit den Nachbauten auf diesem Rechner, nicht mit „%1“").arg(host));
    }

    void befehleEsv()
    {
        m_befehle["esvZugang"] = [this](const QJsonObject &o) {
            verlangeNachbau(QUrl(o["basis"].toString()));
            ersetzeEingebautenEsvToken(QString()); // der Nachbau hat seinen eigenen
            EsvZugangSeite s;
            s.setzeEingabe(o["basis"].toString(), o["benutzer"].toString(), o["kennwort"].toString(), o["token"].toString());
            s.meldung()->clear();
            s.pruefKnopf()->click();
            verlange(warte([&] { return s.pruefKnopf()->isEnabled() && !s.meldung()->text().isEmpty(); }), QStringLiteral("keine Antwort"));
            const QString text = s.meldung()->text();
            const bool gespeichert = s.speichere();
            QSettings einst;
            einst.sync();
            QJsonObject klar;
            for (const QString &k : einst.allKeys())
                klar[k] = einst.value(k).toString();
            return QJsonObject{{"meldung", text}, {"gespeichert", gespeichert}, {"einstellungen", klar}, {"adresse", esvAdresse()}};
        };
        m_befehle["esvVeranstaltung"] = [this](const QJsonObject &o) {
            EsvVeranstaltungDialog d;
            verlange(warte([&] { return d.veranstaltungsliste()->rowCount() > 0; }), QStringLiteral("keine Veranstaltung: %1").arg(d.meldung()->text()));
            d.veranstaltungsliste()->selectRow(0);
            verlange(warte([&] { return d.turnierliste()->topLevelItemCount() > 0; }), QStringLiteral("keine Turniere: %1").arg(d.meldung()->text()));
            QStringList namen;
            const QStringList nur = o["nur"].toVariant().toStringList();
            for (int i = 0; i < d.turnierliste()->topLevelItemCount(); ++i) {
                QTreeWidgetItem *z = d.turnierliste()->topLevelItem(i);
                namen << z->text(0);
                if (!nur.isEmpty() && (z->flags() & Qt::ItemIsUserCheckable))
                    z->setCheckState(0, std::any_of(nur.begin(), nur.end(), [&](const QString &x) { return z->text(0).contains(x); }) ? Qt::Checked : Qt::Unchecked);
            }
            d.anlegeKnopf()->click();
            verlange(warte([&] { return d.result() == QDialog::Accepted; }), QStringLiteral("nicht angelegt: %1").arg(d.meldung()->text()));
            setzeVeranstaltung(d.veranstaltung());
            return QJsonObject{{"turniere", liste(namen)}, {"hinweise", liste(d.bericht().hinweise)}};
        };
        m_befehle["esvStartliste"] = [this](const QJsonObject &) {
            if (const QString grund = esvAbgleichGrund(v()); !grund.isEmpty())
                throw Ablehnung(grund);
            EsvStartlisteDialog d(v());
            verlange(warte([&] { return d.uebernehmenKnopf()->isEnabled(); }), d.meldung()->text());
            const QString text = d.meldung()->text();
            d.uebernehmenKnopf()->click();
            const EsvAbgleichbericht b = aktualisiereAusEsv(v(), d.daten());
            verlange(b.fehler.isEmpty(), b.fehler);
            m_fenster.meldeBearbeitet();
            return QJsonObject{{"meldung", text}, {"bericht", esvAbgleichText(b)}};
        };
        // „ESV: Rangliste und Sternchenpaare“: abrufen, Vorschlag lesen, übernehmen.
        m_befehle["esvSterne"] = [this](const QJsonObject &o) {
            Turnier &t = turnier(o);
            EsvRanglisteDialog d(v(), t.id);
            verlange(warte([&] { return !d.laedt() && (d.tabelle()->rowCount() > 0 || !d.abrufKnopf()->isEnabled() || !d.meldung()->text().isEmpty()); }), d.meldung()->text());
            if (!d.meldung()->text().isEmpty() || d.abrufKnopf()->isEnabled())
                verlange(d.tabelle()->rowCount() > 0, d.meldung()->text());
            else // keine Rangliste zu diesem Turnier: Der Grund steht oben
                verlange(d.tabelle()->rowCount() > 0, d.findChild<QLabel *>(QStringLiteral("esvRanglisteKopf"))->text());
            QJsonArray zeilen;
            for (int z = 0; z < d.tabelle()->rowCount(); ++z) {
                const auto *wahl = qobject_cast<QComboBox *>(d.tabelle()->cellWidget(z, d.tabelle()->columnCount() - 1));
                zeilen.append(QJsonObject{{"rang", d.tabelle()->item(z, 0)->text().toInt()}, {"nummer", d.tabelle()->item(z, 5)->text()}, {"sterne", wahl ? wahl->currentIndex() : -1}});
            }
            const bool frei = d.uebernehmKnopf()->isEnabled();
            const int geaendert = frei ? uebernimmEsvSterne(t, d.sterne(), d.rangliste(), "2027-03-13T10:00:00") : 0;
            m_fenster.meldeBearbeitet();
            return QJsonObject{{"zeilen", zeilen}, {"uebersicht", d.uebersicht()->text()}, {"uebernommen", frei}, {"geaendert", geaendert}};
        };
        m_befehle["esvMeldestand"] = [this](const QJsonObject &) { // wie beim Öffnen der Veranstaltung
            m_fenster.pruefeEsvMeldestand();
            return QJsonObject{{"status", v().esv.status}};
        };
        m_befehle["esvSenden"] = [this](const QJsonObject &o) {
            // Über das Hauptfenster, wie aus dem Ablauf: Danach fragt es nach Ausfällen und merkt sich die Stichrunden.
            QStringList befunde, fehler;
            bool versucht = false, gesendet = false;
            QString status;
            const auto sonst = druckoptionenAbfangen();
            druckoptionenAbfangen() = [&](QDialog &x) {
                auto *d = qobject_cast<EsvDialog *>(&x);
                if (!d)
                    return sonst(x);
                for (const esv::Befund &b : d->befunde()) {
                    befunde << b.text;
                    if (b.schwere == esv::Schwere::Fehler)
                        fehler << b.text;
                }
                if (d->hatFehler())
                    d->setzeTrotzdem(true);
                versucht = d->sende();
                if (versucht)
                    warte([&] { return !d->sendet(); });
                gesendet = d->gesendet();
                status = d->statusText();
                return false;
            };
            const auto zurueck = qScopeGuard([&] { druckoptionenAbfangen() = sonst; });
            m_fenster.oeffneEsvDatei(index(o), o["art"].toString() == QLatin1String("ausfall"));
            return QJsonObject{{"ok", gesendet}, {"versucht", versucht}, {"status", status}, {"befunde", liste(befunde)}, {"blockierend", liste(fehler)}};
        };
        m_befehle["esvSperre"] = [this](const QJsonObject &o) {
            return QJsonObject{{"sperre", esv::uploadSperre(turnier(o), o["endergebnis"].toBool())}, {"erneut", erneuterUploadNoetig(turnier(o), regelnDesTurniers(v(), turnier(o)))}};
        };
        m_befehle["esvAusfaelle"] = [this](const QJsonObject &) {
            EsvAusfallDialog d(v());
            QStringList offen;
            for (int i = 0; i < d.liste()->count(); ++i)
                offen << d.liste()->item(i)->text();
            d.sendeKnopf()->click();
            warte([&] { return !d.laeuft(); });
            return QJsonObject{{"offen", liste(offen)}, {"danach", d.liste()->count()}, {"meldung", d.meldung()->text()}};
        };
        m_befehle["turnierAusfallen"] = [this](const QJsonObject &o) {
            lasseTurnierAusfallen(turnier(o), QDateTime::currentDateTime().toString(Qt::ISODate).toStdString(), "zu wenig Paare");
            return QJsonObject{};
        };
        m_befehle["esvLizenztraeger"] = [this](const QJsonObject &o) {
            EsvLizenzsucheDialog s(esvLizenzjahr(v())); // wie das Hauptfenster
            s.nummer()->setText(o["wert"].toString());
            s.sucheKnopf()->click();
            warte([&] { return s.sucheKnopf()->isEnabled(); });
            QFile roh(esvBestandDatei());
            return QJsonObject{{"ergebnis", s.ergebnis()->text()}, {"bestand", QString::fromLatin1(roh.open(QIODevice::ReadOnly) ? roh.readAll().toHex() : QByteArray())}};
        };
        m_befehle["leitung"] = [this](const QJsonObject &o) {
            Turnier &t = turnier(o);
            const Rollen vorher = t.rollen;
            const int id = o["funktionaer"].toInt();
            const QString rolle = o["rolle"].toString();
            if (rolle == QLatin1String("Turnierleiter"))
                t.rollen.turnierleiterId = id;
            else if (rolle == QLatin1String("Beisitzer"))
                t.rollen.beisitzerIds = {id};
            else
                t.rollen.chairmanId = id;
            warneLeitungslizenz(&m_fenster, v(), t, vorher);
            return QJsonObject{};
        };
        // Welche Stammdaten lassen sich auf den Seiten noch ändern?
        m_befehle["stammdaten"] = [this](const QJsonObject &o) {
            Kontext k;
            k.v = &v();
            k.geaendert = [] {};
            StarterSeite s(k);
            s.zeige(-1);
            s.waehleStarter(o["starter"].toInt());
            TurnierSeite t(k);
            t.zeige(index(o));
            WertungsrichterSeite w(k);
            w.zeige(-1);
            QJsonObject richter;
            for (int i = 0; i < w.tabelle()->columnCount() && w.tabelle()->rowCount(); ++i)
                richter[w.tabelle()->horizontalHeaderItem(i)->text()] = bool(w.tabelle()->item(0, i) && (w.tabelle()->item(0, i)->flags() & Qt::ItemIsEditable));
            return QJsonObject{{"nachnameFrei", !s.nachname()->isReadOnly()}, {"turniernummerFrei", !t.turnierNummer()->isReadOnly()}, {"richterFrei", richter}};
        };
        m_befehle["nachmelden"] = [this](const QJsonObject &o) {
            Starter neu;
            neu.id = 1;
            for (const Starter &s : v().starter)
                neu.id = std::max(neu.id, s.id + 1);
            const QJsonObject p = o["paar"].toObject();
            neu.partner = {p["vorname"].toString().toStdString(), p["nachname"].toString().toStdString(), p["dtvId"].toString().toStdString(), {}};
            neu.partnerin = {p["vorname2"].toString().toStdString(), p["nachname2"].toString().toStdString(), p["dtvId2"].toString().toStdString(), {}};
            v().starter.push_back(neu);
            PaarCheckinDialog d(v(), {}, neu.id);
            d.setzeRueckfrage([this](const QString &t) { return antworte(QStringLiteral("Check-in"), t); });
            QString fehler;
            const bool ok = d.nachmelden(index(o), &fehler);
            const bool abgleich = ok && !d.esvAbgleichKnopf()->isHidden();
            if (abgleich)
                d.esvAbgleichKnopf()->click();
            const bool gespeichert = ok && d.speichere(&fehler);
            if (!ok)
                v().starter.pop_back();
            m_fenster.meldeBearbeitet();
            return QJsonObject{{"ok", ok && gespeichert}, {"grund", fehler}, {"abgleich", abgleich}, {"starter", neu.id}, {"meldung", d.meldung()->text()}};
        };
        m_befehle["checkin"] = [this](const QJsonObject &o) { // was der Check-in-Dialog zu einem Paar anzeigt
            PaarCheckinDialog d(v(), {}, o["starter"].toInt());
            QStringList t;
            for (const QLabel *l : d.findChildren<QLabel *>())
                t << l->text();
            for (const QTableWidget *x : d.findChildren<QTableWidget *>())
                for (int z = 0; z < x->rowCount(); ++z)
                    for (int s = 0; s < x->columnCount(); ++s)
                        if (x->item(z, s))
                            t << x->item(z, s)->text();
            t.removeAll(QString());
            return QJsonObject{{"texte", liste(t)}, {"startbuch", !d.startbuchBereich()->isHidden()}};
        };
    }

    void befehleWdsf()
    {
        m_befehle["wdsfZugang"] = [this](const QJsonObject &o) {
            verlangeNachbau(QUrl(o["basis"].toString()));
            m_wdsf = QUrl(o["basis"].toString());
            m_token = o["token"].toString();
            WdsfZugangSeite s;
            s.setzeBasis(m_wdsf);
            s.setzeEingabe(m_token);
            s.pruefKnopf()->click();
            warte([&] { return s.pruefKnopf()->isEnabled() && !s.meldung()->text().isEmpty(); });
            return QJsonObject{{"meldung", s.meldung()->text()}};
        };
        m_befehle["wdsfVeranstaltung"] = [this](const QJsonObject &o) {
            WdsfVeranstaltungDialog d(m_token);
            d.setzeBasis(m_wdsf);
            d.setzeZeitraum(QDate(2027, 3, 1), QDate(2027, 3, 31));
            d.ergebnisseWahl()->setChecked(o["ergebnisse"].toBool());
            d.suchKnopf()->click();
            verlange(warte([&] { return d.gruppenliste()->rowCount() > 0; }), QStringLiteral("keine Veranstaltung: %1").arg(d.meldung()->text()));
            d.gruppenliste()->selectRow(0);
            verlange(warte([&] { return d.wettbewerbsliste()->topLevelItemCount() > 0; }), d.meldung()->text());
            for (int i = 0; i < d.wettbewerbsliste()->topLevelItemCount(); ++i) {
                QTreeWidgetItem *z = d.wettbewerbsliste()->topLevelItem(i);
                if (z->flags() & Qt::ItemIsUserCheckable)
                    z->setCheckState(0, i == o["wettbewerb"].toInt() ? Qt::Checked : Qt::Unchecked);
            }
            verlange(warte([&] { return d.anlegeKnopf()->isEnabled(); }), QStringLiteral("nicht übernehmbar: %1").arg(d.meldung()->text()));
            d.anlegeKnopf()->click();
            verlange(warte([&] { return d.result() == QDialog::Accepted; }), d.meldung()->text());
            setzeVeranstaltung(d.veranstaltung());
            return QJsonObject{{"hinweise", liste(d.bericht().hinweise)}, {"verglichen", d.bericht().plaetzeVerglichen}, {"gleich", d.bericht().plaetzeGleich}};
        };
        m_befehle["wdsfPlan"] = [this](const QJsonObject &o) {
            const WdsfUploadplan p = planeWdsfUpload(v(), turnier(o));
            return QJsonObject{{"schritte", liste(p.schritte)}, {"runden", liste(p.runden)}, {"hindernisse", liste(p.hindernisse)}, {"hinweise", liste(p.hinweise)}};
        };
        m_befehle["wdsfHochladen"] = [this](const QJsonObject &o) {
            WdsfHochladenDialog d(m_token, v(), index(o));
            d.setzeBasis(m_wdsf);
            const bool ohneBestaetigung = d.sendeKnopf()->isEnabled();
            d.bestaetigung()->setChecked(o["bestaetigt"].toBool(true));
            if (d.sendeKnopf()->isEnabled()) {
                d.sendeKnopf()->click();
                warte([&] { return !d.laeuft(); });
            }
            const WdsfUploadergebnis &e = d.ergebnis();
            return QJsonObject{{"ohneBestaetigung", ohneBestaetigung}, {"vorschau", d.vorschau()->toPlainText()}, {"gesendet", e.gesendet},
                               {"offen", e.offen}, {"meldungen", liste(e.fehler)}, {"abbruch", e.abbruch}, {"meldung", d.meldung()->text()}};
        };
        m_befehle["wdsfOffizielleHochladen"] = [this](const QJsonObject &o) {
            Turnier &t = turnier(o);
            WdsfOffizielleHochladenDialog d(m_token, v(), t.id);
            d.setzeBasis(m_wdsf);
            verlange(warte([&] { return d.abrufKnopf()->isEnabled() && !d.vorschau()->toPlainText().isEmpty(); }), d.meldung()->text());
            const QString vorschau = d.vorschau()->toPlainText();
            d.bestaetigung()->setChecked(true);
            if (d.sendeKnopf()->isEnabled()) {
                d.sendeKnopf()->click();
                warte([&] { return !d.laeuft() && !d.laedt(); });
            }
            uebernimmWdsfKennungen(t, d.wettbewerb(), d.kennungen());
            m_fenster.meldeBearbeitet();
            return QJsonObject{{"vorschau", vorschau}, {"gesendet", d.ergebnis().gesendet}, {"meldungen", liste(d.ergebnis().fehler)}, {"meldung", d.meldung()->text()}};
        };
        m_befehle["menue"] = [this](const QJsonObject &) { // was sich im Hauptfenster gerade wählen lässt
            QStringList namen;
            for (const QAction *a : m_fenster.findChildren<QAction *>())
                if (a->isVisible() && a->isEnabled() && !a->text().isEmpty())
                    namen << a->text().remove(QLatin1Char('&'));
            return QJsonObject{{"eintraege", liste(namen)}};
        };
        m_befehle["wdsfSternpaare"] = [this](const QJsonObject &o) {
            Turnier &t = turnier(o);
            WdsfRanglisteDialog d(m_token, v(), t.id);
            d.setzeBasis(m_wdsf);
            d.abrufKnopf()->click();
            verlange(warte([&] { return d.abrufKnopf()->isEnabled() && d.tabelle()->rowCount() > 0; }), d.meldung()->text());
            const int freilose = uebernimmSternpaare(t, d.vorschlag(), d.gesetzt(), d.stand());
            m_fenster.meldeBearbeitet();
            return QJsonObject{{"freilose", freilose}, {"hoechstens", d.vorschlag().hoechstens}, {"uebersicht", d.uebersicht()->text()}};
        };
    }

    void befehleDigi()
    {
        m_befehle["server"] = [this](const QJsonObject &) {
            if (!m_fenster.server().port())
                verlange(m_fenster.starteServer(), QStringLiteral("kein Port frei"));
            m_fenster.server().setzeSprache(QStringLiteral("de"));
            return QJsonObject{{"port", m_fenster.server().port()}};
        };
        m_befehle["pins"] = [this](const QJsonObject &o) {
            DigiDienst &d = m_fenster.server().digi();
            if (o.contains("frei"))
                d.setzePinFreigabe(turnier(o).id, o["frei"].toBool(), QStringLiteral("Prüfstand"));
            return QJsonObject{{"pins", d.pinListe()}};
        };
        m_befehle["freigeben"] = [this](const QJsonObject &o) {
            QString fehler;
            DigiDienst &d = m_fenster.server().digi();
            const QString id = d.gibFrei(turnier(o).id, runde(o), &fehler);
            verlange(!id.isEmpty(), fehler);
            return QJsonObject{{"freigabe", id}};
        };
        m_befehle["entsperren"] = [this](const QJsonObject &o) {
            return QJsonObject{{"ok", m_fenster.server().digi().entsperreBogen(turnier(o).id, runde(o), o["wr"].toInt(), QStringLiteral("Tippfehler"), QStringLiteral("Prüfstand"))}};
        };
        m_befehle["digiBoegen"] = [this](const QJsonObject &o) {
            const DigiBogen *b = m_fenster.server().digi().bogen(turnier(o).id, runde(o), o["wr"].toInt());
            verlange(b, QStringLiteral("kein Bogen"));
            return QJsonObject{{"abgesendet", b->abgesendet}, {"pruefsumme", b->wdsfPruefsumme}, {"unterschrift", static_cast<int>(b->unterschrift.size())}};
        };
        // „Bögen drucken“ der Digi-Seite: was in der Druckvorschau stünde.
        m_befehle["digiDruck"] = [this](const QJsonObject &o) {
            TurnierFenster &f = fenster(o);
            auto *seite = f.findChild<DigiSeite *>();
            verlange(seite, QStringLiteral("keine Digi-Seite"));
            seite->zeige(index(o));
            QJsonObject blatt;
            vorschauAbfangen() = [&](const QList<Dokument> &d) { blatt = json(d.first()); };
            const auto zurueck = qScopeGuard([] { vorschauAbfangen() = nullptr; });
            seite->findChild<QPushButton *>(QStringLiteral("digiBoegen"))->click();
            verlange(!blatt.isEmpty(), QStringLiteral("nichts gedruckt"));
            return blatt;
        };
        // „Werten im Browser erlauben“ aus oder an
        m_befehle["browserwertung"] = [this](const QJsonObject &o) {
            m_fenster.server().setzeBrowserwertung(o["an"].toBool());
            return QJsonObject{};
        };
        // Akkuwarnung der Digi-Seite und des Knopfes „Digis“ in der laufenden Runde
        m_befehle["akku"] = [this](const QJsonObject &o) {
            auto *seite = fenster(o).findChild<DigiSeite *>();
            verlange(seite, QStringLiteral("keine Digi-Seite"));
            seite->zeige(index(o));
            const auto *w = seite->findChild<QLabel *>(QStringLiteral("digiAkku"));
            return QJsonObject{{"warnung", w->isHidden() ? QString() : w->text()}, {"kurz", seite->kurzstand()}};
        };
        // Was der Turnierrechner über die Geräte und die Runde zeigt.
        m_befehle["digiStand"] = [this](const QJsonObject &o) {
            const DigiDienst &d = m_fenster.server().digi();
            return QJsonObject{{"status", d.status()}, {"befunde", liste(d.rundenstand(turnier(o).id, runde(o)).befunde)}};
        };
        // Der Rechner fällt aus: Datei zu, wieder auf; der Zustand kommt aus der Begleitdatei.
        m_befehle["neustart"] = [this](const QJsonObject &) {
            const QString pfad = m_fenster.pfad();
            verlange(!pfad.isEmpty(), QStringLiteral("Veranstaltung ist nicht gespeichert"));
            QString fehler;
            verlange(m_fenster.speichereJetzt(&fehler), fehler);
            m_fenster.schliesseTurnierfenster();
            m_fenster.schliesseDatei();
            verlange(m_fenster.oeffneVeranstaltungsdatei(pfad, &fehler), fehler);
            return QJsonObject{};
        };
    }

    // Großturnier (tests/behave/grossturnier): mehrere Prüfstände als eigene Rechner, dazwischen eine Strecke, die
    // sich stören lässt. Anders als bei „arbeitsplatz“ läuft jeder Rechner in einem eigenen Prozess und kann ausfallen.
    void befehleGrossturnier()
    {
        const auto betrieb = [this](const QString &name, const QString &ordner) {
            if (!m_netz) {
                m_netz = std::make_unique<netz::Speichernetz>(); // keine Ankündigung über UDP, verbunden wird über die Adresse
                // „ordner“: Schlüssel und angeheftete Rechner bleiben dort über einen Neustart, wie auf einem echten Rechner.
                Netzeinstellungen e = Netzeinstellungen::laden(ordner.isEmpty() ? m_ordner.filePath(QStringLiteral("netz")) : ordner);
                e.rechnerName = name;
                e.dienstPort = 0;
                auto *b = new Netzbetrieb(e, m_fenster.netz());
                b->setzeKanal(m_netz->neuerKanal(b));
                b->setzeDienstAdresse(QHostAddress::LocalHost);
                b->setzeFluechtig(ordner.isEmpty());
                m_fenster.netz()->rueckfrage = [this](const QString &t, const QString &x) {
                    const bool ja = antworte(t, x);
                    m_netzmeldungen << QString(t + QStringLiteral(": ") + x + (ja ? QStringLiteral(" [ja]") : QStringLiteral(" [nein]")));
                    return ja;
                };
                m_fenster.netz()->hinweis = [this](const QString &t, const QString &x) { m_netzmeldungen << QString(t + QStringLiteral(": ") + x); };
                m_fenster.netz()->setzeBetrieb(b);
                connect(b, &Netzbetrieb::checkinErgebnis, this, [this](const QString &kennung, bool gebucht, const QString &grund) {
                    if (const auto x = m_buchungen.find(kennung); x != m_buchungen.end())
                        x->second = {{"antwort", true}, {"gebucht", gebucht}, {"grund", grund}, {"ms", static_cast<double>(m_buchungsuhr.elapsed())}};
                });
            }
            return m_fenster.netz()->betrieb();
        };
        // „tun“: bereitstellen (Antwort: Verbindungstext), verbinden (Text, dazu Port der gestörten Strecke), sonst nur der Stand.
        m_befehle["netz"] = [this, betrieb](const QJsonObject &o) {
            const QString tun = o["tun"].toString();
            if (tun == QLatin1String("bereitstellen")) {
                betrieb(o["name"].toString(), o["ordner"].toString());
                QString fehler;
                verlange(m_fenster.netz()->bereitstellen(&fehler), fehler);
            } else if (tun == QLatin1String("verbinden")) {
                Netzbetrieb *b = betrieb(o["name"].toString(), o["ordner"].toString());
                b->starte();
                auto ziel = Netzbetrieb::ausVerbindungstext(o["text"].toString());
                verlange(ziel.has_value(), QStringLiteral("kein Verbindungstext"));
                ziel->adresse = QStringLiteral("127.0.0.1");
                ziel->port = static_cast<quint16>(o["port"].toInt(ziel->port));
                verlange(m_fenster.netz()->verbindeMit(*ziel), QStringLiteral("verbindet nicht"));
                verlange(warte([&] { return b->empfangen().has_value() && m_fenster.nurAnsicht(); }, o["frist"].toInt(15000)),
                         QStringLiteral("bekommt den Stand nicht"));
            } else if (tun == QLatin1String("trennen")) {
                m_fenster.netz()->beenden(false);
            }
            verlange(m_netz != nullptr, QStringLiteral("dieser Rechner ist nicht im Netz"));
            Netzbetrieb *b = m_fenster.netz()->betrieb();
            static constexpr const char *farben[] = {"grün", "gelb", "rot"};
            return QJsonObject{{"text", b->modus() == Netzbetrieb::Modus::Hauptrechner ? b->verbindungstext() : QString()},
                               {"ampel", QString::fromUtf8(farben[static_cast<int>(b->ampel())])}, {"status", b->statusText()},
                               {"arbeitsplaetze", b->arbeitsplatzAnzahl()}, {"checkinMoeglich", b->checkinMoeglich()},
                               {"unterwegs", b->checkinsUnterwegs()}, {"meldungen", std::exchange(m_netzmeldungen, {})}};
        };
        // Check-ins buchen wie der Check-in-Platz: am Arbeitsplatz über das Netz, am Hauptrechner direkt. Alle werden
        // sofort gestellt; zurück kommt je Buchung, ob und wann sie bestätigt war. Ohne „stellen“ nur die letzten Antworten.
        m_befehle["checkinBuchen"] = [this](const QJsonObject &o) {
            if (o.contains("stellen")) {
                m_buchungen.clear();
                m_buchungsfolge.clear();
                m_buchungsuhr.start();
                for (const QJsonValue &w : o["stellen"].toArray()) {
                    Checkinbuchung b;
                    b.kennung = QUuid::createUuid().toString(QUuid::WithoutBraces).toStdString();
                    b.zeitpunkt = QDateTime::currentDateTime().toString(Qt::ISODate).toStdString();
                    b.starterId = w["starter"].toInt();
                    for (const QJsonValue &t : w["turniere"].toArray()) {
                        Checkinbuchung::Eintrag e;
                        e.turnierId = t.toInt();
                        b.eintraege.push_back(e);
                    }
                    const QString kennung = q(b.kennung);
                    m_buchungsfolge << kennung;
                    m_buchungen[kennung] = {{"antwort", false}, {"gebucht", false}};
                    QString grund;
                    if (m_fenster.nurAnsicht()) {
                        if (!m_fenster.netz()->betrieb()->checkinStellen(b, &grund))
                            m_buchungen[kennung] = {{"antwort", true}, {"gebucht", false}, {"grund", grund}, {"ms", static_cast<double>(m_buchungsuhr.elapsed())}};
                    } else {
                        const bool ok = m_fenster.bucheCheckin(b, &grund);
                        m_buchungen[kennung] = {{"antwort", true}, {"gebucht", ok}, {"grund", grund}, {"ms", static_cast<double>(m_buchungsuhr.elapsed())}};
                    }
                }
            }
            warte([this] { return std::all_of(m_buchungen.begin(), m_buchungen.end(), [](const auto &x) { return x.second["antwort"].toBool(); }); },
                  o["frist"].toInt(15000));
            QJsonArray a;
            for (const QString &k : m_buchungsfolge)
                a << m_buchungen[k];
            return QJsonObject{{"buchungen", a}};
        };
        // Lässt sich das Turnier an diesem Rechner öffnen und führen? „frist“: so lange auf die Sperre warten.
        m_befehle["turnierSchliessen"] = [this](const QJsonObject &o) {
            const int id = v().turniere[static_cast<size_t>(index(o))].id;
            for (TurnierFenster *f : m_fenster.turnierfenster())
                if (f->turnierId() == id)
                    f->close();
            Netzbetrieb *b = m_fenster.netz()->betrieb();
            verlange(warte([&] { return !b->haeltSperre(id); }, 5000), QStringLiteral("Turnier bleibt gehalten"));
            return QJsonObject{{"ok", true}};
        };
        m_befehle["turnierOeffnen"] = [this](const QJsonObject &o) {
            TurnierFenster *f = m_fenster.oeffneTurnierfenster(index(o));
            if (!f)
                return QJsonObject{{"offen", false}, {"fuehrt", false}};
            Netzbetrieb *b = m_fenster.netz()->betrieb();
            warte([&] { return b->haeltSperre(f->turnierId()); }, o["frist"].toInt(10000));
            const auto *ohne = f->findChild<QLabel *>(QStringLiteral("ohneVerbindung"));
            return QJsonObject{{"offen", true}, {"fuehrt", b->haeltSperre(f->turnierId()) && f->ablauf()->isEnabled()},
                               {"hinweis", sperrhinweis(f)}, {"ohneVerbindung", ohne && ohne->isVisibleTo(f) ? ohne->text() : QString()},
                               {"offeneAenderungen", b->offeneAenderungen(f->turnierId())}};
        };
        // Turnierleitung am Hauptrechner: Bearbeitung eines hängenden Rechners freigeben (Netzwerkstatus).
        m_befehle["sperreAufheben"] = [this](const QJsonObject &o) {
            return QJsonObject{{"ok", m_fenster.netz()->betrieb()->sperreAufheben(turnier(o).id)}};
        };
        m_befehle["pruefliste"] = [this](const QJsonObject &) {
            QJsonArray a;
            for (const GesicherteEingabe &e : gesicherteEingaben(m_fenster.netz()->betrieb()->einstellungen().datenOrdner))
                a << QJsonObject{{"bereich", e.bereich}, {"grund", e.grund}, {"stand", e.stand}};
            return QJsonObject{{"eintraege", a}};
        };
        // Testmodus (docs/testmodus.md): die laufende Runde zufällig werten bzw. bis zur Endrunde durchlaufen.
        m_befehle["zufall"] = [this](const QJsonObject &o) {
            AblaufSeite *a = fenster(o).ablauf();
            a->setzeStartwert(static_cast<unsigned>(o["startwert"].toInt(1)));
            const bool ok = o["bisEndrunde"].toBool() ? a->laufeBisEndrunde() : (a->fuelleZufaellig(), true);
            return ablaufstand(o, ok);
        };
        m_befehle["fensterZu"] = [this](const QJsonObject &) {
            m_fenster.schliesseTurnierfenster();
            return QJsonObject{};
        };
        // Urkunden auf ein Ausgabegerät geben. „pfad“ steht für den Drucker: Lässt er sich nicht beschreiben, ist er ausgefallen.
        m_befehle["urkunden"] = [this](const QJsonObject &o) {
            Urkundenauftrag a;
            a.turnierIndex = index(o);
            a.auswahl = o.contains("von") ? Urkundenauftrag::Auswahl::Plaetze : Urkundenauftrag::Auswahl::Alle;
            a.von = o["von"].toInt(1);
            a.bis = o["bis"].toInt(a.von);
            const Dokument d = urkunden(v(), a);
            QString fehler;
            const int seiten = speicherePdf(d, o["pfad"].toString(), &fehler);
            return QJsonObject{{"seiten", seiten}, {"grund", d.fehler.isEmpty() ? fehler : d.fehler}};
        };
    }

    QByteArray geheimnis() const { return {reinterpret_cast<const char *>(m_geheimnis.data()), kLizenzGeheimnisBytes}; }

    static inline const QString kLizenzinhaber = QStringLiteral("Prüfstand");
    std::array<quint32, kLizenzGeheimnisBytes / 4> m_geheimnis{};
    QString m_schluessel;
    QTemporaryDir m_ordner;
    Hauptfenster m_fenster;
    std::unique_ptr<netz::Speichernetz> m_netz;
    std::unique_ptr<Hauptfenster> m_arbeitsplatz;
    std::map<QString, QJsonObject> m_buchungen; // Check-ins von „checkinBuchen“ mit ihrer Antwort
    QStringList m_buchungsfolge;
    QElapsedTimer m_buchungsuhr;
    std::map<QString, Befehl> m_befehle;
    QJsonArray m_fragen;
    QJsonArray m_netzmeldungen; // seit dem letzten „netz“, auch was zwischen zwei Befehlen kam
    bool m_fuelltSelbst = false; // ein Befehl bedient den nächsten Dialog, der Ereignisfilter lässt ihn in Ruhe
    QVariantList m_antworten;
    bool m_vorgabe = false;
    QJsonObject m_feedEingabe;
    bool m_feedAngenommen = false;
    QStringList m_eingaben, m_kennwoerter;
    QStringList m_angebot; // zuletzt zur Wahl gestellte Runden
    QUrl m_wdsf;
    QString m_token;
};

} // namespace

int starteZertifizierungspruefstand()
{
    auto stand = std::make_shared<Zertifizierungspruefstand>();
    // Lesen blockiert, darum in einem eigenen Faden; ausgeführt wird im Hauptfaden.
    std::thread leser([stand] {
        std::string zeile;
        while (std::getline(std::cin, zeile))
            QMetaObject::invokeMethod(qApp, [stand, roh = QByteArray::fromStdString(zeile)] {
                const QJsonObject aus = stand->fuehreAus(QJsonDocument::fromJson(roh).object());
                std::cout << QJsonDocument(aus).toJson(QJsonDocument::Compact).toStdString() << std::endl;
            });
        QMetaObject::invokeMethod(qApp, [] { QCoreApplication::exit(0); });
    });
    const int rc = QCoreApplication::exec();
    leser.join();
    return rc;
}

} // namespace tz
