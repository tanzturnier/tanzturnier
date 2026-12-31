// Werkzeug für ganze Turnierabläufe: Bedienung der Fenster und Geräte. Lesen und Vergleichen: ablauflesenselbsttest.cpp.
#include "ablaufwerkzeugselbsttest.h"

#include "ablaufseite.h"
#include "auswahl.h"
#include "digiseite.h"
#include "druckoptionen.h"
#include "esvveranstaltung.h"
#include "esvzugang.h"
#include "exportdialoge.h"
#include "hauptfenster.h"
#include "liveexport.h"
#include "starterbezeichnung.h"
#include "stichrundendialog.h"
#include "tanzmaske.h"
#include "turnierfenster.h"
#include "vorschau.h"
#include "zettelleiste.h"

#include "upload/zugangsdaten.h"
#include "esv/esvbestand.h"
#include "kern/ablauf.h"
#include "kern/modell.h"

#include <QAbstractButton>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QElapsedTimer>
#include <QJsonArray>
#include <QJsonDocument>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QMessageBox>
#include <QNetworkProxy>
#include <QNetworkReply>
#include <QPushButton>
#include <QRegularExpression>
#include <QSettings>
#include <QTimer>
#include <QTreeWidget>

#include <algorithm>
#include <utility>

namespace tz::ablauf {

namespace {
QString q(const std::string &s) { return QString::fromStdString(s); }
} // namespace

// --- Zettel -------------------------------------------------------------------

QList<int> nummern(const QString &text)
{
    QList<int> l;
    for (const QString &x : text.split(u' ', Qt::SkipEmptyParts)) {
        const int von = x.section(u'-', 0, 0).toInt(), bis = x.section(u'-', -1).toInt();
        for (int i = von; i <= bis; ++i)
            l << i;
    }
    return l;
}

Zettel kreuze(const QStringList &jeTanz)
{
    Zettel z;
    for (const QString &x : jeTanz) {
        z.emplaceBack();
        for (int nr : nummern(x))
            z.last()[nr] = 1;
    }
    return z;
}

Zettel kreuzeOhne(const QString &feld, const QStringList &jeTanz)
{
    Zettel z;
    for (const QString &x : jeTanz) {
        z.emplaceBack();
        const QList<int> ohne = nummern(x);
        for (int nr : nummern(feld))
            if (!ohne.contains(nr))
                z.last()[nr] = 1;
    }
    return z;
}

Zettel plaetze(const QString &feld, const QStringList &jeTanz)
{
    Zettel z;
    const QList<int> wer = nummern(feld);
    for (const QString &x : jeTanz) {
        z.emplaceBack();
        for (qsizetype i = 0; i < x.size() && i < wer.size(); ++i)
            z.last()[wer[i]] = qMax(0, x[i].digitValue()); // „-“: kein Platz, das Paar tanzt nicht mehr
    }
    return z;
}

// --- Bühne --------------------------------------------------------------------

Buehne::Buehne(Hauptfenster &f, Pruefer pruefe, const QString &name) : m_f(f), m_pruefe(std::move(pruefe)), m_name(name)
{
    m_netz.setProxy(QNetworkProxy::NoProxy);
    m_f.server().setzeBrowserwertung(true); // die Geräte hier sprechen http, ab Werk ist das aus
    m_zeige = qEnvironmentVariableIntValue("TANZTURNIER_ABLAUF_AUSGABEN") > 0;
    m_dialogErsatz = std::exchange(druckoptionenAbfangen(), {}); // im vollen Selbsttest nimmt er sonst jeden Dialog unbedient an
}

Buehne::~Buehne()
{
    warteBis([this] { return m_f.liveExport()->untaetig(); }, 30000); // schreibt noch in den Ordner
    m_f.server().setzeBrowserwertung(browserwertungErlaubt());
    druckoptionenAbfangen() = m_dialogErsatz;
}

const Turnier &Buehne::t() const { return m_f.veranstaltung().turniere.at(static_cast<std::size_t>(m_turnier)); }
AblaufSeite *Buehne::a() const { return m_tf->ablauf(); }

int Buehne::wrId(const QString &kennung) const
{
    for (const Wertungsrichter &w : m_f.veranstaltung().wertungsrichter)
        if (q(w.kennung) == kennung)
            return w.id;
    return 0;
}

void Buehne::warte(int ms) const
{
    QElapsedTimer uhr;
    uhr.start();
    do
        QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
    while (uhr.elapsed() < ms);
}

bool Buehne::warteBis(const std::function<bool()> &fertig, int ms) const
{
    QElapsedTimer uhr;
    uhr.start();
    while (!fertig() && uhr.elapsed() < ms)
        QCoreApplication::processEvents(QEventLoop::AllEvents | QEventLoop::WaitForMoreEvents, 20);
    return fertig();
}

void Buehne::oeffneDatei(const QString &pfad)
{
    QString fehler;
    const bool ok = m_f.oeffneVeranstaltungsdatei(pfad, &fehler);
    pruefe(ok, QStringLiteral("Veranstaltung geöffnet %1").arg(fehler));
    if (!ok)
        qFatal("Ablauf %s: ohne Veranstaltung geht es nicht weiter", qPrintable(m_name)); // jeder weitere Schritt griffe ins Leere
}

void Buehne::oeffne(const QString &pfad, int turnier)
{
    if (m_f.pfad() != pfad)
        oeffneDatei(pfad);
    ExportEinstellungen e;
    e.ordner = m_web.path();
    e.live = true;
    speichereExportEinstellungen(m_f.veranstaltung(), e);
    richteEin(turnier);
    koppleTablet();
}

void Buehne::koppleTablet()
{
    int status = 0;
    m_tablet = http("POST", QStringLiteral("/api/kopplung/leitung"), {{"code", m_f.server().leitung().code()}, {"geraet", "Tablet"}}, {}, &status)["sitzung"].toString();
    pruefe(status == 200 && !m_tablet.isEmpty(), QStringLiteral("Tablet der Turnierleitung gekoppelt"));
}

void Buehne::richteEin(int turnier)
{
    m_turnier = turnier;
    m_tf = m_f.oeffneTurnierfenster(turnier);
    a()->setzeRueckfrage([this](const QString &titel, const QString &text) {
        fragen << titel;
        if (m_zeige)
            printf("    Frage: %s: %s\n", qPrintable(titel), qPrintable(text));
        return true;
    });
    a()->setzeMeldung([this](const QString &, const QString &text) { meldungen << text; });
    a()->setzeStartwert(20270313); // feste Auslosung: gleicher Lauf bei jedem Start
}

void Buehne::oeffneNeu()
{
    const QString pfad = m_f.pfad();
    const QStringList vorher = liesAlles();
    QString fehler;
    const bool zu = m_f.speichereJetzt(&fehler) && m_f.zeigeAuswahl();
    pruefe(zu && m_f.zeigtAuswahl(), QStringLiteral("gespeichert und geschlossen %1").arg(fehler));
    oeffneDatei(pfad);
    richteEin(m_turnier);
    warte(400);
    koppleTablet(); // docs/tablet-turnierleitung.md: endet mit der Veranstaltung; die Digis bleiben angemeldet
    const QStringList nachher = liesAlles();
    QStringList anders;
    for (const QString &x : vorher)
        if (!nachher.contains(x))
            anders << QStringLiteral("vorher: ") + x;
    for (const QString &x : nachher)
        if (!vorher.contains(x))
            anders << QStringLiteral("nachher: ") + x;
    pruefe(anders.isEmpty() && !vorher.isEmpty(), QStringLiteral("nach dem Öffnen sagt jede Ausgabe dasselbe (%1 Aussagen) %2").arg(vorher.size()).arg(anders.join(u'\n')));
}

bool Buehne::weiter(const QString &was, const QStringList &erwarteteFragen)
{
    fragen.clear();
    meldungen.clear();
    const bool ok = a()->weiter();
    if (!ok)
        for (int i = 0; a()->offenePunkte()->isVisibleTo(a()) && i < a()->offenePunkte()->count(); ++i)
            meldungen << a()->offenePunkte()->item(i)->text();
    pruefe(ok && fragen == erwarteteFragen,
           QStringLiteral("%1 (%2; Fragen: %3)").arg(was, (QStringList(a()->statusZeile()->text()) + meldungen).join(QStringLiteral(" · ")),
                                                      fragen.isEmpty() ? QStringLiteral("keine") : fragen.join(QStringLiteral(", "))));
    return ok;
}

void Buehne::imDialog(const std::function<void()> &ausloesen, const std::function<bool(QWidget *)> &bediene)
{
    QList<QWidget *> gesehen;
    bool darin = false;
    QTimer takt;
    connect(&takt, &QTimer::timeout, this, [&] {
        QWidget *d = QApplication::activeModalWidget();
        if (!d || darin || gesehen.contains(d))
            return;
        gesehen << d;
        darin = true;
        QObject::connect(d, &QObject::destroyed, this, [&gesehen, d] { gesehen.removeAll(d); });
        if (!bediene(d)) {
            auto *m = qobject_cast<QMessageBox *>(d);
            pruefe(false, QStringLiteral("unerwarteter Dialog „%1“ %2").arg(d->windowTitle(), m ? m->text() : QString()));
            if (auto *x = qobject_cast<QDialog *>(d))
                x->reject();
            else
                d->close();
        }
        darin = false;
    });
    takt.start(5);
    ausloesen();
}

bool Buehne::klick(QWidget *in, const QString &text)
{
    for (auto *b : in->findChildren<QPushButton *>())
        if (b->isVisibleTo(in) && b->isEnabled() && b->text().startsWith(text)) {
            b->click();
            return true;
        }
    for (auto *b : in->findChildren<QPushButton *>())
        if (b->menu() && b->isVisibleTo(in))
            for (QAction *x : b->menu()->actions())
                if (x->isVisible() && x->isEnabled() && x->text().startsWith(text)) {
                    x->trigger();
                    return true;
                }
    pruefe(false, QStringLiteral("kein Knopf „%1“").arg(text));
    return false;
}

void Buehne::anwesend(int nr, bool da)
{
    // Spalte „Anwesenheit“ ist ein Auswahlfeld je Zeile
    QTableWidget *tab = a()->checkinTabelle();
    for (int z = 0; z < tab->rowCount(); ++z)
        for (int s = 0; s < tab->columnCount(); ++s)
            if (tab->item(z, s) && tab->item(z, s)->text() == QString::number(nr))
                for (int k = 0; k < tab->columnCount(); ++k)
                    if (auto *wahl = qobject_cast<QComboBox *>(tab->cellWidget(z, k))) {
                        const int i = wahl->findText(da ? QStringLiteral("anwesend") : QStringLiteral("fehlt unentschuldigt"), Qt::MatchFixedString);
                        if (i < 0)
                            break;
                        wahl->setCurrentIndex(i);
                        emit wahl->activated(i);
                        return;
                    }
    pruefe(false, QStringLiteral("Check-in: Anwesenheit von %1").arg(nr));
}

void Buehne::nachmeldung(const QString &partner, const QString &partnerin, const QString &verein, const QString &nummer)
{
    imDialog([this] { klick(a(), starterText(m_f.veranstaltung(), t(), QStringLiteral("Paar nachmelden"))); }, [&](QWidget *d) {
        const auto felder = d->findChildren<QLineEdit *>();
        const QStringList texte{partner, partnerin, verein};
        for (qsizetype i = 0; i < texte.size() && i < felder.size(); ++i)
            felder[i]->setText(texte[i]);
        for (QLineEdit *l : felder)
            if (!nummer.isEmpty() && l->placeholderText().startsWith(QStringLiteral("DE-Nummer"))) {
                l->setText(nummer);
                klick(d, QStringLiteral("Aus der ESV ergänzen"));
                pruefe(felder[0]->isReadOnly(), QStringLiteral("Nachmeldung: Starter %1 in der Liste der ESV gefunden").arg(nummer));
            }
        d->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok)->click();
        return true;
    });
}

void Buehne::ausfall(int nr, int abTanz, const QString &art, const QString &grund)
{
    imDialog([this] { klick(a(), QStringLiteral("Ausfall / Disqualifikation")); }, [&](QWidget *d) {
        const auto wahl = d->findChildren<QComboBox *>();
        if (wahl.size() < 3)
            return false;
        wahl[0]->setCurrentIndex(wahl[0]->findText(QString::number(nr), Qt::MatchStartsWith));
        wahl[1]->setCurrentIndex(abTanz < 0 ? wahl[1]->count() - 1 : abTanz);
        wahl[2]->setCurrentIndex(wahl[2]->findText(art, Qt::MatchStartsWith));
        if (auto *l = d->findChild<QLineEdit *>())
            l->setText(grund);
        d->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok)->click();
        return true;
    });
}

void Buehne::wechsleWertungsrichter(const QString &alt, const QString &neu, const QString &grund, const QString &entschieden)
{
    imDialog([this] { a()->wrAusfallAktion()->trigger(); }, [&](QWidget *d) {
        auto *wer = d->findChild<QComboBox *>(QStringLiteral("wrAusfallWer"));
        auto *kandidat = d->findChild<QComboBox *>(QStringLiteral("wrAusfallKandidat"));
        if (!wer || !kandidat)
            return false;
        wer->setCurrentIndex(wer->findData(wrId(alt)));
        d->findChild<QAbstractButton *>(QStringLiteral("wrAusfallErsatz"))->click();
        kandidat->setCurrentIndex(kandidat->findData(wrId(neu)));
        d->findChild<QLineEdit *>(QStringLiteral("wrAusfallGrund"))->setText(grund);
        if (auto *l = d->findChild<QLineEdit *>(QStringLiteral("wrAusfallEntschieden")))
            l->setText(entschieden);
        for (QCheckBox *k : d->findChildren<QCheckBox *>()) // WDSF: Pflichtangabe
            if (k->isVisibleTo(d) && k->isEnabled() && k->text().startsWith(QStringLiteral("Die Chairperson")))
                k->setChecked(true);
        d->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok)->click();
        return true;
    });
}

void Buehne::papier(const QString &wr, const Zettel &z)
{
    ZettelLeiste *leiste = a()->zettelLeiste();
    int stelle = -1;
    for (int i = 0; i < leiste->anzahl(); ++i)
        if (leiste->eintraege()[i].kennung == wr)
            stelle = i;
    if (stelle < 0)
        return pruefe(false, QStringLiteral("Zettel %1 in der Leiste").arg(wr));
    leiste->waehle(stelle);
    ZettelTabelle *tab = a()->zettel();
    if (!tab->isVisibleTo(a())) // bei digitaler Wertung stehen dort zuerst die Digis
        klick(a(), QStringLiteral("Erfassung"));
    if (!tab->isVisibleTo(a()))
        return pruefe(false, QStringLiteral("Zettel %1: Erfassung ist nicht zu sehen").arg(wr));
    const auto taste = [tab](int key, const QString &text) {
        QKeyEvent e(QEvent::KeyPress, key, Qt::NoModifier, text);
        QCoreApplication::sendEvent(tab, &e);
    };
    for (int zeile = 0; zeile < tab->rowCount(); ++zeile) {
        const int nr = QRegularExpression(QStringLiteral("\\d+")).match(tab->verticalHeaderItem(zeile)->text()).captured().toInt();
        for (int d = 0; d < z.size() && d < tab->columnCount(); ++d) {
            tab->setCurrentCell(zeile, d);
            if (const int wert = z[d].value(nr)) {
                for (QChar c : QString::number(wert))
                    taste(Qt::Key_0 + c.digitValue(), c);
            } else {
                taste(Qt::Key_Delete, {});
            }
        }
    }
    a()->zettelFertig()->setChecked(true);
    pruefe(a()->zettelFertig()->isChecked(), QStringLiteral("Papierzettel %1 erfasst").arg(wr));
}

const Veranstaltung &Buehne::veranstaltung() const { return m_f.veranstaltung(); }

QJsonArray Buehne::digiAuftrag(const QString &wr)
{
    return http("GET", QStringLiteral("/api/digi/v1/auftrag"), {}, m_digis.value(wr))["runden"].toArray();
}

QString Buehne::digiSitzung(const QString &wr)
{
    if (!m_digis.contains(wr)) {
        const int id = wrId(wr);
        int status = 0;
        m_digis[wr] = http("POST", QStringLiteral("/api/digi/v1/anmelden"), {{"pin", m_f.server().digi().pin(id)}, {"geraet", QStringLiteral("Digi %1").arg(wr)}}, {}, &status)["sitzung"].toString();
        pruefe(status == 200, QStringLiteral("Digi %1 angemeldet").arg(wr));
    }
    return m_digis[wr];
}

void Buehne::digi(const QString &wr, const Zettel &z)
{
    int status = 0;
    digiSitzung(wr);
    // Das Gerät fragt laufend nach; der Server bekommt eine neue Runde erst mit dem nächsten Takt.
    QJsonArray runden;
    for (int i = 0; i < 20 && runden.isEmpty(); ++i) {
        runden = digiAuftrag(wr);
        if (runden.isEmpty())
            warte(50);
    }
    if (runden.isEmpty())
        return pruefe(false, QStringLiteral("Digi %1 hat keine Runde zu werten").arg(wr));
    const QJsonObject r = runden.last().toObject();
    QJsonArray werte;
    for (const auto &tanz : z) {
        QJsonArray w;
        for (const QJsonValue &nr : r["startnummern"].toArray())
            w.append(tanz.value(nr.toInt()));
        werte.append(w);
    }
    QJsonObject zettel{{"werte", werte}};
    if (r.contains("punkteMax")) { // Formation: Punkte je Wertungsgebiet, aus denen das Gerät Kreuze bzw. Plätze vorschlägt
        QJsonArray gebiete, punkte;
        for (const QJsonValue &g : r["gebiete"].toArray()) {
            QJsonArray zeile;
            for (const QJsonValue &wert : werte.first().toArray())
                zeile.append(r["art"].toString() == QStringLiteral("plaetze") ? (wert.toInt() ? 10 - wert.toInt() : 1) : wert.toInt() ? 8 : 5);
            gebiete.append(g["kuerzel"]);
            punkte.append(zeile);
        }
        zettel["gebiete"] = gebiete;
        zettel["punkte"] = punkte;
    }
    const QString pfad = QStringLiteral("/api/digi/v1/runde/%1/").arg(r["freigabe"].toString());
    int entwurf = 0;
    zettel["revision"] = ++m_revision;
    http("PUT", pfad + QStringLiteral("entwurf"), zettel, m_digis[wr], &entwurf);
    zettel["revision"] = ++m_revision;
    const QJsonObject o = http("POST", pfad + QStringLiteral("absenden"), zettel, m_digis[wr], &status);
    pruefe(entwurf == 200 && status == 200, QStringLiteral("Digi %1 abgesendet %2").arg(wr, (QStringList(o["text"].toString()) + o["meldungen"].toVariant().toStringList()).join(u' ').trimmed()));
}

void Buehne::stichrunde(const QList<Zettel> &jeRichter)
{
    a()->stichrundenKnopf()->click(); // ansetzen, getanzt wird danach
    imDialog([this] { a()->stichrundenKnopf()->click(); }, [&](QWidget *w) {
        auto *d = qobject_cast<StichrundenDialog *>(w);
        if (!d || d->richterZahl() != jeRichter.size())
            return false;
        const std::vector<int> &wer = d->stichrunde().startnummern;
        for (int j = 0; j < jeRichter.size(); ++j)
            for (int tanz = 0; tanz < jeRichter[j].size(); ++tanz)
                for (std::size_t i = 0; i < wer.size(); ++i)
                    d->setzePlatz(j, tanz, static_cast<int>(i), jeRichter[j][tanz].value(wer[i]));
        d->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok)->click();
        return true;
    });
}

void Buehne::unterlagen()
{
    const auto vorher = vorschauAbfangen();
    int gezeigt = 0;
    vorschauAbfangen() = [&gezeigt](const QList<Dokument> &) { ++gezeigt; };
    for (const QString &text : {QStringLiteral("Ergebnisliste erstellen"), QStringLiteral("Turnierbericht erstellen")}) {
        klick(a()->offenePunkte(), text);
        warte(20); // die Liste baut sich danach neu auf
    }
    vorschauAbfangen() = vorher;
    pruefe(gezeigt == 2, QStringLiteral("Ergebnisliste und Turnierbericht erstellt"));
    a()->zettelEingesandt()->setChecked(true);
}

QJsonObject Buehne::http(const char *methode, const QString &pfad, const QJsonObject &rumpf, const QString &sitzung, int *status)
{
    QNetworkRequest r(QUrl(QStringLiteral("http://localhost:%1%2").arg(m_f.server().port()).arg(pfad)));
    r.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
    if (!sitzung.isEmpty())
        r.setRawHeader("Authorization", "Bearer " + sitzung.toLatin1());
    QNetworkReply *a = m_netz.sendCustomRequest(r, methode, rumpf.isEmpty() ? QByteArray() : QJsonDocument(rumpf).toJson(QJsonDocument::Compact));
    warteBis([a] { return a->isFinished(); });
    if (status)
        *status = a->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const QJsonObject o = QJsonDocument::fromJson(a->readAll()).object();
    a->deleteLater();
    return o;
}

// --- ESV -------------------------------------------------------------------------

EsvGegenstelle::EsvGegenstelle(Buehne &b) : m_b(b)
{
    setzeGeheimspeicher(std::make_unique<SitzungsGeheimspeicher>());
    ersetzeEingebautenEsvToken(QString());
    setzeEsvBestandDatei(m_ordner.filePath(QStringLiteral("bestand.tze"))); // Liste der Lizenzträger, nicht in die echte
    EsvZugangSeite zugang;
    const bool laeuft = api.starte();
    zugang.setzeEingabe(api.basis(), QStringLiteral("verein"), QStringLiteral("ganz-geheim"), QStringLiteral("nur-im-speicher"));
    m_b.pruefe(laeuft && zugang.speichere() && esvAdresse() == api.basis(), QStringLiteral("ESV-Nachbau läuft, Zugang eingetragen"));
    exportErsatz().lizenz = [](const QDate &) {
        return Lizenzpruefung{Lizenzbefund::Gueltig, {QStringLiteral("x"), {QStringLiteral("dtv")}, QDate(2026, 1, 1), {}}};
    };
    exportErsatz().rueckfrage = [this](const QString &titel, const QString &) {
        m_b.fragen << titel;
        return true;
    };
}

EsvGegenstelle::~EsvGegenstelle()
{
    exportErsatz() = {};
    QSettings().remove(QStringLiteral("esvNetz"));
    setzeGeheimspeicher(nullptr);
    ersetzeEingebautenEsvToken(std::nullopt);
}

void EsvGegenstelle::setze(const QJsonObject &veranstaltung, const QJsonObject &startliste, const QJsonObject &nachmelder)
{
    api.ersatz["veranstaltung"] = QJsonDocument(veranstaltung).toJson(QJsonDocument::Compact);
    api.ersatz["startliste"] = QJsonDocument(startliste).toJson(QJsonDocument::Compact);
    api.ersatz["starterliste"] = QJsonDocument(nachmelder).toJson(QJsonDocument::Compact);
}

QJsonObject EsvGegenstelle::paar(int id, int startnummer, int turnier, const QString &klasse)
{
    QJsonObject o = EsvAttrappe::vorlageStartliste()["starter"].toArray().first().toObject();
    QJsonArray personen = o["personen"].toArray();
    for (int i = 0; i < personen.size(); ++i) {
        QJsonObject p = personen[i].toObject();
        p["id"] = QStringLiteral("DE2%1").arg(id * 10 + i, 8, 10, QLatin1Char('0'));
        p["vorname"] = i ? QStringLiteral("Dame") : QStringLiteral("Herr");
        p["nachname"] = QStringLiteral("%1%2").arg(i ? QStringLiteral("Probe") : QStringLiteral("Muster")).arg(startnummer);
        personen[i] = p;
    }
    QJsonObject meldung = o["meldungen"].toArray().first().toObject();
    meldung["turnierId"] = turnier;
    meldung["startNr"] = startnummer;
    QJsonObject buch = o["startbuch"].toArray().first().toObject();
    buch["startklasse"] = klasse;
    o["id"] = id;
    o["personen"] = personen;
    o["meldungen"] = turnier ? QJsonArray{meldung} : QJsonArray();
    o["startbuch"] = QJsonArray{buch};
    return o;
}

QJsonObject EsvGegenstelle::lizenztraeger(int nr, const QStringList &lizenzen)
{
    QJsonObject o = EsvAttrappe::vorlageVeranstaltung()["wertungsrichter"].toArray().at(1).toObject();
    o["id"] = QStringLiteral("DE1%1").arg(nr, 8, 10, QLatin1Char('0'));
    o["vorname"] = QStringLiteral("Vor%1").arg(nr);
    o.remove(QStringLiteral("nachname"));
    o["nachame"] = QStringLiteral("Nach%1").arg(nr); // so schreibt es die Doku der ESV
    QJsonObject club = o["club"].toObject();
    club["id"] = 600 + nr;
    club["name"] = QStringLiteral("TC Erfunden %1").arg(nr);
    o["club"] = club;
    o["lizenzen"] = QJsonArray::fromStringList(lizenzen);
    return o;
}

QString EsvGegenstelle::lade(Hauptfenster &f)
{
    f.zeigeAuswahl();
    QStringList berichte;
    m_b.imDialog([&] { m_b.klick(f.auswahlSeite(), QStringLiteral("Aus der ESV")); }, [&](QWidget *w) {
        if (auto *d = qobject_cast<EsvVeranstaltungDialog *>(w)) {
            if (!m_b.warteBis([d] { return d->veranstaltungsliste()->rowCount() > 0; }))
                return false;
            d->veranstaltungsliste()->selectRow(0);
            if (!m_b.warteBis([d] { return d->turnierliste()->topLevelItemCount() > 0 && d->anlegeKnopf()->isEnabled(); })) {
                m_b.pruefe(false, QStringLiteral("ESV-Nachbau: %1").arg(d->meldung()->text()));
                return false;
            }
            d->anlegeKnopf()->click();
            return true;
        }
        if (auto *d = qobject_cast<QDialog *>(w)) { // Bericht der Übernahme
            for (QLabel *l : d->findChildren<QLabel *>())
                berichte << l->text();
            d->accept();
            return true;
        }
        return false;
    });
    m_b.pruefe(!f.pfad().isEmpty() && !f.zeigtAuswahl(), QStringLiteral("Veranstaltung aus der ESV angelegt (%1)").arg(berichte.join(u' ').simplified()));
    return f.pfad();
}

void EsvGegenstelle::melde(Hauptfenster &f, int turnier, const QStringList &erwarteteFehler)
{
    api.rumpf.clear();
    m_b.imDialog([&] { f.oeffneEsvDatei(turnier, false); }, [&](QWidget *w) {
        auto *d = qobject_cast<EsvDialog *>(w);
        if (!d)
            return false;
        QStringList fehler;
        for (const esv::Befund &x : d->befunde())
            if (x.schwere == esv::Schwere::Fehler)
                fehler << x.text;
        bool wieErwartet = fehler.size() == erwarteteFehler.size();
        for (qsizetype i = 0; wieErwartet && i < fehler.size(); ++i)
            wieErwartet = fehler[i].startsWith(erwarteteFehler[i]);
        m_b.pruefe(wieErwartet, QStringLiteral("ESV-Prüfung vor dem Senden: %1").arg(fehler.isEmpty() ? QStringLiteral("keine Fehler") : fehler.join(QStringLiteral(" | "))));
        if (!fehler.isEmpty())
            for (QCheckBox *trotzdem : d->findChildren<QCheckBox *>())
                if (trotzdem->isVisibleTo(d) && trotzdem->text().startsWith(QStringLiteral("Trotz")))
                    trotzdem->setChecked(true);
        d->sendeKnopf()->click();
        m_b.warteBis([d] { return !d->sendet(); });
        m_b.pruefe(d->gesendet(), QStringLiteral("Ergebnis an den ESV-Nachbau gesendet (%1)").arg(d->statusText()));
        d->reject();
        return true;
    });
    m_b.meldung = api.rumpf;
}

} // namespace tz::ablauf
