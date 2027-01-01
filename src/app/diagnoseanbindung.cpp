#include "diagnoseanbindung.h"

#include "daten/speicher.h"
#include "diagnose/flugschreiber.h"
#include "hauptfenster.h"
#include "netz/identitaet.h"
#include "netzbetrieb.h"
#include "problemdialog.h"
#include "server/webserver.h"
#include "systemfarben.h"
#include "systemmeldung.h"

#include <QAbstractButton>
#include <QApplication>
#include <QBuffer>
#include <QClipboard>
#include <QDesktopServices>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QHeaderView>
#include <QJsonArray>
#include <QJsonDocument>
#include <QKeyEvent>
#include <QLabel>
#include <QMenu>
#include <QMenuBar>
#include <QNetworkInterface>
#include <QNetworkProxy>
#include <QNetworkReply>
#include <QPainter>
#include <QPrinterInfo>
#include <QProcess>
#include <QPushButton>
#include <QScreen>
#include <QScrollArea>
#include <QStandardPaths>
#include <QStatusBar>
#include <QStorageInfo>
#include <QTabBar>
#include <QTableWidget>
#include <QVBoxLayout>

#include <memory>

#ifdef Q_OS_MACOS
extern "C" void tz_menue_immer_frei(void *, const char *, void (*)()); // nativ/menue_mac.swift
#endif

namespace tz {

namespace {

constexpr auto kGeheim = "tzGeheim";
constexpr int kAndereMs = 8000;      // so lange auf die anderen Rechner warten
constexpr int kErreichbarMs = 2000;
constexpr int kDigiprotokoll = 3000; // Zeilen

QByteArray json(const QJsonObject &o) { return QJsonDocument(o).toJson(); }

QString ohneKuerzel(QString s)
{
    const qsizetype tab = s.indexOf(QLatin1Char('\t'));
    return (tab < 0 ? s : s.left(tab)).remove(QLatin1Char('&')).simplified();
}

QString fensterName(const QWidget *w)
{
    const QWidget *f = w->window();
    const QString t = f->windowTitle();
    return t.isEmpty() ? QString::fromLatin1(f->metaObject()->className()) : t;
}

// Schreibt mit, welche Fenster aufgehen und was bedient wird. Eingetippte Texte nicht.
class Bedienspur : public QObject {
public:
    using QObject::QObject;

protected:
    bool eventFilter(QObject *o, QEvent *e) override
    {
        switch (e->type()) {
        case QEvent::Show:
            if (auto *m = qobject_cast<QMenu *>(o))
                connect(m, &QMenu::triggered, this, &Bedienspur::menue, Qt::UniqueConnection);
            else if (auto *w = qobject_cast<QWidget *>(o); w && w->isWindow() && !e->spontaneous() && zaehlt(w))
                fenster(w);
            break;
        case QEvent::Hide:
            if (auto *w = qobject_cast<QWidget *>(o); w && w->isWindow() && !e->spontaneous() && zaehlt(w))
                Flugschreiber::vermerke(QStringLiteral("Fenster zu: %1").arg(fensterName(w)));
            break;
        case QEvent::MouseButtonRelease:
            if (static_cast<QMouseEvent *>(e)->button() == Qt::LeftButton)
                bedient(o);
            break;
        case QEvent::KeyPress:
            if (auto *k = static_cast<QKeyEvent *>(e); !k->isAutoRepeat() && (k->key() == Qt::Key_Space || k->key() == Qt::Key_Return || k->key() == Qt::Key_Enter))
                bedient(o);
            break;
        default:
            break;
        }
        return false;
    }

private:
    static bool zaehlt(const QWidget *w)
    {
        const Qt::WindowType art = w->windowType();
        return art != Qt::ToolTip && art != Qt::Popup && art != Qt::SplashScreen;
    }
    static void fenster(QWidget *w)
    {
        QString t = QStringLiteral("Fenster: %1").arg(fensterName(w));
        if (auto *box = qobject_cast<QMessageBox *>(w); box && !box->property("tzVermerkt").toBool())
            t += QStringLiteral(" | ") + box->text() + QLatin1Char(' ') + box->informativeText();
        Flugschreiber::vermerke(t);
    }
    static void bedient(QObject *o)
    {
        if (auto *b = qobject_cast<QAbstractButton *>(o)) {
            QString t = ohneKuerzel(b->text());
            if (t.isEmpty())
                t = b->toolTip().isEmpty() ? b->objectName() : b->toolTip().simplified().left(80);
            if (b->isEnabled() && !t.isEmpty())
                Flugschreiber::vermerke(QStringLiteral("Knopf „%1“ in „%2“").arg(t, fensterName(b)));
        } else if (auto *r = qobject_cast<QTabBar *>(o)) {
            Flugschreiber::vermerke(QStringLiteral("Reiter „%1“ in „%2“").arg(ohneKuerzel(r->tabText(r->currentIndex())), fensterName(r)));
        }
    }
    void menue(QAction *a)
    {
        // Ein Untermenü meldet dieselbe Wahl auch über seine Eltern.
        if (a == m_letzte && m_seit.isValid() && m_seit.elapsed() < 50)
            return;
        m_letzte = a;
        m_seit.start();
        Flugschreiber::vermerke(QStringLiteral("Menü „%1“").arg(ohneKuerzel(a->text())));
    }

    QAction *m_letzte = nullptr;
    QElapsedTimer m_seit;
};

// Ein modaler Dialog sperrt das Menü. Gerade dann hakt es oft, also geht Strg+F1 trotzdem (macOS: der Menüpunkt, siehe baueMenue).
class Meldetaste : public QObject {
public:
    explicit Meldetaste(DiagnoseAnbindung *a) : QObject(a), m_a(a) {}

protected:
    bool eventFilter(QObject *, QEvent *e) override
    {
        if ((e->type() != QEvent::ShortcutOverride && e->type() != QEvent::KeyPress) || !QApplication::activeModalWidget())
            return false;
        auto *k = static_cast<QKeyEvent *>(e);
        if (k->key() != Qt::Key_F1 || !(k->modifiers() & Qt::ControlModifier))
            return false;
        k->accept();
        if (e->type() == QEvent::KeyPress)
            QTimer::singleShot(0, m_a, &DiagnoseAnbindung::meldeProblem);
        return true;
    }

private:
    DiagnoseAnbindung *m_a;
};

void schwaerze(QPainter &p, QWidget *fenster)
{
    auto alle = fenster->findChildren<QWidget *>();
    alle.prepend(fenster);
    for (QWidget *w : std::as_const(alle)) {
        const QVariant g = w->property(kGeheim);
        if (!g.isValid() || !w->isVisibleTo(fenster))
            continue;
        QRect r = w->rect();
        if (auto *t = qobject_cast<QTableView *>(w); t && g.toInt() >= 0) {
            if (t->isColumnHidden(g.toInt()))
                continue;
            r = QRect(t->viewport()->mapTo(w, QPoint(t->columnViewportPosition(g.toInt()), 0)), QSize(t->columnWidth(g.toInt()), t->viewport()->height()));
        }
        p.fillRect(QRect(w->mapTo(fenster, r.topLeft()), r.size()), Qt::black);
    }
}

QJsonObject systemangaben(const Hauptfenster &f)
{
    QJsonArray schirme, drucker, netze;
    for (const QScreen *s : QGuiApplication::screens())
        schirme << QStringLiteral("%1×%2, Faktor %3").arg(s->size().width()).arg(s->size().height()).arg(s->devicePixelRatio());
    for (const QString &d : QPrinterInfo::availablePrinterNames())
        drucker << d;
    for (const QNetworkInterface &i : QNetworkInterface::allInterfaces()) {
        QStringList a;
        for (const QNetworkAddressEntry &e : i.addressEntries())
            a << e.ip().toString();
        netze << QJsonObject{{"name", i.humanReadableName()}, {"an", i.flags().testFlag(QNetworkInterface::IsRunning)},
                             {"wlan", i.type() == QNetworkInterface::Wifi}, {"adressen", a.join(QStringLiteral(", "))}};
    }
    const QStorageInfo platte(f.pfad().isEmpty() ? QDir::homePath() : QFileInfo(f.pfad()).path());
    return {{"version", QCoreApplication::applicationVersion()},
            {"qt", QString::fromLatin1(qVersion())},
            {"system", QSysInfo::prettyProductName()},
            {"prozessor", QSysInfo::currentCpuArchitecture()},
            {"sprache", QLocale().name()},
            {"plattform", QGuiApplication::platformName()},
            {"bildschirme", schirme},
            {"drucker", drucker},
            {"standarddrucker", QPrinterInfo::defaultPrinterName()},
            {"netze", netze},
            {"freierPlatzMB", platte.bytesAvailable() / 1'000'000}};
}

// Ohne Namen: Umfang und Fortschritt der Turniere.
QJsonObject veranstaltungskurz(const Hauptfenster &f)
{
    const Veranstaltung &v = f.veranstaltung();
    QJsonArray turniere;
    for (const Turnier &t : v.turniere)
        turniere << QJsonObject{{"id", t.id}, {"titel", QString::fromStdString(t.titel)}, {"runden", int(t.runden.size())}, {"runde", t.ablauf.runde}};
    return {{"offen", !f.zeigtAuswahl()}, {"gespeichert", !f.pfad().isEmpty()}, {"turniere", turniere}, {"wertungsrichter", int(v.wertungsrichter.size())}};
}

// Protokoll der digitalen Wertung ohne Namen, Wertungen und Unterschriften.
QByteArray digiprotokollKurz(const QByteArray &voll)
{
    QList<QByteArray> zeilen = voll.split('\n');
    if (zeilen.size() > kDigiprotokoll)
        zeilen = zeilen.sliced(zeilen.size() - kDigiprotokoll);
    QByteArray aus;
    for (const QByteArray &z : std::as_const(zeilen)) {
        const QJsonObject o = QJsonDocument::fromJson(z).object();
        QJsonObject k;
        for (const char *feld : {"nr", "zeit", "art", "geraet", "adresse", "turnierId", "runde"})
            if (o.contains(QLatin1String(feld)))
                k[QLatin1String(feld)] = o[QLatin1String(feld)];
        if (!k.isEmpty())
            aus += QJsonDocument(k).toJson(QJsonDocument::Compact) + '\n';
    }
    return aus;
}

QByteArray inhalt(const QString &pfad)
{
    QFile f(pfad);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}

// Ablage für Berichte: „rechner/Büro 2.tzbericht“
QString dateiname(QString s)
{
    for (QChar &c : s)
        if (!c.isLetterOrNumber() && c != QLatin1Char('-') && c != QLatin1Char(' '))
            c = QLatin1Char('_');
    return s.left(40);
}

} // namespace

void schwaerzeImBericht(QWidget *w, int spalte) { w->setProperty(kGeheim, spalte); }

QList<QImage> fensterbilder()
{
    QWidgetList fenster = QApplication::topLevelWidgets();
    const QWidget *aktiv = QApplication::activeWindow();
    std::stable_partition(fenster.begin(), fenster.end(), [aktiv](const QWidget *w) { return w == aktiv; });
    QList<QImage> aus;
    for (QWidget *w : std::as_const(fenster)) {
        if (!w->isVisible() || w->isMinimized() || w->windowType() == Qt::ToolTip || w->width() < 80 || w->height() < 40)
            continue;
        QPixmap bild = w->grab();
        QPainter p(&bild);
        schwaerze(p, w);
        p.end();
        aus << bild.toImage();
        if (aus.size() == 6)
            break;
    }
    return aus;
}

void zeigeVerbindungspruefung(QWidget *eltern)
{
    for (QWidget *w : QApplication::topLevelWidgets())
        if (auto *f = qobject_cast<Hauptfenster *>(w); f && f->diagnose())
            return f->diagnose()->pruefeVerbindung(eltern);
}

DiagnoseAnbindung::DiagnoseAnbindung(Hauptfenster *fenster) : QObject(fenster), m_fenster(fenster), m_sender(basis())
{
    m_netz.setProxy(QNetworkProxy::NoProxy); // nur für die eigene Adresse
#ifndef Q_OS_MACOS
    qApp->installEventFilter(new Meldetaste(this));
#endif
}

QString DiagnoseAnbindung::basis() { return Flugschreiber::basis(); }
ProblemDialog *DiagnoseAnbindung::offenerDialog() const { return m_dialog; }

void DiagnoseAnbindung::baueMenue(QMenu *hilfe)
{
    QAction *melden = hilfe->addAction(tr("&Problem melden …"), this, &DiagnoseAnbindung::meldeProblem);
    melden->setObjectName(QStringLiteral("problemMelden"));
#ifndef Q_OS_MACOS
    melden->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_F1));
#else
    // Auch bei offenem Dialog. Nach einem Sprachwechsel gibt es ein neues Menü, darum statisch.
    static QPointer<QAction> aktion;
    aktion = melden;
    if (QGuiApplication::platformName() == QLatin1String("cocoa"))
        connect(hilfe, &QMenu::aboutToShow, melden, [hilfe, melden] {
            tz_menue_immer_frei(hilfe->toNSMenu(), ohneKuerzel(melden->text()).toUtf8().constData(), [] {
                if (aktion) // erst wenn das Menü zu ist
                    QMetaObject::invokeMethod(aktion.data(), &QAction::trigger, Qt::QueuedConnection);
            });
        });
#endif
    hilfe->addAction(tr("&Verbindung prüfen …"), this, [this] { pruefeVerbindung(); });
    hilfe->addAction(tr("&Fernwartung …"), this, &DiagnoseAnbindung::zeigeFernwartung);
    QAction *selbst = hilfe->addAction(tr("Absturzberichte automatisch senden"));
    selbst->setCheckable(true);
    selbst->setChecked(berichteAutomatisch());
    selbst->setToolTip(tr("Nach einem Absturz geht ein verschlüsselter Bericht an den Hersteller"));
    connect(selbst, &QAction::toggled, this, [](bool an) {
        setzeBerichteAutomatisch(an);
        if (!an)
            verwirfAutomatische(basis()); // auch was noch auf Internet wartet
    });
}

void DiagnoseAnbindung::starte()
{
    if (!Flugschreiber::laeuft())
        return;
    static bool eingerichtet = false; // nach einem Sprachwechsel gibt es ein neues Hauptfenster
    if (!eingerichtet) {
        eingerichtet = true;
        qApp->installEventFilter(new Bedienspur(qApp));
    }
    connect(m_fenster->statusBar(), &QStatusBar::messageChanged, this, [](const QString &t) {
        if (!t.isEmpty())
            Flugschreiber::vermerke(QStringLiteral("Statuszeile: %1").arg(t));
    });
    QString nummer;
    for (const Flugschreiber::Abbruch &a : Flugschreiber::abbrueche())
        if (!a.nummer.isEmpty())
            nummer = a.nummer;
    if (!nummer.isEmpty()) {
        bool wartet = false;
        for (const QString &d : ausgang(basis()))
            wartet = wartet || d.contains(nummer);
        // Nicht modal: Wer mitten im Turnier neu startet, will zuerst weiterarbeiten.
        auto *box = new QMessageBox(QMessageBox::Information, tr("Unerwartet beendet"),
                                    tr("Tanzturnier wurde beim letzten Mal unerwartet beendet. Ihre Eingaben sind bis zum letzten "
                                       "Speichern erhalten.\n\n%1\n\nBerichtsnummer: %2")
                                        .arg(wartet ? tr("Der Fehlerbericht geht an den Hersteller, sobald dieser Rechner Internet hat.")
                                                    : tr("Ein Fehlerbericht ist beim Hersteller."),
                                             nummer),
                                    QMessageBox::Close, m_fenster);
        box->setObjectName(QStringLiteral("absturzhinweis"));
        auto *was = box->addButton(tr("Beschreiben, was passiert ist …"), QMessageBox::ActionRole);
        connect(was, &QAbstractButton::clicked, this, [this] { QTimer::singleShot(0, this, &DiagnoseAnbindung::meldeProblem); });
        box->setDefaultButton(QMessageBox::Close);
        box->setAttribute(Qt::WA_DeleteOnClose);
        box->setModal(false);
        box->show();
    }
    constexpr int kSpaeter = 5000; // ms: erst das Programm, dann das Netz
    QTimer::singleShot(kSpaeter, &m_sender, &Berichtsender::sende);
}

void DiagnoseAnbindung::verbindeNetz(Netzbetrieb *b)
{
    m_betrieb = b;
    if (b)
        b->setzeDiagnosequelle([ich = QPointer(this)] { return ich ? ich->protokolleDiesesRechners() : QByteArray(); });
}

QByteArray DiagnoseAnbindung::protokolleDiesesRechners() const
{
    // Kopplung im Netz ist oft offen: Ohne Berichtsschlüssel verlässt nichts den Rechner.
    if (berichtSchluessel().isEmpty())
        return {};
    Bericht b;
    b.art = QStringLiteral("rechner");
    b.version = QCoreApplication::applicationVersion();
    b.nimm(QStringLiteral("system.json"), json(systemangaben(*m_fenster)));
    b.nimm(QStringLiteral("verbindung.txt"), Verbindungsbefund::alsText(Verbindungsbefund::werteAus(lage())).toUtf8());
    b.nimmLaeufe(basis(), 2);
    return verschlossen(b);
}

void DiagnoseAnbindung::sammleAndere(std::function<void(const Dateiliste &)> fertig)
{
    const int erwartet = m_betrieb && !berichtSchluessel().isEmpty() ? m_betrieb->frageDiagnose(++m_frage) : 0;
    if (!erwartet) {
        fertig({});
        return;
    }
    struct Stand {
        Dateiliste da;
        int offen;
        bool zu = false;
    };
    auto s = std::make_shared<Stand>(Stand{{}, erwartet});
    auto *halter = new QObject(this);
    const auto ende = [s, halter, fertig = std::move(fertig)] {
        if (std::exchange(s->zu, true))
            return;
        halter->deleteLater();
        fertig(s->da);
    };
    connect(m_betrieb, &Netzbetrieb::diagnoseEmpfangen, halter, [s, ende, nr = m_frage](quint64 zu, const QString &name, const QByteArray &daten) {
        if (zu != nr)
            return;
        if (!daten.isEmpty())
            s->da.append({QStringLiteral("rechner/%1-%2%3").arg(s->da.size() + 1).arg(dateiname(name), berichtsendung()), daten});
        if (--s->offen <= 0)
            ende();
    });
    QTimer::singleShot(kAndereMs, halter, ende);
}

void DiagnoseAnbindung::stelleZusammen(const Angaben &a, std::function<void(const Bericht &)> fertig)
{
    messeVerbindung([this, a, fertig = std::move(fertig)](const QList<Befund> &befunde) {
        sammleAndere([this, a, befunde, fertig](const Dateiliste &andere) {
            Bericht b;
            b.art = QStringLiteral("problem");
            b.version = QCoreApplication::applicationVersion();
            b.nimm(QStringLiteral("problem.txt"), (a.text + QStringLiteral("\n\nRückfragen: ") + (a.kontakt.isEmpty() ? QStringLiteral("–") : a.kontakt)).toUtf8());
            QString netz = Verbindungsbefund::alsText(befunde);
            if (m_betrieb) {
                netz += QLatin1Char('\n') + m_betrieb->statusText() + QLatin1Char('\n');
                for (const Netzbetrieb::Rechnerzeile &r : m_betrieb->rechnerliste())
                    netz += QStringList{r.name, r.rolle, r.zustand, r.stand, r.programm}.join(QStringLiteral(" | ")) + QLatin1Char('\n');
            }
            b.nimm(QStringLiteral("verbindung.txt"), netz.toUtf8());
            b.nimm(QStringLiteral("system.json"), json(systemangaben(*m_fenster)));
            b.nimm(QStringLiteral("veranstaltung-kurz.json"), json(veranstaltungskurz(*m_fenster)));
            QJsonArray digis;
            for (const DigiGeraet &g : m_fenster->server().verbindungen().digis())
                digis << QJsonObject{{"digi", g.digi}, {"name", g.name}, {"system", g.system}, {"app", g.app}, {"ip", g.ip}, {"wlan", g.wlan},
                                     {"signal", g.signal}, {"akku", g.akku}, {"verbunden", g.verbunden}, {"wertet", g.wertet}, {"sekunden", g.sekunden}};
            b.nimm(QStringLiteral("digis.json"), json({{"digis", digis}, {"imBrowser", m_fenster->server().browserDigis()},
                                                        {"browserErlaubt", m_fenster->server().browserwertung()}}));
            for (int i = 0; i < a.bilder.size(); ++i) {
                QByteArray png;
                QBuffer puffer(&png);
                puffer.open(QIODevice::WriteOnly);
                a.bilder[i].save(&puffer, "PNG");
                b.nimm(QStringLiteral("bild-%1.png").arg(i + 1), png);
            }
            if (!m_fenster->pfad().isEmpty()) {
                const QByteArray protokoll = inhalt(DigiDienst::begleitdatei(m_fenster->pfad(), QStringLiteral("digiprotokoll")));
                if (a.veranstaltung) {
                    b.nimm(QStringLiteral("veranstaltung.json"), ohneKennwortPruefwert(inhalt(m_fenster->pfad())));
                    b.nimm(QStringLiteral("veranstaltung.digiprotokoll"), protokoll);
                } else if (!protokoll.isEmpty()) {
                    b.nimm(QStringLiteral("digiprotokoll-kurz.jsonl"), digiprotokollKurz(protokoll));
                }
            }
            b.nimmLaeufe(basis());
            for (const auto &[name, daten] : andere)
                b.nimm(name, daten);
            Flugschreiber::vermerke(QStringLiteral("Problem gemeldet: %1, Rechner dabei: %2").arg(b.nummer).arg(andere.size() + 1));
            fertig(b);
        });
    });
}

void DiagnoseAnbindung::meldeProblem()
{
    if (m_dialog && m_dialog->isVisible()) { // ein geschlossener lebt noch bis zur nächsten Ereignisschleife
        m_dialog->raise();
        m_dialog->activateWindow();
        return;
    }
    const QList<QImage> bilder = fensterbilder(); // bevor der Dialog selbst darauf ist
    QWidget *eltern = QApplication::activeModalWidget();
    m_dialog = new ProblemDialog(*this, bilder, !m_fenster->pfad().isEmpty(), eltern ? eltern : m_fenster);
    m_dialog->setAttribute(Qt::WA_DeleteOnClose);
    m_dialog->setWindowModality(eltern ? Qt::ApplicationModal : Qt::NonModal);
    m_dialog->show();
}

Verbindungslage DiagnoseAnbindung::lage() const
{
    Verbindungslage l;
#ifdef Q_OS_WIN
    l.windows = true;
#endif
    bool kabel = false, funk = false;
    for (const QNetworkInterface &i : QNetworkInterface::allInterfaces()) {
        if (!i.flags().testFlag(QNetworkInterface::IsRunning) || i.flags().testFlag(QNetworkInterface::IsLoopBack))
            continue;
        for (const QNetworkAddressEntry &e : i.addressEntries())
            if (e.ip().protocol() == QAbstractSocket::IPv4Protocol && !e.ip().isLinkLocal()) {
                l.adressen << e.ip().toString();
                (i.type() == QNetworkInterface::Wifi ? funk : kabel) = true;
            }
    }
    l.nurFunk = funk && !kabel;
    Webserver &s = m_fenster->server();
    l.port = s.port();
    l.selbstErreichbar = l.port != 0;
    l.appZugang = s.appPort() != 0;
    if (!l.appZugang) {
        const QString ordner = Netzeinstellungen::standardOrdner();
        l.kennungBeschaedigt = netz::identitaetBeschaedigt(ordner);
        l.kennungOrdner = QDir::toNativeSeparators(ordner);
    }
    l.browserweg = s.browserwertung();
    for (const QJsonValue &r : s.digi().rundenUebersicht())
        l.wertungLaeuft = l.wertungLaeuft || !r[QStringLiteral("freigabe")].isNull();
    for (const DigiGeraet &g : s.verbindungen().digis()) {
        if (!g.wertetBei.isEmpty() || !g.gehoert.isEmpty())
            continue; // gehört gerade einem anderen Rechner
        l.digis << Digilage{g.name.isEmpty() ? g.digi : g.name, g.verbunden, g.sekunden, g.signal, g.akku, g.laedt, g.wlan};
    }
    if (m_betrieb) {
        l.arbeitsplatz = m_betrieb->modus() == Netzbetrieb::Modus::Arbeitsplatz;
        const netz::Knoten *k = m_betrieb->knoten();
        l.hauptrechnerVerbunden = k && k->verbindung() && k->verbindung()->angemeldet();
        l.hauptrechner = m_betrieb->ziel().hauptrechnerName;
        l.arbeitsplaetze = k && k->dienst() ? int(k->dienst()->arbeitsplaetze().size()) : 0;
        l.konflikt = m_betrieb->konfliktText();
    }
    return l;
}

void DiagnoseAnbindung::messeVerbindung(std::function<void(const QList<Befund> &)> fertig)
{
    messe([fertig = std::move(fertig)](const Verbindungslage &l) { fertig(Verbindungsbefund::werteAus(l)); });
}

void DiagnoseAnbindung::messeVerbindungOhneNamen(std::function<void(const QList<Befund> &)> fertig)
{
    messe([fertig = std::move(fertig)](const Verbindungslage &l) { fertig(Verbindungsbefund::werteAus(Verbindungsbefund::ohneNamen(l))); });
}

void DiagnoseAnbindung::messe(std::function<void(const Verbindungslage &)> fertig)
{
    const Verbindungslage l = lage();
    if (!l.port || l.adressen.isEmpty()) {
        fertig(l);
        return;
    }
    // Von einem Rechner aus lässt sich nicht beweisen, dass andere ihn erreichen. Scheitert
    // aber schon der Weg über die eigene Netzadresse, liegt es sicher an diesem Rechner.
    struct Stand {
        Verbindungslage l;
        qsizetype offen;
    };
    auto s = std::make_shared<Stand>(Stand{l, l.adressen.size()});
    s->l.selbstErreichbar = false;
    for (const QString &a : l.adressen) {
        QNetworkRequest r(QUrl(QStringLiteral("http://%1:%2/api/digi/v1/start").arg(a).arg(l.port)));
        r.setTransferTimeout(kErreichbarMs);
        QNetworkReply *antwort = m_netz.get(r);
        connect(antwort, &QNetworkReply::finished, this, [s, antwort, fertig] {
            antwort->deleteLater();
            // 403: Werten im Browser ist ausgeschaltet, erreichbar ist er trotzdem.
            s->l.selbstErreichbar = s->l.selbstErreichbar || antwort->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt() > 0;
            if (--s->offen == 0)
                fertig(s->l);
        });
    }
}

void DiagnoseAnbindung::pruefeVerbindung(QWidget *eltern)
{
    auto *d = new QDialog(eltern ? eltern : m_fenster);
    d->setObjectName(QStringLiteral("verbindungspruefung"));
    d->setAttribute(Qt::WA_DeleteOnClose);
    d->setWindowTitle(tr("Verbindung prüfen"));
    d->resize(620, 460);
    auto *l = new QVBoxLayout(d);
    auto *rolle = new QScrollArea;
    rolle->setWidgetResizable(true);
    rolle->setFrameShape(QFrame::NoFrame);
    l->addWidget(rolle, 1);
    auto *k = new QDialogButtonBox(QDialogButtonBox::Close);
    auto *nochmal = k->addButton(tr("Noch einmal prüfen"), QDialogButtonBox::ActionRole);
    auto *melden = k->addButton(tr("Problem melden …"), QDialogButtonBox::ActionRole);
    l->addWidget(k);
    connect(k, &QDialogButtonBox::rejected, d, &QDialog::close);
    connect(melden, &QPushButton::clicked, this, &DiagnoseAnbindung::meldeProblem);
    const auto pruefe = [this, ziel = QPointer(d), rolle, nochmal] {
        nochmal->setEnabled(false);
        nochmal->setText(tr("Prüfe …"));
        messeVerbindung([ziel, rolle, nochmal](const QList<Befund> &befunde) {
            if (!ziel)
                return;
            Flugschreiber::vermerke(QStringLiteral("Verbindung geprüft: ") + Verbindungsbefund::alsText(befunde));
            auto *flaeche = new QWidget;
            auto *fl = new QVBoxLayout(flaeche);
            // Fehler zuerst: Die oberste Zeile ist das, was jetzt zu tun ist.
            for (const Befund::Art art : {Befund::Art::Fehler, Befund::Art::Hinweis, Befund::Art::Gut})
                for (const Befund &b : befunde) {
                    if (b.art != art)
                        continue;
                    auto *z = new QLabel(QStringLiteral("<b>%1 %2</b>%3")
                                             .arg(art == Befund::Art::Gut ? QStringLiteral("✓") : art == Befund::Art::Hinweis ? QStringLiteral("!") : QStringLiteral("✗"),
                                                  b.text.toHtmlEscaped(), b.rat.isEmpty() ? QString() : QStringLiteral("<br>") + b.rat.toHtmlEscaped()));
                    z->setTextFormat(Qt::RichText);
                    z->setWordWrap(true);
                    z->setContentsMargins(0, 4, 0, 4);
                    setzeTextrolle(z, art == Befund::Art::Gut ? Farbrolle::Erfolg : art == Befund::Art::Hinweis ? Farbrolle::Wartet : Farbrolle::Fehler);
                    fl->addWidget(z);
                }
            fl->addStretch();
            rolle->setWidget(flaeche); // löscht die vorige
            nochmal->setEnabled(true);
            nochmal->setText(tr("Noch einmal prüfen"));
        });
    };
    connect(nochmal, &QPushButton::clicked, d, pruefe);
    pruefe();
    d->show();
}

void DiagnoseAnbindung::zeigeFernwartung()
{
    struct Programm {
        QString name, pfad;
    };
    QList<Programm> da;
    const auto suche = [&da](const QString &name, const QStringList &orte) {
        for (const QString &o : orte) {
            const QString p = o.contains(QLatin1Char('/')) ? (QFileInfo::exists(o) ? o : QString()) : QStandardPaths::findExecutable(o);
            if (!p.isEmpty()) {
                da << Programm{name, p};
                return;
            }
        }
    };
    const QString programme = qEnvironmentVariable("ProgramFiles");
    suche(QStringLiteral("RustDesk"), {QStringLiteral("/Applications/RustDesk.app"), programme + QStringLiteral("/RustDesk/rustdesk.exe"), QStringLiteral("rustdesk")});
    suche(QStringLiteral("TeamViewer"), {QStringLiteral("/Applications/TeamViewer.app"), programme + QStringLiteral("/TeamViewer/TeamViewer.exe"), QStringLiteral("teamviewer")});
    suche(QStringLiteral("AnyDesk"), {QStringLiteral("/Applications/AnyDesk.app"), programme + QStringLiteral(" (x86)/AnyDesk/AnyDesk.exe"), QStringLiteral("anydesk")});

    QMessageBox box(QMessageBox::Information, tr("Fernwartung"),
                    tr("Mit einem Fernwartungsprogramm sieht jemand anderes diesen Bildschirm und kann mithelfen. Öffnen Sie es nur, wenn "
                       "Sie die Person kennen und mit ihr telefonieren. Lesen Sie ihr dann die Nummer und das Kennwort vor, die das "
                       "Programm anzeigt."),
                    QMessageBox::Close, m_fenster);
    box.setObjectName(QStringLiteral("fernwartung"));
    QHash<QAbstractButton *, QString> wahl;
    for (const Programm &p : std::as_const(da))
        wahl.insert(box.addButton(tr("%1 öffnen").arg(p.name), QMessageBox::ActionRole), p.pfad);
#ifdef Q_OS_WIN
    wahl.insert(box.addButton(tr("Windows-Remotehilfe öffnen"), QMessageBox::ActionRole), QStringLiteral("ms-quick-assist:"));
#endif
    if (wahl.isEmpty())
        box.setInformativeText(tr("Auf diesem Rechner ist keines der bekannten Programme installiert (RustDesk, TeamViewer, AnyDesk)."));
    Systemmeldung::zeige(box, tr("Fernwartung"));
    const QString p = wahl.value(box.clickedButton());
    if (p.isEmpty())
        return;
    Flugschreiber::vermerke(QStringLiteral("Fernwartung: %1").arg(p));
    const bool ok = p.endsWith(QLatin1Char(':')) ? QDesktopServices::openUrl(QUrl(p))
                    : p.endsWith(QLatin1String(".app")) ? QDesktopServices::openUrl(QUrl::fromLocalFile(p))
                                                        : QProcess::startDetached(p, {});
    if (!ok)
        Systemmeldung::warning(m_fenster, tr("Fernwartung"), tr("Das Programm ließ sich nicht öffnen."));
}

} // namespace tz
