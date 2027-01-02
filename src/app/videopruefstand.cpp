// Prüfstand der Videoausgabe für `--video-pruefstand`: nimmt je Zeile einen
// Befehl als JSON von der Standardeingabe und antwortet mit einer Zeile JSON.
// Bedient wird dasselbe Steuerfenster wie im Programm, nur ohne Anzeige; die
// Behave-Tests in tests/behave fahren darüber die Anforderungen an die
// Fernsehgrafik ab. Es gibt nur erfundene Beispieldaten.
#include "videoausgabe.h"
#include "videofernsteuerung.h"
#include "videolagen.h"
#include "videotasten.h"

#include "demo.h"
#include "daten/regelwerkdatei.h"
#include "kern/ablauf.h"
#include "kern/ajs.h"
#include "kern/auswertung.h"
#include "sprache.h"
#include "kern/formation.h"
#include "kern/gesamtergebnis.h"
#include "kern/regelfassung.h"
#include "kern/solofinale.h"
#include "kern/stammdaten.h"
#include "kern/zeitplan.h"

#include <QAbstractButton>
#include <QAbstractSpinBox>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QImage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QKeyEvent>
#include <QKeySequenceEdit>
#include <QLabel>
#include <QMessageBox>
#include <QPainter>
#include <QPushButton>
#include <QRegularExpression>
#include <QSettings>
#include <QScrollArea>
#include <QShortcut>
#include <QTimer>
#include <QToolButton>
#include <QWheelEvent>

#include <algorithm>
#include <cmath>
#include <iostream>
#include <memory>
#include <string>
#include <thread>

namespace tz {

namespace {

QJsonObject alsJson(const Videoszene &s)
{
    static const char *const formen[] = {"leer", "bauchbinde", "liste", "nummern", "tafel", "uhr", "podest", "punkte"};
    QJsonArray zeilen;
    for (const Videozeile &z : s.zeilen)
        zeilen << QJsonObject{{"links", z.links}, {"mitte", z.mitte}, {"rechts", z.rechts}, {"rechtsUnten", z.rechtsUnten},
                              {"rang", z.rang}, {"flagge", z.flagge}, {"kuerzel", z.kuerzel}, {"nummer", z.nummer}, {"nation", z.nation}, {"hervor", z.hervor}, {"werte", QJsonArray::fromStringList(z.werte)}};
    return {{"form", QLatin1String(formen[static_cast<int>(s.form)])}, {"kennung", s.kennung}, {"titel", s.titel},
            {"oberzeile", s.oberzeile}, {"untertitel", s.untertitel}, {"hervorgehoben", s.hervorgehoben}, {"flagge", s.flagge},
            {"zeilen", zeilen}, {"spalten", QJsonArray::fromStringList(s.spalten)}, {"summenspalte", s.summenspalte}, {"legende", s.legende},
            {"rang", s.rang}, {"sieger", s.sieger}, {"nummern", QJsonArray::fromStringList(s.nummern)}, {"danachTitel", s.danachTitel}, {"danach", QJsonArray::fromStringList(s.danach)}, {"seiten", s.seiten},
            {"ohneLand", ohneLand(s.untertitel, s)}, {"nation", s.felder.value(QStringLiteral("nation"))}, {"hinweis", s.hinweis}, {"herkunftHinweis", s.herkunftHinweis}, {"tafel1", s.ecke1}, {"tafel2", s.ecke2}};
}

class Pruefstand {
public:
    QJsonObject fuehreAus(const QJsonObject &o);

private:
    void neu(const QJsonObject &farben);
    void oeffne(); // Steuerfenster neu, Einstellungen bleiben
    bool lage(const QString &name, QString *grund);
    QJsonObject stand() const;
    // Beantwortet das nächste Rückfragefenster; ohne Antwort wird abgebrochen.
    void beantworte(const QString &antwort);
    Turnier &t() { return m_v->turniere.at(0); }
    Runde &endrunde() { return t().runden.back(); }

    std::unique_ptr<Veranstaltung> m_v;
    std::unique_ptr<VideoSteuerung> m_st;
    std::unique_ptr<VideoFernsteuerung> m_fern;
    QHash<QString, Videoszene> m_gemerkt;
    QString m_frage; // Text der letzten Rückfrage
    int m_fragen = 0;
};

void Pruefstand::neu(const QJsonObject &farben)
{
    richteSpracheEin(Oberflaechensprache::Deutsch);
    m_fern.reset();
    if (m_st)
        m_st->setzeAusgabeAktiv(false);
    m_st.reset();
    QSettings().remove(QStringLiteral("video"));
    for (auto it = farben.begin(); it != farben.end(); ++it)
        QSettings().setValue(QStringLiteral("video/") + it.key(), it.value().toVariant());
    m_v = std::make_unique<Veranstaltung>(druckDemo());
    m_gemerkt.clear();
    m_frage.clear();
    m_fragen = 0;
    oeffne();
}

void Pruefstand::oeffne()
{
    m_fern.reset();
    m_st.reset();
    m_st = std::make_unique<VideoSteuerung>(*m_v);
    m_st->setzeVorschaumodus(true); // Vorgabe der Szenarien, Befehl „vorschaumodus“ schaltet um
    m_st->speichereVorlagen = [this](const QList<Videovorlage> &liste, const QString &wahl) { setzeVideovorlagen(*m_v, liste, wahl); };
    m_st->speichereTurniervorlage = [this](int turnier, const QString &k) { m_v->turniere.at(static_cast<std::size_t>(turnier)).videovorlage = k.toStdString(); };
    m_st->setAttribute(Qt::WA_DontShowOnScreen);
    m_st->show();
    m_st->setzeTurnier(0);
}

// Stellt eine Turnierlage her, wie sie im Betrieb durch Eingaben entsteht.
bool Pruefstand::lage(const QString &name, QString *grund)
{
    if (!stelleVideolage(*m_v, name, QDateTime::currentDateTime(), grund))
        return false;
    m_st->aktualisiere();
    return true;
}

QJsonObject Pruefstand::stand() const
{
    const Videowahl w = m_st->wahl(), s = m_st->sendewahl();
    const auto wahl = [](const Videowahl &x) {
        return QJsonObject{{"bild", videobildName(x.bild)}, {"turnier", x.turnier}, {"runde", x.runde}, {"tanz", x.tanz}, {"gruppe", x.gruppe},
                           {"startnummer", x.startnummer}, {"platz", x.platz}, {"seite", x.seite}};
    };
    const auto text = [this](const char *name) {
        const auto *l = m_st->findChild<QLabel *>(QLatin1String(name));
        return l ? l->text() : QString();
    };
    const auto *test = m_st->findChild<QPushButton *>(QStringLiteral("videotestbild"));
    QJsonObject gesperrt;
    for (const Videobild b : videoknopfbilder())
        for (const auto *k : m_st->findChildren<QPushButton *>())
            if (k->accessibleName() == videobildName(b) && !k->isEnabled())
                gesperrt.insert(videobildName(b), k->toolTip());
    QJsonArray feld;
    for (int nr : m_v->turniere.at(0).runden.back().startnummern)
        feld << nr;
    const int stufe = static_cast<int>(m_st->freigabe());
    const auto *vorschlag = m_st->findChild<QPushButton *>(QStringLiteral("videovorschlag"));
    return {{"vorlage", m_st->geltendeVorlage()},
            {"vorlagenInDatei", static_cast<int>(m_v->videovorlagen.size())},
            {"vorschlag", vorschlag && !vorschlag->isHidden() ? vorschlag->text() : QString()},
            {"wahl", wahl(w)},
            {"sendewahl", wahl(s)},
            {"vorschau", alsJson(m_st->szene())},
            {"sendung", alsJson(m_st->sendeszene())},
            {"rundenname", w.turnier == 0 ? videoRundenName(*m_v, m_v->turniere.at(0), w.runde) : QString()},
            {"runden", static_cast<int>(m_v->turniere.at(0).runden.size())},
            {"endrundenfeld", feld},
            {"freigabe", stufe == 0 ? "gesperrt" : stufe == 1 ? "Siegerehrung" : "alles"},
            {"ausgabe", m_st->ausgabeAktiv()},
            {"ausgabeszene", m_st->ausgabe() ? alsJson(m_st->ausgabe()->szene()) : QJsonObject()},
            {"ausgabeSichtbar", m_st->ausgabe() && m_st->ausgabe()->isVisible()},
            {"bewegt", m_st->ausgabe() && m_st->ausgabe()->laeuft()},
            {"testbild", test && test->isChecked()},
            {"tafel", m_st->ecke()},
            {"automatik", m_st->automatikAn()},
            {"hinweise", text("videohinweis")},
            {"sendetitel", text("videosendetitel")},
            {"balken", m_st->sendegestaltung().balkenVon.name()},
            {"frage", m_frage},
            {"gesperrt", gesperrt},
            {"fragen", m_fragen}};
}

void Pruefstand::beantworte(const QString &antwort)
{
    QTimer::singleShot(0, m_st.get(), [this, antwort] {
        auto *frage = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
        if (!frage)
            return;
        ++m_fragen;
        m_frage = frage->text();
        for (QAbstractButton *k : frage->buttons())
            if ((frage->buttonRole(k) == QMessageBox::RejectRole) == (antwort != QLatin1String("ja")))
                return k->click();
        frage->reject();
    });
}

// Gruppen und Einblendungen, wie sie auf dem Schirm stehen: gelesen an der Lage
// der Felder, nicht an der Liste, aus der sie gebaut sind.
template<typename Feld>
QJsonArray knopfordnung(const QWidget &fenster)
{
    struct Stueck {
        QPoint ort;
        QString name;
    };
    const auto ort = [&](const QWidget *w) { return w->mapTo(&fenster, QPoint(0, 0)); };
    const auto lies = [](const Stueck &a, const Stueck &b) { return std::pair(a.ort.y(), a.ort.x()) < std::pair(b.ort.y(), b.ort.x()); };
    QList<Stueck> titel;
    for (const auto *l : fenster.findChildren<QLabel *>(QStringLiteral("videogruppe")))
        titel << Stueck{ort(l), l->text()};
    std::sort(titel.begin(), titel.end(), [](const Stueck &a, const Stueck &b) { return std::pair(a.ort.x(), a.ort.y()) < std::pair(b.ort.x(), b.ort.y()); });
    QList<QList<Stueck>> felder(titel.size());
    const QList<Videobild> bilder = videoknopfbilder();
    for (const auto *f : fenster.findChildren<Feld *>()) {
        const bool einblendung = std::any_of(bilder.begin(), bilder.end(), [&](Videobild b) { return videobildName(b) == f->accessibleName(); });
        qsizetype zu = -1; // letzte Überschrift darüber in derselben oder einer Spalte links davon
        for (qsizetype i = 0; i < titel.size(); ++i)
            if (titel.at(i).ort.x() <= ort(f).x() && titel.at(i).ort.y() < ort(f).y())
                zu = i;
        if (einblendung && zu >= 0)
            felder[zu] << Stueck{ort(f), f->accessibleName()};
    }
    QJsonArray aus;
    for (qsizetype i = 0; i < titel.size(); ++i) {
        std::sort(felder[i].begin(), felder[i].end(), lies);
        QJsonArray namen;
        for (const Stueck &s : std::as_const(felder[i]))
            namen << s.name;
        aus << QJsonArray{titel.at(i).name, namen};
    }
    return aus;
}

QJsonObject Pruefstand::fuehreAus(const QJsonObject &o)
{
    const QString was = o.value("befehl").toString();
    const QString wert = o.value("wert").toString();
    const auto fehler = [](const QString &grund) { return QJsonObject{{"fehler", grund}}; };
    bool ok = true;
    if (was == QLatin1String("neu"))
        neu(o.value("gestaltung").toObject());
    if (!m_st)
        return fehler(QStringLiteral("Zuerst „neu“."));
    if (was == QLatin1String("belege")) { // wie der Tastendialog, danach das Fenster frisch geöffnet
        Videotasten tasten = ladeVideotasten();
        for (const Videobild b : videoknopfbilder())
            if (videobildName(b) == wert)
                tasten.insert(b, QKeySequence(o.value("taste").toString(), QKeySequence::PortableText));
        if (const QString grund = videotastenfehler(tasten); !grund.isEmpty())
            return fehler(grund);
        speichereVideotasten(tasten);
        oeffne();
    }
    VideoSteuerung &st = *m_st;

    const auto szene = [&](const QString &name) {
        return name == QLatin1String("vorschau") ? st.szene() : name == QLatin1String("sendung") ? st.sendeszene()
            : name == QLatin1String("ausgabe") && st.ausgabe() ? st.ausgabe()->szene()
                                                               : m_gemerkt.value(name);
    };
    const QSize groesse(o.value("breite").toInt(1920), o.value("hoehe").toInt(1080));
    const auto male = [&](auto &&zeichne) {
        Videogestaltung g = st.sendegestaltung();
        if (o.value("grund").toString() != QLatin1String("key"))
            g.hintergrund = Videohintergrund::Durchsichtig;
        if (g.video)
            g.video->hole(&g.videobild);
        QImage b(groesse, QImage::Format_ARGB32_Premultiplied);
        b.fill(Qt::transparent);
        {
            QPainter p(&b);
            zeichne(p, b.rect(), g);
        }
        return b.save(o.value("datei").toString());
    };

    if (was == QLatin1String("neu") || was == QLatin1String("belege") || was == QLatin1String("stand")) {
    } else if (was == QLatin1String("lage")) {
        QString grund;
        if (!lage(wert, &grund))
            return fehler(grund);
    } else if (was == QLatin1String("waehle")) {
        ok = false;
        for (int i = 0; i <= static_cast<int>(Videobild::Tanzpunkte); ++i)
            if (videobildName(static_cast<Videobild>(i)) == wert) {
                st.waehle(static_cast<Videobild>(i));
                ok = true;
            }
        if (!ok)
            return fehler(QStringLiteral("Unbekannte Einblendung „%1“.").arg(wert));
    } else if (was == QLatin1String("vorschaumodus")) {
        st.setzeVorschaumodus(o.value("an").toBool());
    } else if (was == QLatin1String("blaettere")) {
        ok = st.blaettere(wert, o.value("um").toInt(1));
    } else if (was == QLatin1String("pfeil")) { // Mausklick auf ◀ ▶ oder den Pfeil des Zahlenfelds
        const int d = o.value("um").toInt(1);
        const QString name = QStringLiteral("videoschritt-") + wert;
        auto *k = st.findChild<QToolButton *>(name + (d > 0 ? QStringLiteral("-vor") : QStringLiteral("-zurueck")));
        auto *zahl = st.findChild<QAbstractSpinBox *>(name);
        if (!k && !zahl)
            return fehler(QStringLiteral("Neben „%1“ steht kein Pfeil.").arg(wert));
        if (o.contains("antwort"))
            beantworte(o.value("antwort").toString());
        if (k)
            k->click();
        else
            zahl->stepBy(d);
        QCoreApplication::processEvents();
    } else if (was == QLatin1String("sende")) {
        if (o.contains("antwort"))
            beantworte(o.value("antwort").toString());
        ok = o.contains("antwort") ? st.sendeMitRueckfrage() : st.sende();
        QCoreApplication::processEvents();
    } else if (was == QLatin1String("ausblenden")) {
        st.nimmWeg();
    } else if (was == QLatin1String("freigabe")) {
        st.setzeErgebnisFreigabe(o.value("an").toBool());
    } else if (was == QLatin1String("aufdecken")) {
        st.setzeAufdecken(o.value("sekunden").toInt());
    } else if (was == QLatin1String("einteilungnamen")) {
        st.setzeEinteilungNamen(o.value("an").toBool());
    } else if (was == QLatin1String("autoaus")) {
        st.setzeAutoAus(o.value("sekunden").toInt());
    } else if (was == QLatin1String("blaettern")) {
        const QString w = o.value("was").toString();
        st.setzeBlaettern(w == QLatin1String("nie")   ? VideoSteuerung::Blaettern::Nie
                          : w == QLatin1String("alle") ? VideoSteuerung::Blaettern::Alle
                                                       : VideoSteuerung::Blaettern::Wertungsgericht,
                          o.value("sekunden").toInt());
    } else if (was == QLatin1String("vorlagengrund")) {
        st.setzeVorlagengrund(wert == QLatin1String("ohne")    ? VideoSteuerung::Vorlagengrund::Ohne
                              : wert == QLatin1String("video") ? VideoSteuerung::Vorlagengrund::Video
                                                               : VideoSteuerung::Vorlagengrund::Bild,
                              o.value("datei").toString());
        // Erstes Bild oder Fehler abwarten.
        QElapsedTimer z;
        z.start();
        while (st.videoLaedt() && z.elapsed() < 10000)
            QCoreApplication::processEvents(QEventLoop::AllEvents | QEventLoop::WaitForMoreEvents, 20);
    } else if (was == QLatin1String("automatik")) {
        st.findChild<QCheckBox *>(QStringLiteral("videoautomatik"))->setChecked(o.value("an").toBool());
    } else if (was == QLatin1String("automatik spulen")) { // jede Einblendung nur einmal, in Reihenfolge
        QJsonArray gesehen;
        QString zuletzt;
        for (int i = 0; i < o.value("sekunden").toInt(); ++i) {
            st.spuleAutomatik(1);
            const QString jetzt = QString::fromUtf8(QJsonDocument(alsJson(st.sendeszene())).toJson()) + videobildName(st.sendewahl().bild);
            if (jetzt == zuletzt)
                continue;
            zuletzt = jetzt;
            if (st.sendeszene().form != Videoform::Leer)
                gesehen << QJsonObject{{"bild", videobildName(st.sendewahl().bild)}, {"ab", i + 1}, {"szene", alsJson(st.sendeszene())}};
        }
        QJsonObject aus = stand();
        aus.insert("ok", true);
        aus.insert("gesehen", gesehen);
        return aus;
    } else if (was == QLatin1String("ausgabe")) {
        st.setzeAusgabeAktiv(o.value("an").toBool());
    } else if (was == QLatin1String("schliesse ausgabe")) {
        beantworte(o.value("antwort").toString());
        ok = st.ausgabe() && st.ausgabe()->close();
        QCoreApplication::processEvents();
    } else if (was == QLatin1String("starte weg")) {
        QString grund;
        ok = st.starteWeg(wert, &grund);
        if (!ok)
            return fehler(grund);
    } else if (was == QLatin1String("knopf")) {
        QPushButton *k = nullptr;
        for (QPushButton *x : st.findChildren<QPushButton *>())
            if (x->text().remove(QLatin1Char('&')) == wert)
                k = x;
        if (!k)
            return fehler(QStringLiteral("Den Knopf „%1“ gibt es nicht.").arg(wert));
        beantworte(o.value("antwort").toString());
        k->click();
        QCoreApplication::processEvents();
    } else if (was == QLatin1String("taste")) {
        // Ohne sichtbares Fenster kommen Kürzel nicht über das System an.
        const QKeySequence taste(wert, QKeySequence::PortableText);
        if (o.contains("antwort"))
            beantworte(o.value("antwort").toString());
        ok = false;
        for (QShortcut *k : st.findChildren<QShortcut *>())
            if (k->key() == taste && !ok) {
                emit k->activated();
                ok = true;
            }
        for (QAbstractButton *k : st.findChildren<QAbstractButton *>())
            if (!ok && k->shortcut() == taste) {
                k->click();
                ok = true;
            }
        if (!ok)
            return fehler(QStringLiteral("Auf der Taste %1 liegt nichts.").arg(wert));
    } else if (was == QLatin1String("tippe")) {
        for (const QChar c : wert) {
            const bool eingabe = c == QLatin1Char('\n');
            QKeyEvent k(QEvent::KeyPress, eingabe ? static_cast<int>(Qt::Key_Return) : static_cast<int>(c.unicode()), Qt::NoModifier, QString(c));
            QCoreApplication::sendEvent(&st, &k);
        }
    } else if (was == QLatin1String("bildschirm")) {
        // „weg“ und „da“ melden, was das System beim Abziehen und Anstecken meldet.
        auto *wahl = st.findChild<QComboBox *>(QStringLiteral("videobildschirm"));
        const auto schirme = QGuiApplication::screens();
        if (wert == QLatin1String("weg"))
            emit qApp->screenRemoved(schirme.last());
        else if (wert == QLatin1String("da"))
            emit qApp->screenAdded(schirme.last());
        else
            wahl->setCurrentIndex(wahl->count() - 1);
        QCoreApplication::processEvents();
    } else if (was == QLatin1String("tafel")) {
        st.schalteEcke(o.value("an").toBool());
    } else if (was == QLatin1String("infotext")) {
        st.setzeInfotext(wert, o.value("zeile2").toString());
    } else if (was == QLatin1String("pause")) {
        st.setzePause(QTime::fromString(wert, QStringLiteral("HH:mm:ss")), o.value("mit").toString());
    } else if (was == QLatin1String("offizieller")) {
        ok = st.blaettere(QStringLiteral("offizieller"), o.value("um").toInt(1));
    } else if (was == QLatin1String("nation")) { // aller Offiziellen; dazu die des Ausrichters
        for (Funktionaer &x : m_v->funktionaere)
            x.verein.nation = wert.toStdString();
        m_v->ausrichter.nation = o.value("ausrichter").toString().toStdString();
        m_v->ausrichter.ltv.clear();
        m_v->veranstalter = m_v->ausrichter;
        st.aktualisiere();
    } else if (was == QLatin1String("mausrad")) {
        // Über jeder Auswahlliste und jedem Zahlenfeld einmal drehen.
        for (QWidget *x : st.findChildren<QWidget *>())
            if (qobject_cast<QComboBox *>(x) || qobject_cast<QAbstractSpinBox *>(x)) {
                const QPointF mitte = QRectF(x->rect()).center();
                QWheelEvent e(mitte, x->mapToGlobal(mitte), QPoint(), QPoint(0, -120), Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
                QCoreApplication::sendEvent(x, &e);
            }
    } else if (was == QLatin1String("warte")) {
        QEventLoop schleife;
        QTimer::singleShot(o.value("ms").toInt(), &schleife, &QEventLoop::quit);
        schleife.exec();
    } else if (was == QLatin1String("sprache")) { // nur die Einblendungen, die Steuerung bleibt deutsch
        richteSpracheEin(Oberflaechensprache::Englisch);
        st.aktualisiere();
    } else if (was == QLatin1String("mehrtaegig")) {
        m_v->datumBis = QDate::fromString(QString::fromStdString(m_v->datumVon), Qt::ISODate).addDays(1).toString(Qt::ISODate).toStdString();
        st.aktualisiere();
    } else if (was == QLatin1String("musik")) { // allen Formationen
        for (Starter &x : m_v->starter)
            if (x.art == StarterArt::Team) {
                x.musikthema = wert.toStdString();
                x.trainer = o.value("trainer").toString().toStdString();
            }
        st.aktualisiere();
    } else if (was == QLatin1String("merke")) {
        Videoszene s = szene(o.value("quelle").toString(QStringLiteral("vorschau")));
        if (o.contains("titel"))
            s.titel = o.value("titel").toString();
        if (o.contains("danachTitel"))
            s.danachTitel = o.value("danachTitel").toString();
        for (const auto &[name, liste] : {std::pair{"nummern", &s.nummern}, std::pair{"danach", &s.danach}})
            if (o.contains(QLatin1String(name)))
                *liste = o.value(QLatin1String(name)).toVariant().toStringList();
        const QJsonObject felder = o.value("felder").toObject();
        for (auto it = felder.begin(); it != felder.end(); ++it)
            s.felder.insert(it.key(), it.value().toString());
        m_gemerkt.insert(wert, s);
    } else if (was == QLatin1String("sprechblase")) {
        const auto *k = st.findChild<QWidget *>(wert);
        if (!k)
            return fehler(QStringLiteral("„%1“ gibt es im Steuerfenster nicht.").arg(wert));
        return {{"ok", true}, {"text", k->toolTip()}};
    } else if (was == QLatin1String("vorlage")) {
        st.waehleVorlage(wert);
    } else if (was == QLatin1String("turniervorlage")) {
        st.waehleTurniervorlage(wert);
    } else if (was == QLatin1String("turnierform")) {
        t().turnierform = wert.toStdString();
        st.aktualisiere();
    } else if (was == QLatin1String("turnier")) {
        st.setzeTurnier(wert.toInt());
    } else if (was == QLatin1String("bild")) {
        nimmGekuerzteTexte();
        ok = male([&](QPainter &p, const QRect &r, const Videogestaltung &g) {
            zeichneVideoszene(p, r, tanzAlsTafel(mitVorlage(szene(wert), st.sendegestaltung().vorlage)), g);
        });
        const Videobinde binde = videoBinde(szene(wert), st.sendegestaltung());
        const QStringList gekuerzt = nimmGekuerzteTexte();
        // Texte der Vorlage, wie sie im Bild stehen (Raster 1920 × 1080); die mitgelieferten Bausteine fehlen darin.
        const Videoszene gezeichnet = tanzAlsTafel(mitVorlage(szene(wert), st.sendegestaltung().vorlage));
        QJsonArray texte;
        for (const Zeichenteil &x : zeichenliste(gezeichnet, st.sendegestaltung()))
            if (x.text)
                texte << QJsonObject{{"name", x.element->name}, {"inhalt", x.inhalt}, {"zeile", x.zeile}, {"groesse", x.groesse}, {"farbe", QJsonArray{x.farbe.red(), x.farbe.green(), x.farbe.blue()}},
                                     {"feld", QJsonArray{x.feld.left(), x.feld.top(), x.feld.right(), x.feld.bottom()}}};
        return {{"ok", ok}, {"zeile", binde.untertitel}, {"namen", QJsonArray::fromStringList(binde.namen)}, {"namensgroesse", binde.namensgroesse},
                {"untergroesse", binde.untergroesse}, {"logobreite", binde.logobreite}, {"gekuerzt", QJsonArray::fromStringList(gekuerzt)}, {"texte", texte}};
    } else if (was == QLatin1String("uebergang")) {
        const auto gestaltet = [&](const char *was) { // wie im Ausgabefenster: mit dem Layout der gewählten Vorlage
            return tanzAlsTafel(mitVorlage(szene(o.value(QLatin1String(was)).toString()), st.sendegestaltung().vorlage));
        };
        const Videoszene von = gestaltet("von"), nach = gestaltet("nach");
        const double dauer = videouebergangDauer(von, nach);
        if (o.contains("datei"))
            ok = male([&](QPainter &p, const QRect &r, const Videogestaltung &g) {
                zeichneVideouebergang(p, r, von, nach, dauer * o.value("anteil").toDouble(), g);
            });
        QJsonObject aus{{"ok", ok}, {"dauer", dauer}, {"aufbau", videoaufbauDauer(von, nach)}};
        return aus;
    } else if (was == QLatin1String("testbild")) {
        ok = male([&](QPainter &p, const QRect &r, const Videogestaltung &g) {
            zeichneTestbild(p, r, o.value("nummer").toInt(), 50, QStringLiteral("Prüfstand"), g);
        });
    } else if (was == QLatin1String("knopfordnung")) {
        st.resize(1280, 720); // auf einem kleinen Bildschirm
        QCoreApplication::processEvents();
        Videotastendialog d(ladeVideotasten());
        d.setAttribute(Qt::WA_DontShowOnScreen);
        d.show();
        // Die Spalte darf nach unten rollen, aber kein Knopf darf seitlich abgeschnitten sein.
        int spalte = 0;
        for (const auto *r : st.findChildren<QScrollArea *>())
            if (r->findChild<QCheckBox *>(QStringLiteral("videovorschaumodus")))
                spalte = r->viewport()->mapTo(&st, QPoint(0, 0)).x() + r->viewport()->width();
        QJsonArray verdeckt;
        for (const auto *k : st.findChildren<QPushButton *>())
            for (const Videobild b : videoknopfbilder())
                if (k->accessibleName() == videobildName(b) && QRect(k->mapTo(&st, QPoint(0, 0)), k->size()).right() >= spalte)
                    verdeckt << videobildName(b);
        return {{"ok", true},
                {"fenster", knopfordnung<QPushButton>(st)},
                {"dialog", knopfordnung<QKeySequenceEdit>(d)},
                {"breite", st.width()},
                {"hoehe", st.height()},
                {"dialoghoehe", d.height()},
                {"verdeckt", verdeckt}};
    } else if (was == QLatin1String("fernsteuerung")) {
        m_fern = std::make_unique<VideoFernsteuerung>(st, QStringLiteral("probe"));
        m_fern->erlaubeFreigabe(o.value(QStringLiteral("freigabe")).toBool());
        if (!m_fern->starte(0))
            return fehler(QStringLiteral("Die Fernsteuerung startet nicht."));
        QJsonArray adressen;
        for (const auto &a : m_fern->adressen())
            adressen << a.second;
        return {{"ok", true}, {"port", m_fern->port()}, {"adressen", adressen}};
    } else {
        return fehler(QStringLiteral("Unbekannter Befehl „%1“.").arg(was));
    }
    QJsonObject aus = stand();
    aus.insert("ok", ok);
    return aus;
}

} // namespace

void videoOberflaechentest(const std::function<void(bool, const QString &)> &pruefe)
{
    // R2-TV-2: „Cha Cha Cha“ steht in höchstens zwei Zeilen im Spaltenkopf.
    for (const QString &tanz : {QStringLiteral("Cha Cha Cha"), QStringLiteral("Cha-Cha-Cha"), QStringLiteral("Langsamer Walzer"), QStringLiteral("Jive")})
        pruefe(spaltenkopfZeilen(tanz).size() <= 2 && spaltenkopfZeilen(tanz).join(u' ').remove(u' ') == QString(tanz).remove(u' '),
               QStringLiteral("R2-TV-2: „%1“ passt in den Spaltenkopf (%2)").arg(tanz, spaltenkopfZeilen(tanz).join(u'|')));

    // TV3-3: Im Solotanz blättert „nächstes Paar“ in der gelosten Folge, im Gruppentanz nach Startnummer.
    Veranstaltung v;
    v.datumVon = v.datumBis = "2027-03-13";
    Turnier t;
    t.id = 1;
    t.wettbewerbsart = "Einzel";
    t.turnierform = "OT";
    t.startgruppe = "Hauptgruppe";
    t.startklasse = "S";
    t.turnierart = "Latein";
    t.taenze = {"Samba", "Rumba"};
    Runde r;
    r.art = Rundenart::Endrunde;
    r.solotaenze = {"Rumba"};
    for (int nr = 1; nr <= 6; ++nr) {
        Starter s;
        s.id = nr;
        s.partner = {"Paul", "Probe" + std::to_string(nr), "", ""};
        s.partnerin = {"Paula", "Probe" + std::to_string(nr), "", ""};
        v.starter.push_back(s);
        Meldung m;
        m.starterId = m.startnummer = nr;
        m.anwesenheit = Anwesenheit::Anwesend;
        t.meldungen.push_back(m);
        r.startnummern.push_back(nr);
    }
    const std::vector<int> los = {3, 1, 2, 4, 6, 5};
    const bool gelost = setzeSolofolgen(t, r, {los}, "2027-03-13T12:00:00");
    t.runden.push_back(r);
    v.turniere.push_back(t);
    VideoSteuerung st(v);
    st.setzeTurnier(0);
    st.waehle(Videobild::Paar);
    const auto folge = [&st] {
        st.blaettere(QStringLiteral("paar"), -10);
        QList<int> l{st.wahl().startnummer};
        for (int i = 0; i < 5; ++i) {
            st.blaettere(QStringLiteral("paar"), 1);
            l << st.wahl().startnummer;
        }
        return l;
    };
    const QList<int> nachNummer{1, 2, 3, 4, 5, 6}, gelosteFolge(los.begin(), los.end());
    pruefe(gelost && folge() == nachNummer, QStringLiteral("TV3-3: Gruppentanz blättert nach Startnummer"));
    st.blaettere(QStringLiteral("tanz"), 1);
    pruefe(folge() == gelosteFolge, QStringLiteral("TV3-3: Solotanz blättert in der gelosten Folge"));
    st.blaettere(QStringLiteral("tanz"), -1);
    pruefe(folge() == nachNummer, QStringLiteral("TV3-3: zurück im Gruppentanz wieder nach Startnummer"));
}

int starteVideoPruefstand()
{
    auto stand = std::make_shared<Pruefstand>();
    // Lesen blockiert, darum in einem eigenen Faden; ausgeführt wird im Hauptfaden.
    std::thread leser([stand] {
        std::string zeile;
        while (std::getline(std::cin, zeile)) {
            const QByteArray roh = QByteArray::fromStdString(zeile);
            QMetaObject::invokeMethod(qApp, [stand, roh] {
                QJsonParseError f;
                const QJsonDocument d = QJsonDocument::fromJson(roh, &f);
                const QJsonObject aus = d.isObject() ? stand->fuehreAus(d.object()) : QJsonObject{{"fehler", f.errorString()}};
                std::cout << QJsonDocument(aus).toJson(QJsonDocument::Compact).toStdString() << std::endl;
            });
        }
        QMetaObject::invokeMethod(qApp, [] { QCoreApplication::exit(0); });
    });
    const int rc = QCoreApplication::exec();
    leser.join();
    return rc;
}

} // namespace tz
