#include "hauptfenster.h"
#include "wachhalten.h"
#include "app/expertenmodus.h"

#include "diagnose/flugschreiber.h"
#include "assistentanbindung.h"
#include "diagnoseanbindung.h"
#include "freiesfenster.h"

#include "anzeigenamen.h"

#include "gestaltung.h"
#include "sprache.h"
#include "daten/regelwerkdatei.h"

#include "daten/speicher.h"
#include "ordner.h"
#include "ligafenster.h"
#include "serienfenster.h"
#include "lizenzdialog.h"
#include "lizenzendialog.h"
#include "netzdialoge.h"
#include "pruefliste.h"
#include "kern/qsatz.h"
#include "kern/ablauf.h"
#include "kern/regelfassung.h"
#include "kern/zeitplan.h"
#include "kern/satz.h"
#include "kern/stammdaten.h"
#include "kern/startgeld.h"
#include "kern/kombiniert.h"
#include "esv/esv.h"
#include "kern/rundenablauf.h"
#include "designer.h"
#include "druckoptionen.h"
#include "kombinationsdialog.h"
#include "exportdialoge.h"
#include "digiseite.h"
#include "digiuebersicht.h"
#include "displaysdialog.h"
#include "liveexport.h"
#include "tvliveexport.h"
#include "feeddialog.h"
#include "onlinedialog.h"
#include "nativ/nativrahmen.h"
#include "vorschau.h"
#include "zettelausdrucke.h"
#include "wdsfdialog.h"
#include "zugangsdialog.h"
#include "esvausfaelle.h"
#include "kern/stichrunde.h"
#include "esvlizenzen.h"
#include "esvveranstaltung.h"
#include "esvzugang.h"
#include "wdsflizenzen.h"
#include "wdsfhochladen.h"
#include "wdsfoffiziellehochladen.h"
#include "esvranglistendialog.h"
#include "wdsfrangliste.h"
#include "wdsfturnier.h"
#include "daten/sicherung.h"
#include "sicherungsdialog.h"
#include "systemfarben.h"
#include "umbruchzeile.h"
#include "fenstergroesse.h"
#include "chairfreigabe.h"
#include "systemmeldung.h"
#include "updateanbindung.h"

#include <QAction>
#include <QApplication>
#include <QCloseEvent>
#include <QDate>
#include <QDateTime>
#include <QLocale>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QHostAddress>
#include <QJsonArray>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QNetworkInterface>
#include <QPushButton>
#include <QScreen>
#include <QSplitter>
#include <QStackedWidget>
#include <QStatusBar>
#include <QStyledItemDelegate>
#include <QTime>
#include <QTimer>
#include <QResizeEvent>
#include <QTreeWidget>
#include <QTreeWidgetItemIterator>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QAbstractItemView>
#include <QAbstractSlider>
#include <QAbstractSpinBox>
#include <QComboBox>
#include <QHeaderView>
#include <QKeyEvent>
#include "uebersicht.h"
#include "personalplanseite.h"
#include "pruefungsfenster.h"
#include "zeitplanseite.h"

#include <QScopeGuard>
#include <QScopedValueRollback>
#include <QSettings>
#include <QScrollBar>
#include <QTabBar>
#include <QClipboard>
#include <QDesktopServices>
#include <QToolButton>
#include <QToolBar>
#include <QRegularExpression>
#include <QDialog>
#include <QDialogButtonBox>
#include <QHash>
#include <QIcon>
#include <QPainter>
#include <QPixmap>
#include <QTextBrowser>

#include <algorithm>

namespace tz {

namespace {
// Ruft nach dem siebten Klick auf das Objekt einmal „dann“ auf (Versionsnummer im Über-Fenster).
class Siebenmal : public QObject {
public:
    Siebenmal(QObject *eltern, std::function<void()> dann) : QObject(eltern), m_dann(std::move(dann)) {}
    bool eventFilter(QObject *o, QEvent *e) override
    {
        // Schnelle Klicks meldet Qt als Doppelklick.
        if ((e->type() == QEvent::MouseButtonPress || e->type() == QEvent::MouseButtonDblClick) && ++m_klicks == 7)
            QMetaObject::invokeMethod(this, m_dann, Qt::QueuedConnection);
        return QObject::eventFilter(o, e);
    }

private:
    std::function<void()> m_dann;
    int m_klicks = 0;
};
} // namespace

namespace {

// Mehrplatz 2a, Arbeitsplatz „nur Ansicht“: schluckt Eingaben im
// Arbeitsbereich. Erlaubt bleiben Rollen, Reiter, Spaltenköpfe und das
// Blättern in Listen mit den Pfeiltasten.
// 2026-12-21: `schlucken` entscheidet je Eingabe (Sperrbereiche im Netz,
// Hauptfenster::seiteEingabe); Argument: true bei Drücken (Anfordern erlaubt),
// false bei Loslassen. Ohne Rückruf wird jede Eingabe geschluckt.
class Ansichtssperre final : public QObject {
public:
    Ansichtssperre(QWidget *bereich, QObject *eltern, std::function<bool(QWidget *, bool)> schlucken = {})
        : QObject(eltern), m_bereich(bereich), m_schlucken(std::move(schlucken))
    {
    }

protected:
    bool eventFilter(QObject *o, QEvent *e) override
    {
        switch (e->type()) {
        case QEvent::MouseButtonPress:
        case QEvent::MouseButtonRelease:
        case QEvent::MouseButtonDblClick:
        case QEvent::KeyPress:
        case QEvent::KeyRelease:
        case QEvent::Wheel:
        case QEvent::DragEnter:
        case QEvent::Drop:
        case QEvent::ContextMenu:
            break;
        default:
            return false;
        }
        auto *w = qobject_cast<QWidget *>(o);
        if (!w || !m_bereich || !(w == m_bereich || m_bereich->isAncestorOf(w)))
            return false;
        auto hat = [w, this](auto pruefe) {
            for (QWidget *x = w; x && x != m_bereich; x = x->parentWidget())
                if (pruefe(x))
                    return true;
            return false;
        };
        if (hat([](QWidget *x) {
                return qobject_cast<QScrollBar *>(x) || qobject_cast<QTabBar *>(x) || qobject_cast<QHeaderView *>(x);
            }))
            return false;
        if (e->type() == QEvent::Wheel)
            return hat([](QWidget *x) {
                       return qobject_cast<QComboBox *>(x) || qobject_cast<QAbstractSpinBox *>(x)
                              || qobject_cast<QAbstractSlider *>(x);
                   })
                   && (!m_schlucken || m_schlucken(w, true));
        if (e->type() == QEvent::KeyPress || e->type() == QEvent::KeyRelease) {
            const int k = static_cast<QKeyEvent *>(e)->key();
            const bool blaettern = k == Qt::Key_Up || k == Qt::Key_Down || k == Qt::Key_PageUp || k == Qt::Key_PageDown
                                   || k == Qt::Key_Home || k == Qt::Key_End || k == Qt::Key_Tab || k == Qt::Key_Backtab;
            if (blaettern && hat([](QWidget *x) { return qobject_cast<QAbstractItemView *>(x) != nullptr; }))
                return false;
        }
        if (m_schlucken) {
            const bool druecken = e->type() == QEvent::MouseButtonPress || e->type() == QEvent::MouseButtonDblClick
                                  || e->type() == QEvent::KeyPress || e->type() == QEvent::Drop
                                  || e->type() == QEvent::Wheel || e->type() == QEvent::ContextMenu;
            return m_schlucken(w, druecken);
        }
        return true;
    }

private:
    QPointer<QWidget> m_bereich;
    std::function<bool(QWidget *, bool)> m_schlucken;
};

// Liste der Seitenleiste: so hoch wie ihr Inhalt; wird es eng, gibt sie bis auf `kZeilenMindestens` nach und rollt.
template<typename Liste>
class Inhaltsliste final : public Liste {
public:
    QSize sizeHint() const override { return {Liste::sizeHint().width(), this->maximumHeight()}; }
    void setzeInhalt(int zeilen, int zeile, int rand)
    {
        constexpr int kZeilenMindestens = 3;
        this->setMinimumHeight(std::min(zeilen, kZeilenMindestens) * zeile + rand);
        this->setMaximumHeight(zeilen * zeile + rand);
        this->updateGeometry();
        if (this->parentWidget() && this->parentWidget()->layout())
            this->parentWidget()->layout()->activate(); // gleich, sonst rollt die Liste erst kurz
    }
};

// Zeilenhöhe der Navigation ohne Stylesheet: Der Systemstil zeichnet die Zeile,
// nur die Höhe wächst um `zusatz` Pixel.
class Zeilenabstand final : public QStyledItemDelegate {
public:
    explicit Zeilenabstand(QObject *eltern, int zusatz = 8) : QStyledItemDelegate(eltern), m_zusatz(zusatz) {}

    QSize sizeHint(const QStyleOptionViewItem &option, const QModelIndex &index) const override
    {
        QSize s = QStyledItemDelegate::sizeHint(option, index);
        s.rheight() += m_zusatz;
        return s;
    }

private:
    int m_zusatz;
};

// Turnierliste: Ein Name, der nicht in die Spalte passt, bricht um; die Zeile wird so hoch wie nötig.
class Namensumbruch final : public QStyledItemDelegate {
public:
    explicit Namensumbruch(QTreeWidget *baum, int zusatz = 8) : QStyledItemDelegate(baum), m_baum(baum), m_zusatz(zusatz) {}

    QSize sizeHint(const QStyleOptionViewItem &option, const QModelIndex &index) const override
    {
        QSize s = QStyledItemDelegate::sizeHint(option, index);
        s.rheight() += m_zusatz;
        if (index.column() != 0)
            return s;
        QStyleOptionViewItem o = option;
        initStyleOption(&o, index);
        int tiefe = 1;
        for (QModelIndex e = index.parent(); e.isValid(); e = e.parent())
            ++tiefe;
        const int deko = o.icon.isNull() ? 0 : o.decorationSize.width() + 6;
        const int breite = m_baum->header()->sectionSize(0) - tiefe * m_baum->indentation() - deko - 10;
        if (breite < 40)
            return s;
        const QFontMetrics fm(o.font);
        const int hoehe = fm.boundingRect(QRect(0, 0, breite, 10000), Qt::TextWordWrap, o.text).height();
        s.setHeight(std::max(s.height(), hoehe + m_zusatz));
        return s;
    }

private:
    QTreeWidget *m_baum;
    int m_zusatz;
};

constexpr quint16 kStartPort = 8090;
constexpr int kPortVersuche = 20;
constexpr int kSpeicherVerzoegerung = 1000; // ms nach der letzten Änderung
constexpr int kSpeicherHoechstens = 2000;   // danach schiebt eine weitere Änderung das Speichern nicht mehr auf

QString lokaleAdresse()
{
    for (const QHostAddress &a : QNetworkInterface::allAddresses()) {
        if (a.protocol() == QAbstractSocket::IPv4Protocol && !a.isLoopback())
            return a.toString();
    }
    return QStringLiteral("localhost");
}

enum Rolle { RolleArt = Qt::UserRole, RolleTurnier, RolleZusatz, RolleTag, RolleFlaeche };

// Programmweites Stylesheet (vom Hauptfenster gesetzt), aus der Farbtabelle (systemfarben.h)
// erzeugt und bei jedem Wechsel des Farbschemas neu gesetzt. Nur Beschriftungen,
// Listen und Kästen. Knöpfe zeichnet der native Stil; Ausnahmen sind die Zettelwahl
// und die eine Hauptaktion eines Schritts (setzeHauptaktion).
QString hauptStil()
{
    const QPalette p = QApplication::palette();
    const QString text = p.color(QPalette::Text).name();
    const QString flaeche = flaechenfarbe(Farbrolle::Keine).name();
    const QString rand = randfarbe(Farbrolle::Keine).name();
    const QString akzent = akzentfarbe().name();
    auto f = [](Farbrolle r) { return farbe(r).name(); };
    auto fl = [](Farbrolle r) { return flaechenfarbe(r).name(); };
    auto rd = [](Farbrolle r) { return randfarbe(r).name(); };
    // Schriftgrößen relativ zur Systemschrift (macOS 13 pt, Windows 9 pt Segoe UI),
    // damit Systemeinstellungen und Plattformgewohnheit greifen (ADR-23).
    const QString klein = schriftmass(Schriftstufe::Klein), titel = schriftmass(Schriftstufe::Titel);
    QString s;
    // Navigationsbäume und die Liste der offenen Fenster bekommen bewusst kein
    // Stylesheet: Sonst zeichnet Qt sie selbst statt mit dem Systemstil (G2).
    // Rahmen und Zeilenabstand setzt der Konstruktor im Code.
    s += QStringLiteral("QWidget#navigationsleiste { background: palette(base); }\n"
                        "QLabel#hinweis { color: palette(placeholder-text); }\n"
                        "QLineEdit#filter { margin: 4px 8px 4px 8px; }\n");
    s += QStringLiteral("QLabel#ueberschrift { font-size: %1; font-weight: 600; padding: 0 0 8px 0; }\n").arg(titel);
    s += QStringLiteral("QLabel#version { font-weight: 600; padding: 0 0 8px 0; }\n");
    s += QStringLiteral("QLabel#marke { font-weight: 600; padding: 12px 8px 8px 8px; }\n");
    s += QStringLiteral("QLabel#warnung { color: %1; }\nQLabel#erfolg { color: %2; }\n").arg(f(Farbrolle::Fehler), f(Farbrolle::Erfolg));
    s += QStringLiteral("QLabel#abschnitt { font-size: %1; font-weight: 700; letter-spacing: 0.4px; color: %2; "
                        "background: %3; border-top: 1px solid %4; "
                        "padding: 8px 8px 4px 8px; margin-top: 8px; }\n")
             .arg(klein, f(Farbrolle::Gedaempft), flaeche, rand);
    s += QStringLiteral("QLabel#speicherfehler { color: %1; font-weight: 600; }\n").arg(f(Farbrolle::Fehler));
    // Statuskästen: Fläche, Rand und Text immer aus demselben Schema.
    s += QStringLiteral("QLabel#ablaufstatus { background: %1; border: 1px solid %2; "
                        "border-left: 4px solid %3; border-radius: 4px; color: %4; padding: 8px 12px; margin: 4px 0 8px 0; }\n"
                        "QLabel#ablaufstatus[leiste=\"true\"] { padding: 4px 8px; margin: 0; }\n"
                        "QLabel#ablaufstatus[leiste=\"true\"][zustand=\"bereit\"] { background: transparent; border: none; }\n")
             .arg(flaeche, rand, akzent, text);
    s += QStringLiteral("QSplitter#arbeitsteiler::handle { background: %1; }\n").arg(rand);
    auto kasten = [&](const QString &waehler, Farbrolle r) {
        s += QStringLiteral("%1 { background: %2; border-color: %3; border-left-color: %4; }\n")
                 .arg(waehler, fl(r), rd(r), f(r));
    };
    kasten(QStringLiteral("QLabel#ablaufstatus[zustand=\"blockiert\"]"),
           Farbrolle::Fehler);
    kasten(QStringLiteral("QLabel#ablaufstatus[zustand=\"erledigt\"]"),
           Farbrolle::Erfolg);
    kasten(QStringLiteral("QLabel#ablaufstatus[zustand=\"wartet\"]"), Farbrolle::Wartet);
    kasten(QStringLiteral("QLabel#ablaufstatus[zustand=\"hinweis\"]"),
           Farbrolle::Hinweis);
    // Startwarnung: volle Fläche statt getöntem Kasten; im Puls kurz getönt.
    kasten(QStringLiteral("QLabel#ablaufstatus[zustand=\"alarm\"]"), Farbrolle::Fehler);
    s += QStringLiteral("QLabel#ablaufstatus[zustand=\"alarm\"] { background: %1; color: %2; }\n"
                        "QLabel#ablaufstatus[zustand=\"alarm\"][puls=\"true\"] { background: %2; color: %1; }\n")
             .arg(f(Farbrolle::Fehler), fl(Farbrolle::Fehler));
    s += QStringLiteral("QLabel#turnierstand { font-weight: 600; border: 1px solid %1; border-radius: 4px; "
                        "padding: 4px 8px; margin-right: 8px; background: %2; color: %3; }\n")
             .arg(rand, flaeche, text);
    // Zettel je Wertungsrichter (zettelleiste.h): gewählt = fett mit kräftigem Rahmen.
    s += QStringLiteral("QPushButton#zettelwahl { background: %1; border: 1px solid %2; border-radius: 4px; padding: 0; color: %3; }\n")
             .arg(flaeche, rand, text);
    s += QStringLiteral("QPushButton#zettelwahl[zustand=\"fertig\"] { background: %1; border-color: %2; color: %3; }\n")
             .arg(fl(Farbrolle::Erfolg), rd(Farbrolle::Erfolg), f(Farbrolle::Erfolg));
    s += QStringLiteral("QPushButton#zettelwahl[zustand=\"abweichend\"] { background: %1; border-color: %2; color: %3; }\n") // sperrt nichts
             .arg(fl(Farbrolle::Wartet), rd(Farbrolle::Wartet), f(Farbrolle::Wartet));
    s += QStringLiteral("QPushButton#zettelwahl[zustand=\"fehlerhaft\"] { background: %1; border-color: %2; color: %3; }\n")
             .arg(fl(Farbrolle::Fehler), rd(Farbrolle::Fehler), f(Farbrolle::Fehler));
    s += QStringLiteral("QPushButton#zettelwahl:hover, QPushButton#zettelwahl:focus { border-color: %1; }\n"
                        "QPushButton#zettelwahl:checked { border: 2px solid %1; font-weight: 700; }\n"
                        "QLabel#zettelname { font-weight: 700; font-size: %2; }\n")
             .arg(akzent, titel);
    // Hauptaktion: gefüllt und größer; gesperrt ohne Füllung. Der Tastaturfokus ist ein Rahmen in Textfarbe.
    const QString haupt = QStringLiteral("QPushButton[hauptaktion=\"true\"]");
    const Knopffarben kn = hauptaktionsfarben(akzentfarbe());
    s += QStringLiteral("%1 { background: %2; color: %3; border: 2px solid %2; border-radius: 6px; "
                        "padding: 8px 16px; font-weight: 600; }\n")
             .arg(haupt, kn.flaeche.name(), kn.schrift.name());
    s += QStringLiteral("%1:hover { background: %2; }\n%1:pressed { background: %3; }\n%1:focus { border-color: %4; }\n")
             .arg(haupt, kn.flaeche.darker(110).name(), kn.flaeche.darker(125).name(), text);
    s += QStringLiteral("%1:disabled { background: %2; border: 2px solid %3; color: %4; }\n")
             .arg(haupt, flaeche, rand, p.color(QPalette::Disabled, QPalette::ButtonText).name());
    auto stand = [&](const char *zustand, Farbrolle flaechenrolle, Farbrolle textrolle) {
        s += QStringLiteral("QLabel#turnierstand[zustand=\"%1\"] { background: %2; border-color: %3; color: %4; }\n")
                 .arg(QLatin1String(zustand), fl(flaechenrolle), rd(flaechenrolle), f(textrolle));
    };
    stand("bereit", Farbrolle::Hinweis, Farbrolle::Aktiv);
    stand("laeuft", Farbrolle::Aktiv, Farbrolle::Aktiv);
    stand("erledigt", Farbrolle::Erfolg, Farbrolle::Erfolg);
    stand("ausgefallen", Farbrolle::Wartet, Farbrolle::Wartet);
#ifdef Q_OS_WIN
    // Gruppen wie die Karten von WinUI: Titel darüber, Fläche mit feinem Rand.
    s += QStringLiteral("QGroupBox { background: %1; border: 1px solid %2; border-radius: 4px; margin-top: 28px; padding: 4px; }\n"
                        "QGroupBox::title { subcontrol-origin: margin; subcontrol-position: top left; padding: 4px 0 4px 0; }\n")
             .arg(flaeche, rand);
#endif
    return s;
}

bool istTurnierArt(Seitenart a)
{
    return a == Seitenart::Turnier;
}

QString turnierNavigationsTitel(const Turnier &t, int i)
{
    const QString original = anzeigeTitel(t, i).trimmed();
    static const QRegularExpression datumImTitel(QStringLiteral(R"(^\s*\d{1,2}\.\d{1,2}\.,?\s*)"));
    QString bereinigt = original;
    const QString result = bereinigt.replace(datumImTitel, QString()).trimmed();
    return result.isEmpty() ? original : result;
}

// Jedes Turnier hat einen Tag: fehlt er (ältere Importe), zuerst „TT.MM.“ am
// Titelanfang, sonst der Veranstaltungsbeginn, ohne diesen der heutige Tag.
void ergaenzeTurniertageAusTiteln(Veranstaltung &v)
{
    QDate veranstaltungsdatum = QDate::fromString(QString::fromStdString(v.datumVon), Qt::ISODate);
    if (!veranstaltungsdatum.isValid())
        veranstaltungsdatum = QDate::currentDate();
    const std::string rueckfall = veranstaltungsdatum.toString(Qt::ISODate).toStdString();
    const QRegularExpression muster(QStringLiteral(R"(^\s*(\d{1,2})\.(\d{1,2})\.)"));
    for (Turnier &t : v.turniere) {
        if (!t.datum.empty())
            continue;
        const auto match = muster.match(QString::fromStdString(t.titel));
        const QDate datum = match.hasMatch()
                                ? QDate(veranstaltungsdatum.year(), match.captured(2).toInt(), match.captured(1).toInt())
                                : QDate();
        t.datum = datum.isValid() ? datum.toString(Qt::ISODate).toStdString() : rueckfall;
    }
}

QString turnierSuchtext(const Turnier &t, int i)
{
    return turnierNavigationsTitel(t, i) + QLatin1Char(' ') + anzeigeTitel(t, i) + QLatin1Char(' ')
           + QString::fromStdString(t.turnierNummer) + QLatin1Char(' ') + QString::fromStdString(t.wdsfNummer);
}

// Zustandszeichen, -farbe und -symbol: gemeinsam mit der Turniertabelle (seiten.h).

// Turnierzeile der Navigation: Name (Spalte 0, mit Zustandszeichen), Kurzstand
// wie im Menü „Turnier öffnen“ (Spalte 1). Spalte 0 trägt in der ToolTip-Rolle
// den Suchtext des Filters; sie bleibt unangetastet.
void setzeNavigationsZeile(QTreeWidgetItem *item, const Veranstaltung &v, int i, bool turniertag)
{
    const Turnier &t = v.turniere[static_cast<size_t>(i)];
    const Turnierstand st = anzeigestand(v, t);
    const Turnier *fuehrend = fuehrendesTurnier(v, t);
    item->setText(0, turnierNavigationsTitel(t, i));
    item->setIcon(0, zustandsSymbol(st.zustand));
    // Noch nicht begonnen: Startzeit, dazu die Anwesenheit kurz („14:30 · 20/21“).
    QString rechts = anzeigeKurzstand(st.kurz);
    if (st.zustand == Turnierzustand::NichtBegonnen) {
        const Checkinstand da = checkinStand(t);
        if (!fuehrend)
            rechts = da.gesamt > 0 && (turniertag || da.fertig > 0) ? QStringLiteral("%1/%2").arg(da.fertig).arg(da.gesamt) : QString();
        const QString zeit = QString::fromStdString(t.uhrzeit);
        rechts = zeit.isEmpty() || rechts.isEmpty() ? zeit + rechts : zeit + QStringLiteral(" · ") + rechts;
    }
    item->setText(1, rechts);
    item->setTextAlignment(1, Qt::AlignRight | Qt::AlignVCenter);
    item->setForeground(1, farbe(Farbrolle::Gedaempft));
    // Die Leiste ist schmal: „fertig“ genügt, was noch offen ist, steht im Tooltip.
    QString hinweis = kernText(standText(st));
    if (st.endeOffen && !fuehrend) {
        item->setText(1, hinweis);
        hinweis += QStringLiteral(" · ") + anzeigeKurzstand(st.kurz);
    }
    if (fuehrend) {
        hinweis += QObject::tr(" – tanzt gemeinsam mit „%1“").arg(anzeigeBezeichnung(QString::fromStdString(fuehrend->titel)));
    } else if (st.zustand == Turnierzustand::Laeuft && !t.runden.empty()) {
        hinweis += QObject::tr(" – %1 mit %2").arg(anzeigeRunde(v, t, static_cast<int>(t.runden.size()) - 1))
                       .arg(t.runden.back().startnummern.size());
    } else if (st.zustand == Turnierzustand::NichtBegonnen || st.zustand == Turnierzustand::Laeuft) {
        const Checkinstand da = checkinStand(t);
        hinweis += QObject::tr(" – %1 von %2 anwesend").arg(da.fertig).arg(da.gesamt);
        if (da.fehlen)
            hinweis += QObject::tr(", %1 als fehlend vermerkt").arg(da.fehlen);
    }
    item->setToolTip(1, hinweis);
}

// Stammdaten auf- oder zugeklappt: gemerkt je Betriebsart, nicht je Veranstaltung.
QString stammdatenSchluessel(bool turniertag)
{
    return turniertag ? QStringLiteral("seitenleiste/stammdatenTurniertag") : QStringLiteral("seitenleiste/stammdatenVorbereitung");
}

// Programmseitig auf- und zuklappen, ohne es als Wunsch des Nutzers zu merken.
void klappe(QTreeWidgetItem *i, bool offen)
{
    const QSignalBlocker b(i->treeWidget());
    i->setExpanded(offen);
}

// Tageszeile kurz: „Sa 19.12. · 45“, gefiltert „Sa 19.12. · 3 von 45“.
QString tagesZeile(const QString &tag, int sichtbar, int gesamt, bool gefiltert)
{
    const QDate d = QDate::fromString(tag, Qt::ISODate);
    QString datum = QCoreApplication::translate("tz::Hauptfenster", "Ohne Datum");
    if (d.isValid()) {
        const QLocale gebiet = anzeigeLocale();
        QString wochentag = gebiet.dayName(d.dayOfWeek(), QLocale::ShortFormat);
        if (wochentag.endsWith(QLatin1Char('.')))
            wochentag.chop(1);
        datum = wochentag + QLatin1Char(' ') + gebiet.toString(d, datumsmuster(QStringLiteral("dd.MM.")));
    }
    const QString anzahl = gefiltert ? QCoreApplication::translate("tz::Hauptfenster", "%1 von %2").arg(sichtbar).arg(gesamt)
                                     : QString::number(gesamt);
    return datum + QStringLiteral(" · ") + anzahl;
}

QString gruppenZeile(const QString &schluessel, int sichtbar, int gesamt, bool gefiltert)
{
    if (schluessel == QLatin1String("laeuft"))
        return QCoreApplication::translate("tz::Hauptfenster", "Läuft");
    if (schluessel == QLatin1String("naechste"))
        return QCoreApplication::translate("tz::Hauptfenster", "Als Nächstes");
    if (schluessel == QLatin1String("erledigt"))
        return QCoreApplication::translate("tz::Hauptfenster", "Erledigt · %1").arg(sichtbar);
    return tagesZeile(schluessel, sichtbar, gesamt, gefiltert);
}

} // namespace

Hauptfenster::Hauptfenster(QWidget *eltern)
    : QMainWindow(eltern)
    , m_server(this)
{
    // Regeldaten (ADR „Regelwerk als Daten“): mitgelieferte Ressourcen und
    // eigene Fassungen aus dem Benutzerordner anmelden; es gilt die Fassung der
    // Veranstaltung. Abgelehnte Dateien werden gemeldet, nie ersetzt.
    {
        QStringList meldungen;
        meldeMitgelieferteRegelwerkeAn(&meldungen, QStringLiteral(":/regelwerk"), &m_regelwerkWarnungen);
        meldeEigeneRegelwerkeAn(&meldungen, &m_regelwerkWarnungen);
        for (const QString &m : meldungen)
            qWarning("Regelwerk: %s", qPrintable(m));
        // Unbekannte Zusatzfelder: sichtbar (Protokoll, Statuszeile, Veranstaltungsdaten), nicht still.
        for (const QString &w : m_regelwerkWarnungen)
            qWarning("Regelwerk: Warnung %s", qPrintable(w));
        if (!m_regelwerkWarnungen.isEmpty())
            statusBar()->showMessage(tr("Regeldateien mit Hinweisen beim Laden (%1), siehe Stammdaten → "
                                        "Veranstaltung → Regelwerke verwalten.")
                                         .arg(m_regelwerkWarnungen.size()),
                                     20000);
    }
    waehleRegelwerk();

    m_kontext.server = &m_server;
    auto aktuelleRunde = [this](int id, int ri) -> Runde * {
        for (auto &t : m_veranstaltung.turniere)
            if (t.id == id && t.ablauf.schritt == Ablaufschritt::Wertung
                && turnierstand(t).zustand == Turnierzustand::Laeuft && t.ablauf.runde == ri
                && ri >= 0 && ri < static_cast<int>(t.runden.size()))
                return &t.runden[ri];
        return nullptr;
    };
    m_server.setzeSprache(aktiveSprache() == Oberflaechensprache::Englisch ? QStringLiteral("en") : QStringLiteral("de"));
    new Wachbedarf([this] { // D3-1
        const Netzbetrieb *nb = aktiverNetzbetrieb();
        return mussWachBleiben(m_server, nb ? nb->arbeitsplatzAnzahl() : 0);
    }, this);
    auto &digi = m_server.digi();
    digi.pruefeAbgabe = [this, aktuelleRunde](const DigiFreigabe &f, int wr) -> QString {
        const Runde *r = aktuelleRunde(f.turnierId, f.rundenIndex);
        if (!r || r->eingabeart == Eingabeart::Kreuzsumme)
            return tr("Die Runde ist nicht mehr zur Einzelwertung geöffnet.");
        for (const auto &t : m_veranstaltung.turniere) {
            if (t.id != f.turnierId)
                continue;
            const auto &ids = effektiveWertungsrichter(t, *r);
            if (ids != f.wertungsrichterIds || effektiveTaenze(t, *r) != f.taenze || r->startnummern != f.startnummern)
                return tr("Die Runde wurde geändert. Bitte gleich noch einmal versuchen.");
            const auto j = std::find(ids.begin(), ids.end(), wr) - ids.begin();
            if (f.tanz >= 0) { // AJS: ein Bogen je Tanz
                if (std::ranges::any_of(r->ajs.wertungen, [&](const AjsEintrag &e) {
                        return e.tanz == f.tanz && e.wertungsrichterId == wr && (e.wert1 >= 0 || e.wert2 >= 0);
                    }))
                    return tr("Für diesen Zettel liegen bereits manuelle Eingaben vor.");
                continue;
            }
            if (std::ranges::count(r->erfassteZettel, wr)
                || std::ranges::count(r->erfassteTanzzettel, wr, &Tanzzettel::wertungsrichterId)
                || std::ranges::any_of(r->lifts, [wr](const auto &l) { return l.wertungsrichterId == wr; }))
                return tr("Für diesen Zettel liegt bereits eine Wertung vor.");
            for (const auto &tanz : r->wertungen)
                for (const auto &paar : tanz)
                    if (j < static_cast<int>(paar.size()) && paar[j])
                        return tr("Für diesen Zettel liegen bereits manuelle Eingaben vor.");
        }
        return {};
    };
    connect(&digi, &DigiDienst::bogenAbgesendet, this, [this, aktuelleRunde](int id, int ri, int wr, int tanz) {
        const auto *b = m_server.digi().bogen(id, ri, wr, tanz);
        auto *r = aktuelleRunde(id, ri);
        const bool uebernommen = r && b && trageBogenEin(m_veranstaltung, *b);
        m_server.digi().meldeUebernahme(id, ri, wr, uebernommen, tanz); // Protokoll der digitalen Wertung
        if (uebernommen) {
            // Bei Importen ist „läuft“ zunächst nur aus der Runde abgeleitet.
            // Auch nach dem letzten Finalbogen muss die Korrektur möglich bleiben.
            for (auto &t : m_veranstaltung.turniere)
                if (t.id == id)
                    t.ablauf.zustand = Ablaufzustand::Laeuft;
            r->eingabe = Eingabeweg::Digital;
            bearbeitet();
            m_abgleichQuellen.clear();
            navigationGewaehlt();
        }
    });
    // Öffnen der Runde für die Wertungsrichter = Startsignal im Zeitplan. Eingereiht: Der
    // Dienst ist sonst noch mitten in der Freigabe.
    connect(&digi, &DigiDienst::rundeFreigegeben, this, [this, aktuelleRunde](int id, int ri, int tanz) {
        if (!aktuelleRunde(id, ri)
            || !meldeRundenstart(m_veranstaltung, id, ri, tanz, QDateTime::currentDateTime().toString(Qt::ISODate).toStdString()))
            return;
        bearbeitet();
        m_abgleichQuellen.clear(); // auch das Turnierfenster zeigt „läuft seit“
        if (m_stapel->currentWidget() == m_zeitplan)
            m_zeitplan->nachziehen();
    }, Qt::QueuedConnection);
    // Tablet der Turnierleitung: „Läuft jetzt“ und Rücknahme im Zeitplan, mit
    // denselben Prüfungen wie auf der Seite „Zeitplan“.
    m_server.starteBlock = [this](int id, bool zurueck) -> QString {
        if (m_nurAnsicht)
            return tr("Geplant wird am Hauptrechner, dieser Rechner zeigt nur an.");
        const Zeitplanposition *p = findePosition(m_veranstaltung.zeitplan, id);
        if (!p)
            return tr("Der Block steht nicht mehr im Zeitplan.");
        if (p->art != Positionsart::FreierBlock)
            if (const QString bei = m_kontext.turnierBearbeitetVon(p->turnierId); !bei.isEmpty())
                return tr("Das Turnier wird gerade an Rechner „%1“ bearbeitet. Den Start dort im Turnierfenster melden oder zurücknehmen.").arg(bei);
        const std::string jetzt = QDateTime::currentDateTime().toString(Qt::ISODate).toStdString();
        if (!zurueck)
            if (const std::string grund = startHindernis(m_veranstaltung, id, jetzt); !grund.empty())
                return kernText(grund);
        if (!(zurueck ? nimmStartZurueck(m_veranstaltung, id) : startePosition(m_veranstaltung, id, jetzt)))
            return tr("Der Beginn lässt sich nicht mehr ändern.");
        bearbeitet();
        m_abgleichQuellen.clear();
        m_server.setzeVeranstaltung(m_veranstaltung); // das Tablet lädt gleich nach
        if (m_stapel->currentWidget() == m_zeitplan)
            m_zeitplan->nachziehen();
        return {};
    };
    // Self-Service-Terminal: bucht wie ein Check-in-Arbeitsplatz, auch in Turniere,
    // die gerade ein anderer Rechner hält.
    m_server.bucheCheckin = [this](const Checkinbuchung &b) -> QString {
        if (m_nurAnsicht || zeigtAuswahl())
            return tr("Eingecheckt wird am Hauptrechner.");
        Veranstaltung probe = m_veranstaltung;
        if (const std::string e = tz::bucheCheckin(probe, b); !e.empty())
            return kernText(e);
        if (m_netz && m_netz->hatBetrieb() && !m_netz->betrieb()->checkinEinordnen(b))
            return tr("Der Check-in konnte im Netz nicht eingeordnet werden.");
        QString fehler;
        bucheCheckin(b, &fehler);
        m_server.setzeVeranstaltung(m_veranstaltung); // die Antwort zeigt den neuen Stand
        return fehler;
    };
    m_kontext.webadresse = [this] {
        return m_server.port() ? QStringLiteral("http://%1:%2").arg(lokaleAdresse()).arg(m_server.port()) : QString();
    };
    m_kontext.anzeigebilderGewaehlt = [this] { ladeAnzeigebilderNeu(); };
    digi.darfEntsperren = [this, aktuelleRunde](const DigiBogen &b) {
        const auto *r = aktuelleRunde(b.turnierId, b.rundenIndex);
        if (!r || r->eingabeart == Eingabeart::Kreuzsumme)
            return false;
        // Nur den unveränderten Originalbogen zur Korrektur zurückgeben.
        const auto &ts = m_veranstaltung.turniere;
        const auto t = std::ranges::find(ts, b.turnierId, &Turnier::id);
        if (b.tanz >= 0)
            return effektiveTaenze(*t, *r) == b.taenze && ajsBogenStehtImModell(*r, b);
        if (r->startnummern != b.startnummern || effektiveTaenze(*t, *r) != b.taenze
            || r->wertungen.size() != b.werte.size()
            || !std::ranges::count(r->erfassteZettel, b.wertungsrichterId))
            return false;
        std::set<std::pair<std::string, int>> liftsImModell, liftsAufDemBogen;
        for (const auto &l : r->lifts)
            if (l.wertungsrichterId == b.wertungsrichterId)
                liftsImModell.emplace(l.tanz, l.startnummer);
        for (size_t d = 0; d < b.lifts.size() && d < b.taenze.size(); ++d)
            for (int nr : b.lifts[d])
                liftsAufDemBogen.emplace(b.taenze[d], nr);
        if (liftsImModell != liftsAufDemBogen)
            return false;
        const auto &ids = effektiveWertungsrichter(*t, *r);
        const size_t j = std::find(ids.begin(), ids.end(), b.wertungsrichterId) - ids.begin();
        if (j == ids.size())
            return false;
        for (size_t d = 0; d < b.werte.size(); ++d) {
            if (r->wertungen[d].size() != b.werte[d].size())
                return false;
            for (size_t i = 0; i < b.werte[d].size(); ++i)
                if (r->wertungen[d][i].size() <= j || r->wertungen[d][i][j] != b.werte[d][i])
                    return false;
        }
        return true;
    };
    connect(&digi, &DigiDienst::bogenEntsperrt, this,
            [this, aktuelleRunde](int id, int ri, int wr, int tanz, const QString &begruendung, const QString &wer) {
                if (!aktuelleRunde(id, ri))
                    return;
                nimmBogenHeraus(m_veranstaltung, id, ri, wr, tanz, QDateTime::currentDateTime().toString(Qt::ISODate).toStdString(),
                                begruendung.toStdString(), wer.toStdString());
                bearbeitet();
                m_abgleichQuellen.clear();
                navigationGewaehlt();
            });
    // Ein Wertungsrichter meldet ein Paar, das auf den Bögen fehlt (WDSF 7.21). Eingereiht: Der Dienst
    // beantwortet noch die Anfrage des Geräts.
    connect(&digi, &DigiDienst::paarFehlt, this, [this, aktuelleRunde](int id, int ri, int wr, int nr) {
        const Runde *r = aktuelleRunde(id, ri);
        const auto t = std::ranges::find(m_veranstaltung.turniere, id, &Turnier::id);
        if (!r || t == m_veranstaltung.turniere.end())
            return;
        const auto w = std::ranges::find(m_veranstaltung.wertungsrichter, wr, &Wertungsrichter::id);
        const QString wer = w == m_veranstaltung.wertungsrichter.end() ? QString::number(wr) : QString::fromStdString(w->kennung.empty() ? w->name : w->kennung);
        if (Systemmeldung::bestaetige(this, tr("Paar fehlt auf dem Bogen"),
                                      tr("Wertungsrichter %1 meldet in %2: Nr. %3 tanzt, steht aber nicht auf dem Bogen.\n\nIn die Runde aufnehmen? Alle Geräte bekommen das "
                                         "Paar, die bisherigen Wertungen bleiben. Schon bestätigte Tänze bestätigen die Wertungsrichter noch einmal.")
                                          .arg(wer, QString::fromStdString(rundenName(*t, ri))).arg(nr),
                                      tr("Aufnehmen")))
            nimmFehlendesPaarAuf(id, ri, nr, wer);
    }, Qt::QueuedConnection);
    connect(&digi, &DigiDienst::statusGeaendert, this, &Hauptfenster::gleicheDigiSperrenAb);
    m_kontext.v = &m_veranstaltung;
    m_kontext.regelwerk = &m_regelwerk;
    m_kontext.geaendert = [this] { bearbeitet(); };
    m_kontext.eingabeGesperrt = [this](QWidget *w) { return seiteEingabe(w, true); };
    m_kontext.regelwerkGewechselt = [this] { waehleRegelwerk(); };
    m_kontext.struktur = [this](int turnier) {
        baueNavigation(turnier >= 0 ? Seitenart::Turnier : Seitenart::Veranstaltung, turnier);
        bearbeitet();
    };
    m_kontext.turnierliste = [this] {
        const QTreeWidgetItem *item = aktuellesItem();
        const auto art = item ? static_cast<Seitenart>(item->data(0, RolleArt).toInt()) : Seitenart::Turniere;
        baueNavigation(istTurnierArt(art) ? Seitenart::Turniere : art, -1);
        bearbeitet();
    };
    m_kontext.zeigeTurnier = [this](int turnier) { oeffneTurnierfenster(turnier); };
    m_kontext.starterGesperrt = [this] {
        return m_nurAnsicht ? tr("Starterdaten und Startnummern, die für mehrere Turniere gelten, ändert nur der Hauptrechner (zentrale "
                                 "Starterliste); hier nur Meldungen dieses Turniers.")
                            : QString();
    };
    m_kontext.arbeitsplatz = [this] { return m_nurAnsicht; };
    m_kontext.teamGeaendert = [this](int turnierId, int starterId, const Teamaenderung &a) {
        if (Netzbetrieb *nb = aktiverNetzbetrieb())
            nb->teamGeaendert(turnierId, starterId, a);
    };
    m_kontext.nachmeldenGesperrt = [this] {
        if (!m_nurAnsicht || m_veranstaltung.startnummernModus == StartnummernModus::JeTurnier)
            return QString();
        const Netzbetrieb *nb = aktiverNetzbetrieb();
        return nb && nb->kannBuchen() ? QString()
                                      : tr("Die Startnummern gelten für mehrere Turniere. Ohne Verbindung zum Hauptrechner lässt sich hier keine "
                                           "vergeben, sie könnte schon an einem anderen Rechner ausgegeben sein. Bitte warten, bis die Verbindung steht.");
    };
    m_kontext.wertungsrichterGesperrt = [this] {
        return m_nurAnsicht ? tr("Steht die Person nicht in der Liste, trägt sie der Hauptrechner unter „Wertungsrichter“ ein.") : QString();
    };
    m_kontext.turnierlisteHalten = [this] { return turnierlisteHalten(); };
    m_kontext.turnierlisteLoslassen = [this] { turnierlisteLoslassen(); };
    m_kontext.turnierBearbeitetVon = [this](int turnierId) {
        Netzbetrieb *nb = aktiverNetzbetrieb();
        return nb ? nb->sperreBei(turnierId) : QString();
    };
    m_kontext.verteile = [this] {
        if (Netzbetrieb *nb = aktiverNetzbetrieb(); nb && nb->modus() == Netzbetrieb::Modus::Hauptrechner)
            nb->standJetztSenden();
    };
    m_kontext.drucken = [this](Liste liste, int turnier) { druckeListe(liste, turnier); };
    m_kontext.druckDialog = [this](int turnier, int runde) { oeffneDruckDialog(turnier, runde); };
    m_kontext.vorschau = [this](const QList<Dokument> &d) { zeigeVorschau(d, this, QString(), druckOrdner()); };
    m_kontext.druckvorschau = [this](const QList<Dokument> &d) { zeigeVorschau(d, this, QString(), druckOrdner(), false, Vorschauweg::Drucken); };
    m_kontext.checkin = [this](int turnier) { oeffneCheckin(turnier); };
    m_kontext.checkinStellen = [this](const Checkinbuchung &b, QString *f) {
        if (Netzbetrieb *nb = aktiverNetzbetrieb())
            return nb->checkinStellen(b, f);
        if (f)
            *f = tr("Warten auf Verbindung zum Hauptrechner. Es wurde nichts gespeichert.");
        return false;
    };
    m_kontext.wrCheckin = [this](int turnier) {
        if (CheckinFenster *c = oeffneCheckin(turnier))
            c->setzeWrModus(true);
    };
    m_kontext.htmlExport = [this](int turnier) { oeffneHtmlExport(turnier); };
    m_liveExport = new LiveExport(m_veranstaltung, this);
    connect(m_liveExport, &LiveExport::meldung, this,
            [this](const QString &text, bool fehler) { statusBar()->showMessage(text, fehler ? 20000 : 6000); });
    connect(this, &Hauptfenster::standGeaendert, m_liveExport, [this] {
        // Bloßes Öffnen ist keine Änderung: Wer eine alte oder kopierte Datei nur
        // ansieht, soll damit nicht die Seiten im Netz ersetzen.
        if (!m_nurAnsicht)
            m_liveExport->setzeDatei(m_pfad);
        if (!m_nurAnsicht && !m_wirdGeladen)
            m_liveExport->aenderung();
        zeigeWebStand();
    });
    // Dateien für die Fernsehgrafik (src/tvexport): gleiche Auslöser, eigener Ordner.
    m_tvExport = new TvLiveExport(m_veranstaltung, this);
    connect(m_tvExport, &TvLiveExport::meldung, this,
            [this](const QString &text, bool fehler) { statusBar()->showMessage(text, fehler ? 20000 : 6000); });
    connect(this, &Hauptfenster::standGeaendert, m_tvExport, [this] {
        if (m_nurAnsicht)
            return;
        m_tvExport->setzeDatei(m_pfad);
        if (!m_wirdGeladen)
            m_tvExport->aenderung();
    });
    // Ergebnisdaten für Grafik und Medien (src/feed): je Zugang ein eigener Ordner.
    m_feed = new FeedAusgabe(m_veranstaltung, FeedZugang::Oeffentlich, this);
    m_feedRegie = new FeedAusgabe(m_veranstaltung, FeedZugang::Regie, this);
    for (FeedAusgabe *f : {m_feed, m_feedRegie}) {
        connect(f, &FeedAusgabe::meldung, this,
                [this](const QString &text, bool fehler) { statusBar()->showMessage(text, fehler ? 20000 : 6000); });
        f->sender().setzeErlaubnis([this] { return !m_nurAnsicht; });
        connect(this, &Hauptfenster::standGeaendert, f, [this, f] {
            if (m_nurAnsicht)
                return;
            f->setzeDatei(m_pfad);
            if (!m_wirdGeladen)
                f->aenderung();
        });
    }
    connect(m_liveExport, &LiveExport::zustandGeaendert, this, &Hauptfenster::zeigeWebStand);
    // Zeitplan ans Online-Tool, nur vom Hauptrechner (docs/online-tool.md).
    m_online = new OnlineSender(m_veranstaltung, this);
    m_online->setzeErlaubnis([this] { return !m_nurAnsicht; });
    connect(this, &Hauptfenster::standGeaendert, m_online, &OnlineSender::aenderung);
    m_kontext.onlineTool = [this] { OnlineDialog(m_veranstaltung, *m_online, this).exec(); };
    m_kontext.rundeAbgeschlossen = [this](int turnierId) {
        if (m_nurAnsicht)
            return; // exportiert der Hauptrechner, sobald der Stand dort ist (uebernehmeTurnier)
        m_liveExport->ausloesen(turnierId);
        m_tvExport->ausloesen();
        m_feed->ausloesen();
        m_feedRegie->ausloesen();
    };
    m_kontext.errechneteKombination = [this] {
        if (zeigtAuswahl() || m_nurAnsicht) // im Netz nur am Hauptrechner
            return;
        KombinationsDialog dlg(m_kontext, this);
        fuehreAus(dlg);
    };
    m_kontext.startgelderFestlegen = [this] { startgelderFestlegen(); };
    m_kontext.esvDatei = [this](int turnier, bool ausfall) { oeffneEsvDatei(turnier, ausfall); };
    m_kontext.wertungsrichterZuteilen = [this](int turnier) {
        zeigeSeite(Seitenart::Turnier, turnier);
        if (m_turnierSeite)
            m_turnierSeite->zeigeWertungsrichter();
        holeNachVorn(this);
    };
    m_kontext.turnierleitungEintragen = [this](int turnier) {
        zeigeSeite(Seitenart::Turnier, turnier);
        if (m_turnierSeite)
            m_turnierSeite->zeigeTurnierleitung();
        holeNachVorn(this);
    };
    m_kontext.wertungsrichterStammdaten = [this](int) {
        zeigeSeite(Seitenart::Wertungsrichter);
        holeNachVorn(this);
    };
    m_kontext.kannSichern = [this] {
        if (m_nurAnsicht)
            return aktiverNetzbetrieb() != nullptr;
        const auto *dienst = findChild<Sicherungsdienst *>();
        return dienst && !m_pfad.isEmpty() && anlassAktiv(dienst->einstellungen(), Sicherungsanlass::VorRundenErsetzen);
    };
    const auto sichereJetzt = [this](Sicherungsanlass anlass, QString *fehler) {
        if (m_nurAnsicht) { // der Hauptrechner sichert beim Übernehmen; ohne Verbindung hier festhalten
            Netzbetrieb *nb = aktiverNetzbetrieb();
            const bool ok = nb && nb->sichereGehaltene(anlass == Sicherungsanlass::VorHerausnehmen ? tr("Vor dem Herausnehmen eines Starters") : tr("Vor dem Ersetzen von Runden"));
            if (!ok && fehler)
                *fehler = tr("Der Stand ließ sich an diesem Rechner nicht festhalten.");
            return ok;
        }
        auto *dienst = findChild<Sicherungsdienst *>();
        if (!dienst) {
            if (fehler)
                *fehler = tr("Keine Sicherung eingerichtet.");
            return false;
        }
        const Sicherungsergebnis r = dienst->ereignis(anlass);
        if (!r.ok && fehler)
            *fehler = r.fehler.isEmpty() ? tr("Die Sicherung ist ausgeschaltet.") : r.fehler;
        return r.ok;
    };
    m_kontext.sichereVorErsetzen = [sichereJetzt](QString *fehler) { return sichereJetzt(Sicherungsanlass::VorRundenErsetzen, fehler); };
    m_kontext.sichereVorHerausnehmen = [sichereJetzt](QString *fehler) { return sichereJetzt(Sicherungsanlass::VorHerausnehmen, fehler); };
    m_kontext.veroeffentlicheSofort = [this]() -> QString {
        if (m_nurAnsicht)
            return {};
        m_server.setzeVeranstaltung(m_veranstaltung);
        if (m_video)
            m_video->aktualisiere();
        m_tvExport->ausloesen();
        m_feed->ausloesen();
        m_feedRegie->ausloesen();
        const auto e = ladeExportEinstellungen(m_veranstaltung);
        if (!e || e->ordner.trimmed().isEmpty())
            return {}; // noch nie exportiert
        if (e->live && !m_liveExport->andereDatei() && m_liveExport->aktualisiere())
            return {};
        return tr("Der automatische Webseiten-Export ist aus. Schon veröffentlichte Webseiten ändern sich erst, wenn Sie sie "
                  "unter „Ergebnisse als Webseiten exportieren“ neu exportieren.");
    };

    // Programmweit, nicht nur am Hauptfenster: auch Fenster ohne Elternfenster
    // (Check-in, Turnierfenster, Dialoge) brauchen #warnung, #ablaufstatus usw.
    qApp->setStyleSheet(hauptStil());
    // Hell/Dunkel gewechselt: Stylesheet und Zustandsfarben der Navigation neu.
    connect(Farbschema::instanz(), &Farbschema::geaendert, this, [this] {
        qApp->setStyleSheet(hauptStil());
        aktualisiereNavigationsfarben();
    });

    // Navigation links: oben die Turniere, unten Starter und die Stammdaten.
    auto *leiste = new QWidget;
    leiste->setObjectName(QStringLiteral("navigationsleiste"));
    auto *leisteLayout = new QVBoxLayout(leiste);
    leisteLayout->setContentsMargins(0, 0, 0, 8);
    leisteLayout->setSpacing(0);
    // Kopf: Name der Veranstaltung (aktualisiereTitel), ohne Veranstaltung „Tanzturnier“.
    m_marke = new QLabel(tr("Tanzturnier"));
    m_marke->setObjectName(QStringLiteral("marke"));
    m_marke->setTextFormat(Qt::PlainText);
    m_marke->setWordWrap(true);
    leisteLayout->addWidget(m_marke);
    auto baum = [this](const QString &name, QTreeWidget *b) {
        b->setObjectName(name);
        b->setHeaderHidden(true);
        // Ohne Stylesheet (Systemstil zeichnet): Rahmen und Zeilenhöhe im Code.
        b->setFrameShape(QFrame::NoFrame);
        b->setItemDelegate(new Zeilenabstand(b));
        b->setIndentation(16);
        b->setFocusPolicy(Qt::NoFocus);
        b->setUniformRowHeights(true);
        connect(b, &QTreeWidget::currentItemChanged, this, [this, b](QTreeWidgetItem *aktuell) {
            if (aktuell && aktuell->flags().testFlag(Qt::ItemIsSelectable))
                navigationsBaumGewaehlt(b);
        });
        // Klick auf einen Gruppenkopf: Die gezeigte Seite bleibt markiert.
        connect(b, &QTreeWidget::itemSelectionChanged, this, [this, b] {
            if (m_gewaehlt && m_gewaehlt->treeWidget() == b && b->selectedItems().isEmpty()) {
                const QSignalBlocker sperre(b);
                m_gewaehlt->setSelected(true);
            }
        });
        return b;
    };
    m_navigation = baum(QStringLiteral("navigation"), new Inhaltsliste<QTreeWidget>);
    m_navigation->setExpandsOnDoubleClick(false); // schon der einfache Klick klappt
    connect(m_navigation, &QTreeWidget::itemClicked, this, [this](QTreeWidgetItem *i) {
        if (i->data(0, RolleArt).toInt() == static_cast<int>(Seitenart::Video))
            oeffneVideo();
        else if (i->childCount() > 0)
            i->setExpanded(!i->isExpanded());
    });
    auto stammdatenGeklappt = [this](const QTreeWidgetItem *i) {
        QSettings().setValue(stammdatenSchluessel(istTurniertag(m_veranstaltung)), i->isExpanded());
        passeNavigationshoeheAn();
        spiegeleNavigation();
    };
    connect(m_navigation, &QTreeWidget::itemExpanded, this, stammdatenGeklappt);
    connect(m_navigation, &QTreeWidget::itemCollapsed, this, stammdatenGeklappt);
    m_turnierKopf = new QLabel(tr("TURNIERE"));
    m_turnierKopf->setObjectName(QStringLiteral("abschnitt"));
    leisteLayout->addWidget(m_turnierKopf);
    m_filter = new QLineEdit;
    m_filter->setObjectName(QStringLiteral("filter"));
    m_filter->setPlaceholderText(tr("Turniere filtern …"));
    m_filter->setClearButtonEnabled(true);
    leisteLayout->addWidget(m_filter);
    connect(m_filter, &QLineEdit::textChanged, this, &Hauptfenster::filtereTurniere);
    // Auswahl nach Tag und Fläche; nur sichtbar, wenn es mehr als einen Tag
    // bzw. mehr als eine Fläche gibt.
    auto *auswahlZeile = new QHBoxLayout;
    auswahlZeile->setContentsMargins(abstand::kKlein, abstand::kEng, abstand::kKlein, abstand::kKlein);
    auswahlZeile->setSpacing(abstand::kKlein);
    m_tagFilter = new QComboBox;
    m_tagFilter->setObjectName(QStringLiteral("tagfilter"));
    m_tagFilter->setToolTip(tr("Nur Turniere dieses Tages zeigen"));
    m_tagFilter->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    m_tagFilter->setMinimumContentsLength(6);
    m_flaechenFilter = new QComboBox;
    m_flaechenFilter->setObjectName(QStringLiteral("flaechenfilter"));
    m_flaechenFilter->setToolTip(tr("Nur Turniere auf dieser Fläche zeigen"));
    m_flaechenFilter->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    m_flaechenFilter->setMinimumContentsLength(6);
    auswahlZeile->addWidget(m_tagFilter, 1);
    auswahlZeile->addWidget(m_flaechenFilter, 1);
    leisteLayout->addLayout(auswahlZeile);
    connect(m_tagFilter, &QComboBox::currentIndexChanged, this, [this] {
        gruppiereNeu(); // der gewählte Tag gilt als aktueller Tag
        filtereTurniere();
    });
    connect(m_flaechenFilter, &QComboBox::currentIndexChanged, this, &Hauptfenster::filtereTurniere);
    m_turnierNav = baum(QStringLiteral("turniernavigation"), new QTreeWidget);
    m_turnierNav->setRootIsDecorated(true);
    // Spalte 0: Zustandszeichen und Turniername, Spalte 1: Kurzstand („VR: 36“).
    m_turnierNav->setColumnCount(2);
    m_turnierNav->header()->setStretchLastSection(false);
    m_turnierNav->header()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_turnierNav->header()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    // Reicht die Breite nicht (die Seite rechts hat eine Mindestbreite), bricht ein langer
    // Turniername in eine zweite Zeile um, statt mit „…“ abgeschnitten zu werden.
    m_turnierNav->setUniformRowHeights(false);
    m_turnierNav->setWordWrap(true);
    m_turnierNav->setTextElideMode(Qt::ElideNone);
    m_turnierNav->setItemDelegate(new Namensumbruch(m_turnierNav));
    connect(m_turnierNav->header(), &QHeaderView::sectionResized, m_turnierNav, [this](int spalte) {
        if (spalte == 0)
            QTimer::singleShot(0, m_turnierNav, [this] { m_turnierNav->doItemsLayout(); });
    });
    leisteLayout->addWidget(m_turnierNav, 1);
    auto gruppeGeklappt = [this](const QTreeWidgetItem *i) {
        if (i->parent())
            return;
        m_klappwunsch.insert(i->data(0, RolleTag).toString(), i->isExpanded());
        spiegeleNavigation();
    };
    connect(m_turnierNav, &QTreeWidget::itemExpanded, this, gruppeGeklappt);
    connect(m_turnierNav, &QTreeWidget::itemExpanded, this, [this] { passeLeistenbreiteAn(); }, Qt::QueuedConnection);
    connect(m_turnierNav, &QTreeWidget::itemCollapsed, this, gruppeGeklappt);
    connect(m_turnierNav, &QTreeWidget::itemDoubleClicked, this, [this](QTreeWidgetItem *i) {
        if (i->data(0, RolleArt).toInt() == static_cast<int>(Seitenart::Turnier))
            oeffneTurnierfenster(i->data(0, RolleTurnier).toInt());
    });
    m_offenKopf = new QLabel(tr("GEÖFFNETE TURNIERFENSTER"));
    m_offenKopf->setObjectName(QStringLiteral("abschnitt"));
    leisteLayout->addWidget(m_offenKopf);
    m_offeneListe = new Inhaltsliste<QListWidget>;
    m_offeneListe->setObjectName(QStringLiteral("offene"));
    m_offeneListe->setFrameShape(QFrame::NoFrame);
    m_offeneListe->setItemDelegate(new Zeilenabstand(m_offeneListe, 6));
    m_offeneListe->setFocusPolicy(Qt::NoFocus);
    m_offeneListe->setToolTip(tr("Klick holt das Turnierfenster nach vorne"));
    leisteLayout->addWidget(m_offeneListe);
    leisteLayout->addSpacing(abstand::kKlein);
    leisteLayout->addWidget(m_navigation);
    connect(m_offeneListe, &QListWidget::itemClicked, this, [this](QListWidgetItem *i) {
        const auto *f = m_fenster.value(m_offeneListe->row(i)).data();
        if (f)
            oeffneTurnierfenster(f->turnierIndex());
    });
    leisteLayout->addSpacing(abstand::kKlein);
    auto *knoepfe = new QHBoxLayout;
    knoepfe->setContentsMargins(8, 0, 8, 0);
    auto *oeffnen = new QPushButton(tr("Turnier öffnen"));
    oeffnen->setToolTip(tr("Turnier in einem eigenen Fenster öffnen (auch Doppelklick auf ein Turnier in der "
                           "Liste; ein einfacher Klick zeigt die Turnierdaten)"));
    auto *oeffnenMenue = new QMenu(oeffnen);
    connect(oeffnenMenue, &QMenu::aboutToShow, this, [this, oeffnenMenue] { fuelleOeffnenMenue(oeffnenMenue); });
    oeffnen->setMenu(oeffnenMenue);
    // B24: kein eigenes „+ Turnier“ mehr; neue Turniere über Menü Turnier → Neues Turnier
    // oder die Seite „Turniere der Veranstaltung“.
    knoepfe->addWidget(oeffnen, 1);
    leisteLayout->addLayout(knoepfe);

    // Arbeitsseiten rechts
    m_stapel = new Seitenstapel;
    m_veranstaltungSeite = new VeranstaltungSeite(m_kontext);
    m_wertungsrichter = new WertungsrichterSeite(m_kontext);
    m_offizielle = new OffizielleSeite(m_kontext);
    m_starter = new StarterSeite(m_kontext);
    m_turnierSeite = new TurnierSeite(m_kontext);
    m_startliste = new StartlisteSeite(m_kontext);
    m_runden = new RundenSeite(m_kontext);
    m_ergebnis = new ErgebnisSeite(m_kontext);
    m_turniere = new TurniereSeite(m_kontext);
    m_flaechen = new FlaechenSeite(m_kontext);
    m_uebersicht = new UebersichtSeite(m_kontext);
    connect(m_uebersicht, &UebersichtSeite::seiteGewuenscht, this, [this](int art) { zeigeSeite(static_cast<Seitenart>(art)); });
    connect(m_uebersicht, &UebersichtSeite::turnierGewuenscht, this, [this](int turnier) {
        // Vorbereitung: Turnierdaten; Turniertag: gleich das Turnierfenster.
        if (m_uebersicht->zeigtTurniertag())
            oeffneTurnierfenster(turnier);
        else
            zeigeSeite(Seitenart::Turnier, turnier);
    });
    connect(m_uebersicht, &UebersichtSeite::wertungsrichterGewuenscht, this, [this](int turnier) {
        zeigeSeite(Seitenart::Turnier, turnier);
        m_turnierSeite->zeigeWertungsrichter();
    });
    connect(m_uebersicht, &UebersichtSeite::checkinGewuenscht, this, [this](const QString &tag) { tag.isEmpty() ? oeffneCheckinHeute() : void(oeffneCheckin(-1, tag)); });
    connect(m_uebersicht, &UebersichtSeite::pruefungGewuenscht, this, &Hauptfenster::zeigePruefung);
    connect(m_uebersicht, &UebersichtSeite::startgeldGewuenscht, this, [this] {
        if (CheckinFenster *c = oeffneCheckin())
            c->oeffneStartgeld();
    });
    // Tageswechsel: „Als Nächstes“ gilt ab Mitternacht für den neuen Tag.
    connect(m_uebersicht, &UebersichtSeite::minuteVergangen, this, [this] {
        if (!zeigtAuswahl())
            gruppiereNeu();
    });
    m_panels = new PanelSeite(m_kontext);
    m_zeitplan = new ZeitplanSeite(m_kontext);
    m_personalplan = new PersonalplanSeite(m_kontext);
    for (QWidget *s : std::initializer_list<QWidget *>{m_veranstaltungSeite, m_wertungsrichter, m_offizielle, m_starter,
                                                       m_turnierSeite, m_startliste, m_runden, m_ergebnis, m_turniere,
                                                       m_flaechen, m_panels, m_uebersicht, m_zeitplan, m_personalplan}) {
        s->layout()->setContentsMargins(abstand::kGruppe, abstand::kMittel, abstand::kGruppe, abstand::kMittel);
        m_stapel->addWidget(s);
    }
    m_uebersicht->layout()->setContentsMargins(0, 0, 0, 0); // ihr Kopfband reicht bis an den Rand

    // Sperrbereiche im Netz (2026-12-21): Hinweis über der Seite und
    // Anfordern bei der ersten Eingabe (Hauptrechner; am Arbeitsplatz über
    // die Ansichtssperre).
    auto *seitenRahmen = new QWidget;
    auto *seitenLayout = new QVBoxLayout(seitenRahmen);
    seitenLayout->setContentsMargins(0, 0, 0, 0);
    seitenLayout->setSpacing(0);
    m_seitenHinweis = new QLabel;
    m_seitenHinweis->setObjectName(QStringLiteral("seitenSperre"));
    m_seitenHinweis->setWordWrap(true);
    m_seitenHinweis->hide();
    seitenLayout->addWidget(m_seitenHinweis);
    seitenLayout->addWidget(m_stapel, 1);
    m_seitenSperre = new Ansichtssperre(m_stapel, this, [this](QWidget *w, bool druecken) {
        return !m_nurAnsicht && seiteEingabe(w, druecken);
    });
    // Startliste in der Starterseite („nach Turnieren“): Turnierwechsel gibt die Sperre zurück.
    {
        auto wechsel = [this] {
            if (!m_seitenBereich.isEmpty() && m_seitenBereich != seitenBereich())
                seitenBereichAbgeben();
            aktualisiereSeitenHinweis();
        };
        connect(m_starter->turnierWahl(), &QComboBox::currentIndexChanged, this, wechsel, Qt::QueuedConnection);
        connect(m_starter->knopfAlle(), &QPushButton::clicked, this, wechsel, Qt::QueuedConnection);
        connect(m_starter->knopfTurniere(), &QPushButton::clicked, this, wechsel, Qt::QueuedConnection);
    }
    qApp->installEventFilter(m_seitenSperre);

    auto *split = new QSplitter;
    m_rahmen = NativRahmen::erzeuge(this);
    if (m_rahmen) {
        // Die Qt-Leiste bleibt als Modell bestehen, sichtbar ist die native.
        leiste->setParent(this);
        leiste->hide();
        split->addWidget(m_rahmen->seitenleiste());
        split->setHandleWidth(1);
        verbindeRahmen();
    } else {
        split->addWidget(leiste);
    }
    split->addWidget(seitenRahmen);
    split->setStretchFactor(1, 1);
    split->setChildrenCollapsible(false);
    split->setSizes({m_rahmen ? 270 : 260, 1000});
    split->setObjectName(QStringLiteral("arbeitsteiler"));
    m_arbeit = split;

    m_auswahl = new AuswahlSeite;
    connect(m_auswahl, &AuswahlSeite::eingeordnet, this,
            [this](const QString &meldung) { statusBar()->showMessage(meldung, 15000); });
    connect(m_auswahl, &AuswahlSeite::oeffnen, this, [this](const QString &pfad) {
        QString meldung;
        if (!oeffneVeranstaltungsdatei(pfad, &meldung))
            fehler(tr("Öffnen fehlgeschlagen"), meldung);
    });
    // Frisch aus der WDSF: die Lizenzen der Offiziellen im Hintergrund nachladen.
    connect(m_auswahl, &AuswahlSeite::ausWdsfAngelegt, this, [this] {
        if (zeigtAuswahl() || m_nurAnsicht)
            return; // ließ sich nicht öffnen
        m_wertungsrichter->wdsf()->holeAlle(WdsfLizenzspalte::Umfang::Fehlende, false);
        m_offizielle->wdsf()->holeAlle(WdsfLizenzspalte::Umfang::Fehlende, false);
    });
    // Verzögert, damit das Menü vorher zu ist.
    connect(m_auswahl, &AuswahlSeite::spracheGewechselt, this, &Hauptfenster::wechsleSprache, Qt::QueuedConnection);

    m_zentral = new Seitenstapel; // die Startseite ist niedriger als die Arbeitsseiten
    m_zentral->addWidget(m_arbeit);
    m_zentral->addWidget(m_auswahl);
    auto *zentralRahmen = new QWidget;
    auto *zentralLayout = new QVBoxLayout(zentralRahmen);
    zentralLayout->setContentsMargins(0, 0, 0, 0);
    zentralLayout->setSpacing(0);
    zentralLayout->addWidget(m_zentral, 1);
    setCentralWidget(zentralRahmen);
    if (m_rahmen) {
        // Die Seitenleiste reicht bis zum unteren Rand; die Statuszeile steht nur
        // unter der Arbeitsseite, auf der Startseite unter der Auswahl.
        m_statuszeile = new QStatusBar;
        m_statuszeile->setSizeGripEnabled(false);
        m_statuszeile->setObjectName(QStringLiteral("statuszeileNativ"));
        // Ohne Trennlinie und Kästchen des Qt-Stils, Text gedämpft wie in Systemprogrammen.
        auto stil = [this] {
            m_statuszeile->setStyleSheet(QStringLiteral("QStatusBar { background: transparent; border: none; }"
                                                        "QStatusBar::item { border: none; }"
                                                        "QStatusBar, QStatusBar QLabel { font-size: %2; color: %1; }")
                                             .arg(farbe(Farbrolle::Gedaempft).name(), schriftmass(Schriftstufe::Klein)));
        };
        stil();
        connect(Farbschema::instanz(), &Farbschema::geaendert, m_statuszeile, stil);
        seitenLayout->addWidget(m_statuszeile);
        connect(m_zentral, &QStackedWidget::currentChanged, this, [this, seitenLayout, zentralLayout] {
            (zeigtAuswahl() ? zentralLayout : seitenLayout)->addWidget(m_statuszeile);
        });
    }
#if defined(Q_OS_MACOS) && QT_VERSION >= QT_VERSION_CHECK(6, 9, 0)
    if (m_rahmen) {
        // Seitenleiste bis unter die Titelleiste; nur die Arbeitsseiten halten
        // den Abstand zur Werkzeugleiste ein.
        setWindowFlags(windowFlags() | Qt::ExpandedClientAreaHint | Qt::NoTitleBarBackgroundHint);
        for (QWidget *w : std::initializer_list<QWidget *>{this, zentralRahmen, m_zentral, m_arbeit, seitenRahmen, m_auswahl})
            w->setAttribute(Qt::WA_ContentsMarginsRespectsSafeArea, false);
    }
#endif

    m_speicherStatus = new QLabel;
    statusBar()->addPermanentWidget(m_speicherStatus);
    m_adresse = new QLabel(tr("Webserver: nicht gestartet"));
    statusBar()->addPermanentWidget(m_adresse);
    // R13: Sicherungskopien (daten/sicherung.h), Stand der letzten Sicherung in der Statuszeile.
    {
        auto *sicherung = new Sicherungsdienst(this);
        sicherung->setzeQuelle([this] { return &m_veranstaltung; }, [this] { return m_pfad; });
        sicherung->setzeEinstellungen(Sicherungseinstellungen::laden());
        auto *status = new QLabel(tr("Noch keine Sicherung"));
        status->setObjectName(QStringLiteral("sicherungsstatus"));
        statusBar()->addPermanentWidget(status);
        connect(sicherung, &Sicherungsdienst::gesichert, this,
                [this, status](const Sicherungsergebnis &r, Sicherungsanlass a) {
                    const QString zeit = QTime::currentTime().toString(QStringLiteral("HH:mm"));
                    if (r.zweitFehler.isEmpty() && !r.platzWarnung.isEmpty()) {
                        status->setProperty("warnung", true);
                        setzeTextrolle(status, Farbrolle::Fehler, true);
                        status->setText(tr("Gesichert %1, Platte fast voll!").arg(zeit));
                        status->setToolTip(kernText(r.platzWarnung));
                        statusBar()->showMessage(kernText(r.platzWarnung), 10000);
                    } else if (r.zweitFehler.isEmpty()) {
                        status->setProperty("warnung", false);
                        setzeTextrolle(status, Farbrolle::Keine);
                        status->setText(tr("Gesichert %1").arg(zeit));
                        status->setToolTip(tr("Letzte Sicherung (%1): %2")
                                               .arg(kernText(anlassText(a)), QDir::toNativeSeparators(r.pfad)));
                    } else {
                        status->setProperty("warnung", true);
                        setzeTextrolle(status, Farbrolle::Fehler, true);
                        status->setText(tr("Gesichert %1, zweites Ziel fehlt!").arg(zeit));
                        status->setToolTip(kernText(r.zweitFehler));
                        statusBar()->showMessage(kernText(r.zweitFehler), 10000);
                    }
                });
        connect(sicherung, &Sicherungsdienst::fehlgeschlagen, this, [this, status](const QString &meldung) {
            status->setProperty("warnung", true);
            setzeTextrolle(status, Farbrolle::Fehler, true);
            status->setText(tr("Sicherung fehlgeschlagen!"));
            status->setToolTip(meldung);
            statusBar()->showMessage(tr("Sicherung fehlgeschlagen: %1").arg(meldung), 10000);
        });
    }

    m_wdsfKnopf = new QPushButton(tr("WDSF aktualisieren"));
    m_wdsfKnopf->setToolTip(tr("Holt für alle WDSF-Turniere dieser Veranstaltung den aktuellen Stand aus der WDSF-Datenbank "
                               "(Offizielle, Startliste, Runden mit Wertungen). Nur lesend."));
    m_wdsfKnopf->setFlat(true);
    m_wdsfKnopf->hide();
    statusBar()->addPermanentWidget(m_wdsfKnopf);
    connect(m_wdsfKnopf, &QPushButton::clicked, this, &Hauptfenster::wdsfAktualisieren);
    m_lizenzKnopf = new QPushButton(tr("Senden an die ESV: Programmlizenz fehlt"));
    m_lizenzKnopf->setObjectName(QStringLiteral("programmlizenzKnopf"));
    m_lizenzKnopf->setToolTip(tr("Diese Veranstaltung enthält Turniere mit ESV-Nummer, und auf diesem Rechner ist keine Programmlizenz mit dem "
                                 "Modul DTV eingetragen, die am Tag des Turniers gilt. Alles außer dem Senden an die ESV geht auch ohne."));
    m_lizenzKnopf->setFlat(true);
    m_lizenzKnopf->hide();
    statusBar()->addPermanentWidget(m_lizenzKnopf);
    connect(m_lizenzKnopf, &QPushButton::clicked, this, &Hauptfenster::zeigeLizenz);
    m_onlineStatus = new QLabel;
    m_onlineStatus->setObjectName(QStringLiteral("onlinestatus"));
    statusBar()->addPermanentWidget(m_onlineStatus);
    connect(m_online, &OnlineSender::standGeaendert, this, &Hauptfenster::zeigeOnlineStand);
    zeigeOnlineStand();

    m_webStatus = new QToolButton;
    m_webStatus->setObjectName(QStringLiteral("webstatus"));
    m_webStatus->setAutoRaise(true);
    m_webStatus->setPopupMode(QToolButton::InstantPopup);
    m_webStatus->hide();
    auto *webMenue = new QMenu(m_webStatus);
    webMenue->addAction(tr("Jetzt aktualisieren"), this, [this] {
        if (m_liveExport->andereDatei()) {
            if (!Systemmeldung::bestaetige(this, tr("Andere Datei"),
                                           tr("Bisher kamen die Webseiten aus einer anderen Datei:\n%1\n\nGeöffnet ist:\n%2\n\n"
                                              "Die Seiten durch den Stand der geöffneten Datei ersetzen und künftig aus ihr "
                                              "aktualisieren?")
                                               .arg(QDir::toNativeSeparators(m_liveExport->bisherigeDatei()), QDir::toNativeSeparators(m_pfad)),
                                           tr("Seiten ersetzen")))
                return;
            m_liveExport->uebernimmDatei();
        }
        m_liveExport->aktualisiere();
    });
    QAction *ansehen = webMenue->addAction(tr("Im Internet ansehen"), this, [this] {
        if (const auto e = ladeExportEinstellungen(m_veranstaltung))
            QDesktopServices::openUrl(QUrl(uploadWebadresse(e->upload, QString::fromStdString(m_veranstaltung.titel))));
    });
    QAction *kopieren = webMenue->addAction(tr("Link kopieren"), this, [this] {
        if (const auto e = ladeExportEinstellungen(m_veranstaltung))
            QApplication::clipboard()->setText(uploadWebadresse(e->upload, QString::fromStdString(m_veranstaltung.titel)));
    });
    webMenue->addAction(tr("Einstellungen …"), this, [this] { oeffneHtmlExport(-1); });
    connect(webMenue, &QMenu::aboutToShow, this, [this, ansehen, kopieren] {
        const auto e = ladeExportEinstellungen(m_veranstaltung);
        const bool adresse =
            e && e->hochladen && !uploadWebadresse(e->upload, QString::fromStdString(m_veranstaltung.titel)).isEmpty();
        ansehen->setEnabled(adresse);
        kopieren->setEnabled(adresse);
    });
    m_webStatus->setMenu(webMenue);
    statusBar()->addPermanentWidget(m_webStatus);

    // Änderungen gesammelt an den Server weiterreichen.
    m_server.digi().setzeBediener(qEnvironmentVariable("USER", qEnvironmentVariable("USERNAME")));
    m_serverTakt = new QTimer(this);
    m_serverTakt->setSingleShot(true);
    m_serverTakt->setInterval(300);
    connect(m_serverTakt, &QTimer::timeout, this, [this] { m_server.setzeVeranstaltung(m_veranstaltung); });
    // Automatisch speichern, entprellt.
    m_speicherTakt = new QTimer(this);
    m_speicherTakt->setSingleShot(true);
    m_speicherTakt->setInterval(kSpeicherVerzoegerung);
    connect(m_speicherTakt, &QTimer::timeout, this, &Hauptfenster::automatischSpeichern);
    // Turnierfenster und Hauptfenster nach Änderungen abgleichen, entprellt.
    m_abgleichTakt = new QTimer(this);
    m_abgleichTakt->setSingleShot(true);
    m_abgleichTakt->setInterval(250);
    connect(m_abgleichTakt, &QTimer::timeout, this, &Hauptfenster::abgleichen);

#ifdef Q_OS_MACOS
    QMenu *datei = menuBar()->addMenu(tr("Ablage")); // so heißt das Menü in deutschen Mac-Programmen
#else
    QMenu *datei = menuBar()->addMenu(tr("&Datei"));
#endif
    datei->addAction(tr("Veranstaltung &wechseln …"), QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_O), this,
                     [this] { zeigeAuswahl(); });
    datei->addAction(tr("Andere Datei &öffnen …"), QKeySequence::Open, this, &Hauptfenster::oeffne);
    datei->addSeparator();
    m_arbeitsAktionen << datei->addAction(tr("Jetzt &speichern"), QKeySequence::Save, this, [this] { speichern(); });
    m_arbeitsAktionen << datei->addAction(tr("Speichern &unter …"), QKeySequence::SaveAs, this,
                                          [this] { speichernUnter(); });
    m_arbeitsAktionen << datei->addAction(tr("Si&cherungen …"), this, [this] {
        // R13: nicht modal, ein Fenster je Hauptfenster.
        if (auto *offen = findChild<SicherungsDialog *>()) {
            offen->aktualisiere();
            offen->raise();
            offen->activateWindow();
            return;
        }
        auto *dlg = new SicherungsDialog(
            findChild<Sicherungsdienst *>(), [this] { return &m_veranstaltung; }, [this] { return m_pfad; },
            [this](const Veranstaltung &v) {
                m_speicherTakt->stop();
                m_dateistand = dateistand(m_pfad); // Datei ist schon geschrieben
                setzeVeranstaltung(v);
                m_geaendert = false;
                aktualisiereTitel();
                emit standErsetzt();
            },
            this);
        dlg->setzeDateipruefung([this] {
            QString f;
            const Dateivergleich stand = vergleicheDatei(m_dateistand, m_pfad, &f);
            return stand == Dateivergleich::Fremd ? tr("Ein anderes Programm oder ein anderer Rechner hat die Datei inzwischen geändert.") : f;
        });
        dlg->setAttribute(Qt::WA_DeleteOnClose);
        dlg->show();
    });
    datei->addSeparator();
    m_arbeitsAktionen << datei->addAction(tr("Ergebnisse als &Webseiten exportieren …"), this,
                                          [this] { oeffneHtmlExport(-1); });
    m_arbeitsAktionen << datei->addAction(tr("TV-&Grafik-Export-Ordner festlegen …"), this, [this] {
        if (m_veranstaltung.kennung.empty()) {
            statusBar()->showMessage(tr("Bitte die Veranstaltung zuerst speichern."), 6000);
            return;
        }
        const QString o = QFileDialog::getExistingDirectory(this, tr("Ordner für den TV-Grafik-Export"),
                                                            tvExportOrdner(m_veranstaltung));
        if (o.isEmpty())
            return;
        speichereTvExportOrdner(m_veranstaltung, o, m_pfad);
        m_tvExport->ausloesen();
        statusBar()->showMessage(tr("TV-Grafik-Export-Ordner gesetzt: %1").arg(QDir::toNativeSeparators(o)), 6000);
    });
    QAction *tvAus = datei->addAction(tr("TV-Grafik-Export ausschalten"), this, [this] {
        speichereTvExportOrdner(m_veranstaltung, QString(), QString());
        statusBar()->showMessage(tr("TV-Grafik-Export ausgeschaltet. Die vorhandenen Dateien bleiben liegen."), 6000);
    });
    connect(datei, &QMenu::aboutToShow, tvAus, [this, tvAus] { tvAus->setVisible(!tvExportOrdner(m_veranstaltung).isEmpty()); });
    tvAus->setVisible(false);
    m_arbeitsAktionen << datei->addAction(tr("E&rgebnisdaten für Grafik und Medien …"), this, [this] {
        if (m_veranstaltung.kennung.empty()) {
            statusBar()->showMessage(tr("Bitte die Veranstaltung zuerst speichern."), 6000);
            return;
        }
        FeedDialog dlg(m_veranstaltung, m_pfad, *m_feed, *m_feedRegie, this);
        dlg.exec();
    });
    datei->addSeparator();
    // Nur bei eingeschaltetem Expertenmodus: der Schalter zum Ausschalten.
    QAction *experteAus = datei->addAction(tr("Expertenmodus ausschalten"), this, [] { setzeExpertenmodus(false); });
    experteAus->setObjectName(QStringLiteral("expertenmodusAus"));
    experteAus->setMenuRole(QAction::NoRole);
    experteAus->setVisible(expertenmodus());
    connect(&Expertenmodus::instanz(), &Expertenmodus::geaendert, experteAus, [experteAus] { experteAus->setVisible(expertenmodus()); });
    baueSprachmenue(datei, this, [this] {
        if (!zeigtAuswahl())
            return false;
        QMetaObject::invokeMethod(this, &Hauptfenster::wechsleSprache, Qt::QueuedConnection);
        return true;
    });
    datei->addSeparator();
    QAction *beenden = datei->addAction(tr("&Beenden"), QKeySequence::Quit, this, &QWidget::close);
    beenden->setMenuRole(QAction::QuitRole); // macOS: „Tanzturnier beenden“ im Programmmenü
    baueBearbeitenMenue();
    QMenu *turnier = menuBar()->addMenu(tr("&Turnier"));
    turnier->addAction(tr("&Neues Turnier"), QKeySequence(Qt::CTRL | Qt::Key_T), this,
                       &Hauptfenster::neuesTurnier);
    turnier->addAction(tr("Alle &Turniere …"), this, [this] { zeigeSeite(Seitenart::Turniere); });
    QAction *pruefungAktion = turnier->addAction(tr("Veranstaltung &prüfen …"), this, [this] { zeigePruefung(); });
    QMenu *oeffnenUnter = turnier->addMenu(tr("Turnier &öffnen"));
    connect(oeffnenUnter, &QMenu::aboutToShow, this, [this, oeffnenUnter] { fuelleOeffnenMenue(oeffnenUnter); });
    QAction *checkinAktion = turnier->addAction(tr("&Check-in …"), this, &Hauptfenster::oeffneCheckinHeute);
    QAction *startgeldAktion = turnier->addAction(tr("&Startgeld …"), this, [this] {
        if (CheckinFenster *c = oeffneCheckin())
            c->oeffneStartgeld();
    });
    turnier->addAction(tr("Startgelder festlegen …"), this, &Hauptfenster::startgelderFestlegen);
    QAction *terminalAktion = turnier->addAction(tr("Check-in-Ter&minal …"), this, [this] {
        sichereCodeschluessel();
        zeigeTerminalDialog(m_server, this);
    });
    turnier->addAction(tr("Di&gis …"), this, [this] { zeigeDigiUebersicht(m_server, this); });
    QAction *kombinationAktion = turnier->addAction(tr("Errechnete K&ombination …"), this, [this] { m_kontext.errechneteKombination(); });
    m_videoAktion = turnier->addAction(tr("&Videoausgabe …"), this, [this] { oeffneVideo(); });
    turnier->addSeparator();
    turnier->addAction(tr("ESV: Startliste akt&ualisieren …"), this, &Hauptfenster::esvStartlisteAktualisieren);
    turnier->addAction(tr("&ESV-Ergebnisdatei speichern …"), this,
                       [this] { oeffneEsvDatei(gewaehltesTurnier(), false); });
    turnier->addAction(tr("ESV-&Ausfallmeldung speichern …"), this,
                       [this] { oeffneEsvDatei(gewaehltesTurnier(), true); });
    turnier->addAction(tr("ESV: Ausgefallene Turniere mel&den …"), this, &Hauptfenster::esvAusfaelleMelden);
    turnier->addAction(tr("ESV: Rangliste und Sternchenpaare …"), this, &Hauptfenster::esvRangliste);
    turnier->addAction(tr("ESV: Li&zenzträger suchen …"), this,
                       [this] { EsvLizenzsucheDialog(esvLizenzjahr(m_veranstaltung), this).exec(); });
    turnier->addSeparator();
    turnier->addAction(tr("WDSF: &Offizielle, Startliste und Ergebnisse übernehmen …"), this, [this] { wdsfUebernehmen(); });
    turnier->addAction(tr("WDSF: O&ffizielle herunterladen …"), this, [this] { wdsfUebernehmen(true); });
    turnier->addAction(tr("WDSF: Off&izielle hochladen …"), this, &Hauptfenster::wdsfOffizielleHochladen);
    turnier->addAction(tr("WDSF: Alle Turniere a&ktualisieren …"), QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_W), this,
                       &Hauptfenster::wdsfAktualisieren);
    turnier->addAction(tr("WDSF: Welt&rangliste und Sternpaare …"), this, &Hauptfenster::wdsfRangliste);
    turnier->addAction(tr("WDSF: Ergebnisse &hochladen …"), this, &Hauptfenster::wdsfHochladen);
    turnier->addAction(tr("WDSF: &Bestand und Lizenzen …"), this, &Hauptfenster::wdsfLizenzen);
    m_arbeitsAktionen << turnier->addAction(tr("&Kennwort der Chairperson …"), this, [this] {
        if (zeigtAuswahl() || m_nurAnsicht) // im Netz nur am Hauptrechner
            return;
        if (frageNeuesChairKennwort(this, m_veranstaltung)) {
            m_kontext.geaendert();
            statusBar()->showMessage(tr("Kennwort der Chairperson gesetzt."), 10000);
        }
    });
    turnier->addSeparator();
    // Rechnet nur mit fremden Dateien: auch ohne geöffnete Veranstaltung und am Arbeitsplatz.
    QAction *ligaAktion = turnier->addAction(tr("&Ligatabelle …"), this, &Hauptfenster::zeigeLigatabelle);
    QAction *serienAktion = turnier->addAction(tr("Se&rienwertung …"), this, &Hauptfenster::zeigeSerienwertung);
    QAction *zugangAktion = turnier->addAction(tr("&Zugangsdaten DTV/WDSF …"), this,
                                               [this] { ZugangsDialog(ZugangsDialog::Reiter::Esv, this).exec(); });
    // Das Menü selbst bleibt am Arbeitsplatz erreichbar (Videoausgabe ist rein
    // lesend); gesperrt werden seine übrigen Einträge (nurAnsichtAktionen).
    for (QAction *a : turnier->actions())
        // Prüfung: liest nur. Check-in/Startgeld: am Arbeitsplatz zum Kassieren (Buchung geht an den Hauptrechner).
        // Zugangsdaten: gehören zum Rechner, also auch in der Veranstaltungsauswahl.
        if (a != m_videoAktion && a != checkinAktion && a != startgeldAktion && a != pruefungAktion && a != zugangAktion && a != ligaAktion && a != serienAktion && !a->isSeparator())
            m_arbeitsAktionen << a;
    // Ohne geöffnete Veranstaltung täten sie wortlos nichts: dort ausgrauen.
    m_offenAktionen << checkinAktion << startgeldAktion << pruefungAktion;
    m_designerAktionen << kombinationAktion << terminalAktion; // ebenso, und nur am Hauptrechner

    // Jeder Punkt führt in die Vorschau; gedruckt oder gespeichert wird dort.
    QMenu *drucken = menuBar()->addMenu(tr("&Drucken"));
    drucken->addAction(tr("&Listen drucken …"), QKeySequence::Print, this,
                       [this] { oeffneDruckDialog(gewaehltesTurnier(), -1); });
    drucken->addSection(tr("Veranstaltung"));
    for (Liste liste : listenDerEbene(Ebene::Veranstaltung))
        drucken->addAction(kernText(listenName(liste)) + QStringLiteral(" …"), this, [this, liste] { druckeListe(liste, -1); });
    // Designer für Urkunden und Startnummern: auch ohne den Umweg über die Druckdialoge.
    drucken->addSection(tr("Gestaltung"));
    QAction *urkundenDesigner =
        drucken->addAction(tr("&Urkundendesigner …"), this, [this] { oeffneDesigner(LayoutArt::Urkunde); });
    urkundenDesigner->setToolTip(tr("Urkunden-Layouts gestalten"));
    QAction *nummernDesigner =
        drucken->addAction(tr("&Startnummerndesigner …"), this, [this] { oeffneDesigner(LayoutArt::Startnummer); });
    nummernDesigner->setToolTip(tr("Startnummern-Layouts gestalten"));
    // Am Arbeitsplatz „nur Ansicht“ bleibt das Menü Drucken frei; die Designer wären dort wirkungslos.
    m_designerAktionen << urkundenDesigner << nummernDesigner;
    m_arbeitsAktionen << drucken->menuAction();

    m_netz = new NetzAnbindung(this); // Menü „Netzwerk“, Ampel (Mehrplatz Stufe 2a)

    baueFensterMenue();

    // Hilfe (B17) als letztes Menü, also nach „Netzwerk“. Bleibt auch am
    // Arbeitsplatz „nur Ansicht“ bedienbar (nicht in m_arbeitsAktionen).
    QMenu *hilfe = menuBar()->addMenu(tr("&Hilfe"));
    hilfe->setObjectName(QStringLiteral("hilfemenue"));
    hilfe->addAction(tr("&Kurzanleitung …"), this, &Hauptfenster::zeigeKurzanleitung);
    hilfe->addAction(tr("&Tastenkürzel …"), this, &Hauptfenster::zeigeTastenkuerzel);
    hilfe->addSeparator();
    m_diagnose = new DiagnoseAnbindung(this);
    m_diagnose->baueMenue(hilfe);
    m_assistent = new AssistentAnbindung(this);
    m_assistent->baueMenue(hilfe);
    hilfe->addSeparator();
    QAction *lizenz = hilfe->addAction(tr("Programml&izenz …"), this, &Hauptfenster::zeigeLizenz);
    connect(hilfe, &QMenu::aboutToShow, lizenz, [lizenz] {
        const QString h = lizenzablaufHinweis(eingetrageneLizenz(), QDate::currentDate());
        lizenz->setText(h.isEmpty() ? tr("Programml&izenz …") : tr("Programml&izenz (%1) …").arg(h));
    });
    hilfe->addAction(tr("Lizenzen &Dritter …"), this, [this] {
        LizenzenDialog d(this);
        d.exec();
    });
    hilfe->addSeparator();
    m_update = new UpdateAnbindung(this);
    m_update->baueMenue(hilfe);
    m_server.digiApp = [this]() -> std::optional<Webserver::AppPaket> {
        const auto d = m_update->digiApp();
        return d ? std::optional(Webserver::AppPaket{d->version, d->pfad, d->sha256}) : std::nullopt;
    };
    hilfe->addSeparator();
    QAction *ueber = hilfe->addAction(tr("Über &Tanzturnier …"), this, &Hauptfenster::zeigeUeber);
    ueber->setObjectName(QStringLiteral("ueberAktion"));
    ueber->setMenuRole(QAction::AboutRole); // macOS: im Programmmenü
    resize(1280, 800);
#ifdef Q_OS_MACOS
    setUnifiedTitleAndToolBarOnMac(true); // Werkzeugleiste „Netzwerk“ verschmilzt mit der Titelleiste
#endif
    fuelleOffeneListe();
    baueNavigation(Seitenart::Veranstaltung, -1);
    aktualisiereTitel();
}

void Hauptfenster::fuegeAnsichtHinzu(QWidget *ansicht, const QString &titel)
{
    m_stapel->addWidget(ansicht);
    m_zusatz.append({ansicht, titel});
    baueNavigation(Seitenart::Zusatz, static_cast<int>(m_zusatz.size()) - 1);
}

void Hauptfenster::waehleRegelwerk()
{
    // Kontext zeigt auf m_regelwerk, bleibt gültig. Fehlt die Fassung, bleibt
    // es leer (regelwerkGeladen() == false) – kein Rückfall auf eine andere.
    m_regelwerk = regelnDerVeranstaltung(m_veranstaltung, Verband::DTV);
}

void Hauptfenster::setzeVeranstaltung(const Veranstaltung &v)
{
    seitenBereichAbgeben();
    if (m_checkin) {
        m_checkin->close();
        m_checkin = nullptr;
    }
    if (m_video) {
        m_video->setzeAusgabeAktiv(false); // gefragt wurde beim Verlassen der Veranstaltung
        m_video->close();
        m_video = nullptr;
    }
    schliesseTurnierfenster(); // die Fenster gehören zum bisherigen Stand
    if (m_druckDialog)
        m_druckDialog->close();
    m_server.digi().zuruecksetzen();
    Zettelausdrucke::hier().vergiss();
    m_veranstaltung = v;
    m_turnierSeite->vergissWechsel();
    m_startgeldVerlauf.clear();
    normalisiere(m_veranstaltung);
    ergaenzeTurniertageAusTiteln(m_veranstaltung);
    belegeRegelwerkVor(m_veranstaltung);
    waehleRegelwerk();
    m_klappwunsch.clear();
    zeigeArbeitsbereich();
    baueNavigation(m_veranstaltung.turniere.empty() ? Seitenart::Veranstaltung : Seitenart::Uebersicht, -1);
    m_turnierNav->verticalScrollBar()->setValue(0);
    aktualisiereTitel();
    m_serverTakt->stop();
    m_server.setzeVeranstaltung(m_veranstaltung);
    ladeAnzeigebilderNeu();
    m_online->setzeZugang(ladeOnlineZugang(m_veranstaltung));
    for (FeedAusgabe *f : {m_feed, m_feedRegie}) {
        f->setzeDatei(m_pfad);
        f->neueVeranstaltung(m_nurAnsicht);
    }
    if (auto *sicherung = findChild<Sicherungsdienst *>()) // R13: Grundlage der Ereigniserkennung
        sicherung->neuerStand();
    // R4: Digi-Zustand der Veranstaltung laden (Neustart/Wechsel) und nach
    // einem Absturz fehlende abgesendete Bögen ins Modell nachholen.
    m_server.digi().setzeAblage(m_pfad);
    m_server.digi().meldeAbgesendeteNach();
    if (m_assistent)
        m_assistent->veranstaltungGewechselt();
    m_wirdGeladen = true;
    emit standGeaendert();
    m_wirdGeladen = false;
}

void Hauptfenster::bearbeitet()
{
    if (m_nurAnsicht) {
        // Arbeitsplatz mit gehaltenem Kopf-Ausschnitt (2026-12-21): als Auftrag
        // an den Hauptrechner, nicht zurücksetzen.
        Netzbetrieb *nb = aktiverNetzbetrieb();
        if (nb && m_quelleJetzt && nb->haeltSperre(m_quelleJetzt->turnierId())) {
            // Turnierfenster: Den Auftrag hat das Fenster schon gestellt, hier folgen die anderen Ansichten.
            m_abgleichQuellen.insert(m_quelleJetzt);
            m_abgleichTakt->start();
            zieheLeisteNach();
            return;
        }
        if (nb && apBearbeitbar(m_seitenBereich) && nb->haeltBereich(m_seitenBereich)) {
            if (const auto id = netz::turnierAusBereich(m_seitenBereich))
                nb->turnierBearbeitet(*id); // Turnierseite/Startliste mit Turniersperre
            else
                nb->kopfBearbeitet(m_seitenBereich);
            m_abgleichAusHaupt = true; // ein Turnierfenster kann dasselbe Turnier zeigen, es schreibt nach Zeilen
            m_abgleichTakt->start();
            aktualisiereTitel();
            zieheLeisteNach();
            return;
        }
        // Sicherheitsnetz: am Arbeitsplatz gilt nur der Stand des Hauptrechners.
        if (m_netz && m_netz->hatBetrieb() && m_netz->betrieb()->empfangen()) {
            if (nb && m_quelleJetzt)
                if (const QString pfad = nb->sichereVerspaetete(m_quelleJetzt->turnierId()); !pfad.isEmpty()) {
                    nb->zeigeEmpfangenes();
                    statusBar()->showMessage(tr("Das Turnier wird hier nicht mehr geführt. Die letzte Eingabe liegt unter „Nicht übertragene Eingaben“ (Netzwerkstatus)."), 20000);
                    return;
                }
            QTimer::singleShot(0, m_netz->betrieb(), &Netzbetrieb::zeigeEmpfangenes);
        }
        statusBar()->showMessage(tr("Änderung nicht übernommen. %1").arg(nurAnsichtText()), 5000);
        return;
    }
    setzePartnermerkerZurueck(m_veranstaltung); // kombiniert: auch die ESV-Datei des Partners gilt nicht mehr
    emit standGeaendert();
    m_geaendert = true;
    if (auto *sicherung = findChild<Sicherungsdienst *>()) // R13: Sicherung bei Auslosung, Zettel, Rundenende …
        sicherung->aenderung();
    aktualisiereTitel();
    zeigeLizenzhinweis(); // der Verband eines Turniers kann gewechselt haben
    for (const auto &f : m_server.digi().freigaben()) {
        const auto &ts = m_veranstaltung.turniere;
        const auto t = std::ranges::find(ts, f.turnierId, &Turnier::id);
        if (t == ts.end() || t->ablauf.schritt != Ablaufschritt::Wertung || t->ablauf.runde != f.rundenIndex)
            m_server.digi().sperre(f.turnierId, f.rundenIndex);
    }
    m_serverTakt->start();
    if (!m_pfad.isEmpty())
        if (!m_speicherTakt->isActive() || !m_offenSeit.isValid())
            m_offenSeit.start();
    // Wer zügig tippt, darf das Speichern nicht immer weiter hinausschieben.
    if (!m_pfad.isEmpty() && (!m_speicherTakt->isActive() || m_offenSeit.elapsed() < kSpeicherHoechstens))
        m_speicherTakt->start();
    if (!m_ausNetz) { // aus dem Netz: uebernehmeTurnier lädt selbst nach
        if (m_quelleJetzt)
            m_abgleichQuellen.insert(m_quelleJetzt);
        else
            m_abgleichAusHaupt = true;
        m_abgleichTakt->start();
    }
    zieheLeisteNach();
}

// Farbschema gewechselt: Zustandszeichen und Kurzstand der Turnierliste neu
// einfärben, offene Turnierfenster ebenso (Symbole tragen Farben).
void Hauptfenster::aktualisiereNavigationsfarben()
{
    aktualisiereNavigationszeilen();
    fuelleOffeneListe();
}

// ---------------------------------------------------------------------------
// Turnierfenster
// ---------------------------------------------------------------------------

TurnierFenster *Hauptfenster::oeffneTurnierfenster(int turnier)
{
    if (m_nurAnsicht && !aktiverNetzbetrieb()) { // Kopie ohne Verbindung: nichts mehr zu führen
        statusBar()->showMessage(tr("Dieser Rechner ist nicht mit dem Hauptrechner verbunden. Netzwerk → Verbindung trennen, dann neu suchen."), 8000);
        return nullptr;
    }
    if (turnier < 0 || turnier >= static_cast<int>(m_veranstaltung.turniere.size()))
        return nullptr;
    const int id = m_veranstaltung.turniere[static_cast<size_t>(turnier)].id;
    TurnierFenster *f = nullptr;
    for (const auto &x : m_fenster)
        if (x && x->turnierId() == id)
            f = x;
    if (!f) {
        f = new TurnierFenster(m_kontext, id, this);
        machFrei(f);
        connect(f, &TurnierFenster::geaendert, this, &Hauptfenster::aenderungAusFenster);
        connect(f, &TurnierFenster::geschlossen, this, [this](TurnierFenster *g) {
            m_fenster.removeAll(g);
            if (m_aktivesFenster == g)
                m_aktivesFenster = nullptr;
            m_abgleichQuellen.remove(g);
            fuelleOffeneListe();
        });
        // Versetzt zum Hauptfenster, damit mehrere Fenster nicht genau übereinander liegen.
        f->move(pos() + QPoint(60 + 30 * static_cast<int>(m_fenster.size() % 8), 60 + 30 * static_cast<int>(m_fenster.size() % 8)));
        begrenzeAufBildschirm(f);
        m_fenster.append(f);
        fuelleOffeneListe();
        // R2-DB-3: Jedes Fenster belegt Speicher, geschlossen wird nur von Hand.
        if (const auto offen = turnierfenster().size(); offen >= 10)
            statusBar()->showMessage(tr("%1 Turnierfenster sind offen, jedes belegt Speicher. Nicht mehr gebrauchte bitte schließen.").arg(offen), 15000);
    }
    m_aktivesFenster = f;
    holeNachVorn(f);
    return f;
}

QList<TurnierFenster *> Hauptfenster::turnierfenster() const
{
    QList<TurnierFenster *> l;
    for (const auto &f : m_fenster)
        if (f)
            l << f;
    return l;
}

void Hauptfenster::schliesseTurnierfenster()
{
    const auto alle = turnierfenster();
    for (TurnierFenster *f : alle)
        f->close();
    m_fenster.clear();
    m_abgleichQuellen.clear();
    if (m_offeneListe)
        fuelleOffeneListe();
}

void Hauptfenster::aenderungAusFenster(TurnierFenster *f)
{
    m_quelleJetzt = f;
    bearbeitet();
    m_quelleJetzt = nullptr;
}

StartlisteSeite *Hauptfenster::startlisteSeite() const
{
    if (m_aktivesFenster && m_aktivesFenster->isVisible())
        return m_aktivesFenster->startliste();
    return m_startliste;
}

RundenSeite *Hauptfenster::rundenSeite() const
{
    if (m_aktivesFenster && m_aktivesFenster->isVisible())
        return m_aktivesFenster->runden();
    return m_runden;
}

EndrundeSeite *Hauptfenster::endrundeSeite() const
{
    return rundenSeite()->endrundeSeite();
}

ErgebnisSeite *Hauptfenster::ergebnisSeite() const
{
    if (m_aktivesFenster && m_aktivesFenster->isVisible())
        return m_aktivesFenster->ergebnis();
    return m_ergebnis;
}

void Hauptfenster::abgleichen()
{
    m_abgleichTakt->stop();
    const QSet<TurnierFenster *> quellen = m_abgleichQuellen;
    const bool ausHaupt = m_abgleichAusHaupt;
    m_abgleichQuellen.clear();
    m_abgleichAusHaupt = false;
    if (m_checkin)
        m_checkin->aktualisiere();
    if (m_video)
        m_video->aktualisiere();
    for (TurnierFenster *f : turnierfenster()) {
        if (quellen.contains(f))
            continue;
        if (!f->aktualisiere())
            f->close(); // Turnier gelöscht
    }
    // Änderungen aus einem Turnierfenster: die gezeigte Seite des Hauptfensters
    // nachladen – nicht, wenn auch dort gerade bearbeitet wurde (Fokus bleibt).
    if (!quellen.isEmpty() && !ausHaupt && !zeigtAuswahl())
        navigationGewaehlt();
    fuelleOffeneListe();
}

void Hauptfenster::startgelderFestlegen()
{
    if (zeigtAuswahl())
        return;
    if (m_nurAnsicht) { // berührt viele Turniere: nur am Hauptrechner
        Systemmeldung::information(this, tr("Startgelder festlegen"),
                                   tr("Startgelder für mehrere Turniere legt nur der Hauptrechner fest. Ein einzelnes Turnier "
                                      "können Sie auch hier auf seiner Seite im Reiter „Startgeld“ ändern."));
        return;
    }
    Startgeldumgebung u;
    u.regelwerk = &m_regelwerk;
    u.titel = [this](const Turnier &t, int index) { return anzeigeTitelMitForm(m_veranstaltung, t, index); };
    u.gesperrtBei = m_kontext.turnierBearbeitetVon;
    u.uebernommen = [this] {
        zeigeWieder(seitenwahl()); // die gezeigte Turnierseite hielte sonst den alten Betrag im Feld
        bearbeitet();
        abgleichen(); // offene Turnierfenster und Check-in
        m_kontext.verteile(); // sofort: Der nächste Rechner, der ein Turnier sperrt, hat den neuen Stand
    };
    StartgeldzuweisungDialog d(m_veranstaltung, m_startgeldVerlauf, std::move(u), this);
    connect(this, &Hauptfenster::standGeaendert, &d, &StartgeldzuweisungDialog::aktualisiere);
    if (Netzbetrieb *nb = aktiverNetzbetrieb())
        connect(nb, &Netzbetrieb::sperrenGeaendert, &d, &StartgeldzuweisungDialog::aktualisiere);
    fuehreAus(d);
}

bool Hauptfenster::bucheStartgeld(const Zahlung &z, QString *fehler)
{
    Netzbetrieb *netz = m_netz && m_netz->hatBetrieb() ? m_netz->betrieb() : nullptr;
    if (m_nurAnsicht) {
        if (netz && netz->modus() == Netzbetrieb::Modus::Arbeitsplatz)
            return netz->zahlungStellen(z, fehler); // erscheint mit dem nächsten Stand des Hauptrechners
        if (fehler)
            *fehler = nurAnsichtText();
        return false;
    }
    bool neu = false;
    const QString e = QString::fromStdString(bucheZahlung(m_veranstaltung, z, &neu));
    if (netz && netz->modus() == Netzbetrieb::Modus::Hauptrechner)
        netz->zahlungVermerken(z, e);
    if (!e.isEmpty()) {
        if (fehler)
            *fehler = e;
        return false;
    }
    if (neu) {
        bearbeitet(); // verteilt den Stand (Kopf) an die Arbeitsplätze
        if (!m_pfad.isEmpty())
            speichereJetzt(); // Geld: nicht erst mit dem Speichertakt
    }
    return true;
}

bool Hauptfenster::wrCheckinErgebnis(const QString &kennung, bool gebucht, const QString &grund)
{
    for (TurnierFenster *f : turnierfenster())
        if (f->ablauf()->wrCheckinErgebnis(kennung, gebucht, grund))
            return true;
    return false;
}

bool Hauptfenster::bucheCheckin(const Checkinbuchung &b, QString *fehler)
{
    const QString e = m_nurAnsicht || zeigtAuswahl() ? tr("Die Veranstaltung ist am Hauptrechner nicht geöffnet.")
                                                     : QString::fromStdString(tz::bucheCheckin(m_veranstaltung, b));
    if (!e.isEmpty()) {
        if (fehler)
            *fehler = e;
        return false;
    }
    meldeBearbeitet(); // verteilt den Stand und zieht Check-in und Turnierfenster nach
    zeigeStartlisteNeu();
    if (!m_pfad.isEmpty())
        speichereJetzt(); // sofort; scheitert es, erfährt es der Arbeitsplatz mit der Bestätigung (speicherfehler)
    return true;
}

void Hauptfenster::trageCheckinNach(int turnierId, const Checkinbuchung &b)
{
    const auto it = std::ranges::find(m_veranstaltung.turniere, turnierId, &Turnier::id);
    if (!m_nurAnsicht || it == m_veranstaltung.turniere.end() || !trageCheckinEin(*it, b))
        return;
    zieheLeisteNach();
    zeigeStartlisteNeu();
    m_abgleichAusHaupt = true;
    m_abgleichTakt->start(); // Check-in im Turnierfenster
}

// Die gezeigte Startliste nach einem Check-in von außen neu laden, aber nicht,
// solange darin getippt wird.
void Hauptfenster::zeigeStartlisteNeu()
{
    if (zeigtAuswahl() || seitenwahl().art != Seitenart::Startliste)
        return;
    QWidget *fokus = QApplication::focusWidget();
    if (fokus && m_stapel->isAncestorOf(fokus) && fokus->inherits("QLineEdit")) {
        QTimer::singleShot(700, this, &Hauptfenster::zeigeStartlisteNeu);
        return;
    }
    zeigeWieder(seitenwahl());
}

QString Hauptfenster::checkinTagHeute() const
{
    const std::string heute = (m_heute.isValid() ? m_heute : turnierdatum()).toString(Qt::ISODate).toStdString();
    const std::string tag = checkinStarttag(m_veranstaltung, heute);
    // Der Tagesfilter der Turnierliste zählt nur, wenn heute nicht getanzt wird: Sonst wäre ein anderer Tag unbemerkt vorbelegt.
    if (!tag.empty() && tag != heute && m_tagFilter->currentIndex() > 0)
        return m_tagFilter->currentData().toString();
    return QString::fromStdString(tag);
}

void Hauptfenster::zieheCheckintagNach()
{
    if (!m_checkin || !m_checkinTag || QApplication::activeModalWidget())
        return;
    const QString tag = checkinTagHeute();
    if (tag == *m_checkinTag)
        return;
    if (const Checkinbereich b = m_checkin->bereich(); b.turnier < 0 && b.tag == m_checkinTag->toStdString()) // sonst gilt die Wahl am Platz
        m_checkin->setzeBereich({tag.toStdString(), -1});
    m_checkinTag = tag;
}

// Am Turniertag gleich auf den Tag eingestellt, sonst alle Tage.
void Hauptfenster::oeffneCheckinHeute()
{
    oeffneCheckin(-1, checkinTagHeute());
}

CheckinFenster *Hauptfenster::bettCheckinEin(QWidget *eltern)
{
    if (zeigtAuswahl() || m_checkin)
        return nullptr;
    baueCheckin(eltern);
    m_checkin->setWindowFlags(Qt::Widget);
    m_checkin->aktualisiere();
    m_checkinTag = checkinTagHeute();
    m_checkin->setzeBereich({m_checkinTag->toStdString(), -1});
    return m_checkin;
}

void Hauptfenster::baueCheckin(QWidget *eltern)
{
    Netzbetrieb *netz = m_netz && m_netz->hatBetrieb() ? m_netz->betrieb() : nullptr;
    const bool arbeitsplatz = netz && netz->modus() == Netzbetrieb::Modus::Arbeitsplatz;
    m_checkin = new CheckinFenster(
        m_veranstaltung,
        [this] {
            meldeBearbeitet(); // wer nach der Auslosung dazukommt, muss im Ablauf erscheinen
            m_kontext.verteile();
        },
        m_kontext.vorschau, eltern);
    m_checkin->setAttribute(Qt::WA_DeleteOnClose);
    connect(m_checkin, &QDialog::finished, this, [this] { m_checkin = nullptr; });
    m_checkinTag.reset();
    if (m_heute.isValid())
        m_checkin->setzeUhr([this] { return QDateTime(m_heute, QTime(10, 0)).toString(Qt::ISODate).toStdString(); });
    // Am Arbeitsplatz entscheidet der Hauptrechner, ob gebucht werden kann.
    if (!arbeitsplatz) {
        m_checkin->setzeSperrpruefung(m_kontext.turnierBearbeitetVon);
        m_checkin->setzeEinordnung([this](const Checkinbuchung &b) { // wie das Self-Service-Terminal
            return m_netz && m_netz->hatBetrieb() && !m_netz->betrieb()->checkinEinordnen(b) ? tr("Der Check-in konnte im Netz nicht eingeordnet werden.")
                                                                                             : QString();
        });
    }
    // Startgeld: Arbeitsplatz bucht über das Netz, sonst ins Modell.
    m_checkin->setzeZahlungsweg([this](const Zahlung &z, QString *f) { return bucheStartgeld(z, f); },
                                Kasse::diesesRechners(netz ? netz->einstellungen().rechnerName : QString()),
                                arbeitsplatz);
    if (arbeitsplatz) {
        m_checkin->setzeCheckinweg([this](const Checkinbuchung &b, QString *f) { return m_netz->betrieb()->checkinStellen(b, f); });
        m_checkin->setzeVerbunden(netz->checkinMoeglich());
    }
}

CheckinFenster *Hauptfenster::oeffneCheckin(int turnier, const QString &tag)
{
    if (zeigtAuswahl())
        return nullptr;
    Netzbetrieb *netz = m_netz && m_netz->hatBetrieb() ? m_netz->betrieb() : nullptr;
    const bool arbeitsplatz = netz && netz->modus() == Netzbetrieb::Modus::Arbeitsplatz;
    if (m_nurAnsicht && !arbeitsplatz) {
        statusBar()->showMessage(nurAnsichtText(), 6000);
        return nullptr;
    }
    if (!m_checkin) {
        baueCheckin(this);
        machFrei(m_checkin);
    }
    m_checkin->aktualisiere();
    m_checkin->setzeBereich({tag.toStdString(), turnier});
    holeNachVorn(m_checkin);
    m_checkin->suchfeld()->setFocus();
    return m_checkin;
}

VideoSteuerung *Hauptfenster::oeffneVideo(int turnier)
{
    if (zeigtAuswahl())
        return nullptr;
    if (!m_video) {
        m_video = new VideoSteuerung(m_veranstaltung, this);
        machFrei(m_video);
        m_video->setAttribute(Qt::WA_DeleteOnClose);
        connect(m_video, &QDialog::finished, this, [this] { m_video = nullptr; });
        // Videovorlagen gehören zur Veranstaltung; in der Ansicht bleiben sie, wie sie sind.
        if (!nurAnsicht())
            m_video->speichereVorlagen = [this](const QList<Videovorlage> &vorlagen, const QString &gewaehlt) {
                if (setzeVideovorlagen(m_veranstaltung, vorlagen, gewaehlt))
                    m_kontext.geaendert();
            };
        if (!nurAnsicht())
            m_video->speichereTurniervorlage = [this](int turnier, const QString &gewaehlt) {
                std::string &alt = m_veranstaltung.turniere.at(static_cast<std::size_t>(turnier)).videovorlage;
                if (alt == gewaehlt.toStdString())
                    return;
                alt = gewaehlt.toStdString();
                m_kontext.geaendert();
            };
        // So groß wie möglich: Vorschau und Sendebild bekommen den ganzen Zuwachs.
        const QSize platz = screen()->availableSize();
        m_video->resize(m_video->sizeHint().expandedTo(QSize(1680, 980)).boundedTo(platz * 9 / 10));
    }
    m_video->aktualisiere(); // auch neu: Die Turniervorlage ist erst mit den Rückrufen oben wählbar.
    if (turnier >= 0)
        m_video->setzeTurnier(turnier);
    holeNachVorn(m_video);
    return m_video;
}

// ---------------------------------------------------------------------------
// Nativer Rahmen
// ---------------------------------------------------------------------------

// Die Obergrenze der Seitenleiste hängt an der Fensterbreite: nach jeder Größenänderung neu prüfen.
void Hauptfenster::resizeEvent(QResizeEvent *e)
{
    QMainWindow::resizeEvent(e);
    QTimer::singleShot(0, this, [this] { passeLeistenbreiteAn(); });
}

void Hauptfenster::showEvent(QShowEvent *e)
{
    QMainWindow::showEvent(e);
    if (!m_rahmen || e->spontaneous())
        return;
    m_rahmen->richteFensterEin();
    // Die Leisten bekommen ihre Höhe erst nach dem nächsten Layout.
    QTimer::singleShot(0, this, [this] {
        const int oben = m_rahmen->obererRand();
        if (oben <= 0)
            return;
        m_seitenHinweis->parentWidget()->setContentsMargins(0, oben, 0, 0);
        m_auswahl->setContentsMargins(0, oben, 0, 0);
    });
}

// Standardbefehle, weitergereicht an das Eingabefeld mit dem Fokus.
void Hauptfenster::baueBearbeitenMenue()
{
    QMenu *m = menuBar()->addMenu(tr("&Bearbeiten"));
    auto befehl = [this, m](const QString &text, QKeySequence::StandardKey taste, const char *slot) {
        QAction *a = m->addAction(text, taste, this, [slot] {
            if (QWidget *w = QApplication::focusWidget(); w && w->metaObject()->indexOfSlot(slot) >= 0)
                QMetaObject::invokeMethod(w, QByteArray(slot).chopped(2).constData());
        });
        // Nur aktiv, wenn das Feld den Befehl kennt; sonst bekäme z. B. eine
        // Tabelle ihre Tastendrücke nicht mehr.
        auto pruefe = [a, slot](QWidget *, QWidget *neu) {
            a->setEnabled(neu && neu->metaObject()->indexOfSlot(slot) >= 0);
        };
        pruefe(nullptr, QApplication::focusWidget());
        connect(qApp, &QApplication::focusChanged, a, pruefe);
    };
    befehl(tr("&Widerrufen"), QKeySequence::Undo, "undo()");
    befehl(tr("Wieder&holen"), QKeySequence::Redo, "redo()");
    m->addSeparator();
    befehl(tr("&Ausschneiden"), QKeySequence::Cut, "cut()");
    befehl(tr("&Kopieren"), QKeySequence::Copy, "copy()");
    befehl(tr("&Einfügen"), QKeySequence::Paste, "paste()");
    m->addSeparator();
    befehl(tr("A&lles auswählen"), QKeySequence::SelectAll, "selectAll()");
}

// Menü „Fenster“ mit den offenen Fenstern.
void Hauptfenster::baueFensterMenue()
{
#ifdef Q_OS_MACOS
    QMenu *m = menuBar()->addMenu(tr("Fenster"));
    m->addAction(tr("Im Dock ablegen"), QKeySequence(Qt::CTRL | Qt::Key_M), this, [] {
        if (QWidget *w = QApplication::activeWindow())
            w->showMinimized();
    });
    m->addAction(tr("Zoomen"), this, [] {
        if (QWidget *w = QApplication::activeWindow())
            w->isMaximized() ? w->showNormal() : w->showMaximized();
    });
    m->addSeparator();
#else
    QMenu *m = menuBar()->addMenu(tr("&Fenster"));
#endif
    m->setObjectName(QStringLiteral("fenstermenue"));
    QAction *haupt = m->addAction(tr("&Hauptfenster"), hauptfensterKuerzel(), this, [this] { holeNachVorn(this); });
    haupt->setShortcutContext(Qt::ApplicationShortcut); // aus jedem Fenster; diese Menüleiste hat nur das Hauptfenster
    haupt->setCheckable(true);
    connect(m, &QMenu::aboutToShow, this, [this, m, haupt] {
        haupt->setChecked(isActiveWindow());
        const QList<QAction *> alle = m->actions();
        for (qsizetype i = alle.indexOf(haupt) + 1; i < alle.size(); ++i)
            delete alle.at(i);
        for (QWidget *w : freieFenster(this)) {
            QString titel = w->windowTitle().remove(QStringLiteral("[*]"));
            QAction *a = m->addAction(titel.replace(QLatin1Char('&'), QLatin1String("&&")), w, [w] { holeNachVorn(w); });
            a->setCheckable(true);
            a->setChecked(w->isActiveWindow());
        }
    });
}

void Hauptfenster::verbindeRahmen()
{
    connect(m_rahmen, &NativRahmen::gewaehlt, this, &Hauptfenster::waehleNavigation);
    connect(m_rahmen, &NativRahmen::geoeffnet, this, [this](const QString &id) {
        if (id.startsWith(QLatin1String("turnier:")))
            oeffneTurnierfenster(id.section(QLatin1Char(':'), 1).toInt());
    });
    connect(m_rahmen, &NativRahmen::geklappt, this, [this](const QString &id, bool offen) {
        QTreeWidgetItem *gruppe = nullptr;
        if (id == QLatin1String("stammdaten")) {
            gruppe = m_stammdaten;
        } else {
            for (int i = 0; i < m_turnierNav->topLevelItemCount() && !gruppe; ++i)
                if (QStringLiteral("gruppe:") + m_turnierNav->topLevelItem(i)->data(0, RolleTag).toString() == id)
                    gruppe = m_turnierNav->topLevelItem(i);
        }
        if (gruppe && gruppe->isExpanded() != offen)
            gruppe->setExpanded(offen); // merkt den Wunsch und spiegelt zurück
    });
    connect(m_rahmen, &NativRahmen::gefiltert, this, [this](const QString &id, int index) {
        QComboBox *box = id == QLatin1String("tag") ? m_tagFilter : m_flaechenFilter;
        if (index >= 0 && index < box->count())
            box->setCurrentIndex(index);
    });
    connect(m_rahmen, &NativRahmen::gesucht, this, [this](const QString &text) { m_filter->setText(text); });
    connect(m_rahmen, &NativRahmen::aktion, this, [this](const QString &name) {
        if (zeigtAuswahl())
            return;
        // Was gerade nicht geht, zeigt die Leiste nicht (schalteNebenAktionen).
        if (name == QLatin1String("digis"))
            zeigeDigiUebersicht(m_server, this);
        else if (name == QLatin1String("checkin"))
            oeffneCheckinHeute();
        else if (name == QLatin1String("drucken")) // rein lesend, auch „nur Ansicht“
            oeffneDruckDialog(gewaehltesTurnier(), -1);
    });
}

void Hauptfenster::waehleNavigation(const QString &id)
{
    const QString art = id.section(QLatin1Char(':'), 0, 0);
    const int nr = id.section(QLatin1Char(':'), 1).toInt();
    if (art == QLatin1String("fenster")) {
        if (const auto *f = m_fenster.value(nr).data())
            oeffneTurnierfenster(f->turnierIndex());
        spiegeleNavigation(); // Auswahl der Leiste bleibt auf der Seite
        return;
    }
    if (art == QLatin1String("seite") && nr == static_cast<int>(Seitenart::Video)) {
        oeffneVideo();
        spiegeleNavigation(); // Auswahl der Leiste bleibt auf der Seite
        return;
    }
    QTreeWidget *baum = art == QLatin1String("turnier") ? m_turnierNav : m_navigation;
    const int rolle = art == QLatin1String("seite") ? RolleArt : art == QLatin1String("zusatz") ? RolleZusatz : RolleTurnier;
    for (QTreeWidgetItemIterator it(baum); *it; ++it) {
        const QVariant wert = (*it)->data(0, rolle);
        if (wert.isValid() && wert.toInt() == nr && (*it)->flags().testFlag(Qt::ItemIsSelectable)) {
            baum->setCurrentItem(*it); // löst den Seitenwechsel aus
            return;
        }
    }
}

void Hauptfenster::spiegeleNavigation()
{
    if (!m_rahmen || m_spiegelnGeplant)
        return;
    m_spiegelnGeplant = true;
    // Gesammelt: Neuaufbau, Filter und Auswahl ändern die Bäume in einem Zug.
    QTimer::singleShot(0, this, [this] {
        m_spiegelnGeplant = false;
        const QTreeWidgetItem *aktuell = aktuellesItem();
        QString auswahl;
        auto zeile = [&](const QTreeWidgetItem *i) {
            const auto art = static_cast<Seitenart>(i->data(0, RolleArt).toInt());
            const int turnier = i->data(0, RolleTurnier).toInt();
            QString id = QStringLiteral("seite:%1").arg(static_cast<int>(art));
            QString symbol, zustand;
            switch (art) {
            case Seitenart::Veranstaltung: symbol = QStringLiteral("calendar"); break;
            case Seitenart::Turniere: symbol = QStringLiteral("trophy"); break;
            case Seitenart::Flaechen: symbol = QStringLiteral("square.dashed"); break;
            case Seitenart::Wertungsrichter: symbol = QStringLiteral("checklist"); break;
            case Seitenart::Offizielle: symbol = QStringLiteral("person.badge.key"); break;
            case Seitenart::Panels: symbol = QStringLiteral("rectangle.3.group"); break;
            case Seitenart::Uebersicht: symbol = QStringLiteral("chart.bar"); break;
            case Seitenart::Zeitplan: symbol = QStringLiteral("clock"); break;
            case Seitenart::Video: symbol = QStringLiteral("video"); break;
            case Seitenart::Personalplan: symbol = QStringLiteral("person.badge.clock"); break;
            case Seitenart::Starter: symbol = QStringLiteral("person.2"); break;
            case Seitenart::Zusatz:
                id = QStringLiteral("zusatz:%1").arg(i->data(0, RolleZusatz).toInt());
                symbol = QStringLiteral("doc");
                break;
            default:
                id = QStringLiteral("turnier:%1").arg(turnier);
                symbol = QStringLiteral("circle");
                zustand = QStringLiteral("bereit");
                if (turnier >= 0 && turnier < static_cast<int>(m_veranstaltung.turniere.size()))
                    switch (zustandImAblauf(m_veranstaltung, m_veranstaltung.turniere[static_cast<size_t>(turnier)])) {
                    case Turnierzustand::NichtBegonnen: break;
                    case Turnierzustand::Laeuft:
                        symbol = QStringLiteral("circle.inset.filled");
                        zustand = QStringLiteral("laeuft");
                        break;
                    case Turnierzustand::Abgeschlossen:
                        symbol = QStringLiteral("checkmark.circle.fill");
                        zustand = QStringLiteral("erledigt");
                        break;
                    case Turnierzustand::Ausgefallen:
                        symbol = QStringLiteral("xmark.circle");
                        zustand = QStringLiteral("ausgefallen");
                        break;
                    }
                break;
            }
            if (i == aktuell)
                auswahl = id;
            return QJsonObject{{QStringLiteral("id"), id},
                               {QStringLiteral("titel"), i->text(0)},
                               {QStringLiteral("symbol"), symbol},
                               {QStringLiteral("zusatz"), i->text(1)},
                               {QStringLiteral("hinweis"), i->toolTip(1)},
                               {QStringLiteral("zustand"), zustand}};
        };
        auto abschnitt = [](const QString &id, const QString &titel, const QJsonArray &eintraege,
                            const QString &symbol = {}, bool klappbar = false, bool offen = true, bool fuss = false) {
            return QJsonObject{{QStringLiteral("id"), id},
                               {QStringLiteral("titel"), titel},
                               {QStringLiteral("symbol"), symbol},
                               {QStringLiteral("klappbar"), klappbar},
                               {QStringLiteral("offen"), offen},
                               {QStringLiteral("fuss"), fuss},
                               {QStringLiteral("eintraege"), eintraege}};
        };
        QJsonArray abschnitte;
        for (int g = 0; g < m_turnierNav->topLevelItemCount(); ++g) {
            const QTreeWidgetItem *gruppe = m_turnierNav->topLevelItem(g);
            QJsonArray turniere;
            for (int j = 0; j < gruppe->childCount(); ++j)
                if (!gruppe->child(j)->isHidden())
                    turniere.append(zeile(gruppe->child(j)));
            const QString schluessel = gruppe->data(0, RolleTag).toString();
            const bool fest = schluessel == QLatin1String("laeuft") || schluessel == QLatin1String("naechste");
            if (!turniere.isEmpty())
                abschnitte.append(abschnitt(QStringLiteral("gruppe:") + schluessel, gruppe->text(0), turniere,
                                            schluessel == QLatin1String("erledigt") ? QStringLiteral("checkmark")
                                                                                    : QStringLiteral("calendar"),
                                            !fest, fest || gruppe->isExpanded()));
        }
        QJsonArray offen;
        for (int i = 0; i < m_offeneListe->count(); ++i)
            offen.append(QJsonObject{{QStringLiteral("id"), QStringLiteral("fenster:%1").arg(i)},
                                     {QStringLiteral("titel"), m_offeneListe->item(i)->text()},
                                     {QStringLiteral("symbol"), QStringLiteral("macwindow")},
                                     {QStringLiteral("zusatz"), QString()},
                                     {QStringLiteral("hinweis"), QString()},
                                     {QStringLiteral("zustand"), QString()}});
        if (!offen.isEmpty())
            abschnitte.append(abschnitt(QStringLiteral("fenster"), tr("Geöffnete Fenster"), offen));
        // Unten fest: Starter (und Zusatzansichten), darunter die Stammdaten.
        QJsonArray schnell, stammdaten;
        for (int i = 0; i < m_navigation->topLevelItemCount(); ++i)
            if (m_navigation->topLevelItem(i) != m_stammdaten)
                schnell.append(zeile(m_navigation->topLevelItem(i)));
        for (int i = 0; m_stammdaten && i < m_stammdaten->childCount(); ++i)
            stammdaten.append(zeile(m_stammdaten->child(i)));
        abschnitte.append(abschnitt(QStringLiteral("schnell"), QString(), schnell, QString(), false, true, true));
        abschnitte.append(abschnitt(QStringLiteral("stammdaten"), tr("Stammdaten"), stammdaten, QStringLiteral("folder"),
                                    true, m_stammdaten && m_stammdaten->isExpanded(), true));
        // Filter nur, wenn es etwas zu wählen gibt (mehrere Tage bzw. Flächen).
        QJsonArray filter;
        for (const auto &[id, box] : {std::pair{QStringLiteral("tag"), m_tagFilter}, {QStringLiteral("flaeche"), m_flaechenFilter}}) {
            if (box->count() <= 2)
                continue;
            QJsonArray optionen;
            for (int i = 0; i < box->count(); ++i)
                optionen.append(box->itemText(i));
            filter.append(QJsonObject{{QStringLiteral("id"), id},
                                      {QStringLiteral("titel"), id == QLatin1String("tag") ? tr("Tag") : tr("Fläche")},
                                      {QStringLiteral("wahl"), box->currentIndex()},
                                      {QStringLiteral("optionen"), optionen}});
        }
        m_rahmen->setzeStand({{QStringLiteral("titel"), QString::fromStdString(m_veranstaltung.titel)},
                              {QStringLiteral("auswahl"), auswahl},
                              {QStringLiteral("filter"), filter},
                              {QStringLiteral("abschnitte"), abschnitte}});
    });
}

void Hauptfenster::fuelleOffeneListe()
{
    const auto alle = turnierfenster();
    m_offeneListe->clear();
    for (TurnierFenster *f : alle) {
        const int index = f->turnierIndex();
        const QString titel = index >= 0 && index < static_cast<int>(m_veranstaltung.turniere.size())
                                  ? turnierNavigationsTitel(m_veranstaltung.turniere[static_cast<size_t>(index)], index) + titelzusatz(m_veranstaltung, index)
                                  : f->titel();
        auto *i = new QListWidgetItem(titel, m_offeneListe);
        i->setToolTip(f->standText());
        // B24: Zustandszeichen wie in der Navigation.
        if (index >= 0 && index < static_cast<int>(m_veranstaltung.turniere.size()))
            i->setIcon(zustandsSymbol(anzeigestand(m_veranstaltung, m_veranstaltung.turniere[static_cast<size_t>(index)]).zustand));
    }
    const int zeile = std::max(m_offeneListe->sizeHintForRow(0), 22);
    static_cast<Inhaltsliste<QListWidget> *>(m_offeneListe)->setzeInhalt(std::min<int>(static_cast<int>(alle.size()), 5), zeile, 6);
    m_offeneListe->setVisible(!alle.isEmpty());
    m_offenKopf->setVisible(!alle.isEmpty());
    spiegeleNavigation();
}

void Hauptfenster::fuelleOeffnenMenue(QMenu *menue)
{
    menue->clear();
    if (m_veranstaltung.turniere.empty()) {
        menue->addAction(tr("Noch keine Turniere"))->setEnabled(false);
        return;
    }
    for (const auto &[tag, indizes] : turniereNachTagen(m_veranstaltung)) {
        const QDate d = QDate::fromString(QString::fromStdString(tag), Qt::ISODate);
        int fertig = 0;
        for (int i : indizes)
            fertig += anzeigestand(m_veranstaltung, m_veranstaltung.turniere[static_cast<size_t>(i)]).zustand == Turnierzustand::Abgeschlossen;
        QAction *kopf = menue->addAction(
            tr("%1  (%2 von %3 erledigt)")
                .arg(d.isValid() ? QLocale().toString(d, datumsmuster(QStringLiteral("dddd, dd.MM.yyyy"))) : tr("Ohne Datum"))
                .arg(fertig)
                .arg(indizes.size()));
        QFont fett = kopf->font();
        fett.setBold(true);
        kopf->setFont(fett);
        kopf->setEnabled(false);
        for (int i : indizes) {
            const Turnier &t = m_veranstaltung.turniere[static_cast<size_t>(i)];
            const Turnierstand st = anzeigestand(m_veranstaltung, t);
            QString text = QStringLiteral("%1   %2").arg(zustandsZeichen(st.zustand), turnierNavigationsTitel(t, i));
            if (!t.uhrzeit.empty())
                text = QString::fromStdString(t.uhrzeit) + QStringLiteral("   ") + text;
            if (!st.kurz.empty())
                text += QStringLiteral("   —  ") + anzeigeKurzstand(st.kurz);
            menue->addAction(text, this, [this, i] { oeffneTurnierfenster(i); });
        }
        menue->addSeparator();
    }
}

void Hauptfenster::neuesTurnier()
{
    if (zeigtAuswahl() || m_nurAnsicht)
        return;
    if (const QString grund = turnierlisteHalten(); !grund.isEmpty()) { // im Netz nur mit Sperre (2026-12-21)
        statusBar()->showMessage(grund, 8000);
        return;
    }
    const auto loslassen = qScopeGuard([this] { turnierlisteLoslassen(); });
    m_veranstaltung.turniere.push_back(vorlageTurnier(m_veranstaltung, &m_regelwerk));
    uebernimmVerband(m_veranstaltung, m_veranstaltung.turniere.back());
    m_kontext.struktur(static_cast<int>(m_veranstaltung.turniere.size()) - 1);
    m_turnierSeite->beginneNeu();
}

void Hauptfenster::zeigeSeite(Seitenart art, int turnier)
{
    if (art == Seitenart::Startliste || art == Seitenart::Runden || art == Seitenart::Ergebnis) {
        QTreeWidgetItem *turnierItem = nullptr;
        for (QTreeWidgetItemIterator it(m_turnierNav); *it; ++it)
            if ((*it)->data(0, RolleTurnier).toInt() == turnier) {
                turnierItem = *it;
                break;
            }
        if (turnierItem && (turnierItem->isHidden() || (turnierItem->parent() && turnierItem->parent()->isHidden())))
            hebeTurnierFilterAuf();
        TurnierFenster *f = oeffneTurnierfenster(turnier);
        if (!f)
            return;
        const int reiter = art == Seitenart::Startliste ? 1 : art == Seitenart::Runden ? 2 : 3;
        f->waehleReiter(reiter);
        return;
    }
    zeigeArbeitsbereich();
    for (QTreeWidget *baum : {m_navigation, m_turnierNav}) {
        for (QTreeWidgetItemIterator it(baum); *it; ++it) {
            if ((*it)->data(0, RolleArt).toInt() == static_cast<int>(art)
                && (!istTurnierArt(art) || (*it)->data(0, RolleTurnier).toInt() == turnier)) {
                if ((*it)->isHidden() || ((*it)->parent() && (*it)->parent()->isHidden())) {
                    hebeTurnierFilterAuf(); // gefiltert: Filter aufheben, damit die Auswahl sichtbar ist
                    zeigeSeite(art, turnier); // die Liste kann neu gruppiert sein
                    return;
                }
                if ((*it)->parent())
                    klappe((*it)->parent(), true);
                passeNavigationshoeheAn();
                baum->setCurrentItem(*it);
                navigationsBaumGewaehlt(baum); // auch wenn die Seite schon gewählt war: neu laden
                return;
            }
        }
    }
}

// Logo und Sponsoren der Zeitplan-Displays; Unlesbares bleibt weg.
// Statuszeile: nur, wenn die Übertragung eingeschaltet ist. Fehler halten nichts an.
void Hauptfenster::zeigeOnlineStand()
{
    using Stand = OnlineSender::Stand;
    const Stand s = m_online->stand();
    m_onlineStatus->setVisible(s != Stand::Aus && !m_nurAnsicht);
    setzeTextrolle(m_onlineStatus, s == Stand::Fehler ? Farbrolle::Fehler : Farbrolle::Keine, s == Stand::Fehler);
    m_onlineStatus->setText(s == Stand::Fehler        ? tr("Online-Tool: Fehler!")
                            : s == Stand::Aktuell     ? tr("Online-Tool: %1").arg(m_online->zuletzt().toString(QStringLiteral("HH:mm")))
                            : s == Stand::Uebertraegt ? tr("Online-Tool: überträgt")
                                                      : tr("Online-Tool: wartet"));
    m_onlineStatus->setToolTip(m_online->text());
}

void Hauptfenster::ladeAnzeigebilderNeu()
{
    const Anzeigebilder b = ladeAnzeigebilder(m_veranstaltung);
    QList<QByteArray> sponsoren;
    for (const QString &p : b.sponsoren)
        sponsoren << leseAnzeigebild(p);
    m_server.setzeAnzeigebilder(b.logo.isEmpty() ? QByteArray() : leseAnzeigebild(b.logo), sponsoren);
}

bool Hauptfenster::starteServer()
{
    for (int i = 0; i < kPortVersuche; ++i) {
        const quint16 port = static_cast<quint16>(kStartPort + 2 * i);
        if (m_server.starte(port)) {
            m_server.setzeVeranstaltung(m_veranstaltung);
            if (!QCoreApplication::arguments().contains(QStringLiteral("--selbsttest"))) { // keine Testturniere auf echten Geräten
                m_server.setzeTerminal(ladeTerminaleinstellung());
                m_server.setzeTabletAnwesenheit(ladeTabletAnwesenheit());
                m_server.setzeBrowserwertung(browserwertungErlaubt());
                if (QString fehler; !m_server.starteApp(Netzeinstellungen::standardOrdner(), &fehler))
                    qWarning().noquote() << "Digi-App:" << fehler;
                else
                    m_digiSuche.starte(m_server.appPort(), m_server.kennung());
            }
            m_adresse->setText(tr("Webserver: http://%1:%2/").arg(lokaleAdresse()).arg(port));
            Flugschreiber::vermerke(QStringLiteral("Webserver an Port %1, Digi-App an %2").arg(port).arg(m_server.appPort()));
            return true;
        }
    }
    m_adresse->setText(tr("Webserver: kein freier Port"));
    Flugschreiber::vermerke(QStringLiteral("FEHLER Webserver: kein freier Port ab %1").arg(kStartPort));
    return false;
}

void Hauptfenster::baueNavigation(Seitenart art, int turnier, bool nutzer)
{
    if (m_pruefung)
        m_pruefung->nachziehen();
    zeigeWdsfKnopf();
    zeigeLizenzhinweis();
    m_turnierSeite->vergissGeloeschte();
    if (fuelleNavigation(art, turnier)->isHidden() && nutzer) {
        hebeTurnierFilterAuf();
        fuelleNavigation(art, turnier);
    }
    if (nutzer && m_gewaehlt->treeWidget() == m_turnierNav)
        m_turnierNav->scrollToItem(m_gewaehlt);
    navigationGewaehlt();
}

Hauptfenster::Seitenwahl Hauptfenster::seitenwahl() const
{
    if (zeigtAuswahl() || !m_gewaehlt)
        return {Seitenart::Uebersicht};
    const auto art = static_cast<Seitenart>(m_gewaehlt->data(0, RolleArt).toInt());
    if (art == Seitenart::Zusatz)
        return {art, 0, m_gewaehlt->data(0, RolleZusatz).toInt()};
    const int i = m_gewaehlt->data(0, RolleTurnier).toInt();
    const bool gueltig = i >= 0 && i < static_cast<int>(m_veranstaltung.turniere.size());
    return {art, gueltig ? m_veranstaltung.turniere[static_cast<size_t>(i)].id : 0, i};
}

void Hauptfenster::zeigeWieder(Seitenwahl w)
{
    if (w.turnierId > 0) {
        const auto &ts = m_veranstaltung.turniere;
        const auto it = std::ranges::find(ts, w.turnierId, &Turnier::id);
        w.index = it == ts.end() ? -1 : static_cast<int>(it - ts.begin());
        if (it == ts.end()) {
            w.art = Seitenart::Uebersicht;
            statusBar()->showMessage(tr("Das gezeigte Turnier gibt es nicht mehr."), 10000);
        }
    }
    if (w.art == Seitenart::Uebersicht && m_veranstaltung.turniere.empty())
        w.art = Seitenart::Veranstaltung;
    baueNavigation(w.art, w.index, false);
}

// Gruppen, Zeilen und Übersicht nach einer Änderung; die Seite mit dem Fokus
// bleibt unberührt.
void Hauptfenster::zieheLeisteNach()
{
    if (m_pruefung)
        m_pruefung->nachziehen();
    gruppiereNeu();
    m_uebersicht->nachziehen();
    if (m_stapel->currentWidget() == m_zeitplan)
        m_zeitplan->nachziehen(); // geänderte Meldungen ändern Gruppen und Dauern
    if (m_stapel->currentWidget() == m_personalplan)
        m_personalplan->nachziehen();
    aktualisiereNavigationszeilen();
}

void Hauptfenster::aktualisiereNavigationszeilen()
{
    const bool turniertag = istTurniertag(m_veranstaltung);
    for (QTreeWidgetItemIterator it(m_turnierNav); *it; ++it) {
        const int t = (*it)->data(0, RolleTurnier).toInt();
        if (t >= 0 && t < static_cast<int>(m_veranstaltung.turniere.size()))
            setzeNavigationsZeile(*it, m_veranstaltung, t, turniertag);
    }
}

std::vector<Turniergruppe> Hauptfenster::aktuelleGruppen() const
{
    const QString tag = m_tagFilter->currentIndex() > 0 ? m_tagFilter->currentData().toString()
                                                        : turnierdatum().toString(Qt::ISODate);
    return turniergruppen(m_veranstaltung, tag.toStdString());
}

// Turnier gestartet, beendet, Zeit geändert oder Tag gewählt: Turniere in die
// passende Gruppe setzen. Die Seite rechts und ihre Eingabe bleiben unberührt.
void Hauptfenster::gruppiereNeu()
{
    if (aktuelleGruppen() == m_gruppen)
        return;
    const QTreeWidgetItem *item = aktuellesItem();
    const auto art = item ? static_cast<Seitenart>(item->data(0, RolleArt).toInt()) : Seitenart::Uebersicht;
    fuelleNavigation(art, !item                       ? -1
                          : art == Seitenart::Zusatz ? item->data(0, RolleZusatz).toInt()
                                                     : item->data(0, RolleTurnier).toInt());
}

bool Hauptfenster::gruppeOffen(const QString &schluessel) const
{
    if (const auto w = m_klappwunsch.constFind(schluessel); w != m_klappwunsch.cend())
        return *w;
    if (schluessel == QLatin1String("laeuft") || schluessel == QLatin1String("naechste"))
        return true;
    // Turniertag: Erledigtes und andere Tage zu. Vorbereitung: offen, solange es
    // überschaubar bleibt.
    return !istTurniertag(m_veranstaltung) && (m_gruppen.size() == 1 || m_veranstaltung.turniere.size() <= 40);
}

// Untere Liste: so hoch wie ihr sichtbarer Inhalt, gerollt wird nur in niedrigen Fenstern.
void Hauptfenster::passeNavigationshoeheAn()
{
    int zeilen = m_navigation->topLevelItemCount();
    if (m_stammdaten && m_stammdaten->isExpanded())
        zeilen += m_stammdaten->childCount();
    const int zeile = std::max(m_navigation->sizeHintForRow(0), 24);
    static_cast<Inhaltsliste<QTreeWidget> *>(m_navigation)->setzeInhalt(zeilen, zeile, 2 * m_navigation->frameWidth() + 4);
}

// Füllt beide Bäume und wählt den Eintrag, ohne die Seite zu wechseln.
// turnier: Index des Turniers bzw. der Zusatzansicht.
QTreeWidgetItem *Hauptfenster::fuelleNavigation(Seitenart art, int turnier)
{
    const QSignalBlocker b1(m_navigation);
    const QSignalBlocker b2(m_turnierNav);
    const int rollstand = m_turnierNav->verticalScrollBar()->value();
    m_stammdaten = nullptr;
    m_gewaehlt = nullptr;
    m_navigation->clear();
    m_turnierNav->clear();
    QTreeWidgetItem *auswahl = nullptr;
    QTreeWidget *auswahlBaum = m_navigation;
    auto eintrag = [](QTreeWidget *baum, QTreeWidgetItem *eltern, const QString &text, Seitenart a, int t) {
        auto *i = eltern ? new QTreeWidgetItem(eltern, {text}) : new QTreeWidgetItem(baum, {text});
        i->setData(0, RolleArt, static_cast<int>(a));
        i->setData(0, RolleTurnier, t);
        return i;
    };
    auto *ue = eintrag(m_navigation, nullptr, tr("Übersicht"), Seitenart::Uebersicht, -1);
    if (art == Seitenart::Uebersicht)
        auswahl = ue;
    if (auto *zp = eintrag(m_navigation, nullptr, tr("Zeitplan"), Seitenart::Zeitplan, -1); art == Seitenart::Zeitplan)
        auswahl = zp;
    // Öffnet ein eigenes Fenster: nicht wählbar, die gezeigte Seite bleibt markiert.
    auto *video = eintrag(m_navigation, nullptr, tr("Videoausgabe"), Seitenart::Video, -1);
    video->setFlags(video->flags() & ~Qt::ItemIsSelectable);
    video->setToolTip(0, tr("Einblendungen für Livestream und Saalbild in eigenem Fenster steuern"));
    if (auto *pp = eintrag(m_navigation, nullptr, tr("Personalplanung"), Seitenart::Personalplan, -1); art == Seitenart::Personalplan)
        auswahl = pp;
    auto *st = eintrag(m_navigation, nullptr, tr("Starter"), Seitenart::Starter, -1);
    QFont fett = st->font(0);
    fett.setBold(true);
    if (art == Seitenart::Starter)
        auswahl = st;
    for (int i = 0; i < static_cast<int>(m_zusatz.size()); ++i) {
        auto *z = eintrag(m_navigation, nullptr, m_zusatz[i].second, Seitenart::Zusatz, -1);
        z->setData(0, RolleZusatz, i);
        if (art == Seitenart::Zusatz && turnier == i)
            auswahl = z;
    }
    m_stammdaten = new QTreeWidgetItem(m_navigation, {tr("Stammdaten")});
    m_stammdaten->setData(0, RolleArt, -1);
    m_stammdaten->setData(0, RolleTurnier, -1);
    m_stammdaten->setFlags(m_stammdaten->flags() & ~Qt::ItemIsSelectable);
    m_stammdaten->setFont(0, fett);
    m_stammdaten->setToolTip(0, tr("Vor der Veranstaltung gepflegte Daten auf- oder zuklappen"));
    const std::pair<Seitenart, QString> stammdaten[] = {{Seitenart::Veranstaltung, tr("Veranstaltung")},
                                                        {Seitenart::Turniere, tr("Turniere")},
                                                        {Seitenart::Flaechen, tr("Flächen")},
                                                        {Seitenart::Wertungsrichter, tr("Wertungsrichter")},
                                                        {Seitenart::Offizielle, tr("Turnierleitung")},
                                                        {Seitenart::Panels, tr("Wertungspanels")}};
    for (const auto &[ea, text] : stammdaten) {
        auto *e = eintrag(m_navigation, m_stammdaten, text, ea, -1);
        if (art == ea || (!auswahl && ea == Seitenart::Veranstaltung))
            auswahl = e;
    }
    // Am Turniertag zu: Dann geht es um die Turniere.
    const bool turniertag = istTurniertag(m_veranstaltung);
    m_stammdaten->setExpanded(QSettings().value(stammdatenSchluessel(turniertag), !turniertag).toBool()
                              || auswahl->parent() == m_stammdaten); // gewählte Seite nicht verstecken
    passeNavigationshoeheAn();

    fuelleTurnierFilter();
    m_gruppen = aktuelleGruppen();
    for (const Turniergruppe &g : m_gruppen) {
        const QString schluessel = QString::fromStdString(g.schluessel);
        auto *gruppe = new QTreeWidgetItem(m_turnierNav); // Text setzt filtereTurniere()
        gruppe->setFirstColumnSpanned(true);
        gruppe->setData(0, RolleArt, -1);
        gruppe->setData(0, RolleTurnier, -1);
        gruppe->setData(0, RolleTag, schluessel);
        gruppe->setFlags(gruppe->flags() & ~Qt::ItemIsSelectable);
        gruppe->setFont(0, fett);
        if (const QDate d = QDate::fromString(schluessel, Qt::ISODate); d.isValid())
            gruppe->setToolTip(0, tr("Turniere am %1").arg(anzeigeLocale().toString(d, datumsmuster(QStringLiteral("dddd, dd.MM.yyyy")))));
        for (int i : g.turniere) {
            const Turnier &tu = m_veranstaltung.turniere[static_cast<size_t>(i)];
            auto *t = eintrag(m_turnierNav, gruppe, turnierNavigationsTitel(tu, i), Seitenart::Turnier, i);
            setzeNavigationsZeile(t, m_veranstaltung, i, turniertag);
            t->setData(0, RolleFlaeche, tu.flaecheId);
            t->setData(0, RolleTag, QString::fromStdString(tu.datum));
            t->setData(0, Qt::ToolTipRole, turnierSuchtext(tu, i).simplified());
            if (art == Seitenart::Turnier && turnier == i) {
                auswahl = t;
                auswahlBaum = m_turnierNav;
            }
        }
    }
    filtereTurniere();
    auswahlBaum->setCurrentItem(auswahl);
    (auswahlBaum == m_navigation ? m_turnierNav : m_navigation)->setCurrentItem(nullptr);
    m_gewaehlt = auswahl;
    auswahl->setSelected(true);
    if (auswahlBaum == m_turnierNav && !auswahl->isHidden())
        auswahl->parent()->setExpanded(true);
    m_turnierNav->doItemsLayout();
    m_turnierNav->verticalScrollBar()->setValue(rollstand);
    passeLeistenbreiteAn();
    return auswahl;
}

// Die Liste zeigt Turniernamen ungekürzt: Die Seitenleiste wächst auf die Breite des längsten
// sichtbaren Namens samt Kurzstand, höchstens auf gut ein Drittel des Fensters. Sie wird hier
// nie schmaler, damit eine von Hand gezogene Breite bleibt.
void Hauptfenster::passeLeistenbreiteAn()
{
    auto *split = qobject_cast<QSplitter *>(m_arbeit);
    if (!split || split->count() < 2 || !m_turnierNav)
        return;
    QWidget *leiste = split->widget(0);
    const int rand = leiste->width() - m_turnierNav->viewport()->width();
    const QAbstractItemView *sicht = m_turnierNav; // sizeHintForColumn ist am Baum geschützt
    // Der Hinweis des Baums rechnet nur schon ausgelegte Zeilen; die Namen selbst zählen deshalb mit.
    int namen = sicht->sizeHintForColumn(0);
    for (QTreeWidgetItemIterator it(m_turnierNav); *it; ++it) {
        const QTreeWidgetItem *z = *it;
        int tiefe = 1;
        bool sichtbar = !z->isHidden();
        for (const QTreeWidgetItem *e = z->parent(); e && sichtbar; e = e->parent(), ++tiefe)
            sichtbar = !e->isHidden() && e->isExpanded();
        if (!sichtbar)
            continue;
        const QFontMetrics fm(z->data(0, Qt::FontRole).isValid() ? z->font(0) : m_turnierNav->font());
        namen = std::max(namen, tiefe * m_turnierNav->indentation() + m_turnierNav->iconSize().width() + 14
                                    + fm.horizontalAdvance(z->text(0)));
    }
    const int bedarf = namen + sicht->sizeHintForColumn(1) + std::max(rand, 0) + 6;
    const int grenze = std::max(260, split->width() * 38 / 100);
    const int ziel = std::min(bedarf, grenze);
    QList<int> g = split->sizes();
    if (g.size() < 2 || ziel <= g[0])
        return;
    g[1] = std::max(g[1] - (ziel - g[0]), 1);
    g[0] = ziel;
    split->setSizes(g);
}

void Hauptfenster::fuelleTurnierFilter()
{
    // Bisherige Auswahl merken und nach dem Neuaufbau wieder setzen, solange es
    // den Tag bzw. die Fläche noch gibt.
    const QVariant tagVorher = m_tagFilter->currentData();
    const QVariant flaecheVorher = m_flaechenFilter->currentData();
    const QSignalBlocker b1(m_tagFilter);
    const QSignalBlocker b2(m_flaechenFilter);

    m_tagFilter->clear();
    m_tagFilter->addItem(tr("Alle Tage"), QString());
    for (const auto &[tag, indizes] : turniereNachTagen(m_veranstaltung)) {
        // Jedes Turnier hat einen Tag (ergaenzeTurniertageAusTiteln).
        m_tagFilter->addItem(tagFilterText(tag), QString::fromStdString(tag));
    }
    const int tagIndex = tagVorher.isValid() ? m_tagFilter->findData(tagVorher) : -1;
    m_tagFilter->setCurrentIndex(std::max(tagIndex, 0));
    m_tagFilter->setVisible(m_tagFilter->count() > 2);

    m_flaechenFilter->clear();
    m_flaechenFilter->addItem(tr("Alle Flächen"), -1);
    QSet<int> bekannt;
    for (const Flaeche &fl : m_veranstaltung.flaechen) {
        bekannt.insert(fl.id);
        m_flaechenFilter->addItem(flaechenFilterText(fl), fl.id);
    }
    bool ohneFlaeche = false;
    for (const Turnier &t : m_veranstaltung.turniere)
        ohneFlaeche = ohneFlaeche || !bekannt.contains(t.flaecheId);
    if (ohneFlaeche && !m_veranstaltung.flaechen.empty())
        m_flaechenFilter->addItem(tr("Ohne Fläche"), 0);
    const int flaechenIndex = flaecheVorher.isValid() ? m_flaechenFilter->findData(flaecheVorher) : -1;
    m_flaechenFilter->setCurrentIndex(std::max(flaechenIndex, 0));
    m_flaechenFilter->setVisible(m_flaechenFilter->count() > 2);
}

bool Hauptfenster::turnierFilterAktiv() const
{
    return !m_filter->text().trimmed().isEmpty() || m_tagFilter->currentIndex() > 0
           || m_flaechenFilter->currentIndex() > 0;
}

void Hauptfenster::hebeTurnierFilterAuf()
{
    {
        const QSignalBlocker b1(m_filter);
        const QSignalBlocker b2(m_tagFilter);
        const QSignalBlocker b3(m_flaechenFilter);
        m_filter->clear();
        m_tagFilter->setCurrentIndex(0);
        m_flaechenFilter->setCurrentIndex(0);
    }
    gruppiereNeu();
    filtereTurniere();
}

void Hauptfenster::filtereTurniere()
{
    const QString text = m_filter->text().trimmed();
    const QString tagWahl = m_tagFilter->currentData().toString();
    const bool tagGefiltert = m_tagFilter->currentIndex() > 0;
    const int flaechenWahl = m_flaechenFilter->currentIndex() > 0 ? m_flaechenFilter->currentData().toInt() : -1;
    QSet<int> bekannteFlaechen;
    for (const Flaeche &fl : m_veranstaltung.flaechen)
        bekannteFlaechen.insert(fl.id);
    const bool gefiltert = turnierFilterAktiv();
    int sichtbar = 0;
    int gesamt = 0;
    for (int i = 0; i < m_turnierNav->topLevelItemCount(); ++i) {
        QTreeWidgetItem *gruppe = m_turnierNav->topLevelItem(i);
        const QString schluessel = gruppe->data(0, RolleTag).toString();
        int gruppenSichtbar = 0;
        for (int j = 0; j < gruppe->childCount(); ++j) {
            QTreeWidgetItem *item = gruppe->child(j);
            const bool tagPasst = !tagGefiltert || item->data(0, RolleTag).toString() == tagWahl;
            const int fl = item->data(0, RolleFlaeche).toInt();
            const bool flaechePasst = flaechenWahl < 0
                                      || (flaechenWahl == 0 ? !bekannteFlaechen.contains(fl) : fl == flaechenWahl);
            const bool zeigen = tagPasst && flaechePasst
                                && (text.isEmpty() || item->data(0, Qt::ToolTipRole).toString().contains(text, Qt::CaseInsensitive));
            item->setHidden(!zeigen);
            gruppenSichtbar += zeigen ? 1 : 0;
        }
        gruppe->setHidden(gruppenSichtbar == 0);
        gruppe->setText(0, gruppenZeile(schluessel, gruppenSichtbar, gruppe->childCount(), gefiltert));
        // Textsuche: Gruppen mit Treffern aufklappen. Sonst wie gewünscht; der
        // gewählte Tag und die Gruppe der gezeigten Seite sind offen.
        const bool auswahlHier = m_gewaehlt && m_gewaehlt->parent() == gruppe && !m_gewaehlt->isHidden();
        klappe(gruppe, !text.isEmpty() ? gruppenSichtbar > 0
                                       : gruppeOffen(schluessel) || auswahlHier
                                             || (tagGefiltert && schluessel == tagWahl && !m_klappwunsch.contains(schluessel)));
        sichtbar += gruppenSichtbar;
        gesamt += gruppe->childCount();
    }
    m_turnierKopf->setText(!gefiltert ? tr("TURNIERE (%1)").arg(gesamt)
                                      : tr("TURNIERE (%1 von %2)").arg(sichtbar).arg(gesamt));
    m_filter->setVisible(gesamt > 1 || !text.isEmpty());
    QStringList filterText;
    for (const QComboBox *box : {m_tagFilter, m_flaechenFilter})
        if (box->currentIndex() > 0)
            filterText << box->currentText();
    m_uebersicht->setzeFilter({tagWahl.toStdString(), flaechenWahl}, filterText.join(QStringLiteral(", ")));
    spiegeleNavigation();
}

QTreeWidgetItem *Hauptfenster::aktuellesItem() const
{
    return m_gewaehlt;
}

void Hauptfenster::navigationsBaumGewaehlt(QTreeWidget *baum)
{
    QTreeWidget *andere = baum == m_navigation ? m_turnierNav : m_navigation;
    m_gewaehlt = baum->currentItem();
    {
        const QSignalBlocker b(andere);
        andere->setCurrentItem(nullptr);
        andere->clearSelection();
    }
    navigationGewaehlt();
}

void Hauptfenster::navigationGewaehlt()
{
    spiegeleNavigation();
    QTreeWidgetItem *item = aktuellesItem();
    if (!item)
        return;
    // Nach dem Seitenwechsel: verlassene Seite gibt ihre Sperre zurück (2026-12-21).
    const auto seiteGewechselt = qScopeGuard([this] {
        if (!m_seitenBereich.isEmpty() && m_seitenBereich != seitenBereich())
            seitenBereichAbgeben();
        aktualisiereSeitenHinweis();
    });
    const auto art = static_cast<Seitenart>(item->data(0, RolleArt).toInt());
    const int turnier = item->data(0, RolleTurnier).toInt();
    Seite *seite = nullptr;
    switch (art) {
    case Seitenart::Veranstaltung: seite = m_veranstaltungSeite; break;
    case Seitenart::Wertungsrichter: seite = m_wertungsrichter; break;
    case Seitenart::Offizielle: seite = m_offizielle; break;
    case Seitenart::Starter: seite = m_starter; break;
    case Seitenart::Turnier: seite = m_turnierSeite; break;
    case Seitenart::Startliste: seite = m_startliste; break;
    case Seitenart::Runden: seite = m_runden; break;
    case Seitenart::Ergebnis: seite = m_ergebnis; break;
    case Seitenart::Turniere: seite = m_turniere; break;
    case Seitenart::Flaechen: seite = m_flaechen; break;
    case Seitenart::Uebersicht: seite = m_uebersicht; break;
    case Seitenart::Zeitplan: seite = m_zeitplan; break;
    case Seitenart::Personalplan: seite = m_personalplan; break;
    case Seitenart::Panels: seite = m_panels; break;
    case Seitenart::Video: return; // öffnet ein Fenster (oeffneVideo), keine Seite
    case Seitenart::Zusatz:
        m_stapel->setCurrentWidget(m_zusatz.value(item->data(0, RolleZusatz).toInt()).first);
        return;
    }
    seite->zeige(turnier);
    m_stapel->setCurrentWidget(seite);
}

void Hauptfenster::aktualisiereTitel()
{
    if (m_marke) {
        const QString name = zeigtAuswahl() ? QString() : QString::fromStdString(m_veranstaltung.titel).trimmed();
        m_marke->setText(name.isEmpty() ? tr("Tanzturnier") : name);
        m_marke->setToolTip(name.isEmpty() ? QString() : tr("Veranstaltung: %1").arg(name));
    }
    if (zeigtAuswahl()) {
        setWindowTitle(tr("Tanzturnier %1 – Veranstaltung wählen").arg(QCoreApplication::applicationVersion()));
        setWindowModified(false);
        return;
    }
    const QString titel = QString::fromStdString(m_veranstaltung.titel);
#ifdef Q_OS_MACOS
    // Mac-üblich: nur der Dokumentname, dazu das Dokumentsymbol; Version im Über-Dialog.
    setWindowFilePath(m_pfad);
    setWindowTitle((titel.isEmpty() ? QStringLiteral("Tanzturnier") : titel) + (m_nurAnsicht ? tr(" – nur Ansicht") : QString())
                   + QStringLiteral("[*]"));
    setWindowModified(m_geaendert);
    return;
#endif
#ifdef Q_OS_WIN
    const QString appTitel = QStringLiteral("Tanzturnier"); // Version im Über-Dialog
#else
    const QString appTitel = QStringLiteral("Tanzturnier %1").arg(QCoreApplication::applicationVersion());
#endif
    setWindowTitle(titel.isEmpty() ? appTitel + QStringLiteral("[*]")
                                   : appTitel + QStringLiteral(" – %1[*]").arg(titel));
    if (m_nurAnsicht)
        setWindowTitle(windowTitle().replace(QStringLiteral("[*]"), tr(" – Arbeitsplatz (nur Ansicht)[*]")));
    setWindowModified(m_geaendert);
}

void Hauptfenster::fehler(const QString &titel, const QString &text)
{
    Systemmeldung::critical(this, titel, text);
}

bool Hauptfenster::frageVerwerfen()
{
    if (!m_geaendert)
        return true;
    const auto antwort = Systemmeldung::question(this, tr("Ungespeicherte Änderungen"),
                                               tr("Die Veranstaltung ist in keiner Datei gespeichert. Änderungen "
                                                  "verwerfen?"));
    return antwort == QMessageBox::Yes;
}

// ---------------------------------------------------------------------------
// Veranstaltungsordner, Auswahl, automatisches Speichern
// ---------------------------------------------------------------------------

void Hauptfenster::setzeVeranstaltungsordner(const QString &pfad, bool merken)
{
    m_auswahl->setzeOrdner(pfad, merken);
}

QString Hauptfenster::veranstaltungsordner()
{
    if (m_auswahl->ordner().isEmpty())
        m_auswahl->setzeOrdner(ordner::gemerkterOrdner(), false);
    return m_auswahl->ordner();
}

bool Hauptfenster::zeigtAuswahl() const
{
    return m_zentral && m_zentral->currentWidget() == m_auswahl;
}

void Hauptfenster::zeigeArbeitsbereich()
{
    if (!m_zentral || m_zentral->currentWidget() == m_arbeit)
        return;
    m_zentral->setCurrentWidget(m_arbeit);
    for (QAction *a : m_arbeitsAktionen)
        a->setEnabled(true);
    zeigeWdsfKnopf();
    zeigeLizenzhinweis();
    if (m_videoAktion)
        m_videoAktion->setEnabled(true);
    schalteNebenAktionen();
}

bool Hauptfenster::speicherTaktLaeuft() const
{
    return m_speicherTakt->isActive();
}

// Wie die Vorgabe für „Name am Turnierrechner“ (digiseite.cpp).
static QString anmeldename()
{
    return qEnvironmentVariable("USER", qEnvironmentVariable("USERNAME"));
}

bool Hauptfenster::speichereJetzt(QString *meldung)
{
    m_speicherTakt->stop();
    if (m_pfad.isEmpty())
        return false;
    if (m_veranstaltung.kennung.empty()) // Mehrplatz: alte Datei oder Import bekommt jetzt eine Kennung
        m_veranstaltung.kennung = ordner::neueVeranstaltungskennung().toStdString();
    // Sonst wäre eine eben gemachte Änderung nach dem Schließen ohne Namen im Protokoll.
    m_server.digi().pruefeHandaenderungen(m_veranstaltung, anmeldename());
    QString f;
    const Dateivergleich datei = vergleicheDatei(m_dateistand, m_pfad, &f);
    QByteArray geschrieben;
    if (datei == Dateivergleich::Fremd) {
        f = tr("Ein anderes Programm oder ein anderer Rechner hat die Datei inzwischen geändert.");
        meldeFremdeAenderung(f);
    } else if (datei == Dateivergleich::Unlesbar || !speichere(m_veranstaltung, m_pfad, &f, &geschrieben)) {
        meldeSpeicherfehler(f);
    }
    if (geschrieben.isEmpty()) {
        if (meldung)
            *meldung = f;
        return false;
    }
    m_dateistand = dateistandNach(m_pfad, geschrieben);
    m_fremdGemeldet = false;
    if (m_fremdBox)
        m_fremdBox->close();
    m_server.digi().setzeAblage(m_pfad, true); // R4: erstes Speichern / „Speichern unter“: Digi-Zustand zieht mit
    m_geaendert = false;
    if (m_speicherFehlerGemeldet || m_speicherStatus->objectName() == QStringLiteral("speicherfehler"))
        statusBar()->clearMessage();
    m_speicherFehlerGemeldet = false;
    m_speicherStatus->setObjectName(QString());
    setzeTextrolle(m_speicherStatus, Farbrolle::Keine);
    m_speicherStatus->setText(tr("Gespeichert %1").arg(QTime::currentTime().toString(QStringLiteral("HH:mm:ss"))));
    m_speicherStatus->setToolTip(QDir::toNativeSeparators(m_pfad));
    aktualisiereTitel();
    return true;
}

void Hauptfenster::automatischSpeichern()
{
    if (!m_pfad.isEmpty() && m_geaendert)
        speichereJetzt();
}

bool Hauptfenster::sperreDatei(const QString &pfad, std::unique_ptr<Dateisperre> &sperre, QString *meldung)
{
    sperre = std::make_unique<Dateisperre>();
    auto ergebnis = sperre->nimm(pfad);
    if (ergebnis == Dateisperre::Ergebnis::AndererRechner) {
        const QString titel = tr("Auf anderem Rechner geöffnet");
        const QString text = tr("„%1“ ist auf dem Rechner „%2“ geöffnet oder wurde dort nicht richtig beendet.\n\nArbeiten zwei Rechner zugleich "
                                "an derselben Datei, gehen Eingaben verloren. Trotzdem öffnen?")
                                 .arg(QFileInfo(pfad).fileName(), sperre->rechner());
        const bool trotzdem = m_sperrfrage ? m_sperrfrage(titel, text)
                                           : Systemmeldung::warning(this, titel, text, QMessageBox::Yes | QMessageBox::No, QMessageBox::No)
                                                 == QMessageBox::Yes;
        if (!trotzdem) {
            if (meldung)
                *meldung = tr("Die Veranstaltung ist auf dem Rechner „%1“ geöffnet.").arg(sperre->rechner());
            return false;
        }
        ergebnis = sperre->nimm(pfad, true);
    }
    Flugschreiber::vermerke(QStringLiteral("Dateisperre %1: %2").arg(pfad).arg(static_cast<int>(ergebnis)));
    if (ergebnis != Dateisperre::Ergebnis::HierOffen)
        return true; // auch ohne Sperre (schreibgeschützter Ordner)
    if (meldung)
        *meldung = tr("„%1“ ist schon in einem anderen Fenster des Turnierprogramms geöffnet. Bitte dort weiterarbeiten oder die Veranstaltung "
                      "dort zuerst schließen.")
                       .arg(QFileInfo(pfad).fileName());
    return false;
}

void Hauptfenster::loeseDatei()
{
    m_pfad.clear();
    m_sperre.reset();
    m_dateistand = {};
    m_fremdGemeldet = false;
    if (m_fremdBox)
        m_fremdBox->close();
}

void Hauptfenster::zeigeNichtGespeichert(const QString &meldung)
{
    Flugschreiber::vermerke(QStringLiteral("FEHLER Speichern %1: %2").arg(m_pfad, meldung));
    m_speicherStatus->setObjectName(QStringLiteral("speicherfehler"));
    setzeTextrolle(m_speicherStatus, Farbrolle::Fehler, true);
    m_speicherStatus->setText(tr("Nicht gespeichert!"));
    m_speicherStatus->setToolTip(meldung);
    statusBar()->showMessage(tr("Speichern fehlgeschlagen: %1").arg(meldung), 10000);
}

QString Hauptfenster::speicherfehler() const
{
    return m_speicherStatus->objectName() == QStringLiteral("speicherfehler") ? (m_speicherStatus->toolTip().isEmpty() ? m_speicherStatus->text() : m_speicherStatus->toolTip()) : QString();
}

bool Hauptfenster::ueberschreibeFremdes(QString *meldung)
{
    if (m_pfad.isEmpty())
        return false;
    if (QFileInfo::exists(m_pfad)) {
        const Sicherungsergebnis r = sichereDateistand(m_pfad, Sicherungsanlass::VorUeberschreiben, Sicherungseinstellungen::laden());
        if (!r.ok) {
            meldeSpeicherfehler(kernText(r.fehler));
            if (meldung)
                *meldung = kernText(r.fehler);
            return false;
        }
    }
    m_dateistand = {};
    return speichereJetzt(meldung);
}

void Hauptfenster::meldeFremdeAenderung(const QString &meldung)
{
    zeigeNichtGespeichert(meldung);
    if (m_fremdGemeldet)
        return;
    m_fremdGemeldet = true;
    // Nicht modal, wie beim Speicherfehler: Der Turnierbetrieb geht weiter, Sicherungen entstehen weiterhin.
    auto *box = new QMessageBox(QMessageBox::Warning, tr("Datei von anderer Seite geändert"),
                                tr("„%1“ wurde um %2 von einem anderen Programm oder Rechner geändert. Damit dort nichts verloren geht, speichert "
                                   "dieses Fenster nicht mehr darüber.\n\n„Speichern unter …“ legt den hier gezeigten Stand als eigene "
                                   "Veranstaltung ab. „Überschreiben“ ersetzt den fremden Stand; er wird vorher als Sicherung abgelegt.")
                                    .arg(QDir::toNativeSeparators(m_pfad),
                                         QLocale().toString(QFileInfo(m_pfad).lastModified().time(), QLocale::ShortFormat)),
                                QMessageBox::NoButton, this);
    QPushButton *unter = box->addButton(tr("Speichern unter …"), QMessageBox::AcceptRole);
    QPushButton *ueber = box->addButton(tr("Überschreiben"), QMessageBox::DestructiveRole);
    QPushButton *spaeter = box->addButton(tr("Später"), QMessageBox::RejectRole);
    unter->setObjectName(QStringLiteral("fremdSpeichernUnter"));
    ueber->setObjectName(QStringLiteral("fremdUeberschreiben"));
    box->setDefaultButton(unter);
    box->setEscapeButton(spaeter);
    box->setObjectName(QStringLiteral("fremdeAenderung"));
    box->setAttribute(Qt::WA_DeleteOnClose);
    box->setWindowModality(Qt::NonModal);
    // Erst nach dem Schließen: speichernUnter() öffnet einen eigenen Dialog.
    connect(unter, &QPushButton::clicked, this, &Hauptfenster::speichernUnter, Qt::QueuedConnection);
    connect(ueber, &QPushButton::clicked, this, [this] { ueberschreibeFremdes(); }, Qt::QueuedConnection);
    m_fremdBox = box;
    box->show();
}

void Hauptfenster::meldeSpeicherfehler(const QString &meldung)
{
    zeigeNichtGespeichert(meldung);
    if (m_speicherFehlerGemeldet)
        return;
    m_speicherFehlerGemeldet = true;
    // Nicht modal: die Arbeit geht weiter, der nächste Versuch folgt mit der nächsten Änderung.
    auto *box = new QMessageBox(QMessageBox::Warning, tr("Speichern fehlgeschlagen"),
                                tr("Die Veranstaltung konnte nicht in „%1“ gespeichert werden:\n\n%2\n\nDas Programm "
                                   "versucht es bei der nächsten Änderung erneut. Mit „Speichern unter …“ lässt sie "
                                   "sich an anderer Stelle sichern.")
                                    .arg(QDir::toNativeSeparators(m_pfad), meldung),
                                QMessageBox::Ok, this);
    box->setAttribute(Qt::WA_DeleteOnClose);
    box->setWindowModality(Qt::NonModal);
    box->show();
}

// Daueranzeige: Was ist im Netz? Ein gescheitertes Hochladen bleibt sichtbar,
// bis es geklappt hat.
void Hauptfenster::zeigeWebStand()
{
    if (!m_webStatus)
        return;
    const auto e = zeigtAuswahl() || m_nurAnsicht ? std::nullopt : ladeExportEinstellungen(m_veranstaltung);
    const Exportstand stand = letzterExport(m_veranstaltung);
    if (!e || !(e->live || e->hochladen) || (!e->live && stand.text.isEmpty())) {
        m_webStatus->hide();
        return;
    }
    const QDateTime &wann = e->hochladen ? stand.imNetz : stand.zuletztOk;
    const QString zeit = !wann.isValid() ? QString()
                         : wann.date() == QDate::currentDate() ? QLocale().toString(wann.time(), QLocale::ShortFormat)
                                                               : QLocale().toString(wann, QLocale::ShortFormat);
    const bool fehler = !stand.ok && !m_liveExport->laeuft();
    QString text;
    const bool angehalten = e->live && m_liveExport->andereDatei();
    if (m_liveExport->laeuft())
        text = tr("Webseiten: werden aktualisiert …");
    else if (angehalten)
        text = tr("Webseiten: angehalten (andere Datei)");
    else if (fehler)
        text = !e->hochladen ? tr("Webseiten: nicht aktualisiert!")
               : zeit.isEmpty() ? tr("Webseiten: nicht im Netz!")
                                : tr("Webseiten: im Netz noch Stand %1!").arg(zeit);
    else if (zeit.isEmpty())
        text = e->hochladen ? tr("Webseiten: noch nicht im Netz") : tr("Webseiten: noch kein Export");
    else
        text = e->hochladen ? tr("Im Netz: Stand %1").arg(zeit) : tr("Webseiten: Stand %1").arg(zeit);
    m_webStatus->setText(text);
    m_webStatus->setToolTip(angehalten ? tr("Bisher kamen die Webseiten aus %1. Aus dieser Datei gehen sie erst nach „Jetzt "
                                            "aktualisieren“ ins Netz.")
                                             .arg(QDir::toNativeSeparators(m_liveExport->bisherigeDatei()))
                                       : stand.text);
    setzeTextrolle(m_webStatus, fehler ? Farbrolle::Fehler : Farbrolle::Keine, fehler);
    m_webStatus->show();
}

bool Hauptfenster::verlasseVeranstaltung()
{
    // Webseiten zu Ende bringen, solange die Veranstaltung noch geladen ist.
    while (!m_nurAnsicht && m_liveExport->schliesseAb(this)) {
        QMessageBox box(QMessageBox::Warning, tr("Webseiten nicht aktuell"),
                        tr("Das letzte Hochladen ist gescheitert; im Netz steht noch der alte Stand. Von selbst holt das Programm "
                           "das erst nach, wenn diese Veranstaltung wieder geöffnet ist und sich etwas ändert."),
                        QMessageBox::NoButton, this);
        QPushButton *nochmal = box.addButton(tr("Erneut versuchen"), QMessageBox::AcceptRole);
        QPushButton *schliessen = box.addButton(tr("Trotzdem schließen"), QMessageBox::DestructiveRole);
        QPushButton *abbrechen = box.addButton(tr("Abbrechen"), QMessageBox::RejectRole);
        box.setDefaultButton(nochmal);
        box.setEscapeButton(abbrechen);
        Systemmeldung::zeige(box, tr("Webseiten nicht aktuell"));
        if (box.clickedButton() == schliessen)
            break;
        if (box.clickedButton() != nochmal) {
            m_liveExport->aenderung(); // bleibt geöffnet: bald wieder versuchen
            return false;
        }
        m_liveExport->aktualisiere();
    }
    m_tvExport->schliesseAb();
    m_feed->schliesseAb();
    m_feedRegie->schliesseAb();
    seitenBereichAbgeben();
    if (m_nurAnsicht) { // Arbeitsplatz: nichts zu speichern, Verbindung trennen
        if (m_netz)
            m_netz->beenden(false);
        return true;
    }
    m_speicherTakt->stop();
    if (m_pfad.isEmpty())
        return frageVerwerfen();
    if (!m_geaendert)
        return true;
    QString meldung;
    if (speichereJetzt(&meldung))
        return true;
    return Systemmeldung::warning(this, tr("Speichern fehlgeschlagen"),
                                tr("Die letzten Änderungen konnten nicht gespeichert werden:\n\n%1\n\nTrotzdem "
                                   "schließen? Die Änderungen gehen dann verloren.")
                                    .arg(meldung),
                                QMessageBox::Yes | QMessageBox::No, QMessageBox::No)
           == QMessageBox::Yes;
}

bool Hauptfenster::schliesseDatei()
{
    const bool ok = m_pfad.isEmpty() || !m_geaendert || speichereJetzt();
    m_speicherTakt->stop();
    loeseDatei();
    m_geaendert = false;
    aktualisiereTitel();
    return ok;
}

bool Hauptfenster::zeigeAuswahl()
{
    if (!zeigtAuswahl() && !verlasseVeranstaltung())
        return false;
    const QString vorher = m_pfad;
    loeseDatei();
    m_geaendert = false;
    setzeVeranstaltung(Veranstaltung{});
    m_speicherStatus->clear();
    veranstaltungsordner(); // Ordner beim ersten Mal aus den Einstellungen
    // Hier ist sicher nichts geöffnet: Dateien aus früheren Fassungen bekommen ihren Ordner.
    m_auswahl->markiere(m_auswahl->raeumeEin(vorher));
    if (m_pruefung)
        m_pruefung->close();
    m_zentral->setCurrentWidget(m_auswahl);
    for (QAction *a : m_arbeitsAktionen)
        a->setEnabled(false);
    zeigeWdsfKnopf();
    zeigeLizenzhinweis();
    if (m_videoAktion)
        m_videoAktion->setEnabled(false);
    schalteNebenAktionen();
    aktualisiereTitel();
    m_auswahl->tabelle()->setFocus();
    return true;
}

// Auf der Auswahlseite ist nichts geöffnet. exit() statt quit(): Es schließt keine
// Fenster, das bisherige bleibt stehen, bis main.cpp das neue zeigt.
void Hauptfenster::wechsleSprache()
{
    if (!zeigtAuswahl() || gewaehlteSprache() == aktiveSprache() || (m_video && !m_video->darfEnden()))
        return;
    m_sprachwechsel = true;
    QCoreApplication::exit();
}

bool Hauptfenster::pruefeRegelwerksstand(Veranstaltung &v)
{
    // Entscheidung im Kern (pruefeRegelstand), hier nur Rückfrage und Hinweis
    // (arc42 8.2a, Regel-Engine-Entwurf 4.4).
    m_regelwerkHinweis.clear();
    bool gewechselt = false;
    bool begonnen = false;
    for (const Turnier &t : v.turniere)
        begonnen = begonnen || turnierHatBegonnen(t);
    const QString warnungGewertet = tr("\n\nAchtung: Es sind schon Runden gewertet. Nach dem anderen Stand können "
                                       "Rundenfolge, Kreuzvorgabe und Hinweise anders ausfallen.");
    QStringList hinweise;
    auto melde = [&](const QString &text, bool warnung) {
        if (m_regelwerkMeldung)
            m_regelwerkMeldung(tr("Regelwerksstand"), text);
        else if (warnung)
            Systemmeldung::warning(this, tr("Regelwerksstand"), text);
        else
            Systemmeldung::information(this, tr("Regelwerksstand"), text);
        hinweise << text;
    };
    QSet<Verband> behandelt; // schon über pruefeRegelstand gemeldet
    for (const Regelstandabweichung &a : pruefeRegelstand(v)) {
        const bool wdsf = a.verband == Verband::WDSF;
        behandelt.insert(a.verband);
        const Fassungsfelder &feld = fassungsfelder(a.verband);
        std::string &summe = v.regelwerk.*feld.pruefsumme;
        std::string &inhalt = v.regelwerk.*feld.inhalt;
        bool &mitgeliefert = v.regelwerk.*feld.mitgeliefert;
        const QString name = QString::fromStdString(a.name);
        auto wechseln = [&] {
            summe.clear();
            inhalt.clear();
            mitgeliefert = false;
            gewechselt = true;
        };
        // Entscheidung der Rückfrage im Turnierbericht festhalten (Regel-Engine
        // Schritt 8, Entwurf 4.4): je Turnier dieses Verbands ein Vermerk,
        // immer auf Deutsch wie alle gespeicherten Vermerke.
        auto vermerkeEntscheidung = [&](bool bleiben, const QString &zusatz) {
            const std::string jetzt = QDateTime::currentDateTime().toString(Qt::ISODate).toStdString();
            const QString text = (bleiben ? QSATZ("Beim Öffnen: beim gespeicherten Regelstand „%1“ geblieben; die "
                                                           "installierte Fassung gleicher Kennung weicht ab%2.")
                                          : QSATZ("Beim Öffnen: vom gespeicherten Regelstand „%1“ auf die installierte "
                                                           "Fassung gleicher Kennung gewechselt%2."))
                                     .arg(name, zusatz);
            for (Turnier &t : v.turniere) {
                if (verbandDesTurniers(t) != a.verband)
                    continue;
                // Abgeschlossene Turniere bleiben unverändert (Entscheidung des
                // Auftraggebers 2026-12-21): Turnierende gesetzt bzw. vollständig
                // gewertet (turnierstand) oder ESV-Ergebnisdatei schon erstellt
                // und hochgeladen. Ihr Bericht ist fertig; ein späterer Vermerk
                // gehörte nicht zum abgeschlossenen Turnier.
                if (turnierstand(t).zustand == Turnierzustand::Abgeschlossen || t.ablauf.esvErstellt)
                    continue;
                // Gleiche Entscheidung beim nächsten Öffnen nicht noch einmal vermerken.
                const Vermerk *letzter = nullptr;
                for (const Vermerk &m : t.ablauf.vermerke)
                    if (m.art == "Regelstand")
                        letzter = &m;
                if (letzter && letzter->text == text.toStdString())
                    continue;
                vermerke(t, jetzt, "Regelstand", text.toStdString());
                gewechselt = true; // Vermerk beim nächsten Speichern übernehmen
            }
        };
        if (a.art == Standabweichung::NurTexte) {
            // Nur Kommentar-/Hinweistexte verschieden (Entscheidung 5): keine Rückfrage.
            hinweise << tr("„%1“: Der gespeicherte Stand unterscheidet sich nur in Kommentaren von der installierten "
                           "Fassung; es gilt die installierte.")
                            .arg(name);
            wechseln();
        } else if (a.art == Standabweichung::GespeicherterStand) {
            const bool alterStandMitgeliefert = a.gespeichert && a.gespeichert->mitgeliefertStand;
            const bool andereRevision = a.gespeichert && a.installiert && a.gespeichert->revision != a.installiert->revision;
            auto mitRevisionen = [&](const QString &muster) {
                return andereRevision ? muster.arg(a.gespeichert->revision).arg(a.installiert->revision) : QString();
            };
            const QString revisionen = mitRevisionen(tr(" (gespeichert: Revision %1, installiert: Revision %2)"));
            // Neue AJS-Fassung: Von der Antwort hängt ab, wie die absolute Wertung rechnet.
            const AjsRegeln leer;
            const AjsRegeln &alt = a.gespeichert ? a.gespeichert->regeln.ajs : leer, &neu = a.installiert ? a.installiert->regeln.ajs : leer;
            const QString ajsHinweis = wdsf && alt.vorhanden && neu.vorhanden && alt.fassung != neu.fassung
                                           ? tr("Absolute Wertung: „Ja“ rechnet weiter nach AJS %1, „Nein“ nimmt für neue Runden AJS %2. "
                                                "Schon angelegte Runden behalten ihre Fassung.\n\n")
                                                 .arg(QString::fromStdString(alt.fassung), QString::fromStdString(neu.fassung))
                                           : QString();
            const QString text =
                (alterStandMitgeliefert
                     ? tr("Die Veranstaltung wurde nach „%1“ in einem früheren Stand der mitgelieferten Fassung bearbeitet%2; "
                          "dieser Stand ist in der Datei gespeichert. Die mit diesem Programm installierte Fassung gleicher "
                          "Kennung weicht davon ab.\n\n")
                           .arg(name, revisionen)
                     : tr("Die Veranstaltung wurde nach „%1“ in einem anderen Stand bearbeitet; dieser Stand ist in der "
                          "Datei gespeichert. Die installierte Fassung gleicher Kennung weicht davon ab.\n\n")
                           .arg(name))
                + ajsHinweis
                + tr("Beim gespeicherten Stand bleiben? (Nein: auf die installierte Fassung wechseln.)")
                + (begonnen ? warnungGewertet : QString());
            const bool bleiben = m_regelwerkFrage ? m_regelwerkFrage(tr("Regelwerksstand"), text)
                                                  : Systemmeldung::question(this, tr("Regelwerksstand"), text) == QMessageBox::Yes;
            hinweise << text;
            vermerkeEntscheidung(bleiben, mitRevisionen(QSATZ(" (gespeichert: Revision %1, installiert: Revision %2)")));
            if (!bleiben)
                wechseln();
        } else if (!a.einbettungFehler.empty()) {
            // Eingebetteter Stand liegt vor, ist aber nicht lesbar (z. B. von einem neueren
            // Programmstand): nicht still verwerfen, sondern fragen. Ohne Wechsel bleibt er
            // unverändert in der Datei (fassungInsJson); gerechnet wird in dieser Sitzung
            // nach der installierten Fassung gleicher Kennung (regelnDerVeranstaltung).
            const QString text =
                tr("Die Veranstaltung wurde nach „%1“ in einem anderen Stand bearbeitet, den dieses Programm nicht "
                   "lesen kann:\n%2\n\n")
                    .arg(name, QString::fromStdString(a.einbettungFehler))
                + tr("Den gespeicherten Stand in der Datei behalten? Ja: Er bleibt unverändert in der Datei; gerechnet "
                     "wird trotzdem nach der installierten Fassung, beim nächsten Öffnen wird wieder gefragt. Nein: auf "
                     "die installierte Fassung wechseln; sie ersetzt beim nächsten Speichern den gespeicherten Stand.")
                + (begonnen ? warnungGewertet : QString());
            // Ja = behalten, wie bei der Rückfrage zum gespeicherten Stand oben.
            const bool behalten = m_regelwerkFrage ? m_regelwerkFrage(tr("Regelwerksstand"), text)
                                                   : Systemmeldung::question(this, tr("Regelwerksstand"), text) == QMessageBox::Yes;
            hinweise << text;
            vermerkeEntscheidung(behalten, QSATZ(" (gespeicherter Stand nicht lesbar; gerechnet wird nach der installierten Fassung)"));
            if (!behalten)
                wechseln();
        } else {
            // Altdatei ohne eingebetteten Inhalt (bis 2026-12-20 bei mitgelieferten Fassungen):
            // wie bisher gilt die installierte Fassung, aber sichtbar statt nur in der Statuszeile.
            QString text = tr("Die Veranstaltung wurde nach „%1“ in einem anderen Stand bearbeitet, der nicht mehr "
                              "vorliegt (die Datei enthält nur seine Prüfsumme). Es gilt die installierte Fassung; beim "
                              "nächsten Speichern wird sie in die Datei übernommen.")
                               .arg(name);
            if (begonnen)
                text += warnungGewertet;
            melde(text, begonnen);
            wechseln(); // Inhalt fehlt ohnehin
        }
    }
    // Auffälligkeiten des Laders, die pruefeRegelstand nicht zeigt: abgelehnte Einbettung
    // ohne installierte Fassung gleicher Kennung, ersetzte Prüfsumme, nicht belegtes
    // Kennzeichen „mitgeliefert“.
    for (const Verband verband : verbaendeDerVeranstaltung(v)) {
        const Fassungsfelder &feld = fassungsfelder(verband);
        const QString name = QString::fromStdString(fassungsName(verband, fassungDerVeranstaltung(v, verband)));
        const std::string &fehler = v.regelwerk.*feld.einbettungFehler;
        const std::string &hinweis = v.regelwerk.*feld.einbettungHinweis;
        if (!fehler.empty() && !behandelt.contains(verband))
            melde(tr("Der in der Datei gespeicherte Stand von „%1“ kann nicht gelesen werden:\n%2\n\nEr bleibt "
                     "unverändert in der Datei. Ohne geladenes Regelwerk rechnet das Programm für die betroffenen "
                     "Turniere nicht weiter.")
                      .arg(name, kernText(fehler)),
                  true);
        if (!hinweis.empty()) {
            melde(tr("„%1“: %2").arg(name, kernText(hinweis)), false);
            gewechselt = true; // berichtigte Prüfsumme bzw. Kennzeichen beim nächsten Speichern übernehmen
        }
    }
    // Abgeschlossene Turniere aus einem Programmstand, der nicht Angetretene noch mitzählte.
    QStringList anders;
    for (const auto &[id, nummern] : andersGezaehlte(v)) {
        const auto t = std::find_if(v.turniere.begin(), v.turniere.end(), [id](const Turnier &x) { return x.id == id; });
        QStringList l;
        for (int nr : nummern)
            l << QString::number(nr);
        anders << tr("%1: Nr. %2").arg(QString::fromStdString(t->titel), l.join(QStringLiteral(", ")));
    }
    if (!anders.isEmpty()) {
        melde(tr("Wer nicht angetreten ist, zählt nicht mehr zum Starterfeld. In diesen abgeschlossenen Turnieren hat sich dadurch die Zahl "
                 "der geschlagenen Paare geändert, die Plätze der übrigen nicht:\n• %1\n\nWurde das Ergebnis schon gemeldet oder ausgedruckt, "
                 "bitte vergleichen, bevor es noch einmal hinausgeht.")
                  .arg(anders.join(QStringLiteral("\n• "))),
              false);
        gewechselt = true; // beim Speichern als gesehen vermerkt
    }
    v.alteZaehlung = false;
    m_regelwerkHinweis = hinweise.join(QStringLiteral("\n\n"));
    if (!m_regelwerkHinweis.isEmpty())
        statusBar()->showMessage(hinweise.constLast().section(u'\n', 0, 0), 15000);
    return gewechselt;
}

bool Hauptfenster::oeffneVeranstaltungsdatei(const QString &pfad, QString *meldung)
{
    const bool ausAuswahl = zeigtAuswahl();
    if (ausAuswahl) {
        m_auswahl->beginneFortschritt(2);
        m_auswahl->naechsterSchritt(tr("Lese die Veranstaltung …"));
    }
    const auto ende = qScopeGuard([this] { m_auswahl->beendeFortschritt(); });
    // Vor dem Lesen: Dieselbe Datei erneut öffnen darf keine eben gemachte Eingabe zurückdrehen.
    const bool dieselbe = m_sperre && !m_pfad.isEmpty() && m_sperre->gehoertZu(pfad);
    if (dieselbe)
        automatischSpeichern();
    std::unique_ptr<Dateisperre> sperre;
    if (!dieselbe && !sperreDatei(pfad, sperre, meldung))
        return false;
    const Dateistand stand = dateistand(pfad);
    Veranstaltung v;
    QString grund;
    const bool gelesen = lade(pfad, v, &grund);
    Flugschreiber::vermerke(QStringLiteral("Veranstaltung öffnen: %1, %2").arg(pfad, gelesen ? QStringLiteral("gelesen") : QStringLiteral("FEHLER ") + grund));
    if (!gelesen) {
        if (meldung)
            *meldung = grund;
        return false;
    }
    if (ausAuswahl)
        m_auswahl->naechsterSchritt(tr("Baue die Seiten der Veranstaltung auf …"));
    if (!zeigtAuswahl() && !verlasseVeranstaltung()) {
        if (meldung)
            *meldung = tr("Abgebrochen.");
        return false;
    }
    if (!dieselbe) {
        loeseDatei();
        m_sperre = std::move(sperre);
    }
    m_pfad = QFileInfo(pfad).absoluteFilePath();
    m_dateistand = stand;
    m_fremdGemeldet = false;
    if (m_fremdBox)
        m_fremdBox->close();
    m_geaendert = false;
    const bool regelwerkGewechselt = pruefeRegelwerksstand(v);
    setzeVeranstaltung(v);
    m_geaendert = regelwerkGewechselt;
    m_speicherStatus->setObjectName(QString());
    m_speicherStatus->setText(tr("Geöffnet"));
    setzeTextrolle(m_speicherStatus, Farbrolle::Keine);
    m_speicherStatus->setToolTip(QDir::toNativeSeparators(m_pfad));
    m_speicherFehlerGemeldet = false;
    aktualisiereTitel();
    emit standErsetzt();
    // Erst nach dem Aufbau, sonst stünde die Rückfrage vor einem halb fertigen Fenster.
    if (esvMeldestandFehlt(m_veranstaltung, QDate::currentDate()))
        QTimer::singleShot(0, this, &Hauptfenster::pruefeEsvMeldestand);
    return true;
}

void Hauptfenster::pruefeEsvMeldestand()
{
    if (zeigtAuswahl() || m_nurAnsicht || !esvMeldestandFehlt(m_veranstaltung, QDate::currentDate()))
        return;
    if (Systemmeldung::warning(this, tr("Finaler Meldestand fehlt"),
                               tr("Die Startliste dieser Veranstaltung ist nicht der finale Meldestand der ESV (Stand: %1). Die ESV gibt ihn am Tag "
                                  "vor der Veranstaltung frei; er muss vor dem ersten Turnier geladen werden.\n\nJetzt laden?")
                                   .arg(esvMeldestandText(m_veranstaltung.esv.status)),
                               QMessageBox::Yes | QMessageBox::No, QMessageBox::Yes)
        == QMessageBox::Yes)
        esvStartlisteAktualisieren();
}

void Hauptfenster::esvAusfaelleMelden()
{
    if (zeigtAuswahl() || m_nurAnsicht)
        return;
    EsvAusfallDialog d(m_veranstaltung, this);
    d.exec();
    if (d.geaendert())
        bearbeitet();
}

void Hauptfenster::esvStartlisteAktualisieren()
{
    if (zeigtAuswahl() || m_nurAnsicht)
        return;
    if (const QString grund = esvAbgleichGrund(m_veranstaltung); !grund.isEmpty()) {
        Systemmeldung::information(this, tr("Startliste nicht aktualisierbar"), grund);
        return;
    }
    if (esvAdresse().isEmpty() || !ladeEsvZugang(true).vollstaendig()) {
        if (ZugangsDialog(ZugangsDialog::Reiter::Esv, this).exec() != QDialog::Accepted || esvAdresse().isEmpty()
            || !ladeEsvZugang(false).vollstaendig())
            return;
    }
    EsvStartlisteDialog dialog(m_veranstaltung, this);
    if (dialog.exec() != QDialog::Accepted)
        return;
    // Starterliste und Meldungen gehören der ganzen Veranstaltung: im Netz nur mit Sperre.
    if (const QString grund = turnierlisteHalten(); !grund.isEmpty()) {
        Systemmeldung::warning(this, tr("Übernahme nicht möglich"), grund);
        return;
    }
    const auto loslassen = qScopeGuard([this] { turnierlisteLoslassen(); });
    const EsvAbgleichbericht b = aktualisiereAusEsv(m_veranstaltung, dialog.daten()); // in den Stand von jetzt
    if (!b.fehler.isEmpty()) {
        Systemmeldung::warning(this, tr("Übernahme nicht möglich"), b.fehler);
        return;
    }
    m_kontext.struktur(gewaehltesTurnier());
    statusBar()->showMessage(tr("Startliste der ESV übernommen, Meldestand %1. ").arg(esvMeldestandText(m_veranstaltung.esv.status)) + esvAbgleichText(b), 15000);
}

Pruefungsfenster *Hauptfenster::zeigePruefung()
{
    if (zeigtAuswahl())
        return nullptr;
    if (!m_pruefung) {
        m_pruefung = new Pruefungsfenster(m_veranstaltung, this);
        connect(m_pruefung, &Pruefungsfenster::sprung, this, &Hauptfenster::zeigeBefund);
    }
    m_pruefung->pruefe();
    m_pruefung->show();
    m_pruefung->raise();
    m_pruefung->activateWindow();
    return m_pruefung;
}

void Hauptfenster::zeigeBefund(const Veranstaltungsbefund &b)
{
    const auto &ts = m_veranstaltung.turniere;
    const auto t = std::ranges::find(ts, b.turnierId, &Turnier::id);
    const int i = t == ts.end() ? -1 : static_cast<int>(t - ts.begin());
    if (b.turnierId != 0 && i < 0)
        return; // inzwischen gelöscht
    switch (b.stelle) {
    case Pruefstelle::Veranstaltung: zeigeSeite(Seitenart::Veranstaltung); break;
    case Pruefstelle::Turnierdaten:
        zeigeSeite(Seitenart::Turnier, i);
        m_turnierSeite->zeigeTurnierdaten();
        break;
    case Pruefstelle::Wertungsrichter:
        zeigeSeite(Seitenart::Turnier, i);
        m_turnierSeite->zeigeWertungsrichter();
        break;
    case Pruefstelle::Turnierleitung:
        zeigeSeite(Seitenart::Turnier, i);
        m_turnierSeite->zeigeTurnierleitung();
        break;
    case Pruefstelle::Startgeld:
        zeigeSeite(Seitenart::Turnier, i);
        m_turnierSeite->zeigeStartgeld();
        break;
    case Pruefstelle::Startliste: zeigeSeite(Seitenart::Startliste, i); return; // eigenes Fenster
    case Pruefstelle::Turnierfenster:
        if (TurnierFenster *f = oeffneTurnierfenster(i))
            f->waehleReiter(0);
        return;
    case Pruefstelle::Starter:
        zeigeSeite(Seitenart::Starter);
        m_starter->waehleStarter(b.id);
        break;
    case Pruefstelle::Zeitplan:
        zeigeSeite(Seitenart::Zeitplan);
        if (b.id)
            m_zeitplan->zeigePosition(b.id);
        break;
    case Pruefstelle::Personalplanung: zeigeSeite(Seitenart::Personalplan); break;
    }
    holeNachVorn(this);
}

void Hauptfenster::zeigeLigatabelle()
{
    if (auto *offen = findChild<LigaFenster *>()) {
        holeNachVorn(offen);
        return;
    }
    auto *f = new LigaFenster(m_pfad.isEmpty() ? veranstaltungsordner() : ordner::ordnerVon(m_pfad), this);
    machFrei(f);
    f->setAttribute(Qt::WA_DeleteOnClose);
    holeNachVorn(f);
}

void Hauptfenster::zeigeSerienwertung()
{
    if (auto *offen = findChild<SerienFenster *>()) {
        holeNachVorn(offen);
        return;
    }
    auto *f = new SerienFenster(m_pfad.isEmpty() ? veranstaltungsordner() : ordner::ordnerVon(m_pfad), this);
    machFrei(f);
    f->setAttribute(Qt::WA_DeleteOnClose);
    holeNachVorn(f);
}

void Hauptfenster::oeffne()
{
    const QString start = m_pfad.isEmpty() ? veranstaltungsordner() : ordner::ordnerVon(m_pfad);
    const QString pfad = QFileDialog::getOpenFileName(this, tr("Veranstaltung öffnen"), start,
                                                      tr("Tanzturnier (*.json);;Alle Dateien (*)"));
    if (pfad.isEmpty())
        return;
    QString meldung;
    if (!oeffneVeranstaltungsdatei(pfad, &meldung))
        fehler(tr("Öffnen fehlgeschlagen"), meldung);
}

bool Hauptfenster::speichern()
{
    if (zeigtAuswahl())
        return false;
    if (m_pfad.isEmpty())
        return speichernUnter();
    m_fremdGemeldet = !m_fremdBox.isNull(); // ausdrücklich gespeichert: die Frage noch einmal stellen
    QString meldung;
    if (!speichereJetzt(&meldung))
        return false;
    statusBar()->showMessage(tr("Gespeichert: %1").arg(QDir::toNativeSeparators(m_pfad)), 4000);
    return true;
}

bool Hauptfenster::speichernUnter()
{
    if (zeigtAuswahl())
        return false;
    // Der Dialog zeigt den Ordner aller Veranstaltungen; den eigenen Unterordner legt das Programm an.
    const QString vorschlag = m_pfad.isEmpty()
                                  ? ordner::freierPfad(veranstaltungsordner(), QString::fromStdString(m_veranstaltung.titel),
                                                       QString::fromStdString(m_veranstaltung.datumVon))
                                  : m_pfad;
    const QString start = QDir(ordner::ordnerVon(vorschlag)).filePath(QFileInfo(vorschlag).fileName());
    QString pfad = QFileDialog::getSaveFileName(this, tr("Veranstaltung speichern"), start,
                                                tr("Tanzturnier (*.json)"));
    if (pfad.isEmpty())
        return false;
    if (QFileInfo(pfad).suffix().isEmpty())
        pfad += QStringLiteral(".json");
    if (const QFileInfo ziel(pfad); !ziel.exists() && ziel.absoluteDir() == QDir(veranstaltungsordner())) {
        pfad = ordner::freierPfadFuer(ziel.absolutePath(), ziel.completeBaseName());
        QDir().mkpath(QFileInfo(pfad).absolutePath()); // scheitert es, meldet das Speichern den Fehler
    }
    std::unique_ptr<Dateisperre> sperre;
    if (m_sperre && m_sperre->gehoertZu(pfad)) { // dieselbe Datei: einen fremden Stand darin vorher sichern
        if (vergleicheDatei(m_dateistand, m_pfad) == Dateivergleich::Fremd && !ueberschreibeFremdes())
            return false;
        sperre = std::move(m_sperre);
    } else if (QString belegt; !sperreDatei(pfad, sperre, &belegt)) {
        fehler(tr("Speichern fehlgeschlagen"), belegt);
        return false;
    }
    // Anstehendes gehört noch der bisherigen Veranstaltung; die Kopie schreibt nicht mehr in deren Ordner.
    bool warFeed = false;
    for (FeedAusgabe *f : {m_feed, m_feedRegie}) {
        f->schliesseAb();
        const FeedEinstellung e = ladeFeedEinstellung(m_veranstaltung, f == m_feed ? FeedZugang::Oeffentlich : FeedZugang::Regie);
        warFeed |= e.an || e.senden;
    }
    loeseDatei();
    m_sperre = std::move(sperre);
    m_pfad = pfad;
    // Mehrplatz: „Speichern unter“ ist eine neue Veranstaltung mit neuer Kennung
    // (Konzept mehrplatz.md 3.3); eine Kopie im Dateisystem behält sie.
    const std::string alteKennung = m_veranstaltung.kennung;
    m_veranstaltung.kennung = ordner::neueVeranstaltungskennung().toStdString();
    m_veranstaltung.netz = {};
    if (m_assistent)
        m_assistent->veranstaltungUmgezogen();
    const bool warLive = uebernimmExportEinstellungen(alteKennung, m_veranstaltung.kennung);
    const bool ok = speichern();
    zeigeWebStand();
    QStringList hinweise;
    if (warLive)
        hinweise << tr("Gespeichert. Die Webseiten werden aus dieser Kopie nicht automatisch aktualisiert; "
                       "bei Bedarf unter „Ergebnisse als Webseiten exportieren …“ einschalten.");
    if (warFeed)
        hinweise << tr("Diese Kopie schreibt und sendet keine Ergebnisdaten für Grafik und Medien; bei Bedarf dort neu einschalten.");
    if (ok && !hinweise.isEmpty())
        statusBar()->showMessage(hinweise.join(u' '), 15000);
    return ok;
}

// ---------------------------------------------------------------------------
// Druck
// ---------------------------------------------------------------------------

void Hauptfenster::oeffneHtmlExport(int turnier)
{
    // Kein gleichzeitiges Schreiben in denselben Ordner: weitere Auslöser bis zum
    // Schließen des Dialogs vormerken, laufenden Export (ggf. Hochladen) bedienbar abwarten.
    m_liveExport->pausiere(true);
    m_liveExport->warteBedienbar(this);
    zeigeHtmlExport(m_veranstaltung, turnier, QApplication::activeWindow() ? QApplication::activeWindow() : this);
    if (const auto e = ladeExportEinstellungen(m_veranstaltung); !e || !e->live)
        m_liveExport->verwirf();
    m_liveExport->pausiere(false);
    m_liveExport->aktualisiere(true); // eben eingeschaltet oder Einstellungen geändert
    zeigeWebStand();
}

void Hauptfenster::oeffneEsvDatei(int turnier, bool ausfall)
{
    if (m_nurAnsicht) { // die Merker (Endzeit, erstellt) kämen sonst nicht beim Hauptrechner an
        Systemmeldung::information(this, tr("ESV-Datei"), tr("Dateien für die ESV erstellt der Hauptrechner. Öffnen Sie das Turnier dort, sobald es hier abgeschlossen und das Turnierfenster geschlossen ist."));
        return;
    }
    // Korrektur-Knöpfe im ESV-Dialog führen zur Stelle, an der nachgetragen wird.
    auto korrigieren = [this, turnier](EsvDialog::Korrektur k) {
        using K = EsvDialog::Korrektur;
        if (k == K::Keine)
            return;
        if (k == K::Wertungsrichter)
            zeigeSeite(Seitenart::Wertungsrichter);
        else if (k == K::Offizielle)
            zeigeSeite(Seitenart::Offizielle);
        else if (k == K::Starter)
            zeigeSeite(Seitenart::Starter);
        else
            zeigeSeite(Seitenart::Turnier, turnier);
        holeNachVorn(this);
    };
    // Mit feststehendem Ergebnis im Schritt Turnierende ist die Datei das Endergebnis und
    // braucht eine Endzeit; ohne Speichern oder Senden bleibt sie offen.
    const auto zuId = [this](int id) -> Turnier * {
        const auto it = std::find_if(m_veranstaltung.turniere.begin(), m_veranstaltung.turniere.end(),
                                     [id](const Turnier &x) { return x.id == id; });
        return it == m_veranstaltung.turniere.end() ? nullptr : &*it;
    };
    Turnier *t = turnier >= 0 && turnier < static_cast<int>(m_veranstaltung.turniere.size())
                     ? &m_veranstaltung.turniere[static_cast<std::size_t>(turnier)] : nullptr;
    const bool ausgefallen = t && t->ablauf.zustand == Ablaufzustand::Ausgefallen; // auch neben einem gewerteten führenden Turnier
    if (t && !ausfall) // den Ausfall meldet jedes Turnier für sich
        if (const Turnier *f = fuehrendesTurnier(m_veranstaltung, *t))
            t = zuId(f->id);
    const bool endergebnis = t && !ausfall && !ausgefallen && endergebnisFuerUnterlagen(*t);
    const int endeId = endergebnis && t->ablauf.ende.empty() && t->ablauf.zustand == Ablaufzustand::Laeuft ? t->id : 0;
    if (endeId)
        t->ablauf.ende = QDateTime::currentDateTime().toString(Qt::ISODate).toStdString();
    bool angenommen = false;
    const bool abgegeben = // gespeichert oder gesendet
        zeigeEsvDatei(m_veranstaltung, turnier, ausfall ? EsvDialog::Art::Ausfall : EsvDialog::Art::Ergebnis,
                      QApplication::activeWindow() ? QApplication::activeWindow() : this, korrigieren, &angenommen);
    zeigeLizenzhinweis(); // im Dialog kann eine Lizenz eingetragen worden sein
    if (Turnier *x = endeId && !abgegeben ? zuId(endeId) : nullptr;
        x && x->ablauf.zustand == Ablaufzustand::Laeuft)
        x->ablauf.ende.clear();
    if (Turnier *x = abgegeben && ausfall && t ? zuId(t->id) : nullptr; x && x->ablauf.zustand == Ablaufzustand::Ausgefallen) {
        x->ablauf.esvErstellt = true; // Ausfall gemeldet
        bearbeitet();
    }
    if (Turnier *x = abgegeben && endergebnis && t ? zuId(t->id) : nullptr) {
        x->ablauf.esvStichrunden = ausgewerteteStichrunden(*x, regelnDesTurniers(m_veranstaltung, *x));
        bearbeitet();
    }
    // Ob die ESV den zuletzt abgegebenen Stand angenommen hat; eine nur gespeicherte Datei gilt nicht als angenommen.
    if (abgegeben && endergebnis && turnier >= 0 && turnier < static_cast<int>(m_veranstaltung.turniere.size())) {
        bool &merker = m_veranstaltung.turniere[static_cast<std::size_t>(turnier)].ablauf.esvAngenommen;
        if (merker != angenommen) {
            merker = angenommen;
            bearbeitet();
        }
    }
    // Merker für die Abschlussliste: Ergebnisdatei liegt bereit (Upload und Signatur in der ESV).
    // Ein Zwischenstand erledigt den Punkt nicht.
    if (abgegeben && endergebnis && turnier >= 0 && turnier < static_cast<int>(m_veranstaltung.turniere.size())
        && !m_veranstaltung.turniere[static_cast<std::size_t>(turnier)].ablauf.esvErstellt) {
        m_veranstaltung.turniere[static_cast<std::size_t>(turnier)].ablauf.esvErstellt = true;
        bearbeitet();
        zeigeLizenzhinweis();
        // Am selben Tag Ausgefallenes nicht vergessen (docs/anforderungen-dtv.md 1.8)
        const std::string tag = m_veranstaltung.turniere[static_cast<std::size_t>(turnier)].datum;
        if (const auto offen = ungemeldeteAusfaelle(m_veranstaltung, tag); !offen.empty() && esvTestsperre(m_veranstaltung).isEmpty()
            && Systemmeldung::question(this, tr("Ausgefallene Turniere"),
                                       tr("%n ausgefallene(s) Turnier(e) dieses Tages sind der ESV noch nicht gemeldet. Jetzt melden?", nullptr,
                                          static_cast<int>(offen.size())))
                   == QMessageBox::Yes)
            esvAusfaelleMelden();
    }
}

bool Hauptfenster::tafTurnierGewaehlt(int index)
{
    if (verbandDesTurniers(m_veranstaltung.turniere[static_cast<std::size_t>(index)]) != Verband::TAF)
        return false;
    Systemmeldung::information(this, tr("TAF-Turnier"), tr("Mit der WDSF werden für TAF-Turniere keine Daten ausgetauscht."));
    return true;
}

void Hauptfenster::wdsfUebernehmen(bool nurOffizielle)
{
    if (zeigtAuswahl() || m_nurAnsicht)
        return;
    const int index = gewaehltesTurnier();
    if (index < 0 || index >= static_cast<int>(m_veranstaltung.turniere.size())) {
        Systemmeldung::information(this, tr("Kein Turnier gewählt"),
                                   tr("Bitte zuerst links das Turnier wählen, in das die Daten der WDSF übernommen werden sollen."));
        return;
    }
    if (tafTurnierGewaehlt(index))
        return;
    const int turnierId = m_veranstaltung.turniere[index].id;
    QString token = ladeWdsfToken(true);
    if (token.isEmpty()) {
        if (ZugangsDialog(ZugangsDialog::Reiter::Wdsf, this).exec() != QDialog::Accepted)
            return;
        token = ladeWdsfToken(false);
        if (token.isEmpty())
            return;
    }
    WdsfTurnierDialog dialog(token, m_veranstaltung, turnierId, this, nurOffizielle);
    if (dialog.exec() != QDialog::Accepted)
        return;
    // Starter- und Wertungsrichterliste gehören der ganzen Veranstaltung: im Netz nur mit Sperre.
    if (const QString grund = turnierlisteHalten(); !grund.isEmpty()) {
        Systemmeldung::warning(this, tr("Übernahme nicht möglich"), grund);
        return;
    }
    const auto loslassen = qScopeGuard([this] { turnierlisteLoslassen(); });
    // In den Stand von jetzt, nicht in den beim Öffnen des Dialogs; das Turnier über seine ID.
    int ziel = -1;
    for (size_t i = 0; i < m_veranstaltung.turniere.size(); ++i)
        if (m_veranstaltung.turniere[i].id == turnierId)
            ziel = static_cast<int>(i);
    if (ziel < 0)
        return;
    Turnier &turnier = m_veranstaltung.turniere[static_cast<size_t>(ziel)];
    const WdsfUebernahme was = dialog.auswahl();
    // Runden fallen weg: vorher sichern, wie beim Ersetzen von Runden im Ablauf (R13).
    if (was.rundenErsetzen && !turnier.runden.empty() && m_kontext.kannSichern && m_kontext.kannSichern()) {
        QString fehler;
        if (!m_kontext.sichereVorErsetzen(&fehler)
            && Systemmeldung::question(this, tr("Sicherung fehlgeschlagen"),
                                       tr("Vor dem Ersetzen der Runden ließ sich keine Sicherung anlegen (%1). Trotzdem übernehmen?").arg(fehler))
                   != QMessageBox::Yes)
            return;
    }
    WdsfImportbericht b;
    uebernimmWdsf(m_veranstaltung, turnier, dialog.daten(), was, b, [&dialog](const QString &land) { return dialog.kuerzel(land); },
                  QDateTime::currentDateTime().toString(Qt::ISODate).toStdString());
    m_kontext.struktur(ziel);
    zeigeWdsfBericht(this, tr("Aus der WDSF-Datenbank übernommen"), wdsfUebernahmeText(b, was, false), b.hinweise);
}

void Hauptfenster::wdsfLizenzen()
{
    if (zeigtAuswahl() || m_nurAnsicht)
        return;
    // Ohne Token geht der Dialog trotzdem auf: Prüfung und Suche laufen gegen den Bestand auf dem Rechner.
    WdsfLizenzDialog dialog(ladeWdsfToken(false), m_veranstaltung, this);
    if (dialog.exec() != QDialog::Accepted)
        return;
    if (const QString grund = turnierlisteHalten(); !grund.isEmpty()) {
        Systemmeldung::warning(this, tr("Übernahme nicht möglich"), grund);
        return;
    }
    const auto loslassen = qScopeGuard([this] { turnierlisteLoslassen(); });
    const int geaendert = ergaenzeWdsfKennungen(m_veranstaltung, dialog.pruefung());
    if (geaendert > 0)
        m_kontext.struktur(gewaehltesTurnier());
    statusBar()->showMessage(tr("MIN und Paarkennungen aus dem WDSF-Bestand bei %1 Startern eingetragen.").arg(geaendert), 10000);
}

void Hauptfenster::wdsfOffizielleHochladen()
{
    if (zeigtAuswahl() || m_nurAnsicht)
        return;
    const int index = gewaehltesTurnier();
    if (index < 0 || index >= static_cast<int>(m_veranstaltung.turniere.size())) {
        Systemmeldung::information(this, tr("Kein Turnier gewählt"), tr("Bitte zuerst links das Turnier wählen, dessen Offizielle zur WDSF sollen."));
        return;
    }
    if (tafTurnierGewaehlt(index))
        return;
    const int turnierId = m_veranstaltung.turniere[static_cast<std::size_t>(index)].id;
    QString token = ladeWdsfToken(true);
    if (token.isEmpty()) {
        if (ZugangsDialog(ZugangsDialog::Reiter::Wdsf, this).exec() != QDialog::Accepted)
            return;
        token = ladeWdsfToken(false);
        if (token.isEmpty())
            return;
    }
    WdsfOffizielleHochladenDialog dialog(token, m_veranstaltung, turnierId, this);
    dialog.exec();
    if (dialog.kennungen().empty()) // nichts gesendet
        return;
    // Gesendet ist gesendet: Ohne Sperre fehlen nur die Kennungen, ein Abruf holt sie nach.
    if (const QString grund = turnierlisteHalten(); !grund.isEmpty()) {
        Systemmeldung::warning(this, tr("Kennungen nicht gespeichert"),
                               grund + QStringLiteral("\n\n")
                                   + tr("Die Offiziellen stehen bei der WDSF. Bitte später „WDSF: Offizielle herunterladen …“ ausführen, bevor Ergebnisse hochgeladen werden."));
        return;
    }
    const auto loslassen = qScopeGuard([this] { turnierlisteLoslassen(); });
    for (Turnier &t : m_veranstaltung.turniere)
        if (t.id == turnierId)
            uebernimmWdsfKennungen(t, dialog.wettbewerb(), dialog.kennungen());
    m_kontext.geaendert();
}

void Hauptfenster::wdsfHochladen()
{
    if (zeigtAuswahl() || m_nurAnsicht)
        return;
    const int index = gewaehltesTurnier();
    if (index < 0 || index >= static_cast<int>(m_veranstaltung.turniere.size())) {
        Systemmeldung::information(this, tr("Kein Turnier gewählt"), tr("Bitte zuerst links das Turnier wählen, dessen Ergebnisse zur WDSF sollen."));
        return;
    }
    if (tafTurnierGewaehlt(index))
        return;
    QString token = ladeWdsfToken(true);
    if (token.isEmpty()) {
        if (ZugangsDialog(ZugangsDialog::Reiter::Wdsf, this).exec() != QDialog::Accepted)
            return;
        token = ladeWdsfToken(false);
        if (token.isEmpty())
            return;
    }
    const int id = m_veranstaltung.turniere[static_cast<std::size_t>(index)].id;
    WdsfHochladenDialog d(token, m_veranstaltung, index, this);
    d.exec();
    // Gesendet oder begonnen: für die Abschlussliste merken, ob alles angekommen ist.
    const auto t = std::ranges::find(m_veranstaltung.turniere, id, &Turnier::id);
    if (d.versucht() && t != m_veranstaltung.turniere.end()) {
        merkeWdsfUpload(*t, d.vollstaendig());
        bearbeitet();
    }
}

bool Hauptfenster::nimmFehlendesPaarAuf(int turnierId, int ri, int nr, const QString &wer)
{
    const auto t = std::ranges::find(m_veranstaltung.turniere, turnierId, &Turnier::id);
    if (t == m_veranstaltung.turniere.end())
        return false;
    if (const std::string grund = paarFehltHindernis(*t, ri, nr); !grund.empty()) {
        Systemmeldung::information(this, tr("Paar fehlt auf dem Bogen"), kernText(grund));
        return false;
    }
    auto &digi = m_server.digi();
    // Schon abgesendete Bögen gehen zurück an die Geräte: Das Paar ist dort noch nicht gewertet.
    for (int id : effektiveWertungsrichter(*t, t->runden[static_cast<std::size_t>(ri)]))
        digi.entsperreBogen(turnierId, ri, id, tr("Nr. %1 fehlte auf dem Bogen").arg(nr), wer);
    if (!tz::nimmFehlendesPaarAuf(*t, ri, nr))
        return false;
    unterlagenVeraltet(*t);
    vermerke(*t, QDateTime::currentDateTime().toString(Qt::ISODate).toStdString(), "Paar",
             satz("%1: Nr. %2 fehlte auf den Bögen und wurde aufgenommen (Meldung von %3).", rundenName(*t, ri), nr, wer.toStdString()));
    bearbeitet();
    digi.setzeVeranstaltung(m_veranstaltung);
    QString fehler;
    if (digi.gibFrei(turnierId, ri, &fehler).isEmpty())
        Systemmeldung::warning(this, tr("Paar fehlt auf dem Bogen"), fehler);
    m_abgleichQuellen.clear();
    navigationGewaehlt();
    return true;
}

void Hauptfenster::esvRangliste()
{
    if (zeigtAuswahl() || m_nurAnsicht)
        return;
    const int index = gewaehltesTurnier();
    if (index < 0 || index >= static_cast<int>(m_veranstaltung.turniere.size())) {
        Systemmeldung::information(this, tr("Kein Turnier gewählt"), tr("Bitte zuerst links das Turnier wählen, zu dem die Rangliste geholt werden soll."));
        return;
    }
    const int turnierId = m_veranstaltung.turniere[static_cast<size_t>(index)].id;
    EsvRanglisteDialog dialog(m_veranstaltung, turnierId, this);
    if (dialog.exec() != QDialog::Accepted)
        return;
    if (const QString grund = turnierlisteHalten(); !grund.isEmpty()) {
        Systemmeldung::warning(this, tr("Übernahme nicht möglich"), grund);
        return;
    }
    const auto loslassen = qScopeGuard([this] { turnierlisteLoslassen(); });
    for (size_t i = 0; i < m_veranstaltung.turniere.size(); ++i) {
        Turnier &t = m_veranstaltung.turniere[i];
        if (t.id != turnierId)
            continue;
        const int geaendert = uebernimmEsvSterne(t, dialog.sterne(), dialog.rangliste(), QDateTime::currentDateTime().toString(Qt::ISODate).toStdString());
        m_kontext.struktur(static_cast<int>(i));
        statusBar()->showMessage(tr("Sterne nach der DTV-Rangliste übernommen (%1 geändert).").arg(geaendert), 10000);
        return;
    }
}

void Hauptfenster::wdsfRangliste()
{
    if (zeigtAuswahl() || m_nurAnsicht)
        return;
    const int index = gewaehltesTurnier();
    if (index < 0 || index >= static_cast<int>(m_veranstaltung.turniere.size())) {
        Systemmeldung::information(this, tr("Kein Turnier gewählt"), tr("Bitte zuerst links das Turnier wählen, zu dem die Weltrangliste geholt werden soll."));
        return;
    }
    const int turnierId = m_veranstaltung.turniere[static_cast<size_t>(index)].id;
    QString token = ladeWdsfToken(true);
    if (token.isEmpty()) {
        if (ZugangsDialog(ZugangsDialog::Reiter::Wdsf, this).exec() != QDialog::Accepted)
            return;
        token = ladeWdsfToken(false);
        if (token.isEmpty())
            return;
    }
    WdsfRanglisteDialog dialog(token, m_veranstaltung, turnierId, this);
    if (dialog.exec() != QDialog::Accepted)
        return;
    if (const QString grund = turnierlisteHalten(); !grund.isEmpty()) {
        Systemmeldung::warning(this, tr("Übernahme nicht möglich"), grund);
        return;
    }
    const auto loslassen = qScopeGuard([this] { turnierlisteLoslassen(); });
    for (size_t i = 0; i < m_veranstaltung.turniere.size(); ++i) {
        Turnier &t = m_veranstaltung.turniere[i];
        if (t.id != turnierId)
            continue;
        const int geaendert = uebernimmSternpaare(t, dialog.vorschlag(), dialog.gesetzt(), dialog.stand());
        int freilose = 0, plaetze = 0;
        for (const Meldung &m : t.meldungen) {
            freilose += m.gesetztFuerRunde >= 2;
            plaetze += m.weltranglistenplatz > 0;
        }
        m_kontext.struktur(static_cast<int>(i));
        statusBar()->showMessage(tr("Weltrangliste übernommen: %1 Paare mit Platz, %2 Freilose (%3 geändert).").arg(plaetze).arg(freilose).arg(geaendert),
                                 10000);
        return;
    }
}

void Hauptfenster::zeigeWdsfKnopf()
{
    if (m_wdsfKnopf)
        m_wdsfKnopf->setVisible(!zeigtAuswahl() && !m_nurAnsicht && !WdsfAktualisierenDialog::wdsfTurniere(m_veranstaltung).empty());
}

void Hauptfenster::zeigeLizenzhinweis()
{
    if (m_lizenzKnopf)
        m_lizenzKnopf->setVisible(!zeigtAuswahl() && !m_nurAnsicht && esvVersandlizenzFehlt(m_veranstaltung));
}

void Hauptfenster::zeigeLizenz()
{
    LizenzDialog d(this);
    alsSheet(&d);
    d.exec();
    zeigeLizenzhinweis();
}

void Hauptfenster::wdsfAktualisieren()
{
    if (zeigtAuswahl() || m_nurAnsicht)
        return;
    if (WdsfAktualisierenDialog::wdsfTurniere(m_veranstaltung).empty()) {
        Systemmeldung::information(this, tr("Kein WDSF-Turnier"),
                                   tr("Kein Turnier dieser Veranstaltung trägt eine Wettbewerbsnummer der WDSF. Die Nummer steht in den "
                                      "Turnierdaten im Feld WDSF-Nummer; „WDSF: Offizielle, Startliste und Ergebnisse übernehmen …“ trägt sie ein."));
        return;
    }
    QString token = ladeWdsfToken(true);
    if (token.isEmpty()) {
        if (ZugangsDialog(ZugangsDialog::Reiter::Wdsf, this).exec() != QDialog::Accepted)
            return;
        token = ladeWdsfToken(false);
        if (token.isEmpty())
            return;
    }
    WdsfAktualisierenDialog dialog(token, m_veranstaltung, this);
    if (dialog.exec() != QDialog::Accepted)
        return;
    if (const QString grund = turnierlisteHalten(); !grund.isEmpty()) {
        Systemmeldung::warning(this, tr("Übernahme nicht möglich"), grund);
        return;
    }
    const auto loslassen = qScopeGuard([this] { turnierlisteLoslassen(); });
    const WdsfUebernahme was = dialog.auswahl();
    const auto ziel = [this](int id) -> Turnier * {
        for (Turnier &t : m_veranstaltung.turniere)
            if (t.id == id)
                return &t;
        return nullptr;
    };
    bool ersetzt = false;
    for (const auto &p : dialog.posten())
        if (const Turnier *t = ziel(p.turnierId))
            ersetzt = ersetzt || (was.rundenErsetzen && !t->runden.empty() && wdsfRundenzahl(p.daten) >= static_cast<int>(t->runden.size()));
    if (ersetzt && m_kontext.kannSichern && m_kontext.kannSichern()) {
        QString fehler;
        if (!m_kontext.sichereVorErsetzen(&fehler)
            && Systemmeldung::question(this, tr("Sicherung fehlgeschlagen"),
                                       tr("Vor dem Ersetzen der Runden ließ sich keine Sicherung anlegen (%1). Trotzdem übernehmen?").arg(fehler))
                   != QMessageBox::Yes)
            return;
    }
    const std::string jetzt = QDateTime::currentDateTime().toString(Qt::ISODate).toStdString();
    WdsfImportbericht gesamt;
    for (const auto &p : dialog.posten())
        if (Turnier *t = ziel(p.turnierId)) {
            WdsfImportbericht b;
            uebernimmWdsf(m_veranstaltung, *t, p.daten, was, b, [&dialog](const QString &land) { return dialog.kuerzel(land); }, jetzt);
            ++gesamt.turniere;
            gesamt.runden += b.runden;
            gesamt.rundenUnveraendert += b.rundenUnveraendert;
            gesamt.abgeschlossen += b.abgeschlossen;
            gesamt.ohneErgebnisse += b.ohneErgebnisse;
            gesamt.rundenRoh += b.rundenRoh;
            gesamt.plaetzeVerglichen += b.plaetzeVerglichen;
            gesamt.plaetzeGleich += b.plaetzeGleich;
            gesamt.meldungen += b.meldungen;
            gesamt.hinweise << b.hinweise;
        }
    const int gewaehlt = gewaehltesTurnier();
    m_kontext.struktur(gewaehlt);
    zeigeWdsfBericht(this, tr("WDSF-Daten aktualisiert"),
                     tr("%1 Turniere aktualisiert, %2 neue Meldungen.").arg(gesamt.turniere).arg(gesamt.meldungen)
                         + (was.ergebnisse ? QLatin1Char('\n') + wdsfErgebnisText(gesamt) : QString()),
                     gesamt.hinweise);
}

int Hauptfenster::gewaehltesTurnier() const
{
    if (const QTreeWidgetItem *item = aktuellesItem()) {
        const int t = item->data(0, RolleTurnier).toInt();
        if (t >= 0)
            return t;
    }
    return m_veranstaltung.turniere.size() == 1 ? 0 : -1;
}

int Hauptfenster::schreibePdf(Liste liste, int turnier, const QString &pfad, QString *meldung)
{
    const Dokument d = erzeuge(m_veranstaltung, {liste, turnier});
    if (!d.fehler.isEmpty()) {
        if (meldung)
            *meldung = d.fehler;
        return -1;
    }
    return speicherePdf(d, pfad, meldung);
}

QString Hauptfenster::druckOrdner() const
{
    return m_pfad.isEmpty() ? QString() : QFileInfo(m_pfad).dir().path();
}

// Alte Dateien haben noch kein Geheimnis für die gedruckten Codes. Es entsteht erst,
// wenn es gebraucht wird: vor dem Drucken der Codes und vor dem Koppeln eines Terminals.
void Hauptfenster::sichereCodeschluessel()
{
    if (m_nurAnsicht || zeigtAuswahl() || !m_veranstaltung.checkin.codeSchluessel.empty())
        return;
    m_veranstaltung.checkin.codeSchluessel = ordner::neuerCodeschluessel();
    bearbeitet(); // speichern und an die Arbeitsplätze verteilen
}

void Hauptfenster::druckeListe(Liste liste, int turnier)
{
    if (liste == Liste::CheckinCodes)
        sichereCodeschluessel();
    const QString name = kernText(listenName(liste));
    const bool veranstaltungsweit = eintrag(liste).ebene == Ebene::Veranstaltung;
    const bool alleTurniere = liste == Liste::Startnummern && turnier < 0; // Auswahl im Dialog
    if (!veranstaltungsweit && !alleTurniere && (turnier < 0 || turnier >= static_cast<int>(m_veranstaltung.turniere.size()))) {
        Systemmeldung::information(this, name, tr("Bitte links zuerst ein Turnier wählen."));
        return;
    }
    // Urkunden und Startnummern brauchen Angaben (Auswahl, Format) – erst der Dialog.
    if (liste == Liste::Startnummern || liste == Liste::Urkunden) {
        QList<Dokument> docs;
        if (liste == Liste::Startnummern) {
            StartnummernDialog dlg(m_veranstaltung, turnier, this);
            const bool ok = fuehreAus(dlg);
            if (dlg.uebernimm(m_veranstaltung, ok)) // Layouts aus dem Designer, gewähltes Layout
                m_kontext.geaendert();
            if (!ok)
                return;
            docs << startnummern(m_veranstaltung, dlg.auftrag());
        } else {
            UrkundenDialog dlg(m_veranstaltung, turnier, this);
            const bool ok = fuehreAus(dlg);
            if (dlg.uebernimm(m_veranstaltung, ok)) // Darstellung, Layouts, gewähltes Layout
                m_kontext.geaendert();
            if (!ok)
                return;
            docs << urkunden(m_veranstaltung, dlg.auftrag());
        }
        if (!docs.front().fehler.isEmpty()) {
            Systemmeldung::information(this, tr("%1 – nicht möglich").arg(name), kernText(docs.front().fehler));
            return;
        }
        zeigeVorschau(docs, this, QString(), druckOrdner());
        return;
    }
    const Dokument d = erzeuge(m_veranstaltung, druckauftrag(liste, veranstaltungsweit ? -1 : turnier));
    if (!d.fehler.isEmpty()) {
        Systemmeldung::information(this, tr("%1 – nicht möglich").arg(name),
                                 tr("Die Liste „%1“ lässt sich noch nicht drucken:\n\n%2").arg(name, kernText(d.fehler)));
        return;
    }
    merkeDruck(liste, veranstaltungsweit ? -1 : turnier);
    zeigeVorschau({d}, this, QString(), druckOrdner());
}

// Merker der Abschlussliste: Turnierbericht und Ergebnisliste gelten als erstellt, gleich über
// welchen Weg sie in die Vorschau gingen (bisher nur über den geführten Ablauf). Wie esvErstellt.
void Hauptfenster::merkeDruck(Liste liste, int turnier)
{
    if (turnier < 0 || turnier >= static_cast<int>(m_veranstaltung.turniere.size()))
        return;
    TurnierFenster *fenster = nullptr;
    if (m_nurAnsicht) { // Arbeitsplatz: nur im hier geführten Turnier
        const int id = m_veranstaltung.turniere[static_cast<std::size_t>(turnier)].id;
        const Netzbetrieb *nb = aktiverNetzbetrieb();
        for (TurnierFenster *f : turnierfenster())
            if (f->turnierId() == id && nb && nb->haeltSperre(id))
                fenster = f;
        if (!fenster)
            return;
    }
    if (!ausdruckZaehlt(m_veranstaltung.turniere[static_cast<std::size_t>(turnier)]))
        return;
    auto &a = m_veranstaltung.turniere[static_cast<std::size_t>(turnier)].ablauf;
    bool &merker = liste == Liste::Turnierbericht ? a.berichtErstellt : a.ergebnislisteErstellt;
    if ((liste != Liste::Turnierbericht && liste != Liste::Ergebnisliste) || merker)
        return;
    merker = true;
    if (!fenster) {
        bearbeitet();
        return;
    }
    aktiverNetzbetrieb()->turnierBearbeitet(fenster->turnierId());
    aenderungAusFenster(fenster);
    fenster->aktualisiere();
}

void Hauptfenster::oeffneDesigner(LayoutArt art)
{
    if (m_nurAnsicht)
        return; // Layouts gehören zur Veranstaltung, die ändert nur der Hauptrechner
    const bool urkunde = art == LayoutArt::Urkunde;
    LayoutDesigner d(m_veranstaltung, art, urkunde ? m_veranstaltung.urkundenLayout : m_veranstaltung.startnummernLayout,
                     this);
    if (!fuehreAus(d))
        return;
    m_veranstaltung.layouts = d.layouts();
    m_veranstaltung.layoutBilder = benutzteLayoutBilder(m_veranstaltung.layouts, d.bilder(), m_veranstaltung.startnummernWerbebild);
    // Welches Layout gedruckt wird, entscheidet weiter der Druckdialog. Nur ein
    // gelöschtes Layout fällt hier auf die Vorgabe zurück.
    std::string &wahl = urkunde ? m_veranstaltung.urkundenLayout : m_veranstaltung.startnummernLayout;
    if (urkunde ? !findeLayout(m_veranstaltung.layouts, wahl) : !gueltigeStartnummernWahl(m_veranstaltung.layouts, wahl))
        wahl.clear();
    m_kontext.geaendert();
}

std::shared_ptr<const DigiVergleichsdaten> Hauptfenster::digiVergleichsdaten(int turnier)
{
    if (turnier < 0 || turnier >= static_cast<int>(m_veranstaltung.turniere.size()))
        return {};
    // Eine eben getippte Änderung steht noch nicht im Protokoll (Takt des Servers).
    m_server.digi().pruefeHandaenderungen(m_veranstaltung, anmeldename());
    return std::make_shared<const DigiVergleichsdaten>(m_server.digi().vergleichsdaten(m_veranstaltung.turniere[static_cast<std::size_t>(turnier)].id));
}

void Hauptfenster::oeffneDruckDialog(int turnier, int runde)
{
    if (m_druckDialog)
        m_druckDialog->close();
    // Dort lassen sich auch Codes drucken; Vergangenes bleibt unverändert.
    if (QString::fromStdString(m_veranstaltung.datumBis) >= QDate::currentDate().toString(Qt::ISODate))
        sichereCodeschluessel();
    m_druckDialog = new DruckDialog(m_veranstaltung, turnier, runde, druckOrdner(), this);
    m_druckDialog->auswahl().setzeDigidaten([this](int t) { return digiVergleichsdaten(t); });
    m_druckDialog->aktualisiere();
    m_druckDialog->setzeGedrucktMelder([this](Liste liste, int t) { merkeDruck(liste, t); });
    m_druckDialog->setAttribute(Qt::WA_DeleteOnClose);
    machFrei(m_druckDialog);
    holeNachVorn(m_druckDialog);
}

// ---------------------------------------------------------------------------
// Sperrbereiche im Netz (2026-12-21, mehrplatz.md §6/§7)
// ---------------------------------------------------------------------------

// Am Arbeitsplatz mit Sperre bearbeitbar: Stammdaten, Flächen, Turnierliste,
// Turnierseite und Startliste (nicht Runden/Ergebnis, nicht das Turnierfenster).
bool Hauptfenster::apBearbeitbar(const QString &bereich) const
{
    if (bereich.isEmpty())
        return false;
    if (!netz::turnierAusBereich(bereich))
        return true;
    if (bereich != seitenBereich())
        return m_seitenBereich == bereich; // gehaltene Seite (z. B. beim Seitenwechsel)
    QWidget *s = m_stapel ? m_stapel->currentWidget() : nullptr;
    return s == m_turnierSeite || s == m_startliste || (s == m_starter && m_starter->nachTurnieren());
}

bool Hauptfenster::uebernehmeTurnier(const Turnier &t, const QString &von)
{
    if (m_nurAnsicht || zeigtAuswahl())
        return false;
    auto it = std::ranges::find(m_veranstaltung.turniere, t.id, &Turnier::id);
    if (it == m_veranstaltung.turniere.end()) {
        statusBar()->showMessage(tr("Turnier-Änderung von „%1“ nicht übernommen: Turnier gibt es nicht mehr.").arg(von),
                                 10000);
        return false;
    }
    m_server.digi().pruefeHandaenderungen(m_veranstaltung, anmeldename()); // eigene Eingaben aus dem laufenden Takt
    // Drüben fallen erfasste Wertungen weg: vorher sichern, wie beim Ersetzen von Runden und beim Herausnehmen eines Starters hier (R13).
    for (size_t i = 0; i < it->runden.size(); ++i)
        if (erfassteWertungen(it->runden[i]) > 0 && (i >= t.runden.size() || erfassteWertungen(t.runden[i]) == 0 || t.runden[i].startnummern.size() < it->runden[i].startnummern.size())) {
            if (QString f; m_kontext.kannSichern() && !m_kontext.sichereVorErsetzen(&f))
                statusBar()->showMessage(tr("Sicherung fehlgeschlagen: %1").arg(f), 20000);
            break;
        }
    const auto vorher = it->ablauf;
    esv::ersetzeTurnier(m_veranstaltung, t);
    m_server.digi().pruefeHandaenderungen(m_veranstaltung, QStringLiteral("Rechner „%1“").arg(von)); // Protokoll: geändert hat es der andere
    // Mehrere Arbeitsplätze schreiben im Sekundentakt: Nachgeladen wird nur, was dieses Turnier zeigt,
    // sonst verlöre die Eingabe hier ständig ihre Stelle.
    const Seitenwahl gezeigt = seitenwahl();
    QWidget *fokus = QApplication::focusWidget();
    const bool tippt = fokus && m_stapel->isAncestorOf(fokus) && (fokus->inherits("QLineEdit") || fokus->inherits("QAbstractSpinBox") || fokus->inherits("QComboBox") || QApplication::activePopupWidget());
    if (gezeigt.turnierId == t.id || ((gezeigt.art == Seitenart::Turniere || gezeigt.art == Seitenart::Starter) && !tippt))
        zeigeWieder(gezeigt);
    for (TurnierFenster *f : turnierfenster())
        if (f->turnierId() == t.id)
            f->aktualisiere();
    fuelleOffeneListe();
    if (m_checkin)
        m_checkin->aktualisiere();
    if (m_video)
        m_video->aktualisiere();
    {
        const QScopedValueRollback<bool> ausNetz(m_ausNetz, true);
        bearbeitet();
    }
    // Wie m_kontext.rundeAbgeschlossen am eigenen Fenster: nächste Runde, Ergebnis oder Abschluss.
    if (t.ablauf.runde > vorher.runde || (t.ablauf.schritt > Ablaufschritt::Endrundenergebnis && vorher.schritt <= Ablaufschritt::Endrundenergebnis)
        || (t.ablauf.zustand == Ablaufzustand::Abgeschlossen && vorher.zustand != Ablaufzustand::Abgeschlossen))
        m_kontext.rundeAbgeschlossen(t.id);
    if (!m_pfad.isEmpty())
        speichereJetzt();
    statusBar()->showMessage(tr("%1: Änderung von „%2“ übernommen")
                                 .arg(sperrbereichName(m_veranstaltung, netz::turnierSperrbereich(t.id)), von),
                             6000);
    return true;
}

QString Hauptfenster::turnierlisteHalten()
{
    Netzbetrieb *nb = aktiverNetzbetrieb();
    if (!nb)
        return {};
    if (m_nurAnsicht) // Arbeitsplatz: Antwort käme verzögert – nur mit schon gehaltener Turnierliste
        return nb->haeltBereich(kSperreTurniere)
                   ? QString()
                   : tr("Turniere anlegen oder löschen geht am Arbeitsplatz nur auf der Seite „Turniere“ (dort zuerst "
                        "in die Liste klicken).");
    nb->bereichAnfordern(kSperreTurniere, QStringLiteral("aktion"));
    if (nb->haeltBereich(kSperreTurniere))
        return {};
    nb->bereichFreigeben(kSperreTurniere, QStringLiteral("aktion"));
    const QString bei = nb->bereichBei(kSperreTurniere);
    return bei.isEmpty() ? tr("Die Turnierliste kann gerade nicht bearbeitet werden.")
                         : tr("Die Turnierliste wird gerade an Rechner „%1“ bearbeitet.").arg(bei);
}

void Hauptfenster::turnierlisteLoslassen()
{
    if (Netzbetrieb *nb = aktiverNetzbetrieb(); nb && !m_nurAnsicht)
        nb->bereichFreigeben(kSperreTurniere, QStringLiteral("aktion"));
}

QString Hauptfenster::vorbereitungHalten()
{
    if (const QString grund = turnierlisteHalten(); !grund.isEmpty())
        return grund;
    Netzbetrieb *nb = aktiverNetzbetrieb();
    if (!nb)
        return {};
    nb->bereichAnfordern(kSperreFlaechen, QStringLiteral("aktion"));
    if (nb->haeltBereich(kSperreFlaechen))
        return {};
    const QString bei = nb->bereichBei(kSperreFlaechen);
    vorbereitungLoslassen();
    return bei.isEmpty() ? tr("Die Flächen können gerade nicht bearbeitet werden.") : tr("Die Flächen werden gerade an Rechner „%1“ bearbeitet.").arg(bei);
}

void Hauptfenster::vorbereitungLoslassen()
{
    if (Netzbetrieb *nb = aktiverNetzbetrieb(); nb && !m_nurAnsicht)
        nb->bereichFreigeben(kSperreFlaechen, QStringLiteral("aktion"));
    turnierlisteLoslassen();
}

Netzbetrieb *Hauptfenster::aktiverNetzbetrieb() const
{
    if (!m_netz || !m_netz->hatBetrieb())
        return nullptr;
    Netzbetrieb *nb = m_netz->betrieb();
    return nb->modus() == Netzbetrieb::Modus::Aus ? nullptr : nb;
}

QString Hauptfenster::seitenBereich() const
{
    if (zeigtAuswahl() || !m_stapel)
        return {};
    QWidget *s = m_stapel->currentWidget();
    if (s == m_veranstaltungSeite)
        return kSperreVeranstaltung;
    if (s == m_flaechen)
        return kSperreFlaechen;
    if (s == m_turniere)
        return kSperreTurniere;
    if (s == m_starter && m_starter->nachTurnieren()) { // eingebettete Startliste
        const int i = m_starter->turnierWahl()->currentIndex();
        if (i >= 0 && i < static_cast<int>(m_veranstaltung.turniere.size()))
            return netz::turnierSperrbereich(m_veranstaltung.turniere[static_cast<size_t>(i)].id);
        return {};
    }
    if (s == m_turnierSeite || s == m_startliste || s == m_runden || s == m_ergebnis) {
        const QTreeWidgetItem *item = aktuellesItem();
        const int i = item ? item->data(0, RolleTurnier).toInt() : -1;
        if (i >= 0 && i < static_cast<int>(m_veranstaltung.turniere.size()))
            return netz::turnierSperrbereich(m_veranstaltung.turniere[static_cast<size_t>(i)].id);
    }
    return {}; // Starter, Wertungsrichter, Offizielle, Panels, Zusatzansichten: ohne Sperre
}

// Lebenszyklus „vorerst“: angefordert wird bei der ersten Eingabe (Klick,
// Taste) auf einer Seite mit Sperrbereich – robuster als der Fokus, der auch
// beim bloßen Blättern wandert. Am Hauptrechner kommt die Antwort sofort,
// die Eingabe geht bei Erteilung durch. Am Arbeitsplatz wird die erste
// Eingabe geschluckt, bis die Antwort da ist.
bool Hauptfenster::seiteEingabe(QWidget *w, bool anfordern)
{
    Netzbetrieb *nb = aktiverNetzbetrieb();
    QString b = nb ? seitenBereich() : QString();
    if (m_stapel && m_stapel->currentWidget() == m_starter) {
        // Starterseite: Ansicht umschalten, Suche und Auswahl sind frei; gesperrt wird nur die
        // eingebettete Startliste („nach Turnieren“), der Rest bleibt ohne Sperre.
        auto in = [w](QWidget *x) { return x && w && (w == x || x->isAncestorOf(w)); };
        if (in(m_starter->turnierWahl()) || in(m_starter->knopfAlle()) || in(m_starter->knopfTurniere())
            || in(m_starter->filterleiste()))
            return false;
        if (!in(m_starter->startliste()))
            b.clear();
    }
    if (m_stapel && m_stapel->currentWidget() == m_uebersicht)
        return false; // nur Anzeige und Wege zu anderen Seiten
    if (nb && nb->abgeloest()) { // Ein anderer Rechner ist jetzt Hauptrechner: zwei Fassungen liefen auseinander
        if (anfordern)
            statusBar()->showMessage(tr("Nur Ansicht: Ein anderer Rechner ist jetzt Hauptrechner."), 8000);
        return true;
    }
    if (b.isEmpty())
        return m_nurAnsicht;
    if (m_nurAnsicht && !apBearbeitbar(b))
        return true; // Runden-/Ergebnisseite am Arbeitsplatz weiter nur Ansicht
    if (m_seitenBereich == b && nb->haeltBereich(b))
        return false;
    if (!anfordern || (m_seitenAngefragt && m_seitenBereich == b))
        return true;
    if (!m_seitenBereich.isEmpty() && m_seitenBereich != b)
        seitenBereichAbgeben();
    m_seitenBereich = b;
    m_seitenAngefragt = true;
    nb->bereichAnfordern(b); // Antwort über seitenBereichBeantwortet (am Hauptrechner sofort)
    if (m_seitenAngefragt && nb->modus() == Netzbetrieb::Modus::Arbeitsplatz)
        aktualisiereSeitenHinweis();
    return !(m_seitenBereich == b && nb->haeltBereich(b));
}

void Hauptfenster::seitenBereichBeantwortet(const QString &bereich, bool erteilt, const QString &bei, bool melden)
{
    if (bereich != m_seitenBereich)
        return;
    m_seitenAngefragt = false;
    if (!erteilt) {
        m_seitenBereich.clear(); // die Seite hält nichts (mehr)
        if (melden)
            statusBar()->showMessage(
                bei.isEmpty() ? tr("%1 kann an diesem Rechner gerade nicht bearbeitet werden.")
                                    .arg(sperrbereichName(m_veranstaltung, bereich))
                              : tr("%1 wird gerade an Rechner „%2“ bearbeitet – nur Ansicht.")
                                    .arg(sperrbereichName(m_veranstaltung, bereich), bei),
                8000);
    }
    aktualisiereSeitenHinweis();
}

void Hauptfenster::seitenBereichAbgeben()
{
    if (m_seitenBereich.isEmpty())
        return;
    const QString b = m_seitenBereich;
    m_seitenBereich.clear();
    m_seitenAngefragt = false;
    if (Netzbetrieb *nb = aktiverNetzbetrieb())
        nb->bereichFreigeben(b);
    aktualisiereSeitenHinweis();
}

void Hauptfenster::aktualisiereSeitenHinweis()
{
    if (!m_seitenHinweis)
        return;
    Netzbetrieb *nb = aktiverNetzbetrieb();
    const QString b = nb ? seitenBereich() : QString();
    QString text;
    bool fremd = false;
    if (nb && nb->abgeloest()) {
        text = tr("Nur Ansicht: Ein anderer Rechner ist jetzt Hauptrechner dieser Veranstaltung. Hier die Bereitstellung beenden (Menü Netzwerk).");
        fremd = true;
    } else if (!b.isEmpty()) {
        if (const QString bei = nb->bereichBei(b); !bei.isEmpty()) {
            text = tr("Wird gerade an Rechner „%1“ bearbeitet – nur Ansicht").arg(bei);
            fremd = true;
        } else if (m_nurAnsicht && apBearbeitbar(b)) {
            if (m_seitenBereich == b && nb->haeltBereich(b))
                text = tr("%1: Sie bearbeiten sie an diesem Rechner; Änderungen gehen an den Hauptrechner.")
                           .arg(sperrbereichName(m_veranstaltung, b));
            else if (m_seitenBereich == b && m_seitenAngefragt)
                text = tr("Bearbeiten wird beim Hauptrechner angefragt …");
            else
                text = tr("Zum Bearbeiten in die Seite klicken – der Hauptrechner gibt sie dann für diesen Rechner frei.");
        }
    }
    m_seitenHinweis->setText(text);
    setzeBandrolle(m_seitenHinweis, fremd ? Farbrolle::Wartet : Farbrolle::Hinweis, fremd, 20);
    m_seitenHinweis->setVisible(!text.isEmpty());
}

void Hauptfenster::abloesungGeaendert()
{
    nurAnsichtAktionen();
    aktualisiereSeitenHinweis();
}

bool Hauptfenster::uebernehmeKopfteil(const QString &bereich, const QJsonObject &teil, const QString &von,
                                      const QString &vonKennung, QString *fehler)
{
    if (m_nurAnsicht || zeigtAuswahl()) {
        if (fehler)
            *fehler = tr("Keine Veranstaltung zum Bearbeiten geöffnet.");
        return false;
    }
    Netzbetrieb *nb = aktiverNetzbetrieb();
    QSet<int> gesperrt; // Turniere, die ein Dritter hält, behalten ihre Fläche
    if (nb)
        for (const netz::Sperre &s : nb->sperren())
            if (s.turnier > 0 && s.inhaber != vonKennung) // Kennung, nicht Name (Namen sind nicht eindeutig)
                gesperrt.insert(s.turnier);
    QString f;
    const Seitenwahl gezeigt = seitenwahl();
    if (!wendeKopfteilAn(m_veranstaltung, bereich, teil, gesperrt, &f)) {
        statusBar()->showMessage(tr("Änderung von „%1“ nicht übernommen: %2").arg(von, f), 10000);
        if (fehler)
            *fehler = f;
        return false;
    }
    // Ansicht nachziehen wie nach dem Bearbeiten der Turnierliste.
    zeigeWieder(gezeigt);
    bearbeitet(); // verteilt den Kopf an alle Arbeitsplätze
    if (!m_pfad.isEmpty())
        speichereJetzt();
    statusBar()->showMessage(tr("%1: Änderung von „%2“ übernommen").arg(sperrbereichName(m_veranstaltung, bereich), von),
                             6000);
    return true;
}

bool Hauptfenster::uebernehmeGesicherteEingabe(const GesicherteEingabe &e, QString *fehler)
{
    auto fehlschlag = [fehler](const QString &t) {
        if (fehler)
            *fehler = t;
        return false;
    };
    if (zeigtAuswahl())
        return fehlschlag(tr("Keine Veranstaltung geöffnet."));
    Netzbetrieb *nb = aktiverNetzbetrieb();
    if (nb && !nb->haeltBereich(e.bereich))
        return fehlschlag(tr("%1 ist für diesen Rechner nicht (mehr) freigegeben.").arg(sperrbereichName(m_veranstaltung, e.bereich)));
    if (m_nurAnsicht && (!nb || nb->modus() != Netzbetrieb::Modus::Arbeitsplatz))
        return fehlschlag(nurAnsichtText());
    QSet<int> gesperrt; // Turniere, die ein anderer Rechner hält
    if (nb)
        for (const netz::Sperre &s : nb->sperren())
            if (s.turnier > 0 && s.inhaber != nb->einstellungen().rechnerKennung)
                gesperrt.insert(s.turnier);
    Veranstaltung neu = m_veranstaltung;
    QString f;
    if (!wendeGesicherteEingabeAn(neu, e, gesperrt, &f))
        return fehlschlag(f);
    QList<Teameingabe> teams = teamsAus(e.starter);
    for (Teameingabe &x : teams) // verglichen wurde mit dem Stand von jetzt, nicht mit dem von damals
        if (const Starter *s = findeStarter(m_veranstaltung, x.team.id); s && x.aenderung.startende)
            x.aenderung.vorher = {aufgestellte(*s)};
    const Seitenwahl gezeigt = seitenwahl();
    m_veranstaltung = std::move(neu);
    zeigeWieder(gezeigt);
    abgleichen(); // offene Turnierfenster nachziehen
    if (m_nurAnsicht) {
        // Arbeitsplatz: normaler Auftragsweg, wie eine Eingabe auf der Seite.
        if (const auto id = netz::turnierAusBereich(e.bereich)) {
            for (const Teameingabe &x : std::as_const(teams))
                nb->teamGeaendert(*id, x.team.id, x.aenderung);
            nb->turnierBearbeitet(*id);
        } else {
            nb->kopfBearbeitet(e.bereich);
        }
        aktualisiereTitel();
    } else {
        bearbeitet(); // Hauptrechner: verteilt den Stand
        if (!m_pfad.isEmpty() && !speichereJetzt(&f))
            return fehlschlag(tr("Übernommen, aber nicht gespeichert: %1").arg(f));
    }
    statusBar()->showMessage(tr("%1: gesicherte Eingabe übernommen").arg(sperrbereichName(m_veranstaltung, e.bereich)), 6000);
    return true;
}

void Hauptfenster::closeEvent(QCloseEvent *e)
{
    auto *liga = findChild<LigaFenster *>();
    auto *serie = findChild<SerienFenster *>();
    if (m_video && !m_video->darfEnden())
        e->ignore();
    else if (liga && liga->isVisible() && !liga->close()) // ungespeicherte Ligatabelle
        e->ignore();
    else if (serie && serie->isVisible() && !serie->close()) // ungespeicherte Serienwertung
        e->ignore();
    else if (zeigtAuswahl() || verlasseVeranstaltung())
        e->accept();
    else
        e->ignore();
}

// ---------------------------------------------------------------------------
// Menü „Hilfe“
// ---------------------------------------------------------------------------

namespace {

QDialog *hilfeDialog(QWidget *eltern, const QString &titel, const QString &html, QSize groesse)
{
    auto *dlg = new QDialog(eltern);
    dlg->setAttribute(Qt::WA_DeleteOnClose);
    dlg->setWindowTitle(titel);
    dlg->resize(groesse);
    auto *lay = new QVBoxLayout(dlg);
    auto *text = new QTextBrowser(dlg);
    text->setOpenExternalLinks(false);
    text->setHtml(mitMenuenamen(html));
    lay->addWidget(text, 1);
    auto *knoepfe = new QDialogButtonBox(QDialogButtonBox::Close, dlg);
    QObject::connect(knoepfe, &QDialogButtonBox::rejected, dlg, &QDialog::close);
    lay->addWidget(knoepfe);
    return dlg;
}

void sammleKuerzel(const QMenu *menue, const QString &pfad, QStringList &zeilen)
{
    for (QAction *a : menue->actions()) {
        if (a->isSeparator())
            continue;
        QString name = a->text();
        name.remove(QLatin1Char('&'));
        if (a->menu()) {
            sammleKuerzel(a->menu(), pfad + QStringLiteral(" → ") + name, zeilen);
            continue;
        }
        const QString taste = a->shortcut().toString(QKeySequence::NativeText);
        if (!taste.isEmpty())
            zeilen << QStringLiteral("<tr><td style='padding-right:16px'><b>%1</b></td><td>%2 → %3</td></tr>")
                          .arg(taste.toHtmlEscaped(), pfad.toHtmlEscaped(), name.toHtmlEscaped());
    }
}

} // namespace

void Hauptfenster::zeigeKurzanleitung()
{
    const QString html = tr(
        "<h3>Ablauf eines Turniers</h3>"
        "<p><b>Vorbereitung</b></p><ul>"
        "<li>Veranstaltung anlegen oder wählen (Datei → Veranstaltung wechseln). Gespeichert wird automatisch.</li>"
        "<li>Seite <i>Veranstaltung</i>: Titel, Datum, Turnierstätte. Die Regelwerksfassung ergibt sich aus dem Datum.</li>"
        "<li>Turniere anlegen (Turnier → Neues Turnier oder Seite <i>Turniere</i>) und auf den Seiten darunter Flächen, Wertungsrichter, Turnierleitung und "
        "Wertungspanels erfassen.</li>"
        "<li>Startgeld für mehrere Turniere auf einmal: Turnier → Startgelder festlegen.</li>"
        "<li>Starter melden: Seite <i>Starter</i> oder im Turnier auf dem Reiter <i>Startliste</i>.</li></ul>"
        "<p><b>Am Turniertag</b></p><ul>"
        "<li>Check-in (Turnier → Check-in): Paare als anwesend vermerken.</li>"
        "<li>Turnier öffnen: Doppelklick auf das Turnier in der Liste links (ein einfacher Klick zeigt die "
        "Turnierdaten). Das Zeichen vor dem Namen zeigt den Stand: ○ nicht begonnen, ● läuft, ✓ abgeschlossen, "
        "⊘ ausgefallen.</li>"
        "<li>Im Turnierfenster führt der Kasten <i>Nächster Schritt</i> durch die Runden: Auslosung, Wertungszettel "
        "erfassen (oder digitale Wertung), Runde auswerten, nächste Runde.</li>"
        "<li>Fehlt etwas, nennt der Kasten, was fehlt und wie es sich beheben lässt.</li></ul>"
        "<p><b>Abschluss</b></p><ul>"
        "<li>Ergebnis prüfen (Reiter <i>Ergebnis</i>) und Listen drucken – jeder Druck zeigt zuerst eine Vorschau.</li>"
        "<li>Beschlussaufsteiger einer Landesmeisterschaft: nach der Endrunde im Turnierfenster unten <i>Aufstieg durch "
        "Beschluss …</i>, vor der ESV-Ergebnisdatei.</li>"
        "<li>ESV-Ergebnisdatei speichern (Menü Turnier) und bei Bedarf Ergebnisse als Webseiten exportieren.</li>"
        "<li>Sicherungen entstehen von selbst; Datei → Sicherungen zeigt sie.</li></ul>"
        "<p><b>Mehrere Rechner</b>: Menü Netzwerk. Weitere Rechner verbinden sich als Arbeitsplatz und zeigen den "
        "Stand des Hauptrechners.</p>");
    hilfeDialog(this, tr("Kurzanleitung"), html, QSize(620, 560))->show();
}

QString Hauptfenster::tastenkuerzelText() const
{
    QStringList zeilen;
    for (QAction *a : menuBar()->actions())
        if (a->menu()) {
            QString name = a->text();
            name.remove(QLatin1Char('&'));
            sammleKuerzel(a->menu(), name, zeilen);
        }
    auto zeile = [](const QString &taste, const QString &was) {
        return QStringLiteral("<tr><td style='padding-right:16px'><b>%1</b></td><td>%2</td></tr>").arg(taste, was);
    };
    QString html = tr("<h3>Menüs</h3>") + QStringLiteral("<table>") + zeilen.join(QString()) + QStringLiteral("</table>");
    html += tr("<h3>Wertungszettel erfassen</h3>") + QStringLiteral("<table>")
            + zeile(tr("X, 1, +, Leertaste"), tr("Kreuz setzen, weiter zum nächsten Feld (im Reiter der Runde nimmt erneutes Drücken es weg)"))
            + zeile(tr("-, 0, /, Entf"), tr("kein Kreuz bzw. Eintrag löschen, weiter zum nächsten Feld"))
            + zeile(tr("Alt+Buchstabe"), tr("Ablauf: Zettel dieses Wertungsrichters öffnen"))
            + zeile(tr("Rücktaste"), tr("Ablauf: letzte Eingabe zurücknehmen und dorthin zurück"))
            + zeile(tr("Eingabe"), tr("weiter zum nächsten Feld; am letzten Feld: Zettel übernehmen, wenn Kreuzzahl "
                                      "bzw. Plätze stimmen, und zum nächsten Wertungsrichter"))
            + zeile(tr("Ziffern"), tr("Endrunde: Platz eintragen (ab 10 Paaren zweistellig)"))
            + zeile(tr("L"), tr("Endrunde, Zettel eines Wertungsrichters: Liftwertung eintragen"))
            + zeile(strgPlus() + tr("Eingabe"), tr("Ablauf: Zettel als vollständig vermerken, weiter zum nächsten "
                                                   "offenen Wertungsrichter"))
            + zeile(tr("Bild ab, Bild auf"), tr("Ablauf: nächster bzw. voriger Wertungsrichter"))
            + QStringLiteral("</table>");
    html += tr("<h3>Geführter Ablauf (Turnierfenster)</h3>") + QStringLiteral("<table>")
            + zeile(strgPlus() + QStringLiteral("→"), tr("Weiter: nächsten Schritt ausführen (wenn nicht gesperrt)"))
            + QStringLiteral("</table>");
    html += tr("<h3>Weitere</h3>") + QStringLiteral("<table>")
            + zeile(tr("Eingabe"), tr("Veranstaltungsliste: gewählte Veranstaltung öffnen"))
            + zeile(tr("Pfeil nach unten"), tr("Check-in: vom Suchfeld in die Trefferliste"))
            + zeile(tr("Buchstabe auf dem Knopf"), tr("Videoausgabe: Einblendung ein- und wieder ausblenden; ändern unter „Tastenkürzel …“"))
            + zeile(tr("Esc"), tr("Videoausgabe: Vollbild-Ausgabe schließen"))
#ifndef Q_OS_MACOS
            + zeile(strgPlus() + QStringLiteral("F1"), tr("Problem melden, auch wenn gerade ein Dialog offen ist"))
#endif
            + zeile(tr("Doppelklick"), tr("Turnier in der Liste links: Turnierfenster öffnen"))
            + QStringLiteral("</table>");
    return html;
}

void Hauptfenster::zeigeTastenkuerzel()
{
    hilfeDialog(this, tr("Tastenkürzel"), tastenkuerzelText(), QSize(560, 520))->show();
}

void Hauptfenster::zeigeUeber()
{
    const QString lizenz = lizenzzeile(eingetrageneLizenz());
    const QString text = tr("<h3>Tanzturnier %1</h3><p>Programm zur Durchführung von Tanzturnieren nach DTV-TSO und "
                          "WDSF-Regeln: Turniere vorbereiten, Wertungen erfassen und auswerten, Listen drucken.</p>")
                               .arg(QCoreApplication::applicationVersion().toHtmlEscaped())
                         + (lizenz.isEmpty() ? QString() : QStringLiteral("<p>%1</p>").arg(lizenz.toHtmlEscaped()))
                         + tr("<p>Kontakt, Lizenzen und Unterstützung:<br/>%1</p>")
                                 .arg(QStringLiteral("Johannes Rudolph, "
                                                     "<a href=\"mailto:johannes.rudolph@gmx.com\">johannes.rudolph@gmx.com</a>"));
    // Die Überschrift mit der Versionsnummer steht für sich: Siebenmal darauf klicken schaltet den Expertenmodus
    // frei (app/expertenmodus.h). Bewusst ohne jeden sichtbaren Hinweis.
    const qsizetype ende = text.indexOf(QStringLiteral("</h3>")) + 5;
    QDialog dialog(this);
    dialog.setObjectName(QStringLiteral("ueberFenster"));
    dialog.setWindowTitle(tr("Über Tanzturnier"));
    auto *lage = new QVBoxLayout(&dialog);
    auto *version = new QLabel(text.left(ende), &dialog);
    version->setObjectName(QStringLiteral("versionsnummer"));
    version->setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Fixed);
    lage->addWidget(version);
    auto *rest = new QLabel(text.mid(ende), &dialog);
    rest->setWordWrap(true);
    rest->setOpenExternalLinks(true);
    rest->setTextInteractionFlags(Qt::TextBrowserInteraction);
    rest->setMinimumWidth(420);
    lage->addWidget(rest);
    auto *knoepfe = new QDialogButtonBox(QDialogButtonBox::Ok, &dialog);
    connect(knoepfe, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    lage->addWidget(knoepfe);
    version->installEventFilter(new Siebenmal(&dialog, [this, &dialog] {
        if (expertenmodus())
            return;
        const QString frage = tr("Expertenmodus einschalten? Dann ist „Vorläufig sperren …“ sichtbar: Ein gesperrtes Paar verschwindet aus "
                                 "allen öffentlichen Ausgaben und tritt nicht an. Ausschalten lässt sich der Modus im Menü „%1“.")
                                  
#ifdef Q_OS_MACOS
                                  .arg(tr("Ablage"));
#else
                                  .arg(tr("&Datei").remove(u'&'));
#endif
        const bool ja = expertenfrageErsatz() ? expertenfrageErsatz()(frage)
                                              : QMessageBox::question(&dialog, tr("Expertenmodus"), frage) == QMessageBox::Yes;
        if (ja)
            setzeExpertenmodus(true);
    }));
    dialog.exec();
}

void Hauptfenster::uebernehmeStarter(const Starter &s)
{
    if (!m_nurAnsicht && !zeigtAuswahl() && !findeStarter(m_veranstaltung, s.id))
        m_veranstaltung.starter.push_back(s); // gespeichert und verteilt mit dem Turnier
}

QStringList Hauptfenster::uebernehmeTeam(const Starter &team, const Teamaenderung &a)
{
    if (zeigtAuswahl())
        return {};
    QStringList offen;
    for (const std::string &x : uebernimmTeamaenderung(m_veranstaltung, team, a))
        offen << QString::fromStdString(x);
    m_abgleichTakt->start();
    if (!m_nurAnsicht) {
        bearbeitet(); // verteilt
        if (!m_pfad.isEmpty())
            speichereJetzt();
    }
    return offen;
}

void Hauptfenster::uebernehmeLaufenden(const Turnier &t, const QList<Starter> &neueStarter)
{
    const auto it = std::ranges::find(m_veranstaltung.turniere, t.id, &Turnier::id);
    if (!m_nurAnsicht || it == m_veranstaltung.turniere.end())
        return;
    for (const Starter &s : neueStarter)
        if (!findeStarter(m_veranstaltung, s.id))
            m_veranstaltung.starter.push_back(s);
    *it = t;
    m_abgleichTakt->start();
    zieheLeisteNach();
}

void Hauptfenster::gleicheDigiSperrenAb()
{
    Netzbetrieb *nb = aktiverNetzbetrieb();
    if (!nb || nb->modus() != Netzbetrieb::Modus::Hauptrechner || zeigtAuswahl()) {
        m_digiSperren.clear();
        return;
    }
    const DigiDienst &d = m_server.digi();
    QSet<int> digital;
    for (const auto &f : d.freigaben())
        digital.insert(f.turnierId);
    for (const Turnier &t : m_veranstaltung.turniere)
        if (d.pinsFrei(t.id))
            digital.insert(t.id);
    const QString halter = QStringLiteral("digi");
    const QSet<int> vorher = std::exchange(m_digiSperren, digital);
    for (int id : digital - vorher)
        nb->bereichAnfordern(netz::turnierSperrbereich(id), halter);
    for (int id : vorher - digital)
        nb->bereichFreigeben(netz::turnierSperrbereich(id), halter);
}

QString Hauptfenster::nurAnsichtText() const
{
    const QString name = m_netz && m_netz->hatBetrieb() ? m_netz->betrieb()->hauptrechnerName() : QString();
    return name.isEmpty() ? tr("Dieses Fenster zeigt nur an; geändert wird am Hauptrechner. Ein Turnier lässt sich hier im Turnierfenster führen.")
                          : tr("Dieses Fenster zeigt nur an; geändert wird am Hauptrechner „%1“. Ein Turnier lässt sich hier im Turnierfenster führen.").arg(name);
}

// ---------------------------------------------------------------------------
// Mehrplatz: Arbeitsplatz „nur Ansicht“
// ---------------------------------------------------------------------------

void Hauptfenster::nurAnsichtAktionen()
{
    // Am Arbeitsplatz bleiben nur Drucken und der Webseiten-Export (lesen).
    const Netzbetrieb *nb = aktiverNetzbetrieb();
    const bool nurLesen = m_nurAnsicht || (nb && nb->abgeloest());
    for (QAction *a : m_arbeitsAktionen)
        a->setEnabled(!zeigtAuswahl()
                      && (!nurLesen || a->text() == tr("&Drucken")
                          || a->text() == tr("Ergebnisse als &Webseiten exportieren …")));
    if (m_videoAktion)
        m_videoAktion->setEnabled(!zeigtAuswahl()); // rein lesend, auch „nur Ansicht“
    schalteNebenAktionen();
}

// Menüpunkte außerhalb von m_arbeitsAktionen, die sonst anklickbar wären und nichts täten.
void Hauptfenster::schalteNebenAktionen()
{
    const bool offen = !zeigtAuswahl();
    for (QAction *a : m_offenAktionen)
        a->setEnabled(offen);
    for (QAction *a : m_designerAktionen)
        a->setEnabled(offen && !m_nurAnsicht);
    if (!offen)
        m_filter->clear(); // sonst filterte die nächste Veranstaltung nach einer Suche, die niemand mehr sieht
    if (!m_rahmen)
        return;
    QStringList aktionen;
    if (offen) // „Neues Turnier“ steht bewusst nur im Menü und auf der Seite „Turniere“
        aktionen << QStringLiteral("digis") << QStringLiteral("checkin") << QStringLiteral("drucken") << QStringLiteral("suche");
    m_rahmen->zeigeAktionen(aktionen);
}

bool Hauptfenster::setzeNurAnsicht(bool an)
{
    if (an == m_nurAnsicht)
        return true;
    if (an) {
        if (!zeigtAuswahl() && !verlasseVeranstaltung())
            return false;
        m_speicherTakt->stop();
        loeseDatei();
        m_geaendert = false;
        if (m_checkin) {
            m_checkin->close();
            m_checkin = nullptr;
        }
        if (m_video) {
            m_video->close();
            m_video = nullptr;
        }
        schliesseTurnierfenster();
        if (m_druckDialog)
            m_druckDialog->close();
        m_server.digi().zuruecksetzen();      // Digi nur am Hauptrechner
        m_server.digi().setzeAblage(QString());
        if (auto *sicherung = findChild<Sicherungsdienst *>())
            sicherung->neuerStand();          // Sicherung nur am Hauptrechner
        m_nurAnsicht = true;
        m_uebersicht->setzeVerbunden([this] {
            return m_netz && m_netz->hatBetrieb() && m_netz->betrieb()->ampel() != netz::Ampelfarbe::Rot;
        });
        if (!m_ansichtsSperre) {
            m_ansichtsSperre = new Ansichtssperre(m_stapel, this, [this](QWidget *w, bool druecken) {
                return seiteEingabe(w, druecken); // gehaltener Kopf-Ausschnitt ist bearbeitbar (2026-12-21)
            });
            qApp->installEventFilter(m_ansichtsSperre);
        }
        if (!m_netzLeiste) {
            m_netzLeiste = addToolBar(tr("Netzwerk"));
            m_netzLeiste->setObjectName(QStringLiteral("netzleiste"));
            m_netzLeiste->setMovable(false);
            m_netzHinweis = new QLabel(nurAnsichtText());
            m_netzHinweis->setObjectName(QStringLiteral("nurAnsicht"));
            setzeBandrolle(m_netzHinweis, Farbrolle::Wartet, true, 10);
            m_netzLeiste->addWidget(m_netzHinweis);
        }
        m_netzLeiste->show();
        m_speicherStatus->setText(tr("Nur Ansicht – nichts wird gespeichert"));
        setzeTextrolle(m_speicherStatus, Farbrolle::Keine);
    } else {
        m_nurAnsicht = false;
        m_uebersicht->setzeVerbunden({});
        if (m_ansichtsSperre) {
            qApp->removeEventFilter(m_ansichtsSperre);
            delete m_ansichtsSperre;
            m_ansichtsSperre = nullptr;
        }
        if (m_netzLeiste)
            m_netzLeiste->hide();
        m_speicherStatus->clear();
    }
    nurAnsichtAktionen();
    zeigeOnlineStand();
    aktualisiereTitel();
    return true;
}

void Hauptfenster::setzeNetzHinweis(const QString &text)
{
    if (m_netzHinweis && !text.isEmpty())
        m_netzHinweis->setText(text);
}

void Hauptfenster::uebernehmeNetzstand(const Veranstaltung &empfangen)
{
    if (!m_nurAnsicht)
        return;
    // Gehaltener Kopf-Ausschnitt (2026-12-21): eigene Eingaben bleiben, der
    // Rest kommt vom Hauptrechner; die bearbeitete Seite wird nicht neu gebaut.
    Netzbetrieb *nb = aktiverNetzbetrieb();
    const bool haelt = nb && apBearbeitbar(m_seitenBereich) && nb->haeltBereich(m_seitenBereich) && !zeigtAuswahl();
    // Ebenso Turniere, die hier in einem Fenster geführt werden (oder deren Fenster zu ist, der Stand aber noch unterwegs).
    std::optional<Veranstaltung> gemischt = nb && !zeigtAuswahl() && (haelt || nb->fuehrtTurniere()) ? nb->mitEmpfangenemKopf(m_veranstaltung) : std::nullopt;
    const Veranstaltung &v = gemischt ? *gemischt : empfangen;
    const Seitenwahl gezeigt = seitenwahl();
    const auto ids = [this] {
        QList<int> l;
        for (const Turnier &t : m_veranstaltung.turniere)
            l << t.id;
        return l;
    };
    const QList<int> vorher = ids();
    // Geführte Fenster bleiben, wie sie sind (Eingabemarke); alle anderen zeigen den neuen Stand.
    const auto fensterNachziehen = [&] {
        const bool verschoben = ids() != vorher;
        const QList<int> jetzt = ids();
        for (TurnierFenster *f : turnierfenster())
            if ((jetzt.indexOf(f->turnierId()) != vorher.indexOf(f->turnierId()) || !nb || !nb->haeltSperre(f->turnierId())) && !f->aktualisiere())
                f->close(); // Turnier gelöscht
            else
                f->ablauf()->wrStandNeu(); // gilt je Tag, kommt also auch beim hier geführten Turnier vom Hauptrechner
        if (m_druckDialog && verschoben)
            m_druckDialog->close(); // gehört zum bisherigen Stand
        else if (m_druckDialog)
            m_druckDialog->aktualisiere();
    };
    if (gemischt && haelt) {
        m_veranstaltung = v;
        normalisiere(m_veranstaltung);
        fensterNachziehen();
        if (m_checkin)
            m_checkin->aktualisiere();
        m_server.setzeVeranstaltung(m_veranstaltung);
        aktualisiereTitel();
        // Die bearbeitete Seite nur neu laden, wenn ihr Turnier verschoben ist:
        // Sie schriebe sonst in ein anderes.
        const auto &ts = m_veranstaltung.turniere;
        if (gezeigt.turnierId > 0
            && (gezeigt.index >= static_cast<int>(ts.size()) || ts[static_cast<size_t>(gezeigt.index)].id != gezeigt.turnierId))
            zeigeWieder(gezeigt);
        else
            zieheLeisteNach();
        return;
    }
    m_veranstaltung = v;
    normalisiere(m_veranstaltung);
    ergaenzeTurniertageAusTiteln(m_veranstaltung);
    belegeRegelwerkVor(m_veranstaltung);
    waehleRegelwerk();
    loeseDatei();
    m_geaendert = false;
    zeigeArbeitsbereich();
    nurAnsichtAktionen();
    if (m_video)
        m_video->aktualisiere(); // Modell ersetzt: Listen neu, Auswahl soweit möglich behalten
    if (m_checkin)
        m_checkin->aktualisiere(); // Startgeld-Buchungen vom Hauptrechner
    zeigeWieder(gezeigt);
    fensterNachziehen();
    m_serverTakt->stop();
    m_server.setzeVeranstaltung(m_veranstaltung);
    aktualisiereTitel();
}

} // namespace tz
