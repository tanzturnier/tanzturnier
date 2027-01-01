// Videoausgabe, dritte Schicht: Ausgabefenster und Steuerfenster (siehe
// videoausgabe.h). Das Steuerfenster liest das Modell nur; es ändert nichts
// und ist deshalb auch am Arbeitsplatz „nur Ansicht“ erreichbar.
#include "diagnoseanbindung.h"
#include "videoausgabe.h"
#include "videoautomatik.h"
#include "sprache.h"
#include "systemmeldung.h"
#include "videoeditor.h"

#include "anzeigenamen.h"
#include "seiten.h"
#include "systemfarben.h"
#include "umbruchzeile.h"
#include "videofernsteuerung.h"
#include "videosaetze.h"
#include "videogpu.h"
#include "videosignalzeile.h"
#include "videotasten.h"
#include "wachhalten.h"

#include "kern/paarsperre.h"
#include "kern/formation.h"
#include "kern/ajs.h"
#include "kern/auswertung.h"
#include "kern/solofinale.h"
#include "kern/gesamtergebnis.h"
#include "kern/kombiniert.h"
#include "kern/regelfassung.h"
#include "kern/rundenablauf.h"
#include "kern/stammdaten.h"
#include "kern/stichrunde.h"
#include "kern/verfahren.h"

#include <QAbstractButton>
#include <QCryptographicHash>
#include <QDateTime>
#include <QDesktopServices>
#include <QUrl>
#include <QAbstractSpinBox>
#include <QButtonGroup>
#include <QCheckBox>
#include <QDialogButtonBox>
#include <QClipboard>
#include <QCloseEvent>
#include <QColor>
#include <QColorDialog>
#include <QComboBox>
#include <QEvent>
#include <QFileDialog>
#include <QFileInfo>
#include <QFont>
#include <QFormLayout>
#include <QFrame>
#include <QGridLayout>
#include <QGroupBox>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QIcon>
#include <QImage>
#include <QImageReader>
#include <QKeyEvent>
#include <QKeySequence>
#include <QLabel>
#include <QLayout>
#include <QLineEdit>
#include <QList>
#include <QMessageBox>
#include <QPaintEvent>
#include <QPainter>
#include <QPixmap>
#include <QPushButton>
#include <QRect>
#include <QResizeEvent>
#include <QScreen>
#include <QScrollArea>
#include <QSet>
#include <QSettings>
#include <QShortcut>
#include <QSignalBlocker>
#include <QSize>
#include <QSpinBox>
#include <QStringList>
#include <QStyle>
#include <QStyleHints>
#include <QElapsedTimer>
#include <QTabWidget>
#include <QTableWidget>
#include <QTimeEdit>
#include <QTimer>
#include <QTimerEvent>
#include <QToolButton>
#include <QVBoxLayout>
#include <QVariant>
#include <QWindow>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <tuple>
#include <utility>

namespace tz {

namespace {

QString q(const std::string &s)
{
    return QString::fromStdString(s);
}

// Rahmen um Vorschau und Sendebild; Rot heißt: Zuschauer sehen es.
QString monitorrahmen(bool rot)
{
    return QStringLiteral("#videomonitor { border: 4px solid %1; }").arg(rot ? QStringLiteral("#d01818") : QStringLiteral("#8a8a8a"));
}

// Alles, was Ergebnis, Wertung und Siegerehrung an Entscheidungen zeigen, als
// Text zum Vergleichen; leer, solange das Ergebnis nicht steht. Namen gehören
// nicht dazu: Eine Schreibkorrektur braucht keine neue Freigabe.
QString ergebnisstand(const Veranstaltung &v, const Turnier &eigenes)
{
    if (!videoErgebnisSteht(v, eigenes))
        return QString();
    const Turnierendstand stand = endstandDesTurniers(v, eigenes);
    const Turnier &t = *stand.getanzt; // gemeinsam getanzt: Runden und Meldungen des führenden
    QStringList aus;
    for (const Ergebniszeile &z : stand.ergebnis.zeilen) {
        int starter = 0;
        for (const Meldung &m : t.meldungen)
            if (m.startnummer == z.startnummer)
                starter = m.starterId;
        aus << QStringLiteral("%1/%2:%3-%4,%5,%6").arg(z.startnummer).arg(starter).arg(z.platz.von).arg(z.platz.bis)
                   .arg(static_cast<int>(z.status)).arg(z.letzteRunde);
    }
    for (const Runde &r : t.runden) {
        if (istAjsRunde(r) && istPlatzierungsrunde(r))
            for (const AjsPaarergebnis &p : werteAjsRunde(t, r).paare)
                for (const AjsTanzergebnis &tanz : p.taenze)
                    aus << QString::number(tanz.summe) + QLatin1Char('/') + QString::number(tanz.tanzplatz);
        if (erfassungsart(r) != Erfassungsart::Plaetze)
            continue;
        const Endrundenauswertung e = werteEndrundeImTurnier(t, r);
        for (const std::vector<double> &tanz : e.ergebnis.tanzplaetze)
            for (double platz : tanz)
                aus << QString::number(platz);
    }
    return aus.join(QLatin1Char(' '));
}

// Eintrag mit den Daten `daten` wählen; sonst `vorgabe` (Index, -1 = keiner).
void waehleNachDaten(QComboBox *box, const QVariant &daten, int vorgabe)
{
    int i = daten.isValid() ? box->findData(daten) : -1;
    if (i < 0)
        i = std::min(vorgabe, box->count() - 1);
    box->setCurrentIndex(i);
}

int datenInt(const QComboBox *box, int ersatz)
{
    const QVariant d = box->currentData();
    return d.isValid() ? d.toInt() : ersatz;
}

} // namespace

// ---------------------------------------------------------------------------
// VideoAusgabe
// ---------------------------------------------------------------------------

VideoAusgabe::VideoAusgabe(QWidget *eltern)
    : QWidget(eltern)
{
    setAttribute(Qt::WA_OpaquePaintEvent);
    setMinimumSize(320, 180);
    setFocusPolicy(Qt::StrongFocus);
    m_zeit.start();
}

void VideoAusgabe::zeige(const Videoszene &s, const Videogestaltung &g)
{
    m_gestaltung = g;
    m_ablauf.zeige(s, m_bewegt && g.bewegung && isVisible(), jetzt());
    takte();
    fordereBild();
}

void VideoAusgabe::setzeTestbild(const QString &text)
{
    m_testbild = text;
    takte();
    fordereBild();
}

void VideoAusgabe::takte()
{
    const bool bewegt = m_ablauf.laeuft() || !m_testbild.isEmpty();
    if (m_flaeche ? bewegt || !zeigtVideo() : !bewegt && !zeigtVideo()) {
        m_takt.stop();
    } else if (!m_takt.isActive()) {
        // Etwas schneller als der Bildschirm: Mit 16 ms fehlten bei 50 Hz Bilder.
        const double hz = screen() ? screen()->refreshRate() : 60.0;
        m_takt.start(std::clamp(static_cast<int>(1000.0 / std::max(hz, 24.0)) - 1, 4, 16), Qt::PreciseTimer, this);
    }
}

void VideoAusgabe::fordereBild()
{
    if (m_flaeche)
        m_flaeche->fordereBild();
    else
        update();
}

void VideoAusgabe::schalteWeiter()
{
    m_ablauf.weiter(jetzt());
    takte();
}

void VideoAusgabe::timerEvent(QTimerEvent *e)
{
    if (e->timerId() == m_takt.timerId()) {
        const bool bewegt = laeuft() || !m_testbild.isEmpty();
        schalteWeiter();
        if (bewegt || (zeigtVideo() && m_gestaltung.video->nummer() != m_videonummer))
            fordereBild();
    } else if (e->timerId() == m_wacht.timerId()) {
        // Verdeckte Fenster bekommen keinen Bildwechsel; der Ablauf geht trotzdem weiter.
        if (laeuft()) {
            schalteWeiter();
            fordereBild();
        }
        const QWindow *fenster = window()->windowHandle();
        if (m_flaeche)
            m_flaeche->pruefe(isVisible() && fenster && fenster->isExposed());
    } else {
        QWidget::timerEvent(e);
    }
}

bool VideoAusgabe::setzeZeichenweg(Zeichenweg w, QString *grund)
{
    if (w == zeichenweg())
        return true;
    if (w == Zeichenweg::Grafikkarte) {
        QString warum;
        VideoGpuflaeche *f = VideoGpuflaeche::erzeuge(
            [this](QImage &bild) {
                schalteWeiter();
                const qreal dpr = devicePixelRatio();
                if (bild.size() != (QSizeF(size()) * dpr).toSize())
                    bild.fill(Qt::black); // sonst bliebe ein Rand unbemalt
                bild.setDevicePixelRatio(dpr);
                QPainter p(&bild);
                male(p);
            },
            this, &warum);
        if (!f) {
            if (grund)
                *grund = warum;
            return false;
        }
        m_flaeche = f;
        f->setCursor(cursor());
        // Der Bildwechsel gibt den Takt.
        connect(f, &VideoGpuflaeche::bildGezeigt, this, [this] {
            if (laeuft() || !m_testbild.isEmpty())
                fordereBild();
        });
        // Verzögert: Das Signal kommt aus der Fläche, die hier gelöscht wird.
        connect(f, &VideoGpuflaeche::ausgefallen, this, [this, f](const QString &warumWeg) {
            if (m_flaeche != f)
                return; // inzwischen von Hand umgeschaltet
            setzeZeichenweg(Zeichenweg::Prozessor);
            emit zeichenwegGefallen(warumWeg);
        }, Qt::QueuedConnection);
        m_rahmen = createWindowContainer(f, this);
        m_rahmen->setFocusPolicy(Qt::NoFocus);
        m_rahmen->setGeometry(rect());
        m_rahmen->show();
        m_wacht.start(250, this);
    } else {
        m_wacht.stop();
        m_flaeche = nullptr;
        delete m_rahmen; // samt Fläche
        m_rahmen = nullptr;
        if (isVisible())
            repaint(); // gleich, damit keine Lücke entsteht
    }
    takte(); // Takt des neuen Wegs
    fordereBild();
    return true;
}

bool VideoAusgabe::event(QEvent *e)
{
    if (e->type() == QEvent::CursorChange && m_flaeche)
        m_flaeche->setCursor(cursor());
    return QWidget::event(e);
}

void VideoAusgabe::resizeEvent(QResizeEvent *e)
{
    if (m_rahmen)
        m_rahmen->setGeometry(rect());
    QWidget::resizeEvent(e);
}

void VideoAusgabe::paintEvent(QPaintEvent *)
{
    // Bis die Grafikkarte ihr erstes Bild zeigt, malt noch der Prozessor.
    if (m_flaeche && m_flaeche->zeigtBild())
        return;
    QPainter p(this);
    male(p);
}

void VideoAusgabe::male(QPainter &p)
{
    QElapsedTimer uhrwerk;
    uhrwerk.start();
    if (m_gestaltung.video)
        m_videonummer = m_gestaltung.video->hole(&m_gestaltung.videobild);
    p.fillRect(rect(), Qt::black);
    // 16:9 eingepasst, Rest schwarz.
    int b = width();
    int h = b * 9 / 16;
    if (h > height()) {
        h = height();
        b = h * 16 / 9;
    }
    const QRect flaeche((width() - b) / 2, (height() - h) / 2, b, h);
    if (!m_testbild.isEmpty()) {
        const double hz = screen() ? std::max(screen()->refreshRate(), 1.0) : 60.0;
        zeichneTestbild(p, flaeche, static_cast<qint64>(jetzt() * hz / 1000.0), hz, m_testbild, m_gestaltung);
    } else {
        m_ablauf.male(p, flaeche, m_gestaltung, jetzt());
    }
    if (m_hilfslinien)
        zeichneSicherheitsraender(p, flaeche);
    if (laeuft())
        m_zeichnenMs = std::max(m_zeichnenMs * 0.98, static_cast<double>(uhrwerk.nsecsElapsed()) / 1e6);
    if (m_messung) {
        m_messung->zeichnenNs << uhrwerk.nsecsElapsed();
        m_messung->fertigNs << std::chrono::steady_clock::now().time_since_epoch().count();
    }
}

void VideoAusgabe::keyPressEvent(QKeyEvent *e)
{
    if (e->key() == Qt::Key_Escape && isWindow()) {
        close();
        return;
    }
    QWidget::keyPressEvent(e);
}

void VideoAusgabe::closeEvent(QCloseEvent *e)
{
    if (darfSchliessen && !darfSchliessen()) {
        e->ignore();
        return;
    }
    emit geschlossen();
    QWidget::closeEvent(e);
}

namespace {

// Zahlenfeld, dessen Pfeile wie ◀ ▶ blättern. Eintippen ändert nur die Auswahl.
class Schrittfeld : public QSpinBox {
public:
    explicit Schrittfeld(std::function<void(int)> schritt)
        : m_schritt(std::move(schritt))
    {
    }
    void stepBy(int d) override { m_schritt(d); }

private:
    std::function<void(int)> m_schritt;
};

} // namespace

// ---------------------------------------------------------------------------
// VideoSteuerung
// ---------------------------------------------------------------------------

VideoSteuerung::VideoSteuerung(const Veranstaltung &v, QWidget *eltern)
    : QDialog(eltern)
    , m_v(v)
{
    setWindowTitle(tr("Videoausgabe"));
    setModal(false);
    // Dialoge haben unter Windows von sich aus keinen Maximieren-Knopf.
    setWindowFlag(Qt::WindowMaximizeButtonHint);
    ladeEinstellungen();

    auto *haupt = new QHBoxLayout(this);

    // --- links: Auswahl und Einblendungen ---
    auto *linkeSpalte = new QWidget;
    auto *links = new QVBoxLayout(linkeSpalte);
    links->setContentsMargins(0, 0, 0, 0);
    auto *form = new QFormLayout;
    m_form = form;
    m_tagFilter = new QComboBox;
    m_tagFilter->setObjectName(QStringLiteral("videotagfilter"));
    m_tagFilter->setToolTip(tr("Nur Turniere dieses Tages zur Wahl stellen"));
    m_tagFilter->setAccessibleName(tr("Tag"));
    m_flaechenFilter = new QComboBox;
    m_flaechenFilter->setObjectName(QStringLiteral("videoflaechenfilter"));
    m_flaechenFilter->setToolTip(tr("Nur Turniere auf dieser Fläche zur Wahl stellen"));
    m_flaechenFilter->setAccessibleName(tr("Fläche"));
    m_filterZeile = new QHBoxLayout;
    m_filterZeile->setContentsMargins(0, 0, 0, 0);
    for (QComboBox *box : {m_tagFilter, m_flaechenFilter}) {
        box->setMinimumContentsLength(8);
        box->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        m_filterZeile->addWidget(box, 1);
    }
    m_turnier = new QComboBox;
    m_turnier->setObjectName(QStringLiteral("videoturnier"));
    m_runde = new QComboBox;
    m_tanz = new QComboBox;
    m_gruppe = new Schrittfeld([this](int d) { blaettereAmSchirm(QStringLiteral("gruppe"), d); });
    m_gruppe->setObjectName(QStringLiteral("videoschritt-gruppe"));
    m_paar = new QComboBox;
    m_offizieller = new QComboBox;
    m_platz = new QComboBox;
    m_platz->setPlaceholderText(tr("erst nach Auswertung der Endrunde"));
    m_seite = new Schrittfeld([this](int d) { blaettereAmSchirm(QStringLiteral("seite"), d); });
    m_seite->setObjectName(QStringLiteral("videoschritt-seite"));
    m_seite->setRange(1, 1);
    m_gruppe->setRange(1, 1);
    m_text1 = new QLineEdit;
    m_text2 = new QLineEdit;
    m_text1->setPlaceholderText(tr("erste Zeile"));
    m_text2->setPlaceholderText(tr("zweite Zeile"));
    for (QComboBox *box : {m_turnier, m_runde, m_tanz, m_paar, m_offizieller, m_platz}) {
        box->setMinimumContentsLength(24);
        // Lange Einträge dürfen die Spalte nicht verbreitern.
        box->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    }

    // Auswahlliste mit Zurück-/Vor-Knöpfen.
    auto mitSchritten = [this](QComboBox *box, const QString &feld) {
        auto *zeile = new QHBoxLayout;
        zeile->setContentsMargins(0, 0, 0, 0);
        auto *zurueck = new QToolButton;
        zurueck->setText(QStringLiteral("◀"));
        zurueck->setToolTip(tr("Vorheriger Eintrag"));
        auto *vor = new QToolButton;
        vor->setText(QStringLiteral("▶"));
        vor->setToolTip(tr("Nächster Eintrag"));
        zurueck->setObjectName(QStringLiteral("videoschritt-%1-zurueck").arg(feld));
        vor->setObjectName(QStringLiteral("videoschritt-%1-vor").arg(feld));
        connect(zurueck, &QToolButton::clicked, this, [this, feld] { blaettereAmSchirm(feld, -1); });
        connect(vor, &QToolButton::clicked, this, [this, feld] { blaettereAmSchirm(feld, 1); });
        zeile->addWidget(box, 1);
        zeile->addWidget(zurueck);
        zeile->addWidget(vor);
        return zeile;
    };
    // Zeile mit Beschriftung, deren Kürzel in das Feld springt.
    auto reihe = [form](const QString &text, QWidget *feld, QLayout *inhalt) {
        auto *l = new QLabel(text);
        l->setBuddy(feld);
        if (inhalt)
            form->addRow(l, inhalt);
        else
            form->addRow(l, feld);
    };
    reihe(tr("Filter:"), m_tagFilter, m_filterZeile);
    // Neben der Auswahl, sichtbar nur, wenn im Turnier schon etwas anderes läuft.
    auto mitSprung = [](QComboBox *box, QPushButton *knopf) {
        auto *zeile = new QHBoxLayout;
        zeile->setContentsMargins(0, 0, 0, 0);
        box->setMinimumContentsLength(10);
        knopf->hide();
        zeile->addWidget(box, 1);
        zeile->addWidget(knopf);
        return zeile;
    };
    m_zumTurnier = new QPushButton(tr("Zum laufenden"));
    m_zurRunde = new QPushButton;
    connect(m_zumTurnier, &QPushButton::clicked, this, [this] { setzeTurnier(anderesLaufendesTurnier()); });
    connect(m_zurRunde, &QPushButton::clicked, this, [this] {
        if (const int i = m_runde->findData(andereLaufendeRunde()); i >= 0)
            m_runde->setCurrentIndex(i);
    });
    reihe(tr("&Turnier:"), m_turnier, mitSprung(m_turnier, m_zumTurnier));
    reihe(tr("&Runde:"), m_runde, mitSprung(m_runde, m_zurRunde));
    reihe(tr("T&anz:"), m_tanz, mitSchritten(m_tanz, QStringLiteral("tanz")));
    form->addRow(tr("Gruppe:"), m_gruppe);
    reihe(tr("&Paar:"), m_paar, mitSchritten(m_paar, QStringLiteral("paar")));
    reihe(tr("&Offizieller:"), m_offizieller, mitSchritten(m_offizieller, QStringLiteral("offizieller")));
    reihe(tr("P&latz:"), m_platz, mitSchritten(m_platz, QStringLiteral("platz")));
    m_freigabe = new QComboBox;
    m_freigabe->addItem(tr("gesperrt, vor dem Senden fragen"), static_cast<int>(Freigabe::Gesperrt));
    m_freigabe->addItem(tr("Siegerehrung, Platz für Platz"), static_cast<int>(Freigabe::Siegerehrung));
    m_freigabe->addItem(tr("alles frei"), static_cast<int>(Freigabe::Alles));
    m_freigabe->setMinimumContentsLength(24);
    m_freigabe->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    m_freigabe->setToolTip(tr("Vor der Freigabe fragt „Auf Sendung“ nach, und das Stream Deck sendet das Ergebnis nicht. "
                              "„Siegerehrung“ gibt nur die Plätze einzeln frei; ist Platz 1 gezeigt, ist alles frei. "
                              "Nach einer Korrektur ist wieder gesperrt."));
    reihe(tr("Er&gebnis:"), m_freigabe, nullptr);
    form->addRow(tr("Se&ite:"), m_seite);
    // Pause: Uhrzeit und was danach kommt.
    m_pauseAn = new QCheckBox;
    m_pauseAn->setToolTip(tr("Uhrzeit auf der Pausentafel zeigen"));
    m_pauseAn->setAccessibleName(m_pauseAn->toolTip());
    m_pauseBis = new QTimeEdit;
    m_pauseBis->setDisplayFormat(QStringLiteral("HH:mm"));
    m_pauseBis->setEnabled(false);
    m_pauseBis->setWrapping(true);
    m_pauseMit = new QComboBox;
    m_pauseMit->setEditable(true);
    m_pauseMit->setInsertPolicy(QComboBox::NoInsert);
    m_pauseMit->setMinimumContentsLength(10);
    m_pauseMit->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    m_pauseMit->lineEdit()->setPlaceholderText(tr("mit …"));
    m_pauseMit->setToolTip(tr("Was nach der Pause kommt; auswählen oder selbst schreiben, darf leer bleiben"));
    auto *pauseZeile = new QHBoxLayout;
    pauseZeile->setContentsMargins(0, 0, 0, 0);
    pauseZeile->addWidget(m_pauseAn);
    pauseZeile->addWidget(m_pauseBis);
    pauseZeile->addWidget(m_pauseMit, 1);
    reihe(tr("Pause, &weiter:"), m_pauseAn, pauseZeile);
    form->addRow(tr("Infotext &1:"), m_text1);
    form->addRow(tr("Infotext &2:"), m_text2);
    links->addLayout(form);

    m_vorschauAn = QSettings().value(QStringLiteral("video/vorschaumodus"), false).toBool();
    auto *knoepfe = new QGroupBox;
    m_knopfkasten = knoepfe;
    auto *knopfspalte = new QVBoxLayout(knoepfe);
    auto *raster = new QGridLayout;
    raster->setVerticalSpacing(4); // die Überschriften kosten auf kleinen Bildschirmen Höhe
    m_bilder = new QButtonGroup(this);
    m_bilder->setExclusive(false); // höchstens eine gewählt, aber abwählbar
    [[maybe_unused]] QFont fett = font();
    fett.setBold(true);
    fett.setPointSizeF(fett.pointSizeF() * 1.15);
    int zeile = 0;
    for (const Videoknopfgruppe &gruppe : videoknopfgruppen()) {
        raster->addWidget(videogruppentitel(gruppe.name), zeile++, 0, 1, 3);
        for (qsizetype i = 0; i < gruppe.bilder.size(); ++i) {
            const Videobild b = gruppe.bilder.at(i);
            auto *k = new QPushButton(videobildName(b));
            k->setCheckable(true);
            k->setAccessibleName(videobildName(b));
            auto *taste = new QShortcut(this);
            taste->setAutoRepeat(false); // gehalten ginge die Einblendung an und aus
            connect(taste, &QShortcut::activated, this, [this, b] { druecke(b); });
            m_tasten.insert(static_cast<int>(b), taste);
#ifndef Q_OS_MACOS // höhere Knöpfe zeichnet macOS als alte Rechtecke
            k->setMinimumHeight(36);
            k->setFont(fett);
#endif
            m_bilder->addButton(k, static_cast<int>(b));
            raster->addWidget(k, zeile + static_cast<int>(i / 3), static_cast<int>(i % 3));
        }
        zeile += static_cast<int>((gruppe.bilder.size() + 2) / 3);
    }
    {
        const Videotasten tasten = ladeVideotasten();
        for (auto it = tasten.begin(); it != tasten.end(); ++it)
            m_tasten.value(static_cast<int>(it.key()))->setKey(it.value());
    }
    auto *modus = new QCheckBox(tr("&Vorschau-Modus"));
    modus->setObjectName(QStringLiteral("videovorschaumodus"));
    modus->setToolTip(tr("Mit Haken legen Knöpfe und Tasten eine Einblendung erst in die Vorschau, „Auf Sendung“ zeigt sie.\n"
                         "Ohne Haken blenden sie direkt ein und beim zweiten Druck wieder aus."));
    modus->setChecked(m_vorschauAn);
    connect(modus, &QCheckBox::toggled, this, [this](bool an) {
        QSettings().setValue(QStringLiteral("video/vorschaumodus"), an);
        setzeVorschaumodus(an);
    });
    auto *tastenwahl = new QPushButton(tr("Tasten&kürzel …"));
    tastenwahl->setToolTip(tr("Eigene Tasten für die Einblendungen festlegen"));
    connect(tastenwahl, &QPushButton::clicked, this, [this] { waehleTasten(); });
    auto *moduszeile = new Umbruchzeile;
    moduszeile->addWidget(modus);
    moduszeile->addStretch();
    moduszeile->addWidget(tastenwahl);
    knopfspalte->addLayout(moduszeile);
    m_automatikAn = new QCheckBox(tr("A&utomatik ohne Bediener"));
    m_automatikAn->setObjectName(QStringLiteral("videoautomatik"));
    m_automatikAn->setToolTip(tr("Blendet nach dem Ablauf des Turniers von selbst ein und aus: Turnier und Runde, Einteilung, Qualifizierte,\n"
                                 "das nächste Turnier und das Ergebnis, sobald das Turnier abgeschlossen ist.\n"
                                 "Laufen mehrere Flächen, oben die Fläche wählen. Eine Einblendung von Hand beendet die Automatik."));
    connect(m_automatikAn, &QCheckBox::toggled, this, [this](bool an) { setzeAutomatik(an); });
    auto *warten = new QSpinBox;
    warten->setObjectName(QStringLiteral("videoautomatikwarten"));
    warten->setRange(0, 15);
    warten->setSuffix(tr(" min"));
    m_automatikWarten = std::clamp(QSettings().value(QStringLiteral("video/automatikWarten"), 2).toInt(), 0, 15);
    warten->setValue(m_automatikWarten);
    warten->setToolTip(tr("So lange wartet die Automatik, bis sie die Paare einer neuen Runde oder das Ergebnis\nnach dem Abschluss nennt. Der Saal soll es zuerst erfahren."));
    connect(warten, &QSpinBox::valueChanged, this, [this](int n) {
        QSettings().setValue(QStringLiteral("video/automatikWarten"), n);
        setzeAutomatikWartezeit(n);
    });
    auto *wartetext = new QLabel(tr("Entscheidungen nach"));
    wartetext->setBuddy(warten);
    auto *automatikzeile = new Umbruchzeile;
    automatikzeile->addWidget(m_automatikAn);
    automatikzeile->addStretch();
    automatikzeile->addWidget(wartetext);
    automatikzeile->addWidget(warten);
    knopfspalte->addLayout(automatikzeile);
    knopfspalte->addLayout(raster);
    links->addWidget(knoepfe);
    links->addStretch(1);
    m_linkeSpalte = linkeSpalte;
    m_linkerBereich = rollbar(linkeSpalte);
    haupt->addWidget(m_linkerBereich, 0);

    // --- rechts: Vorschau und Sendung, Hinweis, Hintergrund, Ausgabe ---
    auto *rechts = new QVBoxLayout;
    auto *monitore = new QGridLayout;
    m_monitore = monitore;
    auto monitor = [monitore](int spalte, QLabel *titel, VideoAusgabe *bild, QPushButton *k) {
        QFont f = titel->font();
        f.setBold(true);
        titel->setFont(f);
        bild->setMinimumSize(224, 180); // zwei nebeneinander passen so auch mit großer Schrift auf 1280 Punkte
        bild->setFocusPolicy(Qt::NoFocus);
        auto *kasten = new QFrame;
        kasten->setObjectName(QStringLiteral("videomonitor"));
        kasten->setStyleSheet(monitorrahmen(false));
        auto *innen = new QVBoxLayout(kasten);
        innen->setContentsMargins(4, 4, 4, 4);
        innen->addWidget(bild);
#ifndef Q_OS_MACOS // höhere Knöpfe zeichnet macOS als alte Rechtecke
        k->setMinimumHeight(48);
#endif
        monitore->addWidget(titel, 0, spalte);
        monitore->addWidget(kasten, 1, spalte);
        auto *zeile = new QHBoxLayout;
        zeile->addWidget(k, 1);
        monitore->addLayout(zeile, 2, spalte);
        monitore->setColumnStretch(spalte, 1);
        return std::pair(kasten, zeile);
    };
    m_vorschau = new VideoAusgabe;
    m_vorschau->setObjectName(QStringLiteral("videovorschau"));
    m_vorschau->setzeHilfslinien(QSettings().value(QStringLiteral("video/hilfslinien"), false).toBool());
    m_sendung = new VideoAusgabe;
    m_sendung->setObjectName(QStringLiteral("videosendung"));
    m_sendung->setzeBewegt(true); // die Vorschau zeigt gleich das fertige Bild
    m_sendetitel = new QLabel;
    m_sendetitel->setObjectName(QStringLiteral("videosendetitel"));
    m_sendetitel->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred); // ein langer Titel darf das Fenster nicht verbreitern
    m_senden = new QPushButton;
    m_senden->setObjectName(QStringLiteral("videosenden"));
    m_weg = new QPushButton(tr("Ausblenden"));
    m_weg->setShortcut(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_Return));
    m_weg->setToolTip(tr("Einblendung aus der Ausgabe nehmen, nur der Hintergrund bleibt (%1)")
                          .arg(m_weg->shortcut().toString(QKeySequence::NativeText)));
    auto *vorschautitel = new QLabel(tr("Vorschau"));
    const auto [vorschaukasten, vorschauzeile] = monitor(0, vorschautitel, m_vorschau, m_senden);
    m_vorschauzeile = vorschauzeile;
    m_nurVorschau = {vorschautitel, vorschaukasten};
    std::tie(m_sendekasten, m_sendezeile) = monitor(1, m_sendetitel, m_sendung, m_weg);
    monitore->setRowStretch(1, 1);
    rechts->addLayout(monitore, 1);
    for (VideoAusgabe *a : {m_vorschau, m_sendung})
        a->setFocusPolicy(Qt::ClickFocus); // hierhin geht der Tastenfokus nach jeder Auswahl
    // Feste Höhe: Ein neuer Hinweis darf die Knöpfe nicht unter dem Mauszeiger verschieben.
    m_hinweis = new QLabel;
    m_hinweis->setObjectName(QStringLiteral("videohinweis"));
    m_hinweis->setWordWrap(true);
    m_hinweis->setTextFormat(Qt::RichText);
    m_hinweis->setAlignment(Qt::AlignLeft | Qt::AlignTop);
    auto *hinweisfeld = new QScrollArea;
    hinweisfeld->setWidget(m_hinweis);
    hinweisfeld->setWidgetResizable(true);
    hinweisfeld->setFrameShape(QFrame::NoFrame);
    hinweisfeld->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    hinweisfeld->setFixedHeight(fontMetrics().lineSpacing() * 3 + 8);
    m_hinweisWeg = new QPushButton(tr("Gelesen"));
    m_hinweisWeg->setToolTip(tr("Erledigte Meldungen entfernen"));
    connect(m_hinweisWeg, &QPushButton::clicked, this, [this] {
        m_zeichenhinweis.clear();
        m_sendehinweis.clear();
        m_fernhinweis.clear();
        m_freigabehinweis.clear();
        m_automatikhinweis.clear();
        zeigeHinweise();
    });
    auto *hinweiszeile = new QHBoxLayout;
    hinweiszeile->addWidget(hinweisfeld, 1);
    hinweiszeile->addWidget(m_hinweisWeg, 0, Qt::AlignTop);
    rechts->addLayout(hinweiszeile);

    // Reiter statt Kästen untereinander: Das Fenster passt so auch auf kleine Bildschirme.
    auto *reiter = new QTabWidget;
    auto *hg = new QWidget;
    auto *hgSpalte = new QVBoxLayout(hg);
    auto *hgZeile = new Umbruchzeile;
    hgSpalte->addLayout(hgZeile);
    m_hintergrund = new QComboBox;
    m_hintergrund->setObjectName(QStringLiteral("videohintergrund"));
    m_hintergrund->addItem(tr("Key-Farbe"), static_cast<int>(Videohintergrund::Keyfarbe));
    m_hintergrund->addItem(tr("Schwarz"), static_cast<int>(Videohintergrund::Schwarz));
    m_hintergrund->addItem(tr("Bild"), static_cast<int>(Videohintergrund::Bild));
    m_hintergrund->setCurrentIndex(m_hintergrund->findData(static_cast<int>(m_gestaltung.hintergrund)));
    m_hintergrund->setToolTip(tr("Was hinter den Einblendungen steht.\n"
                                 "Key-Farbe: Das Videoprogramm macht diese Farbe durchsichtig, die Zuschauer sehen dort das Kamerabild.\n"
                                 "Schwarz oder Bild: Der Hintergrund bleibt auch im Videoprogramm stehen."));
    m_farbe = new QPushButton(tr("&Farbe …"));
    m_farbe->setObjectName(QStringLiteral("videokeyfarbe"));
    m_farbe->setToolTip(tr("Key-Farbe wählen. Im Videoprogramm dieselbe Farbe einstellen, sonst bleibt sie sichtbar.\n"
                           "Sie darf in Balken, Logos und Flaggen nicht vorkommen."));
    m_bildwahl = new QPushButton(tr("&Bild …"));
    auto *uhrZusatz = new QCheckBox(tr("&Uhr immer zeigen"));
    uhrZusatz->setChecked(m_gestaltung.uhrZusatz);
    hgZeile->addWidget(m_hintergrund);
    hgZeile->addWidget(m_farbe);
    hgZeile->addWidget(m_bildwahl);
    hgZeile->addWidget(uhrZusatz);
    m_eckeAn = new QCheckBox(tr("Tanz stehen lassen"));
    m_eckeAn->setToolTip(tr("Kleine Tafel oben links mit Tanz, Runde und Fortschritt, unabhängig von den Einblendungen.\n"
                            "Sie beginnt mit dem gewählten Tanz und folgt jeder gesendeten Einblendung „Tanz“."));
    connect(m_eckeAn, &QCheckBox::toggled, this, [this](bool an) { schalteEcke(an); });
    hgZeile->addWidget(m_eckeAn);
    auto *bewegung = new QCheckBox(tr("Animatione&n"));
    bewegung->setToolTip(tr("Einblendungen bewegt ein- und ausblenden. Ausschalten, wenn der Rechner ruckelt."));
    bewegung->setChecked(m_gestaltung.bewegung);
    hgZeile->addWidget(bewegung);
    hgZeile->addStretch();
    // Farben und Logo der Veranstaltung.
    auto *farbZeile = new Umbruchzeile;
    auto farbknopf = [this, farbZeile](const QString &text, QColor Videogestaltung::*feld) {
        auto *k = new QPushButton(text);
        m_stilknoepfe << k;
        connect(k, &QPushButton::clicked, this, [this, text, feld] {
            const QColor c = QColorDialog::getColor(m_gestaltung.*feld, this, text);
            if (!c.isValid())
                return;
            m_gestaltung.*feld = c;
            merkeFarben();
        });
        farbZeile->addWidget(k);
    };
    farbknopf(tr("Balken links …"), &Videogestaltung::balkenVon);
    farbknopf(tr("Balken rechts …"), &Videogestaltung::balkenBis);
    farbknopf(tr("Akzent …"), &Videogestaltung::akzent);
    auto *logo = new QPushButton(tr("Logo …"));
    logo->setToolTip(tr("Erscheint auf weißer Platte in Bauchbinden, Listen und Tafeln"));
    connect(logo, &QPushButton::clicked, this, [this] {
        const QString pfad = QFileDialog::getOpenFileName(this, tr("Logo wählen"), QFileInfo(m_gestaltung.logoPfad).absolutePath(),
                                                          tr("Bilder (*.png *.jpg *.jpeg *.bmp)"));
        if (pfad.isEmpty())
            return;
        m_gestaltung.logoPfad = pfad;
        merkeFarben();
    });
    farbZeile->addWidget(logo);
    m_stilknoepfe << logo;
    auto *vorgabe = new QPushButton(tr("Vorgabe"));
    m_stilknoepfe << vorgabe;
    vorgabe->setToolTip(tr("Farben zurücksetzen und Logo entfernen"));
    connect(vorgabe, &QPushButton::clicked, this, [this] {
        const Videogestaltung g;
        m_gestaltung.balkenVon = g.balkenVon;
        m_gestaltung.balkenBis = g.balkenBis;
        m_gestaltung.akzent = g.akzent;
        m_gestaltung.logoPfad.clear();
        merkeFarben();
    });
    farbZeile->addWidget(vorgabe);
    farbZeile->addStretch();
    // Vorlage: eigene Gestaltung der Einblendungen, gehört zur Veranstaltung.
    auto *vorlagenZeile = new Umbruchzeile;
    auto *vorlagenText = new QLabel(tr("V&orlage:"));
    m_vorlagenwahl = new QComboBox;
    m_vorlagenwahl->setObjectName(QStringLiteral("videovorlagenwahl"));
    m_vorlagenwahl->setMinimumContentsLength(18);
    m_vorlagenwahl->setToolTip(tr("Aussehen der Einblendungen. Die Wahl gehört zur Veranstaltung und wandert mit ihrer Datei.\n"
                                  "Auf Sendung gilt sie erst mit dem nächsten Bild."));
    vorlagenText->setBuddy(m_vorlagenwahl);
    connect(m_vorlagenwahl, &QComboBox::activated, this, [this] { waehleVorlage(m_vorlagenwahl->currentData().toString()); });
    auto *vorlagenEditor = new QPushButton(tr("Vorlagen bearbeiten …"));
    vorlagenEditor->setToolTip(tr("Farben, Schrift, Logo und eigene Layouts je Einblendung; Vorlagen als Datei speichern und laden"));
    connect(vorlagenEditor, &QPushButton::clicked, this, [this] { oeffneVorlageneditor(); });
    auto *vorlagenLaden = new QPushButton(tr("Datei laden …"));
    connect(vorlagenLaden, &QPushButton::clicked, this, [this] {
        const QString pfad = QFileDialog::getOpenFileName(this, tr("Videovorlage laden"), videovorlagenOrdner(),
                                                          tr("Videovorlagen (*.%1)").arg(QLatin1String(kVideovorlageEndung)));
        QString fehler;
        if (!pfad.isEmpty() && !ladeVorlagendatei(pfad, &fehler))
            Systemmeldung::warning(this, tr("Videovorlage laden"), fehler);
    });
    vorlagenZeile->addWidget(vorlagenText);
    vorlagenZeile->addWidget(m_vorlagenwahl);
    vorlagenZeile->addWidget(vorlagenEditor);
    vorlagenZeile->addWidget(vorlagenLaden);
    vorlagenZeile->addStretch();
    hgSpalte->addLayout(vorlagenZeile);
    auto *grundZeile = new Umbruchzeile;
    auto *grundText = new QLabel(tr("Hintergrund der Vorlage:"));
    m_grundwahl = new QComboBox;
    m_grundwahl->setObjectName(QStringLiteral("videovorlagengrund"));
    m_grundwahl->addItem(tr("Bild zeigen"), static_cast<int>(Vorlagengrund::Bild));
    m_grundwahl->addItem(tr("ohne Bild"), static_cast<int>(Vorlagengrund::Ohne));
    if (Hintergrundvideo::vorhanden())
        m_grundwahl->addItem(tr("Video statt Bild"), static_cast<int>(Vorlagengrund::Video));
    m_grundwahl->setToolTip(tr("Das vollflächige Bild hinter Listen und Tafeln. „Ohne Bild“ steht dort das Kamerabild,\n"
                               "„Video statt Bild“ spielt eine Datei ohne Ton in Endlosschleife ab.\n"
                               "Qualifizierte, Ausgeschiedene und Ergebnis nach Tanz behalten das Bild: Das sind die offiziellen Blätter.\n"
                               "Auf Sendung gilt die Änderung mit dem nächsten Bild."));
    grundText->setBuddy(m_grundwahl);
    m_videowahl = new QPushButton(tr("Video wählen …"));
    m_videowahl->setObjectName(QStringLiteral("videodateiwahl"));
    m_videowahl->setVisible(Hintergrundvideo::vorhanden());
    m_grundwahl->setCurrentIndex(std::max(0, m_grundwahl->findData(static_cast<int>(m_vorlagengrund))));
    connect(m_grundwahl, &QComboBox::activated, this, [this] {
        const auto was = static_cast<Vorlagengrund>(datenInt(m_grundwahl, 0));
        if (was == Vorlagengrund::Video && !QFileInfo(m_videopfad).isFile())
            m_videowahl->click();
        else
            setzeVorlagengrund(was);
    });
    connect(m_videowahl, &QPushButton::clicked, this, [this] {
        const QString pfad = QFileDialog::getOpenFileName(this, tr("Hintergrundvideo wählen"), QFileInfo(m_videopfad).absolutePath(),
                                                          tr("Videos (*.mp4 *.m4v *.mov *.mkv *.webm *.avi *.mpg *.mpeg *.ts)"));
        // Abgebrochen: Es bleibt, was galt, auch in der Auswahl daneben.
        setzeVorlagengrund(pfad.isEmpty() ? m_vorlagengrund : Vorlagengrund::Video, pfad);
    });
    grundZeile->addWidget(grundText);
    grundZeile->addWidget(m_grundwahl);
    grundZeile->addWidget(m_videowahl);
    grundZeile->addStretch();
    hgSpalte->addLayout(grundZeile);
    auto *turnierZeile = new Umbruchzeile;
    auto *turnierText = new QLabel(tr("Nur dieses Turnier:"));
    m_turniervorlage = new QComboBox;
    m_turniervorlage->setObjectName(QStringLiteral("videoturniervorlage"));
    m_turniervorlage->setMinimumContentsLength(18);
    m_turniervorlage->setToolTip(tr("Eigene Vorlage für das gewählte Turnier, etwa der Satz der WDSF neben dem des DTV.\n"
                                    "Sie gilt für alle Einblendungen, solange dieses Turnier oben gewählt ist."));
    turnierText->setBuddy(m_turniervorlage);
    connect(m_turniervorlage, &QComboBox::activated, this, [this] { waehleTurniervorlage(m_turniervorlage->currentData().toString()); });
    m_vorschlag = new QPushButton;
    m_vorschlag->setObjectName(QStringLiteral("videovorschlag"));
    m_vorschlag->setToolTip(tr("Grafiksatz, der zu Verband und Turnierform passt; ein Klick wählt ihn für dieses Turnier."));
    connect(m_vorschlag, &QPushButton::clicked, this, [this] { waehleTurniervorlage(m_vorschlag->property("kennung").toString()); });
    turnierZeile->addWidget(turnierText);
    turnierZeile->addWidget(m_turniervorlage);
    turnierZeile->addWidget(m_vorschlag);
    turnierZeile->addStretch();
    hgSpalte->addLayout(turnierZeile);
    m_nurHier = new QLabel(nurHierText());
    m_nurHier->setObjectName(QStringLiteral("warnung"));
    m_nurHier->setWordWrap(true);
    m_nurHier->hide();
    hgSpalte->addWidget(m_nurHier);
    hgSpalte->addLayout(farbZeile);
    auto *autoZeile = new Umbruchzeile;
    auto *linien = new QCheckBox(tr("Sicherheitsränder in der Vorschau"));
    m_linien = linien;
    linien->setToolTip(tr("Weiß: 3,5 % Rand, gelb: 5 % Rand. Nur in der Vorschau, nie in der Ausgabe."));
    linien->setChecked(QSettings().value(QStringLiteral("video/hilfslinien"), false).toBool());
    connect(linien, &QCheckBox::toggled, this, [this](bool an) {
        QSettings().setValue(QStringLiteral("video/hilfslinien"), an);
        m_vorschau->setzeHilfslinien(an);
    });
    m_autoAn = new QCheckBox(tr("Bauchbinden von selbst ausblenden na&ch"));
    m_autoAn->setToolTip(tr("Gilt für Tanz, Paar, Offizielle, Infotext und Kiss and Cry. Siegerehrung, Listen und Tafeln bleiben stehen.\n"
                            "Deckt Kiss and Cry von selbst auf, zählt die Zeit ab dem letzten Feld."));
    m_aufdeckAn = new QCheckBox(tr("Kiss and Cry von selbst aufdecken, alle"));
    m_aufdeckAn->setToolTip(tr("Nach dem ersten „Auf Sendung“ folgen Kategorien, Gesamt und Platz im eingestellten Abstand.\n"
                               "Ohne Haken deckt jedes „Auf Sendung“ das nächste Feld auf."));
    m_aufdeckSek = new QSpinBox;
    m_aufdeckSek->setRange(1, 10);
    m_aufdeckSek->setSuffix(tr(" s"));
    m_aufdeckSek->setAccessibleName(tr("Sekunden je Feld"));
    m_autoSek = new QSpinBox;
    m_autoSek->setRange(2, 60);
    m_autoSek->setSuffix(tr(" s"));
    m_autoSek->setAccessibleName(tr("Sekunden bis zum Ausblenden"));
    autoZeile->addWidget(m_autoAn);
    autoZeile->addWidget(m_autoSek);
    autoZeile->addStretch();
    hgSpalte->addLayout(autoZeile);
    auto *blaetterZeile = new Umbruchzeile;
    auto *blaetterText = new QLabel(tr("Seiten von selbst &weiterblättern:"));
    m_blaetternWahl = new QComboBox;
    m_blaetternWahl->setObjectName(QStringLiteral("videoblaettern"));
    m_blaetternWahl->addItem(tr("Wertungsgericht"), static_cast<int>(Blaettern::Wertungsgericht));
    m_blaetternWahl->addItem(tr("alle Listen"), static_cast<int>(Blaettern::Alle));
    m_blaetternWahl->addItem(tr("nie"), static_cast<int>(Blaettern::Nie));
    m_blaetternWahl->setToolTip(tr("Auf Sendung folgt auf jede Seite die nächste und auf die letzte wieder die erste, bis etwas anderes gesendet wird."));
    blaetterText->setBuddy(m_blaetternWahl);
    m_blaetterSek = new QSpinBox;
    m_blaetterSek->setRange(3, 60);
    m_blaetterSek->setSuffix(tr(" s"));
    m_blaetterSek->setPrefix(tr("alle "));
    m_blaetterSek->setAccessibleName(tr("Sekunden je Seite"));
    blaetterZeile->addWidget(blaetterText);
    blaetterZeile->addWidget(m_blaetternWahl);
    blaetterZeile->addWidget(m_blaetterSek);
    blaetterZeile->addStretch();
    hgSpalte->addLayout(blaetterZeile);
    auto *weitere = new Umbruchzeile;
    weitere->addWidget(m_aufdeckAn);
    weitere->addWidget(m_aufdeckSek);
    weitere->addSpacing(16);
    m_namenAn = new QCheckBox(tr("Einteilung mit Namen"));
    m_namenAn->setToolTip(tr("Zeigt zur Gruppe die Paare mit Namen, seitenweise.\n"
                             "Ohne Haken stehen alle Startnummern der Gruppe auf einem Bild, darunter die nächste Gruppe."));
    weitere->addWidget(m_namenAn);
    weitere->addSpacing(16);
    weitere->addWidget(linien);
    weitere->addStretch();
    hgSpalte->addLayout(weitere);
    hgSpalte->addStretch(1);

    auto *ausgabeKasten = new QWidget;
    auto *ausSpalte = new QVBoxLayout(ausgabeKasten);
    auto *ausZeile = new QHBoxLayout;
    ausSpalte->addLayout(ausZeile);
    m_bildschirm = new QComboBox;
    m_bildschirm->setObjectName(QStringLiteral("videobildschirm"));
    m_bildschirm->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    m_bildschirm->setMinimumContentsLength(12); // wächst mit dem Fenster
    fuelleBildschirme();
    // Vorgabe: zuletzt benutzter, sonst der zweite Bildschirm, sonst Fenster.
    {
        const int zuletzt = m_bildschirm->findData(QSettings().value(QStringLiteral("video/bildschirm")));
        m_bildschirm->setCurrentIndex(zuletzt >= 0 ? zuletzt : QGuiApplication::screens().size() > 1 ? 3 : 0);
    }
    m_start = new QPushButton(tr("Ausgabe &starten"));
#ifndef Q_OS_MACOS // höhere Knöpfe zeichnet macOS als alte Rechtecke
    m_start->setMinimumHeight(40);
#endif
    ausZeile->addWidget(m_bildschirm, 1);
    ausZeile->addWidget(m_start);
    auto *wegZeile = new QHBoxLayout;
    m_testknopf = new QPushButton(tr("Testbild"));
    m_testknopf->setCheckable(true);
    m_testknopf->setObjectName(QStringLiteral("videotestbild"));
    m_testknopf->setToolTip(tr("Farbbalken, Pegel, Key-Feld und Laufbalken auf alle laufenden Ausgaben. Endet mit dem nächsten "
                               "„Auf Sendung“."));
    connect(m_testknopf, &QPushButton::clicked, this, [this](bool an) {
        // Farbbalken über dem Kamerabild: nur ohne Rückfrage, wenn sicher niemand zusieht.
        const bool rot = std::any_of(m_signale.begin(), m_signale.end(), [](const VideoSignalzeile *z) { return z->rotlicht(); });
        if (an && ausgabeAktiv() && (rot || m_sendewahl.bild != Videobild::Nichts || eckeAn())) {
            QMessageBox frage(QMessageBox::Warning, tr("Testbild senden"),
                              rot ? tr("Der Bildmischer sendet dieses Signal gerade.\nTestbild trotzdem senden?")
                                  : tr("Es steht etwas auf Sendung.\nDas Testbild deckt das ganze Bild zu. Trotzdem senden?"),
                              QMessageBox::NoButton, this);
            QPushButton *ja = frage.addButton(tr("&Testbild senden"), QMessageBox::DestructiveRole);
            QPushButton *nein = frage.addButton(tr("&Abbrechen"), QMessageBox::RejectRole);
            frage.setDefaultButton(nein);
            frage.setEscapeButton(nein);
            frage.exec();
            an = frage.clickedButton() == ja;
        }
        setzeTestbild(an);
    });
    wegZeile->addStretch(1);
    m_zeichenmit = new QComboBox;
    m_zeichenmit->addItem(tr("normal"), static_cast<int>(Zeichenweg::Prozessor));
    m_zeichenmit->addItem(tr("im Takt des Bildschirms"), static_cast<int>(Zeichenweg::Grafikkarte));
    m_zeichenmit->setCurrentIndex(m_zeichenmit->findData(static_cast<int>(m_zeichenweg)));
    m_zeichenmit->setToolTip(tr("Nur für die Bildschirmausgabe, wirkt sofort. „Im Takt des Bildschirms“ zeigt die Bilder über die "
                                "Grafikkarte, das macht Bewegungen gleichmäßiger. Das Bild ist dasselbe. Fällt die "
                                "Grafikkarte aus, geht es von selbst normal weiter."));
    auto *wegText = new QLabel(tr("Bewegung:"));
    wegText->setBuddy(m_zeichenmit);
    wegZeile->addWidget(wegText);
    wegZeile->addWidget(m_zeichenmit);
    ausSpalte->addLayout(wegZeile);
    ausSpalte->addStretch(1);

    // NDI, OMT, SDI, Key/Fill: jeder Weg für sich, auch mehrere zugleich.
    auto *signale = new QWidget;
    auto *signalSpalte = new QVBoxLayout(signale);
    signalSpalte->setContentsMargins(6, 9, 2, 9); // schmal, damit neben dem Rollbalken alles Platz hat
    for (const auto art : {VideoSignalzeile::Art::Sdi, VideoSignalzeile::Art::Ndi, VideoSignalzeile::Art::Omt, VideoSignalzeile::Art::Browser, VideoSignalzeile::Art::Schirme}) {
        auto *z = new VideoSignalzeile(art);
        m_signale << z;
        signalSpalte->addWidget(z);
        connect(z, &VideoSignalzeile::beginnt, this, [this] { beginneErsteAusgabe(); });
        connect(z, &VideoSignalzeile::endeGewuenscht, this, [this, z] {
            if (darfEnden())
                z->beende();
        });
        connect(z, &VideoSignalzeile::geaendert, this, [this] { ausgabeGeaendert(); });
    }
    signalSpalte->addStretch(1);
    reiter->addTab(ausgabeKasten, tr("Bildschirm"));
    auto *signalRolle = new QScrollArea; // fünf Wege: auf kleinen Bildschirmen rollen statt das Fenster zu strecken
    signalRolle->setFrameShape(QFrame::NoFrame);
    signalRolle->setWidgetResizable(true);
    signalRolle->setWidget(signale);
    signalRolle->setMinimumHeight(150);
    signale->setAutoFillBackground(false);
    signalRolle->viewport()->setAutoFillBackground(false);
    reiter->addTab(signalRolle, tr("SDI, NDI, OMT, OBS/vMix"));
    // Die Zeilen brechen um; wird es dabei zu hoch, rollt der Reiter (passt so auch mit breiter Schrift auf 1280).
    reiter->addTab(rollbar(hg), tr("Darstellung"));
    connect(reiter, &QTabWidget::currentChanged, this, [this, reiter, signalRolle] {
        if (reiter->currentWidget() == signalRolle)
            for (VideoSignalzeile *z : m_signale)
                z->sucheGeraete();
    });

    auto *fernKasten = new QWidget;
    auto *fernSpalte = new QVBoxLayout(fernKasten);
    auto *fernZeile = new QHBoxLayout;
    fernSpalte->addLayout(fernZeile);
    m_fernAn = new QCheckBox(tr("&Einschalten"));
    m_fernAn->setToolTip(tr("Nimmt Befehle von Programmen auf diesem Rechner an, solange dieses Fenster offen ist."));
    m_fernAdressen = new QPushButton(tr("A&dressen für die Tasten …"));
    m_fernSeite = new QPushButton(tr("&Bedienseite …"));
    m_fernSeite->setToolTip(tr("Bedienung im Browser mit Vorschau und Sendebild, auch an einem anderen Rechner oder Tablet."));
    m_fernFreigabe = new QCheckBox(tr("Ergebnisse auch von der Bedienseite freigeben"));
    m_fernFreigabe->setToolTip(tr("Ohne Haken gibt nur dieses Fenster Ergebnisse frei. Mit Haken fragt die Bedienseite vor dem Senden "
                                  "nach, so wie hier „Auf Sendung“. Für Stream-Deck-Tasten ändert sich nichts."));
    m_fernStand = new QLabel;
    m_fernStand->setWordWrap(true);
    m_fernNetz = new QCheckBox(tr("Auch aus dem Netz erreichbar"));
    m_fernNetz->setToolTip(tr("Für Steuerpulte an anderen Rechnern der Produktion. Wer die Adresse mit dem Schlüssel kennt, kann "
                              "Einblendungen senden; die Übertragung ist nicht verschlüsselt. Nur im eigenen Produktionsnetz "
                              "einschalten, nicht im WLAN der Halle."));
    fernZeile->addWidget(m_fernAn);
    fernZeile->addWidget(m_fernNetz);
    fernZeile->addStretch(1);
    auto *fernKnoepfe = new QHBoxLayout;
    fernSpalte->addLayout(fernKnoepfe);
    fernKnoepfe->addWidget(m_fernSeite);
    fernKnoepfe->addWidget(m_fernAdressen);
    fernKnoepfe->addStretch(1);
    fernSpalte->addWidget(m_fernFreigabe);
    fernSpalte->addWidget(m_fernStand);
    fernSpalte->addStretch(1);
    reiter->addTab(fernKasten, tr("Fernsteuerung"));
    reiter->setCornerWidget(m_testknopf); // gilt für alle Wege, also in jedem Reiter erreichbar
    rechts->addWidget(reiter);
    haupt->addLayout(rechts, 1);

    m_uhrTakt = new QTimer(this);
    m_uhrTakt->setInterval(1000);
    connect(m_uhrTakt, &QTimer::timeout, this, [this] { uhrTakt(); });
    m_autoAus = new QTimer(this);
    m_autoAus->setSingleShot(true);
    connect(m_autoAus, &QTimer::timeout, this, [this] { nimmWeg(); });
    m_aufdecken = new QTimer(this);
    m_aufdecken->setSingleShot(true);
    connect(m_aufdecken, &QTimer::timeout, this, [this] { deckeAuf(); });
    m_blaettern = new QTimer(this);
    m_blaettern->setSingleShot(true);
    connect(m_blaettern, &QTimer::timeout, this, [this] { blaettereWeiter(); });
    {
        QSettings s;
        const int was = m_blaetternWahl->findData(s.value(QStringLiteral("video/blaettern"), static_cast<int>(Blaettern::Wertungsgericht)).toInt());
        m_blaetternWahl->setCurrentIndex(std::max(0, was));
        m_blaetterSek->setValue(s.value(QStringLiteral("video/blaetterSekunden"), 8).toInt());
        const auto geaendert = [this] {
            const auto wahl = static_cast<Blaettern>(m_blaetternWahl->currentData().toInt());
            m_blaetterSek->setEnabled(wahl != Blaettern::Nie);
            setzeBlaettern(wahl, m_blaetterSek->value());
        };
        const auto merke = [this, geaendert] {
            QSettings s;
            s.setValue(QStringLiteral("video/blaettern"), m_blaetternWahl->currentData());
            s.setValue(QStringLiteral("video/blaetterSekunden"), m_blaetterSek->value());
            geaendert();
        };
        geaendert();
        connect(m_blaetternWahl, &QComboBox::currentIndexChanged, this, merke);
        connect(m_blaetterSek, &QSpinBox::valueChanged, this, merke);
    }
    {
        QSettings s;
        m_aufdeckAn->setChecked(s.value(QStringLiteral("video/aufdecken"), false).toBool());
        m_aufdeckSek->setValue(s.value(QStringLiteral("video/aufdeckSekunden"), 2).toInt());
        m_aufdeckSek->setEnabled(m_aufdeckAn->isChecked());
        setzeAufdecken(m_aufdeckAn->isChecked() ? m_aufdeckSek->value() : 0);
        const auto geaendert = [this] {
            QSettings s;
            s.setValue(QStringLiteral("video/aufdecken"), m_aufdeckAn->isChecked());
            s.setValue(QStringLiteral("video/aufdeckSekunden"), m_aufdeckSek->value());
            m_aufdeckSek->setEnabled(m_aufdeckAn->isChecked());
            setzeAufdecken(m_aufdeckAn->isChecked() ? m_aufdeckSek->value() : 0);
        };
        connect(m_aufdeckAn, &QCheckBox::toggled, this, geaendert);
        connect(m_aufdeckSek, &QSpinBox::valueChanged, this, geaendert);
    }
    {
        const QString schluessel = QStringLiteral("video/einteilungNamen");
        m_namenAn->setChecked(QSettings().value(schluessel, false).toBool());
        m_wahl.namen = m_namenAn->isChecked();
        connect(m_namenAn, &QCheckBox::toggled, this, [this, schluessel](bool an) {
            QSettings().setValue(schluessel, an);
            setzeEinteilungNamen(an);
        });
    }
    {
        QSettings s;
        m_autoAn->setChecked(s.value(QStringLiteral("video/autoAus"), false).toBool());
        m_autoSek->setValue(s.value(QStringLiteral("video/autoSekunden"), 6).toInt());
        m_autoSek->setEnabled(m_autoAn->isChecked());
        m_autoSekunden = m_autoAn->isChecked() ? m_autoSek->value() : 0;
    }

    m_ziffernfrist = new QTimer(this);
    m_ziffernfrist->setSingleShot(true);
    m_ziffernfrist->setInterval(5000);
    connect(m_ziffernfrist, &QTimer::timeout, this, [this] {
        m_ziffern.clear();
        zeigeHinweise();
    });
    // Blättern im Feld, das zur gewählten Einblendung gehört.
    for (const auto &[taste, d] : {std::pair(Qt::CTRL | Qt::Key_Left, -1), std::pair(Qt::CTRL | Qt::Key_Right, 1)})
    {
        auto *k = new QShortcut(QKeySequence(taste), this);
        m_blaettertasten << k;
        connect(k, &QShortcut::activated, this, [this, d] { blaettereAmSchirm(blaetterfeld(), d); });
    }
    connect(qApp, &QGuiApplication::screenRemoved, this, [this](QScreen *x) { schirmWeg(x); });
    connect(qApp, &QGuiApplication::screenAdded, this, [this] { schirmDa(); });

    // --- Verbindungen ---
    for (QComboBox *box : {m_tagFilter, m_flaechenFilter})
        connect(box, &QComboBox::currentIndexChanged, this, [this] { filterGeaendert(); });
    connect(m_turnier, &QComboBox::currentIndexChanged, this, [this] {
        if (m_fuellt)
            return;
        fuelleRunden();
        uebernehmeAuswahl();
    });
    connect(m_runde, &QComboBox::currentIndexChanged, this, [this] {
        if (m_fuellt)
            return;
        fuelleAbhaengige();
        uebernehmeAuswahl();
    });
    connect(m_tanz, &QComboBox::currentIndexChanged, this, [this] {
        if (m_fuellt)
            return;
        const QSignalBlocker sperre(m_gruppe);
        m_gruppe->setValue(1); // ein neuer Tanz beginnt mit der ersten Gruppe
        fuellePaare();
        uebernehmeAuswahl();
    });
    for (QComboBox *box : {m_paar, m_offizieller, m_platz})
        connect(box, &QComboBox::currentIndexChanged, this, [this] { uebernehmeAuswahl(); });
    for (QSpinBox *box : {m_gruppe, m_seite})
        connect(box, &QSpinBox::valueChanged, this, [this] { uebernehmeAuswahl(); });
    for (QLineEdit *e : {m_text1, m_text2})
    {
        connect(e, &QLineEdit::textChanged, this, [this] { uebernehmeAuswahl(); });
        connect(e, &QLineEdit::returnPressed, this, [this] { nimmTastenfokus(); }); // danach gelten die Kürzel wieder
    }
    connect(m_pauseAn, &QCheckBox::toggled, this, [this](bool an) {
        m_pauseBis->setEnabled(an);
        // Vorschlag: in zehn Minuten, aufgerundet auf volle fünf Minuten.
        if (an) {
            const QTime t = QTime::currentTime();
            const int minuten = (t.hour() * 60 + t.minute() + 10 + 4) / 5 * 5 % 1440;
            const QSignalBlocker sperre(m_pauseBis);
            m_pauseBis->setTime(QTime(minuten / 60, minuten % 60));
        }
        uebernehmeAuswahl();
    });
    connect(m_pauseBis, &QTimeEdit::timeChanged, this, [this] { uebernehmeAuswahl(); });
    connect(m_pauseMit, &QComboBox::editTextChanged, this, [this] { uebernehmeAuswahl(); });
    auto autoGeaendert = [this] {
        QSettings s;
        s.setValue(QStringLiteral("video/autoAus"), m_autoAn->isChecked());
        s.setValue(QStringLiteral("video/autoSekunden"), m_autoSek->value());
        m_autoSek->setEnabled(m_autoAn->isChecked());
        setzeAutoAus(m_autoAn->isChecked() ? m_autoSek->value() : 0);
    };
    connect(m_autoAn, &QCheckBox::toggled, this, autoGeaendert);
    connect(m_autoSek, &QSpinBox::valueChanged, this, autoGeaendert);
    connect(m_bilder, &QButtonGroup::idClicked, this, [this](int id) {
        // Ein Doppelklick soll wählen, nicht wählen und gleich wieder leeren.
        static QElapsedTimer seit;
        static int zuletzt = -1;
        const bool doppelt = zuletzt == id && seit.isValid() && seit.elapsed() < QGuiApplication::styleHints()->mouseDoubleClickInterval();
        zuletzt = id;
        seit.start();
        if (doppelt)
            zeichneNeu(); // der Klick hat den Knopf schon umgestellt
        else
            druecke(static_cast<Videobild>(id));
    });
    connect(m_senden, &QPushButton::clicked, this, [this] { sendeMitRueckfrage(); });
    connect(m_weg, &QPushButton::clicked, this, [this] { nimmWeg(); });
    connect(m_hintergrund, &QComboBox::activated, this, [this] {
        m_gestaltung.hintergrund = static_cast<Videohintergrund>(datenInt(m_hintergrund, 0));
        if (m_gestaltung.hintergrund == Videohintergrund::Bild && !QFileInfo::exists(m_gestaltung.bildPfad))
            m_bildwahl->click();
        speichereEinstellungen();
        zeichneNeu();
    });
    connect(m_farbe, &QPushButton::clicked, this, [this] {
        const QColor c = QColorDialog::getColor(m_gestaltung.keyfarbe, this, tr("Key-Farbe wählen"));
        if (!c.isValid())
            return;
        m_gestaltung.keyfarbe = c;
        m_gestaltung.hintergrund = Videohintergrund::Keyfarbe;
        m_hintergrund->setCurrentIndex(m_hintergrund->findData(static_cast<int>(Videohintergrund::Keyfarbe)));
        speichereEinstellungen();
        zeichneNeu();
    });
    connect(m_bildwahl, &QPushButton::clicked, this, [this] {
        const QString pfad = QFileDialog::getOpenFileName(this, tr("Hintergrundbild wählen"),
                                                          QFileInfo(m_gestaltung.bildPfad).absolutePath(),
                                                          tr("Bilder (*.png *.jpg *.jpeg *.bmp)"));
        if (pfad.isEmpty()) {
            // Abgebrochen und kein brauchbares Bild: auf Schwarz zurückfallen.
            if (m_gestaltung.hintergrund == Videohintergrund::Bild && !QFileInfo::exists(m_gestaltung.bildPfad)) {
                m_gestaltung.hintergrund = Videohintergrund::Schwarz;
                m_hintergrund->setCurrentIndex(m_hintergrund->findData(static_cast<int>(Videohintergrund::Schwarz)));
                speichereEinstellungen();
                zeichneNeu();
            }
            return;
        }
        m_gestaltung.bildPfad = pfad;
        m_gestaltung.hintergrund = Videohintergrund::Bild;
        m_hintergrund->setCurrentIndex(m_hintergrund->findData(static_cast<int>(Videohintergrund::Bild)));
        speichereEinstellungen();
        zeichneNeu();
    });
    connect(uhrZusatz, &QCheckBox::toggled, this, [this](bool an) {
        m_gestaltung.uhrZusatz = an;
        speichereEinstellungen();
        zeichneNeu();
    });
    connect(bewegung, &QCheckBox::toggled, this, [this](bool an) {
        m_gestaltung.bewegung = an;
        speichereEinstellungen();
        zeichneNeu();
    });
    connect(m_zeichenmit, &QComboBox::activated, this,
            [this] { setzeZeichenweg(static_cast<Zeichenweg>(datenInt(m_zeichenmit, 0))); });
    connect(m_fernAn, &QCheckBox::toggled, this, [this](bool an) {
        QSettings().setValue(QStringLiteral("video/fernsteuerung"), an);
        setzeFernsteuerung(an);
    });
    m_fernNetz->setChecked(QSettings().value(QStringLiteral("video/fernNetz"), false).toBool());
    connect(m_fernNetz, &QCheckBox::toggled, this, [this](bool an) {
        QSettings().setValue(QStringLiteral("video/fernNetz"), an);
        setzeFernsteuerung(m_fernAn->isChecked());
    });
    connect(m_freigabe, &QComboBox::activated, this,
            [this] { setzeFreigabe(static_cast<Freigabe>(datenInt(m_freigabe, 0))); });
    connect(m_fernAdressen, &QPushButton::clicked, this, [this] { zeigeFernadressen(); });
    connect(m_fernSeite, &QPushButton::clicked, this, [this] { zeigeFernseite(); });
    m_fernFreigabe->setChecked(QSettings().value(QStringLiteral("video/fernFreigabe"), false).toBool());
    connect(m_fernFreigabe, &QCheckBox::toggled, this, [this](bool an) {
        QSettings().setValue(QStringLiteral("video/fernFreigabe"), an);
        if (m_fern)
            m_fern->erlaubeFreigabe(an);
    });
    connect(m_start, &QPushButton::clicked, this, [this] {
        if (m_ausgabe)
            m_ausgabe->close(); // fragt über darfSchliessen
        else
            setzeAusgabeAktiv(true);
    });
    // Eingabetaste in einem Feld darf keine Einblendung auslösen: kein Standardknopf.
    for (QPushButton *k : findChildren<QPushButton *>()) {
        k->setAutoDefault(false);
        k->setDefault(false);
    }
    for (QComboBox *box : findChildren<QComboBox *>()) {
        box->installEventFilter(this);
        // Danach Fokus weg: Getippte Ziffern und Pfeiltasten verstellten sonst die Auswahl, womöglich auf Sendung.
        connect(box, &QComboBox::activated, this, [this] { nimmTastenfokus(); });
    }
    for (QAbstractSpinBox *box : findChildren<QAbstractSpinBox *>())
        box->installEventFilter(this);

    ordneMonitore();
    stelleVideoBereit();
    aktualisiere();
    {
        const QSignalBlocker sperre(m_fernAn);
        m_fernAn->setChecked(QSettings().value(QStringLiteral("video/fernsteuerung"), false).toBool());
    }
    setzeFernsteuerung(m_fernAn->isChecked());
}

VideoSteuerung::~VideoSteuerung()
{
    if (m_ausgabe) {
        m_ausgabe->disconnect(this);
        delete m_ausgabe.data();
    }
}

void VideoSteuerung::showEvent(QShowEvent *e)
{
    // Breit genug für die Spalte samt Rollbalken: die Schrittknöpfe ▶ liegen am
    // rechten Rand. Erst hier stehen Stil und Schrift fest.
    const auto misst = [this] {
        m_knopfkasten->layout()->activate(); // von innen nach außen, sonst gälte noch das alte Maß
        m_linkeSpalte->layout()->activate();
        m_linkerBereich->setMinimumWidth(m_linkeSpalte->minimumSizeHint().width()
                                         + style()->pixelMetric(QStyle::PM_ScrollBarExtent) + 12);
        layout()->activate(); // Fenster gleich auf die neue Mindestbreite bringen
    };
    misst();
    // Große Schrift auf kleinem Bildschirm: Einblendungsknöpfe in normaler Größe, sonst ragt das Fenster hinaus.
    if (layout()->totalMinimumSize().width() > screen()->availableGeometry().width()) {
        for (QAbstractButton *b : m_bilder->buttons())
            b->setFont(font());
        misst();
    }
    QDialog::showEvent(e);
}

void VideoSteuerung::keyPressEvent(QKeyEvent *e)
{
    if (e->key() == Qt::Key_Escape) {
        if (!m_ziffern.isEmpty())
            ziffer(QString());
        e->accept(); // nicht versehentlich Steuerung und Ausgabe schließen
        return;
    }
    // Startnummer tippen und Eingabe: Das Paar liegt in der Vorschau.
    if (e->text().size() == 1 && e->text().at(0).isDigit() && !(e->modifiers() & (Qt::ControlModifier | Qt::AltModifier))) {
        ziffer(m_ziffern + e->text());
        return;
    }
    if ((e->key() == Qt::Key_Return || e->key() == Qt::Key_Enter) && !m_ziffern.isEmpty() && e->modifiers().testFlags(Qt::NoModifier)
        && !e->modifiers().testFlag(Qt::ControlModifier)) {
        const int nr = m_ziffern.toInt();
        ziffer(QString());
        if (!waehleStartnummer(nr)) {
            m_freigabehinweis = tr("Startnummer %1 ist nicht in dieser Runde.").arg(nr);
            zeigeHinweise();
        } else if (!m_vorschauAn) {
            sendeMitRueckfrage();
        }
        return;
    }
    QDialog::keyPressEvent(e);
}

void VideoSteuerung::ziffer(const QString &z)
{
    m_ziffern = z.right(4);
    if (m_ziffern.isEmpty())
        m_ziffernfrist->stop();
    else
        m_ziffernfrist->start();
    zeigeHinweise();
}

QString VideoSteuerung::blaetterfeld() const
{
    switch (m_wahl.bild) {
    case Videobild::Tanz: return QStringLiteral("tanz");
    case Videobild::Offizieller: return QStringLiteral("offizieller");
    case Videobild::Siegerehrung: return QStringLiteral("platz");
    case Videobild::Einteilung: return m_szene.seiten > 1 ? QStringLiteral("seite") : QStringLiteral("gruppe");
    case Videobild::Nichts:
    case Videobild::Paar: return QStringLiteral("paar");
    default: return QStringLiteral("seite");
    }
}

void VideoSteuerung::closeEvent(QCloseEvent *e)
{
    if (darfEnden())
        QDialog::closeEvent(e);
    else
        e->ignore();
}

bool VideoSteuerung::darfEnden()
{
    if (!ausgabeAktiv() || (m_sendewahl.bild == Videobild::Nichts && !m_testbild && !eckeAn()))
        return true;
    QMessageBox frage(QMessageBox::Warning, tr("Ausgabe beenden"),
                      tr("Auf Sendung ist: %1.\nAusgabe trotzdem beenden?").arg(m_testbild ? tr("Testbild") : m_sendewahl.bild == Videobild::Nichts ? tr("die Tafel mit dem Tanz") : videobildName(m_sendewahl.bild)),
                      QMessageBox::NoButton, this);
    QPushButton *ja = frage.addButton(tr("&Beenden"), QMessageBox::DestructiveRole);
    QPushButton *nein = frage.addButton(tr("&Weiter senden"), QMessageBox::RejectRole);
    frage.setDefaultButton(nein);
    frage.setEscapeButton(nein);
    frage.exec();
    return frage.clickedButton() == ja;
}

bool VideoSteuerung::eventFilter(QObject *o, QEvent *e)
{
    if (e->type() == QEvent::Wheel) {
        e->ignore(); // geht an den Elternteil weiter, also an den Rollbereich
        return true;
    }
    // Zahlenfelder nehmen keine Buchstaben, hielten sie aber fest: Die Kürzel gelten auch dort.
    if (e->type() == QEvent::ShortcutOverride && qobject_cast<QAbstractSpinBox *>(o)) {
        const auto *k = static_cast<QKeyEvent *>(e);
        if (!(k->modifiers() & ~Qt::ShiftModifier) && k->key() < Qt::Key_Escape && QChar(k->key()).isLetter()) {
            e->ignore();
            return true;
        }
    }
    return QDialog::eventFilter(o, e);
}

const Turnier *VideoSteuerung::turnier() const
{
    const int t = m_wahl.turnier;
    if (t < 0 || static_cast<std::size_t>(t) >= m_v.turniere.size())
        return nullptr;
    return &m_v.turniere[static_cast<std::size_t>(t)];
}

const Runde *VideoSteuerung::runde() const
{
    const Turnier *t = turnier();
    if (!t || m_wahl.runde < 0 || static_cast<std::size_t>(m_wahl.runde) >= t->runden.size())
        return nullptr;
    return &t->runden[static_cast<std::size_t>(m_wahl.runde)];
}

void VideoSteuerung::setzeTurnier(int index)
{
    if (index < 0 || static_cast<std::size_t>(index) >= m_v.turniere.size())
        return;
    // Ausdrücklich verlangt (z. B. aus dem Hauptfenster): der Filter weicht.
    if (!passtZumFilter(m_v.turniere[static_cast<std::size_t>(index)])) {
        hebeFilterAuf();
        fuelleTurniere();
    }
    const int i = m_turnier->findData(index);
    m_turnier->setCurrentIndex(i); // löst fuelleRunden/uebernehmeAuswahl aus, wenn neu
    if (m_wahl.turnier != index) {
        fuelleRunden();
        uebernehmeAuswahl();
    }
}

void VideoSteuerung::fuelleFilter()
{
    const QSignalBlocker b1(m_tagFilter);
    const QSignalBlocker b2(m_flaechenFilter);
    const auto tage = turniereNachTagen(m_v);

    const QVariant tagVorher = m_tagFilter->currentData();
    m_tagFilter->clear();
    m_tagFilter->addItem(tr("Alle Tage"), QString());
    for (const auto &[tag, indizes] : tage)
        m_tagFilter->addItem(tagFilterText(tag), q(tag));
    waehleNachDaten(m_tagFilter, tagVorher, 0);

    // Flächen mit Turnieren: überhaupt (Sichtbarkeit) und am gewählten Tag (Auswahl).
    QSet<int> alle, amTag;
    for (const auto &[tag, indizes] : tage)
        for (int i : indizes) {
            const int id = m_v.turniere[static_cast<std::size_t>(i)].flaecheId;
            const int fl = findeFlaeche(m_v, id) ? id : 0;
            alle.insert(fl);
            if (m_tagFilter->currentIndex() == 0 || m_tagFilter->currentData().toString() == q(tag))
                amTag.insert(fl);
        }
    const QVariant flaecheVorher = m_flaechenFilter->currentData();
    m_flaechenFilter->clear();
    m_flaechenFilter->addItem(tr("Alle Flächen"), -1);
    for (const Flaeche &f : m_v.flaechen)
        if (amTag.contains(f.id))
            m_flaechenFilter->addItem(flaechenFilterText(f), f.id);
    if (amTag.contains(0))
        m_flaechenFilter->addItem(tr("Ohne Fläche"), 0);
    waehleNachDaten(m_flaechenFilter, flaecheVorher, 0);

    // Wo es nichts zu wählen gibt, steht auch kein Filter.
    const bool mehrereTage = tage.size() > 1;
    const bool mehrereFlaechen = alle.size() > 1;
    m_form->setRowVisible(m_filterZeile, mehrereTage || mehrereFlaechen);
    m_tagFilter->setVisible(mehrereTage);
    m_flaechenFilter->setVisible(mehrereFlaechen);
}

bool VideoSteuerung::passtZumFilter(const Turnier &t) const
{
    if (m_tagFilter->currentIndex() > 0 && m_tagFilter->currentData().toString() != q(t.datum))
        return false;
    if (m_flaechenFilter->currentIndex() <= 0)
        return true;
    return m_flaechenFilter->currentData().toInt() == (findeFlaeche(m_v, t.flaecheId) ? t.flaecheId : 0);
}

void VideoSteuerung::hebeFilterAuf()
{
    {
        const QSignalBlocker b1(m_tagFilter);
        const QSignalBlocker b2(m_flaechenFilter);
        m_tagFilter->setCurrentIndex(0);
        m_flaechenFilter->setCurrentIndex(0);
    }
    fuelleFilter(); // wieder die Flächen aller Tage
}

void VideoSteuerung::filterGeaendert()
{
    fuelleFilter();
    fuelleTurniere();
    fuelleRunden();
    uebernehmeAuswahl();
}

void VideoSteuerung::aktualisiere()
{
    ladeVorlagen();
    fuelleFilter();
    // Verlegt jemand das gewählte Turnier auf einen anderen Tag oder eine andere
    // Fläche, bleibt es gewählt; der Filter weicht.
    if (const Turnier *t = turnier(); t && !passtZumFilter(*t))
        hebeFilterAuf();
    fuelleTurniere();
    fuelleRunden();
    pruefeFreigaben();
    pruefeSendung();
    planeAutomatik();
    uebernehmeAuswahl();
}

void VideoSteuerung::fuelleTurniere()
{
    const bool vorher = m_fuellt;
    m_fuellt = true;
    const QVariant alt = m_wahl.turnier >= 0 ? QVariant(m_wahl.turnier) : QVariant();
    m_turnier->clear();
    int laufend = -1;
    for (std::size_t i = 0; i < m_v.turniere.size(); ++i) {
        const Turnier &t = m_v.turniere[i];
        if (!passtZumFilter(t))
            continue;
        QString titel = videoTurnierName(t);
        if (titel.isEmpty())
            titel = tr("Turnier %1").arg(static_cast<int>(i) + 1);
        m_turnier->addItem(titel, static_cast<int>(i));
        if (laufend < 0 && turnierstand(t).zustand == Turnierzustand::Laeuft)
            laufend = m_turnier->count() - 1;
    }
    // Vorgabe: das laufende Turnier.
    waehleNachDaten(m_turnier, alt, std::max(laufend, 0));
    const int neu = datenInt(m_turnier, -1);
    if (neu != m_wahl.turnier)
        m_wahl.runde = -1; // die Runde gehörte zum bisherigen Turnier
    m_wahl.turnier = neu;
    m_fuellt = vorher;
}

void VideoSteuerung::fuelleRunden()
{
    const bool vorher = m_fuellt;
    m_fuellt = true;
    const int turnierNeu = datenInt(m_turnier, -1);
    const QVariant alt = turnierNeu == m_wahl.turnier && m_wahl.runde >= 0 ? QVariant(m_wahl.runde) : QVariant();
    m_wahl.turnier = turnierNeu;
    m_runde->clear();
    int vorgabe = -1;
    if (const Turnier *t = turnier()) {
        for (std::size_t i = 0; i < t->runden.size(); ++i)
            m_runde->addItem(videoRundenName(m_v, *t, static_cast<int>(i)), static_cast<int>(i));
        // Vorgabe: Runde, an der der Ablauf steht, sonst die letzte.
        const int n = static_cast<int>(t->runden.size());
        vorgabe = t->ablauf.runde >= 0 && t->ablauf.runde < n ? t->ablauf.runde : n - 1;
    }
    waehleNachDaten(m_runde, alt, vorgabe);
    m_wahl.runde = datenInt(m_runde, -1);
    fuelleAbhaengige();
    m_fuellt = vorher;
}

void VideoSteuerung::fuelleAbhaengige()
{
    const bool vorher = m_fuellt;
    m_fuellt = true;
    m_wahl.runde = datenInt(m_runde, -1);
    const Turnier *t = turnier();
    const Runde *r = runde();

    // Andere Runde oder anderes Turnier: Tanz, Gruppe, Platz und Seite von vorn.
    const bool neuesTurnier = m_listenTurnier != m_wahl.turnier;
    const bool neueRunde = neuesTurnier || m_listenRunde != m_wahl.runde;
    m_listenTurnier = m_wahl.turnier;
    m_listenRunde = m_wahl.runde;
    if (neueRunde)
        seiteZurueck();

    // Tänze der Runde (sonst des Turniers).
    const QVariant altTanz = neueRunde ? QVariant() : m_tanz->currentData();
    m_tanz->clear();
    if (t) {
        const std::vector<std::string> &taenze = r ? effektiveTaenze(*t, *r) : t->taenze;
        for (std::size_t i = 0; i < taenze.size(); ++i)
            m_tanz->addItem(anzeigeTanz(taenze[i]), static_cast<int>(i));
    }
    waehleNachDaten(m_tanz, altTanz, 0);

    // Gruppen der Auslosung.
    m_gruppe->setRange(1, r ? videoGruppen(*t, *r) : 1);
    if (auto *schild = qobject_cast<QLabel *>(m_form->labelForField(m_gruppe)))
        schild->setText(r && videoDurchgaenge(*r) ? tr("Durchgang:") : tr("Gruppe:"));
    if (neueRunde)
        m_gruppe->setValue(1);

    fuellePaare();

    // Offizielle: Funktionäre mit Rolle im Turnier, dann die Wertungsrichter.
    const QVariant altOff = m_offizieller->currentData();
    m_offizieller->clear();
    if (t) {
        std::vector<int> ids;
        auto dazu = [&ids](int id) {
            if (id > 0 && std::find(ids.begin(), ids.end(), id) == ids.end())
                ids.push_back(id);
        };
        dazu(t->rollen.turnierleiterId);
        for (int id : t->rollen.beisitzerIds)
            dazu(id);
        dazu(t->rollen.chairmanId);
        for (const std::vector<int> *rolle : {&t->rollen.protokollIds, &t->rollen.musikIds})
            for (int id : *rolle)
                dazu(id);
        for (int id : ids)
            if (const Funktionaer *f = findeFunktionaer(m_v, id)) {
                Videowahl w;
                w.bild = Videobild::Offizieller;
                w.turnier = m_wahl.turnier;
                w.offizieller = id;
                const Videoszene s = baueVideoszene(m_v, w);
                m_offizieller->addItem(tr("%1 (%2)").arg(q(f->name), s.untertitel), id);
            }
        const std::vector<int> &wrs = r ? effektiveWertungsrichter(*t, *r) : t->wertungsrichterIds;
        for (int id : wrs)
            if (const Wertungsrichter *w = findeWertungsrichter(m_v, id))
                m_offizieller->addItem(tr("%1 – %2 (Wertungsrichter)").arg(q(w->kennung), q(w->name)), -id);
    }
    waehleNachDaten(m_offizieller, altOff, 0);

    // Nach der Pause: Runden des Turniers, dann die übrigen Turniere. Geschriebenes bleibt.
    {
        const QSignalBlocker sperre(m_pauseMit);
        const QString alt = m_pauseMit->currentText();
        m_pauseMit->clear();
        // Der Text geht auf Sendung, also in der Sprache der Pausentafel.
        const Englischbereich bereich(t && videoEnglisch(*t));
        if (t)
            for (int i = static_cast<int>(t->runden.size()) - 1; i >= 0; --i)
                m_pauseMit->addItem(videoKlassenName(m_v, *t) + QStringLiteral(" · ") + anzeigeRunde(m_v, *t, i));
        for (const Turnier &x : m_v.turniere)
            m_pauseMit->addItem(videoTurnierName(x));
        m_pauseMit->setCurrentIndex(-1);
        m_pauseMit->setEditText(alt);
    }

    // Plätze nur, wenn das Ergebnis feststeht – sonst verriete schon die Liste es.
    // Reihenfolge der Siegerehrung: schlechtester Platz zuerst, der Sieger zuletzt.
    // Vorgabe ist der letzte Platz der Endrunde, ▶ geht zum nächstbesseren.
    const QVariant altPlatz = !neuesTurnier ? m_platz->currentData()
        : m_platzJeTurnier.contains(freigabeSchluessel(m_wahl.turnier)) ? QVariant(m_platzJeTurnier.value(freigabeSchluessel(m_wahl.turnier)))
                                                                         : QVariant();
    int platzVorgabe = 0;
    m_platz->clear();
    if (t && videoErgebnisSteht(m_v, *t)) {
        const OeffentlicheFassung fassung(m_v); // der Index muss zu baueVideoszene passen
        const Turnierendstand stand = endstandDesTurniers(fassung.v(), fassung.turnier(*t));
        const Gesamtergebnis &g = stand.ergebnis;
        bool gefunden = false;
        for (std::size_t i = g.zeilen.size(); i-- > 0;) {
            const Ergebniszeile &z = g.zeilen[i];
            if (z.status == Ergebnisstatus::Disqualifiziert || z.platz.ohnePlatz())
                continue;
            if (!gefunden && gehoertZurSiegerehrung(stand, z)) {
                platzVorgabe = m_platz->count();
                gefunden = true;
            }
            m_platz->addItem(tr("%1 – %2").arg(q(platzText(z.platz)), videoStarterName(fassung.v(), *stand.getanzt, z.startnummer)),
                             static_cast<int>(i));
        }
    }
    waehleNachDaten(m_platz, altPlatz, platzVorgabe);
    m_fuellt = vorher;
}

void VideoSteuerung::fuellePaare()
{
    const Turnier *t = turnier();
    const Runde *r = runde();
    const bool vorher = m_fuellt;
    m_fuellt = true;
    // Paare: Starterfeld der Runde, ohne Runde die startenden Meldungen.
    const QVariant altPaar = m_paar->currentData();
    m_paar->clear();
    if (t) {
        std::vector<int> nummern;
        if (r)
            nummern = r->startnummern;
        else
            for (const Meldung &m : t->meldungen)
                if (startet(m))
                    nummern.push_back(m.startnummer);
        std::sort(nummern.begin(), nummern.end());
        // Einzelvorträge (Formation) und Solotänze: in Auftrittsfolge, „nächstes“ ist dann der nächste Auftritt.
        if (r) {
            const int tanz = datenInt(m_tanz, -1);
            const std::vector<int> folge = r->einzelvortrag ? startfolge(*t, *r) : solofolge(*t, *r, tanz);
            if (r->einzelvortrag ? folge.size() == nummern.size() : !folge.empty()) {
                // Wer ausgefallen ist, steht nicht in der Solofolge und bleibt hinten wählbar.
                std::vector<int> geordnet = folge;
                for (int nr : nummern)
                    if (std::find(folge.begin(), folge.end(), nr) == folge.end())
                        geordnet.push_back(nr);
                nummern = geordnet;
            }
        }
        for (int nr : nummern) {
            if (const Starter *st = starterMitNummer(m_v, *t, nr); st && st->gesperrt)
                continue; // geht nicht auf Sendung (kern/paarsperre.h)
            const QString name = videoStarterName(m_v, *t, nr);
            m_paar->addItem(name.isEmpty() ? QString::number(nr) : tr("%1 – %2").arg(nr).arg(name), nr);
        }
    }
    waehleNachDaten(m_paar, altPaar, 0);
    m_fuellt = vorher;
}

void VideoSteuerung::uebernehmeAuswahl()
{
    if (m_fuellt)
        return;
    m_tastenhinweis.clear();
    m_wahl.turnier = datenInt(m_turnier, -1);
    // Anderes Turnier, oder seine Vorlage kam von einem anderen Platz.
    const Turnier *t = turnier();
    if (const QStringList fuer = t ? QStringList{QString::number(t->id), QString::fromStdString(t->videovorlage), speichereTurniervorlage ? QStringLiteral("frei") : QString(), vorgeschlagenerVideosatz(*t)} : QStringList();
        fuer != m_turniervorlageFuer) {
        m_turniervorlageFuer = fuer;
        setzeVorlagenzeiger();
        fuelleTurniervorlage();
    }
    m_wahl.runde = datenInt(m_runde, -1);
    m_wahl.tanz = datenInt(m_tanz, 0);
    m_wahl.gruppe = m_gruppe->value() - 1;
    m_wahl.startnummer = datenInt(m_paar, 0);
    m_wahl.offizieller = datenInt(m_offizieller, 0);
    m_wahl.platz = datenInt(m_platz, -1);
    if (m_platz->currentIndex() >= 0)
        m_platzJeTurnier.insert(freigabeSchluessel(m_wahl.turnier), m_wahl.platz);
    m_wahl.seite = m_seite->value() - 1;
    m_wahl.text1 = m_text1->text();
    m_wahl.text2 = m_text2->text();
    m_wahl.pauseBis = m_pauseAn->isChecked() ? m_pauseBis->time() : QTime();
    m_wahl.pauseMit = m_pauseMit->currentText();
    zeichneNeu();
}

void VideoSteuerung::schalte(Videobild bild)
{
    waehle(bild == m_wahl.bild ? Videobild::Nichts : bild);
}

void VideoSteuerung::druecke(Videobild bild)
{
    m_tastenhinweis.clear();
    const bool laeuft = m_sendewahl.bild == bild && !m_testbild;
    if (const QString grund = fehltFuer(bild); !grund.isEmpty() && bild != m_wahl.bild && !laeuft) {
        m_tastenhinweis = tr("„%1“ ist gerade nicht verfügbar: %2").arg(videobildName(bild), grund);
        zeichneNeu();
        return;
    }
    if (m_vorschauAn) {
        schalte(bild);
        return;
    }
    const Videobild vorher = m_wahl.bild;
    const int seite = m_wahl.seite;
    waehle(bild);
    // Was sich nicht mehr zeigen ließe, muss trotzdem weggehen.
    if (laeuft && (bild == Videobild::Uhr || m_szene.form == Videoform::Leer || m_szene == m_sendeszene)) {
        nimmWeg();
        return;
    }
    if (sendeMitRueckfrage() || vorher == bild)
        return;
    // Nicht gesendet: Die Auswahl gehört wieder zu dem, was auf Sendung steht.
    waehle(vorher);
    setzeSeite(seite);
    zeichneNeu();
}

void VideoSteuerung::blaettereAmSchirm(const QString &feld, int d)
{
    const bool folgt = !m_vorschauAn && !m_testbild && m_wahl.bild != Videobild::Nichts && m_sendewahl.bild == m_wahl.bild;
    const bool gehoertDazu = feld == blaetterfeld();
    const Videoszene vorher = m_szene;
    if (folgt && feld == QLatin1String("seite") && m_wahl.bild == Videobild::KissAndCry && zuletztGesendet(m_wahl.bild)) {
        // Gewählt ist schon das nächste Feld; gezählt wird von dem, das zu sehen ist.
        const int ziel = m_sendewahl.seite + d;
        if (ziel < 0 || ziel >= m_seite->maximum())
            return;
        setzeSeite(ziel);
        zeichneNeu();
    } else {
        blaettere(feld, d);
    }
    // Ein Feld, das in der laufenden Einblendung nicht vorkommt, sendet nichts,
    // auch keine andere Auswahl, die noch auf „Auswahl übernehmen“ wartet.
    if (folgt && !(m_szene == m_sendeszene) && (gehoertDazu || !(m_szene == vorher)))
        sendeMitRueckfrage();
}

QString VideoSteuerung::fehltFuer(Videobild bild) const
{
    Videowahl w = m_wahl;
    w.bild = bild;
    w.seite = 0;
    const Videoszene s = baueVideoszene(m_v, w);
    if (s.form != Videoform::Leer)
        return {};
    return s.hinweis.isEmpty() ? tr("Dazu gibt es noch nichts zu zeigen.") : s.hinweis;
}

void VideoSteuerung::setzeVorschaumodus(bool an)
{
    m_vorschauAn = an;
    if (auto *k = findChild<QCheckBox *>(QStringLiteral("videovorschaumodus"))) {
        const QSignalBlocker sperre(k);
        k->setChecked(an);
    }
    ordneMonitore();
    zeichneNeu();
}

void VideoSteuerung::ordneMonitore()
{
    for (QWidget *w : m_nurVorschau)
        w->setVisible(m_vorschauAn);
    m_monitore->setColumnStretch(0, m_vorschauAn ? 1 : 0);
    m_monitore->setHorizontalSpacing(m_vorschauAn ? -1 : 0); // sonst bliebe links ein Rand
    m_vorschauzeile->removeWidget(m_senden);
    m_sendezeile->removeWidget(m_senden);
    if (m_vorschauAn)
        m_vorschauzeile->addWidget(m_senden, 1);
    else
        m_sendezeile->insertWidget(0, m_senden, 1);
    m_senden->setText(m_vorschauAn ? tr("Auf Sendung") : tr("Auswahl übernehmen"));
    m_senden->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_Return)); // nach dem Text, der setzt es zurück
    m_senden->setToolTip((m_vorschauAn ? tr("Vorschau in die Ausgabe übernehmen (%1)")
                                       : tr("Zeigt, was links inzwischen gewählt ist, zum Beispiel das nächste Paar (%1)"))
                             .arg(m_senden->shortcut().toString(QKeySequence::NativeText)));
    m_knopfkasten->setTitle(m_vorschauAn ? tr("Einblendung in die Vorschau legen") : tr("Einblendung ein- und ausblenden"));
    m_linien->setEnabled(m_vorschauAn);
    for (QShortcut *k : std::as_const(m_blaettertasten))
        k->setAutoRepeat(m_vorschauAn);
}

void VideoSteuerung::beschrifteKnoepfe()
{
    const Videobild gezeigt = m_vorschauAn ? m_wahl.bild : m_testbild ? Videobild::Nichts : m_sendewahl.bild;
    for (QAbstractButton *k : m_bilder->buttons()) {
        const auto bild = static_cast<Videobild>(m_bilder->id(k));
        const QKeySequence taste = m_tasten.value(m_bilder->id(k))->key();
        const QString name = videobildName(bild);
        const QString text = taste.isEmpty() ? name : QStringLiteral("%1 (%2)").arg(name, kurztaste(taste));
        if (k->text() != text)
            k->setText(text);
        const QString fehlt = fehltFuer(bild);
        // Was zu sehen ist, muss sich auch wegnehmen lassen.
        const bool an = fehlt.isEmpty() || bild == gezeigt;
        if (!an && k->hasFocus())
            nimmTastenfokus(); // Qt gäbe ihn sonst dem nächsten Feld
        k->setEnabled(an);
        const QString tun = m_vorschauAn ? tr("In die Vorschau legen") : tr("Ein- und ausblenden");
        k->setToolTip(!fehlt.isEmpty() ? fehlt
                      : taste.isEmpty() ? tun
                                        : QStringLiteral("%1 (%2)").arg(tun, taste.toString(QKeySequence::NativeText)));
        const QSignalBlocker sperre(k);
        k->setChecked(bild == gezeigt);
    }
    const bool neu = m_vorschauAn || m_testbild || m_sendewahl.bild == Videobild::Nichts || !(m_szene == m_sendeszene);
    m_senden->setEnabled(m_szene.form != Videoform::Leer && neu);
}

void VideoSteuerung::nimmTastenfokus()
{
    (m_vorschauAn ? m_vorschau : m_sendung)->setFocus();
}

void VideoSteuerung::waehleTasten()
{
    Videotasten jetzt;
    for (auto it = m_tasten.begin(); it != m_tasten.end(); ++it)
        jetzt.insert(static_cast<Videobild>(it.key()), it.value()->key());
    Videotastendialog d(jetzt, this);
    if (d.exec() != QDialog::Accepted)
        return;
    const Videotasten neu = d.tasten();
    for (auto it = neu.begin(); it != neu.end(); ++it)
        m_tasten.value(static_cast<int>(it.key()))->setKey(it.value());
    speichereVideotasten(neu);
    beschrifteKnoepfe();
}

void VideoSteuerung::zeichneNeu()
{
    // Anderes Paar oder anderer Tanz: Kiss and Cry beginnt wieder verdeckt.
    if (const QList<int> fuer{m_wahl.turnier, m_wahl.runde, m_wahl.tanz, m_wahl.startnummer}; fuer != m_punkteFuer) {
        m_punkteFuer = fuer;
        if (m_wahl.bild == Videobild::KissAndCry)
            seiteZurueck();
    }
    m_wahl.tanzspalten = zeigtTanzspalten(m_gestaltung.vorlage.get(), m_wahl.bild);
    // Seitenzahl der Liste ermitteln und die Seitenwahl begrenzen.
    {
        Videowahl erste = m_wahl;
        erste.seite = 0;
        const int seiten = std::max(1, baueVideoszene(m_v, erste).seiten);
        if (m_seite->maximum() != seiten || m_wahl.seite >= seiten) {
            const QSignalBlocker sperre(m_seite);
            m_seite->setRange(1, seiten);
            m_seite->setSuffix(seiten > 1 ? tr(" von %1").arg(seiten) : QString());
            m_wahl.seite = m_seite->value() - 1;
        }
    }
    m_szene = baueVideoszene(m_v, m_wahl);
    m_vorschau->zeige(vorschauszene(), vorschaugestaltung());
    {
        const Turnier *t = turnier();
        const bool steht = t && videoErgebnisSteht(m_v, *t);
        const QSignalBlocker sperre(m_freigabe);
        m_freigabe->setEnabled(steht);
        m_freigabe->setCurrentIndex(m_freigabe->findData(static_cast<int>(freigabe())));
    }
    zeigeSendung();
    m_zumTurnier->setVisible(anderesLaufendesTurnier() >= 0);
    if (const int i = anderesLaufendesTurnier(); i >= 0)
        m_zumTurnier->setToolTip(tr("Es läuft: %1").arg(videoTurnierName(m_v.turniere[static_cast<std::size_t>(i)])));
    const int laufend = andereLaufendeRunde();
    m_zurRunde->setVisible(laufend >= 0);
    if (laufend >= 0) {
        const QString name = videoRundenName(m_v, *turnier(), laufend);
        m_zurRunde->setText(tr("Zur %1").arg(name));
        m_zurRunde->setToolTip(tr("Im Turnier läuft jetzt: %1").arg(name));
    }
    beschrifteKnoepfe();
    zeigeHinweise();
    QPixmap muster(16, 16);
    muster.fill(m_gestaltung.keyfarbe);
    m_farbe->setIcon(QIcon(muster));
    const QString zurFlaeche = m_gestaltung.hintergrund != Videohintergrund::Keyfarbe ? QString()
        : tr("Die farbige Fläche ist die Key-Farbe. Das Videoprogramm macht sie durchsichtig, die Zuschauer sehen dort das Kamerabild.");
    m_vorschau->setToolTip(zurFlaeche);
    m_sendung->setToolTip(zurFlaeche);
    m_bildwahl->setToolTip(m_gestaltung.bildPfad);
    const bool taktNoetig =
        m_wahl.bild == Videobild::Uhr || m_sendewahl.bild == Videobild::Uhr || m_gestaltung.uhrZusatz
        || m_wahl.bild == Videobild::Pause || m_sendewahl.bild == Videobild::Pause || m_autoAus->isActive()
        || ausZeitplan(m_wahl.bild) || ausZeitplan(m_sendewahl.bild) || vorlageZeigtUhrzeit(vorschauszene())
        || vorlageZeigtUhrzeit(sendungsszene());
    if (taktNoetig && !m_uhrTakt->isActive())
        m_uhrTakt->start();
    else if (!taktNoetig && m_uhrTakt->isActive())
        m_uhrTakt->stop();
}
void VideoSteuerung::zeigeHinweise()
{
    // Rot: Auf der Sendung fehlt oder steht etwas. Gelb: gut zu wissen.
    QStringList rot, hinweise;
    if (m_automatik)
        hinweise << tr("Die Automatik läuft. Eine Einblendung von Hand oder „Ausblenden“ beendet sie.")
                 << (m_automatikplan->hinweis.isEmpty() ? QStringList() : QStringList{tr("Automatik: %1.").arg(m_automatikplan->hinweis)});
    if (!m_automatikhinweis.isEmpty())
        hinweise << m_automatikhinweis;
    if (!m_ziffern.isEmpty())
        hinweise << (m_vorschauAn ? tr("Startnummer %1, mit Eingabe in die Vorschau") : tr("Startnummer %1, mit Eingabe auf Sendung")).arg(m_ziffern);
    if (!m_tastenhinweis.isEmpty())
        hinweise << m_tastenhinweis;
    if (!m_schirmhinweis.isEmpty())
        rot << m_schirmhinweis;
    for (const VideoSignalzeile *z : m_signale)
        if (z->aktiv() && !z->stoerung().isEmpty())
            rot << tr("%1 unterbrochen: %2").arg(z->findChild<QLabel *>()->text(), z->stoerung());
    if (!m_fernhinweis.isEmpty())
        rot << m_fernhinweis;
    if (!m_zeichenhinweis.isEmpty())
        hinweise << m_zeichenhinweis;
    if (!m_sendehinweis.isEmpty())
        rot << tr("Von der Sendung genommen: %1").arg(m_sendehinweis);
    if (!m_freigabehinweis.isEmpty())
        rot << m_freigabehinweis;
    if (const QString x = eckeVeraltet(); !x.isEmpty())
        rot << x;
    for (const QString &x : m_erloschen)
        rot << x;
    if (m_ausgabe) {
        const double hz = m_ausgabe->screen() ? std::max(m_ausgabe->screen()->refreshRate(), 24.0) : 60.0;
        if (m_ausgabe->zeichnenMs() > 1000.0 / hz)
            hinweise << tr("Der Rechner ist für bewegte Einblendungen in dieser Auflösung zu langsam (%1 ms je Bild). Kleinere "
                           "Auflösung wählen oder Animationen ausschalten.").arg(std::lround(m_ausgabe->zeichnenMs()));
        if (m_gestaltung.hintergrund == Videohintergrund::Bild) {
            const QSize bild = QImageReader(m_gestaltung.bildPfad).size();
            if (bild.isValid() && bild.width() < std::lround(m_ausgabe->width() * m_ausgabe->devicePixelRatio()))
                hinweise << tr("Das Hintergrundbild ist kleiner als die Ausgabe (%1×%2) und wird unscharf.").arg(bild.width()).arg(bild.height());
        }
    }
    // Nur bei Einblendungen, die zum laufenden Tanzen gehören; Qualifizierte und
    // Ausgeschiedene zeigt man gewollt aus der Runde davor.
    if (m_wahl.bild == Videobild::Tanz || m_wahl.bild == Videobild::Paar || m_wahl.bild == Videobild::Einteilung) {
        if (const int i = anderesLaufendesTurnier(); i >= 0)
            hinweise << tr("Dieses Turnier läuft nicht. Es läuft: %1.")
                            .arg(videoTurnierName(m_v.turniere[static_cast<std::size_t>(i)]));
        else if (const int r = andereLaufendeRunde(); r >= 0)
            hinweise << tr("Gewählt ist: %1. Im Turnier läuft jetzt: %2.")
                            .arg(m_runde->currentText(), videoRundenName(m_v, *turnier(), r));
    }
    if (verraetErgebnis(m_wahl.bild) && m_szene.form != Videoform::Leer)
        if (const Turnier *t = turnier(); t && stichrundeUmPlatzEins(*t, regelnDesTurniers(m_v, *t)).moeglich)
            hinweise << tr("Platz 1 ist geteilt. Eine Stichrunde ist möglich und noch nicht angesetzt.");
    if (m_szene.form == Videoform::Leer && !m_szene.hinweis.isEmpty() && m_szene.hinweis != m_sendehinweis)
        hinweise << tr("Lässt sich nicht senden: %1").arg(m_szene.hinweis);
    if (!m_szene.herkunftHinweis.isEmpty())
        hinweise << tr("„%1“ ist als Nation oder LTV nicht bekannt, deshalb fehlt eine Flagge.").arg(m_szene.herkunftHinweis);
    else if (const Turnier *t = turnier(); t && m_wahl.bild == Videobild::Offizieller && m_szene.form != Videoform::Leer && m_szene.flagge.isEmpty()
             && verbandDesTurniers(*t) == Verband::WDSF)
        hinweise << tr("Bei „%1“ ist keine Nation eingetragen, deshalb fehlt die Länderkennung.").arg(m_szene.titel);
    const auto vorbei = [](const Videowahl &w) { return w.bild == Videobild::Pause && pauseVorbei(w.pauseBis, QTime::currentTime()); };
    if (vorbei(m_sendewahl))
        hinweise << tr("Die Pause bis %1 Uhr ist vorbei. Auf Sendung steht „Gleich geht es weiter“.")
                        .arg(m_sendewahl.pauseBis.toString(QStringLiteral("HH:mm")));
    else if (vorbei(m_wahl))
        hinweise << tr("Die Uhrzeit für das Ende der Pause ist schon vorbei.");
    if (m_vorlagengrund == Vorlagengrund::Video) {
        const Hintergrundvideo *film = gewaehltesVideo();
        if (film && !film->fehler().isEmpty())
            rot << tr("Das Hintergrundvideo „%1“ läuft nicht, es steht das Bild der Vorlage. %2")
                       .arg(QFileInfo(m_videopfad).fileName(), kernText(film->fehler()));
        else if (!m_gestaltung.vorlage || !std::any_of(m_gestaltung.vorlage->layouts.cbegin(), m_gestaltung.vorlage->layouts.cend(), [](const Vorlagenlayout &l) {
                     return std::any_of(l.elemente.begin(), l.elemente.end(), [](const Vorlagenelement &e) { return e.alsVideo; });
                 }))
            hinweise << tr("Im Auslieferungszustand erscheint das Hintergrundvideo nicht. Bitte eine Vorlage wählen oder unter „Vorlagen bearbeiten …“ mit „Neu“ anlegen.");
        else if (std::any_of(m_signale.cbegin(), m_signale.cend(),
                             [](const VideoSignalzeile *z) { return z->art() == VideoSignalzeile::Art::Browser && z->aktiv(); }))
            hinweise << tr("Die Browserquelle zeigt statt des Hintergrundvideos das Bild der Vorlage.");
    }
    for (const QString &x : vorlagenmaengel(vorschauszene()))
        hinweise << tr("Vorlage: %1").arg(x);
    if (const int n = unlesbareVideovorlagen(m_v); n > 0)
        hinweise << tr("%n Videovorlage(n) dieser Veranstaltung stammen aus einer neueren Programmfassung. Sie bleiben erhalten, "
                       "lassen sich hier aber nicht wählen.", nullptr, n);
    // Halbdurchsichtiges aus einer Vorlage trennt eine Key-Farbe nicht sauber.
    const bool ueberKeyfarbe = m_gestaltung.hintergrund == Videohintergrund::Keyfarbe
        && (m_ausgabe || std::any_of(m_signale.begin(), m_signale.end(), [](const VideoSignalzeile *z) { return z->aktiv() && !z->mitAlpha(); }));
    if (sendungBrauchtAlpha() && ueberKeyfarbe)
        rot << tr("Auf Sendung sind halbdurchsichtige Teile der Vorlage. Über die Key-Farbe gibt das Farbsäume; sauber geht es nur "
                  "über NDI, OMT, die Browserquelle oder SDI mit Key und Fill.");
    else if (vorschauBrauchtAlpha())
        hinweise << (ueberKeyfarbe ? tr("Diese Einblendung hat halbdurchsichtige Teile (Vorlage). Über die Key-Farbe gibt das Farbsäume; "
                                        "sauber geht es nur über NDI, OMT, die Browserquelle oder SDI mit Key und Fill.")
                                   : tr("Diese Einblendung hat halbdurchsichtige Teile (Vorlage): nur über NDI, OMT, die Browserquelle oder SDI mit Key und "
                                        "Fill senden, nicht über eine Key-Farbe. Bei SDI im Bildmischer vormultipliziertes Alpha einstellen."));
    // Grüner Key und Flaggen vertragen sich nicht (ältere gespeicherte Einstellung).
    const bool mitFlagge = !m_szene.flagge.isEmpty()
        || std::any_of(m_szene.zeilen.begin(), m_szene.zeilen.end(), [](const Videozeile &z) { return !z.flagge.isEmpty(); });
    const int ton = m_gestaltung.keyfarbe.hsvHue();
    if (mitFlagge && m_gestaltung.hintergrund == Videohintergrund::Keyfarbe && ton >= 75 && ton <= 170)
        hinweise << tr("Die grüne Key-Farbe stanzt auch das Grün aus Flaggen. Besser Magenta wählen, hier und im "
                       "Bildmischer oder in OBS.");
    m_rotHinweise = rot;
    m_gelbHinweise = hinweise;
    QStringList zeilen;
    for (const QString &x : rot)
        zeilen << QStringLiteral("<span style=\"color:%1;font-weight:bold\">%2</span>").arg(htmlFarbe(Farbrolle::Fehler), x.toHtmlEscaped());
    for (const QString &x : hinweise)
        zeilen << QStringLiteral("<span style=\"color:%1\">%2</span>").arg(htmlFarbe(Farbrolle::Wartet), x.toHtmlEscaped());
    m_hinweis->setText(zeilen.join(QStringLiteral("<br>")));
    m_hinweisWeg->setVisible(!m_zeichenhinweis.isEmpty() || !m_sendehinweis.isEmpty() || !m_fernhinweis.isEmpty()
                             || !m_freigabehinweis.isEmpty() || !m_automatikhinweis.isEmpty());
}

void VideoSteuerung::waehle(Videobild bild)
{
    if (bild != m_wahl.bild)
        seiteZurueck(); // eine neue Liste beginnt vorn
    m_wahl.bild = bild;
    zeichneNeu();
}

void VideoSteuerung::seiteZurueck() { setzeSeite(0); }

void VideoSteuerung::setzeSeite(int seite)
{
    const QSignalBlocker sperre(m_seite);
    m_seite->setValue(seite + 1);
    m_wahl.seite = m_seite->value() - 1;
}

int VideoSteuerung::freigabeSchluessel(int i) const
{
    const bool gibt = i >= 0 && static_cast<std::size_t>(i) < m_v.turniere.size();
    const int id = gibt ? m_v.turniere[static_cast<std::size_t>(i)].id : 0;
    return id != 0 ? id : -1 - i; // ohne Kennung der Index
}

VideoSteuerung::Freigabe VideoSteuerung::freigabe() const
{
    const Turnier *t = turnier();
    const auto it = m_freigegeben.constFind(freigabeSchluessel(m_wahl.turnier));
    return t && it != m_freigegeben.constEnd() && it->stand == ergebnisstand(m_v, *t) ? it->stufe : Freigabe::Gesperrt;
}

bool VideoSteuerung::freigegeben(Videobild bild) const
{
    // Nach dem letzten Auftritt zeigt der Zwischenstand die Wertung.
    Videowahl w = m_wahl;
    w.bild = bild;
    if (videoIstEndstand(m_v, w))
        return freigegeben(Videobild::Wertung);
    if (nurNachrangig(bild) && !listenstand(Videobild::Wertung).isEmpty()
        && m_teilFrei.value(freigabeSchluessel(m_wahl.turnier)) == listenstand(Videobild::Wertung))
        return true;
    // Die Wertung wird im Saal offen gezeigt und braucht keine Freigabe, erst der Platz.
    if (offenePlaetze(bild))
        return m_szene.form != Videoform::Punkte || m_szene.zeilen.last().rechts.isEmpty() || platzFrei(m_wahl);
    if (bild == Videobild::Zwischenstand)
        return !zwischenstand().isEmpty() && m_zwischenFrei.value(freigabeSchluessel(m_wahl.turnier)) == zwischenstand();
    // Nach dem letzten Tanz ist die Punktetafel aller Paare das Endergebnis.
    if (nurDieserTanz(bild))
        return freigabe() == Freigabe::Alles || m_tanzFrei.contains(tanzstand());
    if (bild == Videobild::Tanzpunkte) {
        const Turnier *t = turnier();
        const Runde *r = runde();
        return !t || !r || m_wahl.tanz + 1 < static_cast<int>(effektiveTaenze(*t, *r).size()) || freigabe() == Freigabe::Alles;
    }
    if (!verraetErgebnis(bild))
        return true;
    return freigabe() == Freigabe::Alles || (bild == Videobild::Siegerehrung && freigabe() == Freigabe::Siegerehrung);
}

bool VideoSteuerung::offenePlaetze(Videobild bild) const
{
    const Runde *r = runde();
    return bild == Videobild::KissAndCry && r && videoOffenePlaetze(*r);
}

bool VideoSteuerung::nurDieserTanz(Videobild bild) const
{
    const Runde *r = runde();
    return bild == Videobild::Tanzpunkte && r && !istAjsRunde(*r);
}

QString VideoSteuerung::tanzstand() const
{
    return QStringLiteral("%1/%2/%3 ").arg(freigabeSchluessel(m_wahl.turnier)).arg(m_wahl.runde).arg(m_wahl.tanz)
        + listenstand(Videobild::Tanzpunkte);
}

bool VideoSteuerung::nurNachrangig(Videobild bild) const
{
    const Turnier *t = turnier();
    return t && videoNachrangig(*t, m_wahl.runde) && (bild == Videobild::Wertung || offenePlaetze(bild));
}

bool VideoSteuerung::platzFrei(const Videowahl &w) const
{
    if (w.turnier < 0 || static_cast<std::size_t>(w.turnier) >= m_v.turniere.size())
        return false;
    const Turnier &t = m_v.turniere[static_cast<std::size_t>(w.turnier)];
    const int k = freigabeSchluessel(w.turnier);
    if (videoNachrangig(t, w.runde))
        if (const QString stand = listenstand(Videobild::Wertung, w); !stand.isEmpty() && m_teilFrei.value(k) == stand)
            return true;
    const auto it = m_freigegeben.constFind(k);
    return it != m_freigegeben.constEnd() && it->stufe != Freigabe::Gesperrt && it->stand == ergebnisstand(m_v, t);
}

QString VideoSteuerung::listenstand(Videobild bild, Videowahl w) const
{
    w.bild = bild;
    w.seite = 0;
    QStringList aus;
    for (int seiten = 1; w.seite < seiten; ++w.seite) {
        const Videoszene s = baueVideoszene(m_v, w);
        seiten = s.seiten;
        for (const Videozeile &z : s.zeilen)
            aus << z.nummer + QLatin1Char('/') + z.links + QLatin1Char(':') + z.werte.join(QLatin1Char(','));
    }
    return aus.join(QLatin1Char(' '));
}

// Freigaben aller Turniere, nicht nur des gewählten: Eine Korrektur hebt sie auf.
void VideoSteuerung::pruefeFreigaben()
{
    QHash<int, Freigabestand> gueltig;
    for (std::size_t i = 0; i < m_v.turniere.size(); ++i) {
        const Turnier &t = m_v.turniere[i];
        const int k = freigabeSchluessel(static_cast<int>(i));
        const auto it = m_freigegeben.constFind(k);
        if (it == m_freigegeben.constEnd())
            continue;
        if (it->stand == ergebnisstand(m_v, t))
            gueltig.insert(k, it.value());
        else
            m_erloschen.insert(k, tr("Freigabe erloschen, das Ergebnis hat sich geändert: %1. Bitte prüfen und neu freigeben.")
                                      .arg(videoTurnierName(t)));
    }
    m_freigegeben = gueltig;
}

QString VideoSteuerung::laeuftAnderes() const
{
    if (const int i = anderesLaufendesTurnier(); i >= 0)
        return videoTurnierName(m_v.turniere[static_cast<std::size_t>(i)]);
    if (const int r = andereLaufendeRunde(); r >= 0)
        return videoRundenName(m_v, *turnier(), r);
    return {};
}

bool VideoSteuerung::zurLaufendenRunde()
{
    if (const int i = anderesLaufendesTurnier(); i >= 0)
        setzeTurnier(i);
    if (const int i = m_runde->findData(andereLaufendeRunde()); i >= 0)
        m_runde->setCurrentIndex(i);
    const Turnier *t = turnier();
    return t && turnierstand(*t).zustand == Turnierzustand::Laeuft;
}

namespace {

// Ohne geführten Ablauf gilt die letzte angelegte Runde als die laufende.
int laufendeRunde(const Turnier &t)
{
    const int r = t.ablauf.zustand == Ablaufzustand::Unbestimmt || t.ablauf.runde < 0 ? static_cast<int>(t.runden.size()) - 1 : t.ablauf.runde;
    return r >= 0 && r < static_cast<int>(t.runden.size()) ? r : -1;
}

} // namespace

int VideoSteuerung::andereLaufendeRunde() const
{
    const Turnier *t = turnier();
    if (!t || turnierstand(*t).zustand != Turnierzustand::Laeuft)
        return -1;
    const int r = laufendeRunde(*t);
    return r != m_wahl.runde ? r : -1;
}

int VideoSteuerung::anderesLaufendesTurnier() const
{
    const Turnier *t = turnier();
    if (!t || turnierstand(*t).zustand == Turnierzustand::Laeuft)
        return -1;
    int sonst = -1;
    for (std::size_t i = 0; i < m_v.turniere.size(); ++i) {
        if (turnierstand(m_v.turniere[i]).zustand != Turnierzustand::Laeuft)
            continue;
        if (passtZumFilter(m_v.turniere[i]))
            return static_cast<int>(i); // auf der gefilterten Fläche zuerst
        if (sonst < 0)
            sonst = static_cast<int>(i);
    }
    return sonst;
}

void VideoSteuerung::setzeFreigabe(Freigabe f)
{
    const Turnier *t = turnier();
    const int k = freigabeSchluessel(m_wahl.turnier);
    m_freigabehinweis.clear();
    if (f != Freigabe::Gesperrt && t && videoErgebnisSteht(m_v, *t)) {
        m_freigegeben.insert(k, {ergebnisstand(m_v, *t), f});
        m_erloschen.remove(k);
    } else {
        m_freigegeben.remove(k);
    }
    zeichneNeu();
}

void VideoSteuerung::meldeFernbefehl(const QString &grund)
{
    m_fernhinweis = grund.isEmpty() ? QString()
                                    : tr("Befehl der Fernsteuerung um %1 abgelehnt: %2")
                                          .arg(QTime::currentTime().toString(QStringLiteral("HH:mm:ss")), grund);
    zeigeHinweise();
}

bool VideoSteuerung::blaettere(const QString &feld, int d)
{
    const QList<std::pair<QString, QComboBox *>> listen = {
        {QStringLiteral("runde"), m_runde},
        {QStringLiteral("tanz"), m_tanz},
        {QStringLiteral("paar"), m_paar},
        {QStringLiteral("offizieller"), m_offizieller},
        {QStringLiteral("platz"), m_platz},
    };
    for (const auto &[name, box] : listen)
        if (name == feld) {
            schritt(box, d);
            return true;
        }
    if (feld == QLatin1String("gruppe"))
        m_gruppe->setValue(m_gruppe->value() + d);
    else if (feld == QLatin1String("seite"))
        m_seite->setValue(m_seite->value() + d);
    else
        return false;
    return true;
}

void VideoSteuerung::setzeInfotext(const QString &zeile1, const QString &zeile2)
{
    m_text1->setText(zeile1);
    m_text2->setText(zeile2);
}

void VideoSteuerung::setzePause(const QTime &bis, const QString &mit)
{
    m_pauseAn->setChecked(bis.isValid());
    if (bis.isValid())
        m_pauseBis->setTime(bis);
    m_pauseMit->setEditText(mit);
}

void VideoSteuerung::setzeAutoAus(int sekunden)
{
    m_autoSekunden = std::max(0, sekunden);
    starteAutoAus();
    zeichneNeu();
}

void VideoSteuerung::starteAutoAus()
{
    // Nur Bauchbinden; wie lange der Applaus dauert, weiß bei der Siegerehrung niemand.
    const bool binde = m_sendeszene.form == Videoform::Bauchbinde && m_sendewahl.bild != Videobild::Siegerehrung;
    // Kiss and Cry erst, wenn von selbst kein Feld mehr dazukommt.
    const bool punkte = m_sendeszene.form == Videoform::Punkte && !m_aufdecken->isActive();
    if (m_autoSekunden > 0 && (binde || punkte))
        m_autoAus->start(m_autoSekunden * 1000);
    else
        m_autoAus->stop();
}

// --- Automatik -----------------------------------------------------------------

namespace {
qint64 warteschluessel(const Automatikschritt &s) { return (static_cast<qint64>(s.turnierId) << 32) + s.wartetAuf; }
} // namespace

void VideoSteuerung::setzeAutomatik(bool an)
{
    {
        const QSignalBlocker sperre(m_automatikAn);
        m_automatikAn->setChecked(an);
    }
    m_automatikhinweis.clear();
    if (an == m_automatik)
        return;
    m_automatik = an;
    if (!m_automatikTakt) {
        m_automatikTakt = new QTimer(this);
        m_automatikTakt->setInterval(500);
        connect(m_automatikTakt, &QTimer::timeout, this, [this] { automatikTakt(); });
    }
    m_automatikplan = std::make_unique<Automatikplan>();
    if (!an) {
        m_automatikTakt->stop();
        if (m_automatikBis >= 0)
            leereSendung();
        zeichneNeu();
        return;
    }
    m_automatikUhr.start();
    m_automatikVor = 0;
    m_automatikGesehen.clear();
    m_automatikErgebnisse.clear();
    m_automatikBlock = 0;
    leereSendung();
    schalteEcke(false); // dem Tanz an der Tafel folgt niemand mehr
    planeAutomatik();
    m_automatikRuhe = 0;
    m_automatikTakt->start();
    zeichneNeu();
}

void VideoSteuerung::setzeAutomatikWartezeit(int minuten) { m_automatikWarten = std::max(0, minuten); }

void VideoSteuerung::beendeAutomatikVonHand()
{
    if (!m_automatik)
        return;
    m_automatik = false;
    m_automatikTakt->stop();
    const QSignalBlocker sperre(m_automatikAn);
    m_automatikAn->setChecked(false);
    m_automatikhinweis = tr("Die Automatik ist aus, weil von Hand gesendet oder ausgeblendet wurde.");
}

void VideoSteuerung::planeAutomatik()
{
    if (!m_automatik)
        return;
    m_automatikPlan = automatikzeit() + 30000;
    Automatikplan neu = videoAutomatik(m_v, [this](const Turnier &t) { return passtZumFilter(t); }, QDateTime::currentDateTime(), m_wahl.namen);
    // Ist die Runde weg, steht der Ablauf davor oder ist das Turnier wieder offen, beginnt die Wartezeit neu.
    m_automatikGesehen.removeIf([this](const auto &x) {
        const auto it = std::find_if(m_v.turniere.begin(), m_v.turniere.end(), [&](const Turnier &t) { return t.id == static_cast<int>(x.key() >> 32); });
        const int r = static_cast<int>(x.key() & 0xffffffff);
        return it == m_v.turniere.end()
            || (r == kAutomatikErgebnis ? it->ablauf.zustand != Ablaufzustand::Abgeschlossen : r >= static_cast<int>(it->runden.size()) || r > it->ablauf.runde);
    });
    for (const Automatikschritt &s : std::as_const(neu.schritte))
        if (s.wartetAuf >= 0 && !m_automatikGesehen.contains(warteschluessel(s)))
            m_automatikGesehen.insert(warteschluessel(s), automatikzeit() - (s.wartetAuf == kAutomatikErgebnis ? s.abschlussVor * 1000LL : 0));
    const bool andere = neu.lage != m_automatikplan->lage;
    *m_automatikplan = std::move(neu);
    if (!andere)
        return;
    // Neue Lage oder Korrektur: weg damit und kurz warten, ob noch etwas geändert wird.
    if (m_automatikBis >= 0)
        leereSendung();
    m_automatikGezeigt.clear();
    m_automatikReihe = 0;
    m_automatikWieder = 0;
    m_automatikRuhe = automatikzeit() + 10000;
}

void VideoSteuerung::automatikTakt()
{
    if (!m_automatik || m_testbild)
        return;
    const qint64 jetzt = automatikzeit();
    // Der Abgleich nach einer Änderung kommt verzögert: Der Plan muss noch zum Turnier an dieser Stelle passen.
    const auto passt = [this](const Automatikschritt &s) {
        const int i = s.wahl.turnier;
        return i < 0 || (i < static_cast<int>(m_v.turniere.size()) && m_v.turniere[static_cast<std::size_t>(i)].id == s.turnierId);
    };
    if (jetzt >= m_automatikPlan || !std::all_of(m_automatikplan->schritte.cbegin(), m_automatikplan->schritte.cend(), passt))
        planeAutomatik();
    if (jetzt < m_automatikRuhe || (m_automatikBis >= 0 && jetzt < m_automatikBis))
        return;
    const Automatikplan &p = *m_automatikplan;
    QList<int> wieder;
    for (int i = 0; i < p.schritte.size(); ++i) {
        const Automatikschritt &s = p.schritte.at(i);
        if (s.wartetAuf >= 0 && jetzt < m_automatikGesehen.value(warteschluessel(s)) + m_automatikWarten * 60000LL)
            continue;
        if (s.wiederholt) {
            wieder << i;
            continue;
        }
        if (m_automatikGezeigt.contains(i) || (!s.merkmal.isEmpty() && m_automatikErgebnisse.contains(s.merkmal)))
            continue;
        if (!s.merkmal.isEmpty() && p.laeuft && m_automatikBlock >= kAutomatikTafeln)
            continue; // erst wieder das laufende Turnier
        if (!s.merkmal.isEmpty()) {
            m_automatikErgebnisse.insert(s.merkmal);
            ++m_automatikBlock;
        }
        m_automatikGezeigt << i;
        zeigeAutomatisch(s);
        return;
    }
    if (m_automatikBis >= 0) {
        leereSendung();
        m_automatikWieder = jetzt + 60000; // das Tanzen soll zu sehen sein
        return;
    }
    if (jetzt < m_automatikWieder)
        return;
    m_automatikBlock = 0; // danach die nächsten Ergebnisseiten
    if (!wieder.isEmpty())
        zeigeAutomatisch(p.schritte.at(wieder.at(m_automatikReihe++ % wieder.size())));
}

// Die Auswahl im Steuerfenster bleibt, wie sie ist.
void VideoSteuerung::zeigeAutomatisch(const Automatikschritt &s)
{
    const Videoszene szene = baueVideoszene(m_v, s.wahl);
    if (szene.form == Videoform::Leer)
        return;
    const Turnier *t = s.wahl.turnier >= 0 ? &m_v.turniere[static_cast<std::size_t>(s.wahl.turnier)] : nullptr;
    m_sendewahl = s.wahl;
    m_sendeszene = szene;
    m_sendeturnierId = t ? t->id : 0;
    m_sendestarterId = 0;
    m_sendehinweis.clear();
    const auto bisher = m_gesendet.vorlage;
    m_gesendet = m_gestaltung;
    m_gesendet.vorlage = vorlagenzeiger(t, bisher);
    m_autoAus->stop();
    m_aufdecken->stop();
    m_blaettern->stop();
    m_automatikBis = automatikzeit() + s.sekunden * 1000LL;
    zeichneNeu();
}

void VideoSteuerung::spuleAutomatik(int sekunden)
{
    for (int i = 0; i < sekunden; ++i) {
        m_automatikVor += 1000;
        automatikTakt();
    }
}

Videogestaltung VideoSteuerung::sendegestaltung() const
{
    Videogestaltung g = m_gestaltung;
    g.balkenVon = m_gesendet.balkenVon;
    g.balkenBis = m_gesendet.balkenBis;
    g.akzent = m_gesendet.akzent;
    g.text = m_gesendet.text;
    g.logoPfad = m_gesendet.logoPfad;
    g.vorlage = m_gesendet.vorlage;
    g.video = m_gesendet.video;
    return g; // den Stil der Vorlage trägt die Szene (sendungsszene)
}

void VideoSteuerung::setzeEcke(bool an)
{
    const Turnier *t = turnier();
    const Runde *r = runde();
    m_ecke1.clear();
    m_ecke2.clear();
    if (!an || !t || !r)
        return;
    const std::vector<std::string> &taenze = effektiveTaenze(*t, *r);
    if (m_wahl.tanz < 0 || static_cast<std::size_t>(m_wahl.tanz) >= taenze.size())
        return;
    m_eckeTurnierId = t->id;
    m_eckeRunde = m_wahl.runde;
    const Englischbereich bereich(videoEnglisch(*t));
    m_ecke1 = anzeigeTanz(taenze[static_cast<std::size_t>(m_wahl.tanz)]);
    m_ecke2 = videoRundeTanz(m_v, *t, m_wahl.runde, m_wahl.tanz);
}

Videogestaltung VideoSteuerung::vorschaugestaltung() const
{
    return m_gestaltung; // den Stil der Vorlage trägt die Szene (vorschauszene)
}

Videoszene VideoSteuerung::vorschauszene() const
{
    return tanzAlsTafel(mitVorlage(mitRand(m_szene), m_gestaltung.vorlage));
}

Videoszene VideoSteuerung::sendungsszene() const
{
    return tanzAlsTafel(mitVorlage(mitRand(m_sendeszene), m_gesendet.vorlage));
}

// --- Vorlagen ------------------------------------------------------------------

void VideoSteuerung::ladeVorlagen()
{
    if (m_vorlagenGeladen && m_v.videovorlagen == m_vorlagenStand && m_v.videovorlage == m_vorlagenWahlStand)
        return;
    m_vorlagenGeladen = true;
    m_vorlagenStand = m_v.videovorlagen;
    m_vorlagenWahlStand = m_v.videovorlage;
    m_vorlagen = videovorlagenDer(m_v);
    m_vorlagenkennung = QString::fromStdString(m_v.videovorlage);
    setzeVorlagenzeiger();
    fuelleVorlagen();
}

std::shared_ptr<const Videovorlage> VideoSteuerung::vorlagenzeiger(const Turnier *t, const std::shared_ptr<const Videovorlage> &bisher) const
{
    const QString gilt = geltendeVorlage(t);
    const auto it = std::find_if(m_vorlagen.cbegin(), m_vorlagen.cend(), [&gilt](const Videovorlage &x) { return x.kennung == gilt; });
    const std::shared_ptr<const Videovorlage> satz = it == m_vorlagen.cend() ? videosatz(gilt) : nullptr;
    if (it == m_vorlagen.cend() && !satz)
        return nullptr; // Auslieferungszustand
    const Videovorlage &quelle = satz ? *satz : *it;
    // „Video statt Bild“ wirkt auch ohne Hintergrundbild in der Vorlage, „ohne Bild“ nimmt nur eines weg.
    const bool anders = m_vorlagengrund == Vorlagengrund::Video || (m_vorlagengrund == Vorlagengrund::Ohne && hatHintergrundbild(quelle));
    if (satz && !anders)
        return satz;
    Videovorlage neu = !anders ? quelle : m_vorlagengrund == Vorlagengrund::Ohne ? ohneHintergrundbild(quelle) : mitHintergrundvideo(quelle);
    if (bisher && *bisher == neu) // derselbe Inhalt behält seinen Zeiger
        return bisher;
    meldeVorlageAn(neu);
    return std::make_shared<const Videovorlage>(std::move(neu));
}

void VideoSteuerung::setzeVorlagenzeiger()
{
    if (!kenntVorlage(m_vorlagenkennung) && !istVideosatz(m_vorlagenkennung.toStdString())) // ein Satz einer neueren Fassung bleibt gewählt
        m_vorlagenkennung.clear();
    m_gestaltung.vorlage = vorlagenzeiger(turnier(), m_gestaltung.vorlage);
    // Solange nichts auf Sendung ist, gilt die neue Vorlage dort sofort.
    if (m_sendewahl.bild == Videobild::Nichts && !eckeAn())
        m_gesendet = m_gestaltung;
    for (QWidget *k : m_stilknoepfe) {
        k->setEnabled(!m_gestaltung.vorlage);
        k->setToolTip(m_gestaltung.vorlage ? tr("Farben und Logo bestimmt die gewählte Vorlage.") : QString());
    }
}

bool VideoSteuerung::kenntVorlage(const QString &kennung) const
{
    return videosatz(kennung) || std::any_of(m_vorlagen.cbegin(), m_vorlagen.cend(), [&kennung](const Videovorlage &x) { return x.kennung == kennung; });
}

QString VideoSteuerung::geltendeVorlage(const Turnier *t) const
{
    if (t && !t->videovorlage.empty()) {
        const QString k = QString::fromStdString(t->videovorlage);
        if (k == QLatin1String("-"))
            return QString();
        if (kenntVorlage(k)) // gelöscht oder aus einer neueren Fassung: wie die Veranstaltung
            return k;
    }
    return kenntVorlage(m_vorlagenkennung) ? m_vorlagenkennung : QString();
}

void VideoSteuerung::waehleTurniervorlage(const QString &kennung)
{
    if (!turnier() || !speichereTurniervorlage)
        return;
    speichereTurniervorlage(m_wahl.turnier, kennung);
    setzeVorlagenzeiger();
    fuelleTurniervorlage();
    zeichneNeu();
}

void VideoSteuerung::fuelleTurniervorlage()
{
    if (!m_turniervorlage)
        return;
    const Turnier *t = turnier();
    const QSignalBlocker sperre(m_turniervorlage);
    m_turniervorlage->clear();
    m_turniervorlage->addItem(tr("wie die Veranstaltung"), QString());
    m_turniervorlage->addItem(tr("Auslieferungszustand"), QStringLiteral("-"));
    for (const Videosatz &s : videosaetze())
        m_turniervorlage->addItem(s.name, s.kennung);
    for (const Videovorlage &x : m_vorlagen)
        m_turniervorlage->addItem(x.name.isEmpty() ? tr("Ohne Namen") : x.name, x.kennung);
    m_turniervorlage->setCurrentIndex(std::max(0, m_turniervorlage->findData(t ? QString::fromStdString(t->videovorlage) : QString())));
    m_turniervorlage->setEnabled(t && speichereTurniervorlage);
    m_nurHier->setVisible(!speichereVorlagen); // Arbeitsplatz oder Nur-Ansicht
    const QString vorschlag = t ? vorgeschlagenerVideosatz(*t) : QString();
    m_vorschlag->setVisible(t && speichereTurniervorlage && !vorschlag.isEmpty() && geltendeVorlage() != vorschlag);
    m_vorschlag->setProperty("kennung", vorschlag);
    for (const Videosatz &s : videosaetze())
        if (s.kennung == vorschlag)
            m_vorschlag->setText(tr("Vorschlag: %1").arg(s.name));
}

void VideoSteuerung::fuelleVorlagen()
{
    if (!m_vorlagenwahl)
        return;
    const QSignalBlocker sperre(m_vorlagenwahl);
    m_vorlagenwahl->clear();
    m_vorlagenwahl->addItem(tr("Auslieferungszustand"), QString());
    for (const Videosatz &s : videosaetze())
        m_vorlagenwahl->addItem(s.name, s.kennung);
    for (const Videovorlage &x : m_vorlagen)
        m_vorlagenwahl->addItem(x.name.isEmpty() ? tr("Ohne Namen") : x.name, x.kennung);
    m_vorlagenwahl->setCurrentIndex(std::max(0, m_vorlagenwahl->findData(m_vorlagenkennung)));
    fuelleTurniervorlage();
}

void VideoSteuerung::setzeVorlagen(const QList<Videovorlage> &vorlagen, const QString &gewaehlt)
{
    m_vorlagen = vorlagen;
    m_vorlagenkennung = gewaehlt;
    setzeVorlagenzeiger();
    fuelleVorlagen();
    if (speichereVorlagen)
        speichereVorlagen(m_vorlagen, m_vorlagenkennung);
    zeichneNeu();
}

void VideoSteuerung::waehleVorlage(const QString &kennung)
{
    setzeVorlagen(m_vorlagen, kennung);
}

bool VideoSteuerung::ladeVorlagendatei(const QString &pfad, QString *fehler)
{
    Videovorlage x;
    if (!ladeVideovorlage(pfad, x, fehler))
        return false;
    x.kennung = neueVorlagenkennung(); // dieselbe Datei darf zweimal geladen werden
    x.name = freierVorlagenname(x.name.isEmpty() ? tr("Ohne Namen") : x.name, m_vorlagen); // in der Liste unterscheidbar
    QList<Videovorlage> alle = m_vorlagen;
    alle << x;
    setzeVorlagen(alle, x.kennung);
    return true;
}

QString VideoSteuerung::nurHierText()
{
    return tr("Auf diesem Rechner werden Videovorlagen nicht gespeichert: Änderungen gelten nur, solange das Videofenster offen ist, "
              "und eine Änderung am Hauptrechner ersetzt sie. Dauerhafte Vorlagen am Hauptrechner anlegen.");
}

void VideoSteuerung::oeffneVorlageneditor(const QString &kennung)
{
    if (m_editor) {
        m_editor->raise();
        m_editor->activateWindow();
        return;
    }
    // Nicht modal: Während am Layout gearbeitet wird, bleibt das Steuerfenster bedienbar.
    auto *d = new VideoEditor(m_vorlagen, kennung.isEmpty() ? m_vorlagenkennung : kennung, m_gestaltung, this);
    m_editor = d;
    d->setAttribute(Qt::WA_DeleteOnClose);
    if (m_wahl.bild != Videobild::Nichts)
        d->zeigeEinblendung(m_wahl.bild);
    // Gerade vom Assistenten übernommen: Die Vorlage bleibt auch ohne Änderung im Editor.
    if (auto *k = kennung.isEmpty() ? nullptr : d->findChild<QDialogButtonBox *>())
        k->button(QDialogButtonBox::Cancel)->setText(tr("Ohne Änderung schließen"));
    if (auto *spalte = speichereVorlagen ? nullptr : qobject_cast<QBoxLayout *>(d->QWidget::layout())) {
        auto *warnung = new QLabel(nurHierText(), d);
        warnung->setObjectName(QStringLiteral("warnung"));
        warnung->setWordWrap(true);
        spalte->insertWidget(0, warnung);
    }
    connect(d, &QDialog::accepted, this, [this, d] { uebernimmVorlagen(d->anfangsvorlagen(), d->vorlagen(), d->gewaehlt()); });
    d->show();
}

// Nur was im Editor geändert, angelegt oder gelöscht wurde: Was inzwischen von
// anderer Stelle kam (Mehrplatzbetrieb, „Datei laden“), bleibt erhalten.
void VideoSteuerung::uebernimmVorlagen(const QList<Videovorlage> &anfang, const QList<Videovorlage> &ergebnis, const QString &gewaehlt)
{
    const auto finde = [](const QList<Videovorlage> &liste, const QString &kennung) {
        return std::find_if(liste.begin(), liste.end(), [&kennung](const Videovorlage &x) { return x.kennung == kennung; });
    };
    QList<Videovorlage> jetzt = m_vorlagen;
    for (const Videovorlage &alt : anfang)
        if (finde(ergebnis, alt.kennung) == ergebnis.end())
            jetzt.removeIf([&alt](const Videovorlage &x) { return x.kennung == alt.kennung; });
    for (const Videovorlage &neu : ergebnis) {
        const auto vorher = finde(anfang, neu.kennung);
        if (vorher != anfang.end() && *vorher == neu)
            continue; // unverändert
        if (const auto ziel = std::find_if(jetzt.begin(), jetzt.end(), [&neu](const Videovorlage &x) { return x.kennung == neu.kennung; });
            ziel != jetzt.end())
            *ziel = neu;
        else
            jetzt << neu;
    }
    setzeVorlagen(jetzt, gewaehlt);
}

bool VideoSteuerung::brauchtAlpha(int platz, const Videoszene &s, const Videogestaltung &g) const
{
    if (!s.vorlage.p) // der Auslieferungszustand kennt nur deckend und durchsichtig
        return false;
    if (!(m_alphaSzene[platz] == s)) {
        m_alphaSzene[platz] = s;
        m_alpha[platz] = videoBrauchtAlpha(s, g);
    }
    return m_alpha[platz];
}

bool VideoSteuerung::vorschauBrauchtAlpha() const { return brauchtAlpha(0, vorschauszene(), vorschaugestaltung()); }
bool VideoSteuerung::sendungBrauchtAlpha() const { return brauchtAlpha(1, sendungsszene(), sendegestaltung()); }

Videoszene VideoSteuerung::mitRand(Videoszene s) const
{
    s.ecke1 = m_ecke1;
    s.ecke2 = m_ecke2;
    s.zusatzuhr = m_gestaltung.uhrZusatz;
    // Platzhalter für ein eigenes Layout der Tafel: aus ihrem Turnier, nicht aus der Einblendung daneben.
    s.randfelder.clear();
    if (!m_ecke1.isEmpty()) {
        s.randfelder.insert(QStringLiteral("veranstaltung"), QString::fromStdString(m_v.titel));
        s.randfelder.insert(QStringLiteral("ort"),
                            QString::fromStdString(m_v.turnierstaette.ort.empty() ? m_v.turnierstaette.name : m_v.turnierstaette.ort));
        s.randfelder.insert(QStringLiteral("tanz"), m_ecke1);
        s.randfelder.insert(QStringLiteral("rundeTanz"), m_ecke2);
        const auto it = std::find_if(m_v.turniere.begin(), m_v.turniere.end(), [this](const Turnier &t) { return t.id == m_eckeTurnierId; });
        if (it != m_v.turniere.end()) {
            const Englischbereich bereich(videoEnglisch(*it));
            s.randfelder.insert(QStringLiteral("turnier"), videoKlassenName(m_v, *it));
            s.randfelder.insert(QStringLiteral("runde"), videoRundenName(m_v, *it, m_eckeRunde));
        }
    }
    return s;
}

QString VideoSteuerung::eckeVeraltet() const
{
    if (!eckeAn())
        return QString();
    const auto it = std::find_if(m_v.turniere.begin(), m_v.turniere.end(), [this](const Turnier &t) { return t.id == m_eckeTurnierId; });
    QString jetzt;
    if (it == m_v.turniere.end()) {
        jetzt = tr("Das Turnier gibt es nicht mehr.");
    } else if (turnierstand(*it).zustand == Turnierzustand::Laeuft) {
        if (const int r = laufendeRunde(*it); r >= 0 && r != m_eckeRunde)
            jetzt = tr("Es läuft: %1.").arg(videoRundenName(m_v, *it, r));
    } else {
        for (const Turnier &x : m_v.turniere)
            if (x.flaecheId == it->flaecheId && turnierstand(x).zustand == Turnierzustand::Laeuft) {
                jetzt = tr("Es läuft: %1.").arg(videoTurnierName(x));
                break;
            }
        if (jetzt.isEmpty() && turnierstand(*it).zustand == Turnierzustand::Abgeschlossen)
            jetzt = tr("Das Turnier ist beendet.");
    }
    return jetzt.isEmpty() ? QString() : tr("Oben links steht noch „%1, %2“. %3 Tanz neu senden oder die Tafel wegnehmen.").arg(m_ecke1, m_ecke2, jetzt);
}

void VideoSteuerung::schalteEcke(bool an)
{
    setzeEcke(an);
    const QSignalBlocker sperre(m_eckeAn);
    m_eckeAn->setChecked(eckeAn());
    zeichneNeu();
}

bool VideoSteuerung::starteWeg(const QString &weg, QString *grund)
{
    const auto art = weg == QLatin1String("sdi") ? VideoSignalzeile::Art::Sdi
        : weg == QLatin1String("ndi")            ? VideoSignalzeile::Art::Ndi
        : weg == QLatin1String("omt")            ? VideoSignalzeile::Art::Omt
        : weg == QLatin1String("browser")        ? VideoSignalzeile::Art::Browser
                                                 : VideoSignalzeile::Art::Schirme;
    for (VideoSignalzeile *z : m_signale)
        if (z->art() == art)
            return z->schalteEin(grund);
    return false;
}

void VideoSteuerung::setzeAufdecken(int sekunden)
{
    m_aufdeckSekunden = std::max(0, sekunden);
    if (m_aufdeckSekunden == 0 && m_aufdecken->isActive()) {
        m_aufdecken->stop();
        starteAutoAus(); // es kommt nichts mehr dazu
    }
}

void VideoSteuerung::setzeEinteilungNamen(bool an)
{
    if (m_wahl.namen == an)
        return;
    m_wahl.namen = an;
    if (m_wahl.bild == Videobild::Einteilung)
        m_wahl.seite = 0;
    if (m_automatik)
        planeAutomatik();
    aktualisiere();
}

void VideoSteuerung::setzeBlaettern(Blaettern was, int sekunden)
{
    m_blaetternWas = was;
    m_blaetterSekunden = std::max(1, sekunden);
    starteBlaettern();
}

void VideoSteuerung::starteBlaettern()
{
    // Die Automatik blättert nach ihrem eigenen Plan. Beim Kiss and Cry sind die Seiten aufgedeckte Felder.
    const bool liste = (m_sendeszene.form == Videoform::Liste || m_sendeszene.form == Videoform::Nummern) && m_sendeszene.seiten > 1 && m_automatikBis < 0;
    if (liste && (m_blaetternWas == Blaettern::Alle || (m_blaetternWas == Blaettern::Wertungsgericht && m_sendewahl.bild == Videobild::Wertungsgericht)))
        m_blaettern->start(m_blaetterSekunden * 1000);
    else
        m_blaettern->stop();
}

// Nach der letzten Seite wieder die erste. Die Vorschau blättert nur mit, wenn sie dasselbe zeigt.
void VideoSteuerung::blaettereWeiter()
{
    if (m_sendeszene.seiten < 2)
        return;
    Videowahl w = m_sendewahl;
    w.seite = (w.seite + 1) % m_sendeszene.seiten;
    const Videoszene s = baueVideoszene(m_v, w);
    if (s.form == Videoform::Leer)
        return;
    const bool dasselbe = zuletztGesendet(m_wahl.bild) && m_wahl.seite == m_sendewahl.seite;
    m_sendewahl = m_letzteSendung = w;
    m_sendeszene = s;
    if (dasselbe) {
        const QSignalBlocker sperre(m_seite);
        m_seite->setValue(w.seite + 1);
        m_wahl.seite = m_seite->value() - 1;
    }
    starteBlaettern();
    zeichneNeu();
}

void VideoSteuerung::setzeVorlagengrund(Vorlagengrund was, const QString &pfad)
{
    m_vorlagengrund = was;
    if (!pfad.isEmpty())
        m_videopfad = pfad;
    m_grundwahl->setCurrentIndex(std::max(0, m_grundwahl->findData(static_cast<int>(was))));
    speichereEinstellungen();
    stelleVideoBereit();
    setzeVorlagenzeiger();
    zeichneNeu();
}

const Hintergrundvideo *VideoSteuerung::gewaehltesVideo() const
{
    for (const auto &x : m_videos)
        if (x->quelle() == m_gestaltung.video)
            return x.get();
    return nullptr;
}

// Das gewählte Video läuft schon vor dem Senden, dann steht es mit dem ersten Bild da.
void VideoSteuerung::stelleVideoBereit()
{
    m_videowahl->setToolTip(m_videopfad);
    m_gestaltung.video.reset();
    if (m_vorlagengrund == Vorlagengrund::Video && Hintergrundvideo::vorhanden()) {
        // Nach einem Fehler neu versuchen: Die Datei kann inzwischen da sein.
        const auto it = std::find_if(m_videos.cbegin(), m_videos.cend(),
                                     [this](const auto &x) { return x->pfad() == m_videopfad && x->fehler().isEmpty(); });
        if (it != m_videos.cend()) {
            m_gestaltung.video = (*it)->quelle();
        } else {
            m_videos.push_back(std::make_unique<Hintergrundvideo>(m_videopfad));
            connect(m_videos.back().get(), &Hintergrundvideo::gefallen, this, [this] { zeigeHinweise(); });
            m_gestaltung.video = m_videos.back()->quelle();
        }
    }
    raeumeVideos();
}

void VideoSteuerung::raeumeVideos()
{
    std::erase_if(m_videos, [this](const auto &x) { return x->quelle() != m_gestaltung.video && x->quelle() != m_gesendet.video; });
}

// Läuft auf dem, was auf Sendung ist; die Vorschau darf inzwischen etwas anderes zeigen.
void VideoSteuerung::deckeAuf()
{
    if (m_sendewahl.bild != Videobild::KissAndCry || m_aufdeckSekunden <= 0)
        return;
    Videowahl w = m_sendewahl;
    ++w.seite;
    const Videoszene s = baueVideoszene(m_v, w);
    if (s.form == Videoform::Leer) {
        starteAutoAus();
        return;
    }
    const bool dasselbe = m_wahl.bild == w.bild && m_wahl.turnier == w.turnier && m_wahl.runde == w.runde && m_wahl.tanz == w.tanz
        && m_wahl.startnummer == w.startnummer;
    // Der Platz nach offener Wertung kommt nur mit Freigabe, nie von selbst ohne sie.
    if (const Runde &r = m_v.turniere[static_cast<std::size_t>(w.turnier)].runden[static_cast<std::size_t>(w.runde)];
        videoOffenePlaetze(r) && !s.zeilen.last().rechts.isEmpty() && !platzFrei(w)) {
        starteAutoAus();
        return;
    }
    m_sendewahl = m_letzteSendung = w;
    m_sendeszene = s;
    if (dasselbe) {
        const QSignalBlocker sperre(m_seite);
        m_seite->setValue(std::min(w.seite + 2, s.seiten));
        m_wahl.seite = m_seite->value() - 1;
    }
    if (w.seite + 1 < s.seiten)
        m_aufdecken->start(m_aufdeckSekunden * 1000);
    starteAutoAus();
    zeichneNeu();
}

bool VideoSteuerung::zuletztGesendet(Videobild bild) const
{
    const Videowahl &a = m_letzteSendung;
    const Videowahl &b = m_wahl;
    if (a.bild != bild || a.turnier != b.turnier || a.runde != b.runde)
        return false;
    switch (bild) {
    case Videobild::Tanz: return a.tanz == b.tanz;
    case Videobild::Einteilung: return a.tanz == b.tanz && a.gruppe == b.gruppe;
    case Videobild::Paar: return a.startnummer == b.startnummer;
    case Videobild::Tanzpunkte: return a.tanz == b.tanz;
    case Videobild::KissAndCry: return a.startnummer == b.startnummer && a.tanz == b.tanz;
    case Videobild::Offizieller: return a.offizieller == b.offizieller;
    case Videobild::Siegerehrung: return a.platz == b.platz;
    default: return true;
    }
}

void VideoSteuerung::setzeFernsteuerung(bool an)
{
    delete m_fern;
    m_fern = nullptr;
    QString text;
    if (an) {
        // Schlüssel einmal erzeugen und behalten, sonst müssten die Tasten neu belegt werden.
        QSettings s;
        QString schluessel = s.value(QStringLiteral("video/fernschluessel")).toString();
        if (schluessel.isEmpty()) {
            schluessel = VideoFernsteuerung::neuerSchluessel();
            s.setValue(QStringLiteral("video/fernschluessel"), schluessel);
        }
        m_fern = new VideoFernsteuerung(*this, schluessel, this);
        m_fern->erlaubeFreigabe(m_fernFreigabe->isChecked());
        const bool netz = m_fernNetz->isChecked();
        if (m_fern->starte(VideoFernsteuerung::kPort, netz)) {
            text = netz ? tr("Bereit, auch aus dem Netz erreichbar.") : tr("Bereit, nur auf diesem Rechner erreichbar.");
        } else {
            delete m_fern;
            m_fern = nullptr;
            text = tr("Port %1 ist belegt. Läuft das Programm zweimal?").arg(VideoFernsteuerung::kPort);
        }
    }
    setzeTextrolle(m_fernStand, an && !m_fern ? Farbrolle::Fehler : Farbrolle::Gedaempft, false);
    m_fernStand->setText(text);
    m_fernAdressen->setEnabled(m_fern != nullptr);
    m_fernSeite->setEnabled(m_fern != nullptr);
}

void VideoSteuerung::zeigeFernseite()
{
    if (!m_fern)
        return;
    const QString adresse = m_fern->seitenadresse();
    QMessageBox m(QMessageBox::Information, tr("Bedienseite"),
                  m_fernNetz->isChecked() ? tr("Diese Adresse am Rechner oder Tablet des Bedieners im Browser öffnen:")
                                          : tr("Diese Adresse geht nur auf diesem Rechner. Für einen anderen Platz erst „Auch aus dem "
                                               "Netz erreichbar“ einschalten."),
                  QMessageBox::NoButton, this);
    m.setInformativeText(adresse + QStringLiteral("\n\n")
                         + tr("Die Adresse enthält den Schlüssel: Wer sie hat, kann Einblendungen senden."));
    schwaerzeImBericht(&m);
    QPushButton *kopieren = m.addButton(tr("Adresse &kopieren"), QMessageBox::AcceptRole);
    QPushButton *oeffnen = m.addButton(tr("Hier &öffnen"), QMessageBox::ActionRole);
    m.setEscapeButton(m.addButton(tr("&Schließen"), QMessageBox::RejectRole));
    m.setDefaultButton(kopieren);
    m.exec();
    if (m.clickedButton() == kopieren)
        QGuiApplication::clipboard()->setText(adresse);
    else if (m.clickedButton() == oeffnen)
        QDesktopServices::openUrl(QUrl(adresse));
}


void VideoSteuerung::zeigeFernadressen()
{
    if (!m_fern)
        return;
    QDialog d(this);
    d.setWindowTitle(tr("Adressen für das Stream Deck"));
    auto *l = new QVBoxLayout(&d);
    auto *text = new QLabel(tr("Im Stream Deck je Taste die Aktion „System: Website“ anlegen, die Adresse einfügen und "
                               "„GET-Anfrage im Hintergrund“ ankreuzen. Die Adressen enthalten einen Schlüssel; nicht "
                               "weitergeben."));
    text->setWordWrap(true);
    l->addWidget(text);
    const auto adressen = m_fern->adressen();
    auto *tabelle = new QTableWidget(static_cast<int>(adressen.size()), 2);
    tabelle->setHorizontalHeaderLabels({tr("Taste"), tr("Adresse")});
    schwaerzeImBericht(tabelle, 1);
    tabelle->verticalHeader()->hide();
    tabelle->setEditTriggers(QAbstractItemView::NoEditTriggers);
    tabelle->setSelectionBehavior(QAbstractItemView::SelectRows);
    tabelle->setSelectionMode(QAbstractItemView::SingleSelection);
    for (int i = 0; i < tabelle->rowCount(); ++i) {
        tabelle->setItem(i, 0, new QTableWidgetItem(adressen.at(i).first));
        tabelle->setItem(i, 1, new QTableWidgetItem(adressen.at(i).second));
    }
    tabelle->resizeColumnToContents(0);
    tabelle->horizontalHeader()->setStretchLastSection(true);
    tabelle->selectRow(0);
    l->addWidget(tabelle, 1);
    auto *zeile = new QHBoxLayout;
    auto *kopieren = new QPushButton(tr("Adresse &kopieren"));
    auto *zu = new QPushButton(tr("&Schließen"));
    zeile->addWidget(kopieren);
    zeile->addStretch(1);
    zeile->addWidget(zu);
    l->addLayout(zeile);
    auto kopiere = [tabelle] {
        if (const QTableWidgetItem *i = tabelle->item(tabelle->currentRow(), 1))
            QGuiApplication::clipboard()->setText(i->text());
    };
    connect(kopieren, &QPushButton::clicked, &d, kopiere);
    connect(tabelle, &QTableWidget::cellDoubleClicked, &d, kopiere);
    connect(zu, &QPushButton::clicked, &d, &QDialog::accept);
    d.resize(820, 520);
    d.exec();
}

bool VideoSteuerung::sende()
{
    zeichneNeu(); // Vorschau frisch aus dem Modell
    if (m_szene.form == Videoform::Leer)
        return false;
    if (m_testbild)
        setzeTestbild(false);
    beendeAutomatikVonHand();
    m_automatikBis = -1;
    m_sendewahl = m_wahl;
    m_sendeszene = m_szene;
    const Videowahl gesendet = m_wahl;
    m_gesendet = m_gestaltung;
    if (m_wahl.bild == Videobild::Tanz && eckeAn())
        setzeEcke(true);
    const Turnier *t = turnier();
    m_sendeturnierId = t ? t->id : 0;
    const Starter *st = t && (m_wahl.bild == Videobild::Paar || m_wahl.bild == Videobild::KissAndCry)
        ? starterMitNummer(m_v, *t, m_wahl.startnummer) : nullptr;
    m_sendestarterId = st ? st->id : 0;
    m_sendehinweis.clear();
    m_freigabehinweis.clear();
    m_fernhinweis.clear();
    // Der Sieger ist gezeigt, jetzt gibt es nichts mehr zu verraten.
    if (m_wahl.bild == Videobild::Siegerehrung && m_szene.sieger && ausgabeAktiv() && freigabe() == Freigabe::Siegerehrung)
        m_freigegeben[freigabeSchluessel(m_wahl.turnier)].stufe = Freigabe::Alles;
    m_letzteSendung = gesendet;
    m_aufdecken->stop();
    if (m_wahl.bild == Videobild::KissAndCry && m_wahl.seite + 1 < m_szene.seiten) {
        // Das nächste Feld liegt gleich in der Vorschau: Jedes „Auf Sendung“ deckt eins auf.
        const QSignalBlocker sperre(m_seite);
        m_seite->setValue(m_seite->value() + 1);
        m_wahl.seite = m_seite->value() - 1;
        if (m_aufdeckSekunden > 0)
            m_aufdecken->start(m_aufdeckSekunden * 1000);
    }
    starteAutoAus();
    starteBlaettern();
    zeichneNeu();
    return true;
}

VideoSteuerung::Rueckfrage VideoSteuerung::rueckfrage() const
{
    // Ohne laufende Ausgabe sieht es niemand: proben ohne Rückfrage und ohne Freigabe.
    const Turnier *t = turnier();
    if (!t || !ausgabeAktiv() || m_szene.form == Videoform::Leer || freigegeben(m_wahl.bild))
        return {};
    const Videobild bild = videoIstEndstand(m_v, m_wahl) ? Videobild::Wertung : m_wahl.bild;
    const bool teil = nurNachrangig(bild); // nur das Kleine Finale, das Große bleibt gesperrt
    const bool einzeln = bild == Videobild::Siegerehrung || offenePlaetze(bild);
    Rueckfrage f;
    const bool tanz = nurDieserTanz(bild);
    f.titel = bild == Videobild::Zwischenstand ? tr("Zwischenstand zeigen") : tr("Ergebnis zeigen");
    f.text = tanz ? tr("%1 jetzt öffentlich zeigen?\n%2").arg(m_szene.titel, videoTurnierName(*t))
        : m_erloschen.contains(freigabeSchluessel(m_wahl.turnier)) ? tr("Das Ergebnis wurde seit der Freigabe geändert. Plätze geprüft?\n%1").arg(videoTurnierName(*t))
        : teil ? tr("%1 jetzt öffentlich zeigen?\n%2").arg(videoRundenName(m_v, *t, m_wahl.runde), videoTurnierName(*t))
        : bild == Videobild::Zwischenstand ? tr("Zwischenstand jetzt öffentlich zeigen?\n%1").arg(videoTurnierName(*t))
                                           : tr("Ergebnis jetzt öffentlich zeigen?\n%1").arg(videoTurnierName(*t));
    f.zusatz = tanz ? tr("Freigegeben werden nur die Plätze in diesem Tanz.")
        : teil ? tr("Freigegeben werden nur die Plätze dieses Finales. Ergebnis, Siegerehrung und Podest bleiben gesperrt.")
        : bild == Videobild::Zwischenstand ? tr("Die Runde läuft noch. Gefragt wird nach jedem gewerteten Tanz neu.")
        : einzeln
            ? tr("Freigegeben wird nur die Siegerehrung, Platz für Platz. Ergebnis, Wertung und Podest gehen erst, wenn Platz 1 gezeigt ist.")
            : tr("Danach senden auch die Stream-Deck-Tasten Ergebnis, Wertung, Podest und Siegerehrung dieses Turniers.");
    f.marke = QStringLiteral("%1-%2").arg(fernnummer(false)).arg(
        QString::fromLatin1(QCryptographicHash::hash(freigabestand(bild).toUtf8(), QCryptographicHash::Sha1).toHex()));
    return f;
}

QString VideoSteuerung::freigabestand(Videobild bild) const
{
    return nurDieserTanz(bild) ? tanzstand()
        : nurNachrangig(bild) ? listenstand(Videobild::Wertung)
        : bild == Videobild::Zwischenstand ? zwischenstand() : ergebnisstand(m_v, *turnier());
}

bool VideoSteuerung::gibFreiUndSende(const QString &marke)
{
    zeichneNeu();
    if (marke.isEmpty() || rueckfrage().marke != marke) {
        m_freigabehinweis = tr("Nicht gesendet: Während der Rückfrage hat sich die Vorschau geändert. Bitte prüfen.");
        zeigeHinweise();
        return false;
    }
    const Videobild bild = videoIstEndstand(m_v, m_wahl) ? Videobild::Wertung : m_wahl.bild;
    const int k = freigabeSchluessel(m_wahl.turnier);
    if (nurDieserTanz(bild))
        m_tanzFrei.insert(freigabestand(bild));
    else if (nurNachrangig(bild))
        m_teilFrei.insert(k, freigabestand(bild));
    else if (bild == Videobild::Zwischenstand)
        m_zwischenFrei.insert(k, freigabestand(bild));
    else
        setzeFreigabe(bild == Videobild::Siegerehrung || offenePlaetze(bild) ? Freigabe::Siegerehrung : Freigabe::Alles);
    return sende();
}

bool VideoSteuerung::sendeMitRueckfrage()
{
    zeichneNeu();
    const Rueckfrage f = rueckfrage();
    if (f.marke.isEmpty())
        return sende();
    QMessageBox frage(QMessageBox::Question, f.titel, f.text, QMessageBox::NoButton, this);
    frage.setInformativeText(f.zusatz);
    QPushButton *ja = frage.addButton(tr("&Jetzt zeigen"), QMessageBox::AcceptRole);
    QPushButton *nein = frage.addButton(tr("&Abbrechen"), QMessageBox::RejectRole);
    frage.setDefaultButton(nein);
    frage.setEscapeButton(nein);
    // „Ausblenden“ muss immer gehen, auch während der Frage.
    bool ausblenden = false;
    connect(new QShortcut(m_weg->shortcut(), &frage), &QShortcut::activated, &frage, [&] {
        ausblenden = true;
        nein->click();
    });
    frage.exec();
    if (ausblenden) {
        nimmWeg();
        m_freigabehinweis = tr("Ausgeblendet. Das Ergebnis wurde nicht gesendet.");
        zeigeHinweise();
        return false;
    }
    if (frage.clickedButton() != ja)
        return false;
    // Netz und Fernsteuerung laufen während der Frage weiter: nur senden, wonach gefragt wurde.
    return gibFreiUndSende(f.marke);
}

// --- Bedienseite im Browser ----------------------------------------------------

qint64 VideoSteuerung::fernnummer(bool sendung) const
{
    const int i = sendung ? 1 : 0;
    const Videoszene s = sendung ? sendungsszene() : vorschauszene();
    const Videogestaltung g = sendung ? sendegestaltung() : vorschaugestaltung();
    const Videogestaltung &a = m_ferngestaltung[i];
    if (m_fernnummer[i] == 0 || !(s == m_fernszene[i]) || a.hintergrund != g.hintergrund || a.keyfarbe != g.keyfarbe
        || a.bildPfad != g.bildPfad || a.balkenVon != g.balkenVon || a.balkenBis != g.balkenBis || a.akzent != g.akzent || a.text != g.text
        || a.logoPfad != g.logoPfad || a.uhrZusatz != g.uhrZusatz) {
        m_fernszene[i] = s;
        m_ferngestaltung[i] = g;
        // Aus der Uhr: Auch nach einem Neustart hat eine offene Seite keine alte Nummer in der Hand.
        m_fernnummer[i] = std::max(m_fernnummer[i] + 1, QDateTime::currentMSecsSinceEpoch());
    }
    return m_fernnummer[i];
}

QImage VideoSteuerung::fernbild(bool sendung, const QSize &groesse) const
{
    QImage b(groesse, QImage::Format_RGB32);
    b.fill(Qt::black);
    QPainter p(&b);
    if (sendung && m_testbild)
        zeichneTestbild(p, b.rect(), 0, 50, tr("Testbild"), sendegestaltung());
    else
        zeichneVideoszene(p, b.rect(), sendung ? sendungsszene() : vorschauszene(), sendung ? sendegestaltung() : vorschaugestaltung());
    return b;
}

QList<VideoSteuerung::Fernliste> VideoSteuerung::fernlisten() const
{
    QList<Fernliste> aus;
    const auto liste = [&aus](const char *feld, const QString &name, const QComboBox *box) {
        Fernliste f{QString::fromLatin1(feld), name, {}, box->currentIndex(), box->count()};
        for (int i = 0; i < box->count(); ++i)
            f.eintraege << box->itemText(i);
        aus << f;
    };
    const auto zahl = [&aus](const char *feld, const QString &name, const QSpinBox *box) {
        aus << Fernliste{QString::fromLatin1(feld), name, {}, box->value() - box->minimum(), box->maximum() - box->minimum() + 1};
    };
    liste("turnier", tr("Turnier"), m_turnier);
    liste("runde", tr("Runde"), m_runde);
    liste("tanz", tr("Tanz"), m_tanz);
    zahl("gruppe", runde() && videoDurchgaenge(*runde()) ? tr("Durchgang") : tr("Gruppe"), m_gruppe);
    liste("paar", tr("Paar"), m_paar);
    liste("offizieller", tr("Offizieller"), m_offizieller);
    liste("platz", tr("Platz"), m_platz);
    zahl("seite", tr("Seite"), m_seite);
    return aus;
}

bool VideoSteuerung::waehleEintrag(const QString &feld, int nr)
{
    for (const auto &[name, box] : QList<std::pair<QString, QComboBox *>>{{QStringLiteral("turnier"), m_turnier},
                                                                          {QStringLiteral("runde"), m_runde},
                                                                          {QStringLiteral("tanz"), m_tanz},
                                                                          {QStringLiteral("paar"), m_paar},
                                                                          {QStringLiteral("offizieller"), m_offizieller},
                                                                          {QStringLiteral("platz"), m_platz}})
        if (name == feld) {
            if (nr < 0 || nr >= box->count())
                return false;
            box->setCurrentIndex(nr);
            return true;
        }
    return false;
}

bool VideoSteuerung::waehleStartnummer(int nr)
{
    const int i = m_paar->findData(nr);
    if (i < 0)
        return false;
    m_paar->setCurrentIndex(i);
    if (m_wahl.bild != Videobild::KissAndCry) // dort gleich die Punkte dieses Paars
        waehle(Videobild::Paar);
    return true;
}

void VideoSteuerung::nimmWeg(const QString &grund)
{
    beendeAutomatikVonHand();
    leereSendung(grund);
}

void VideoSteuerung::leereSendung(const QString &grund)
{
    m_automatikBis = -1;
    m_sendewahl = Videowahl();
    m_sendeszene = Videoszene();
    m_sendeturnierId = 0;
    m_sendehinweis = grund;
    if (m_testbild)
        setzeTestbild(false); // sonst bliebe es nach „Ausblenden“ stehen
    m_autoAus->stop();
    m_aufdecken->stop();
    m_blaettern->stop();
    zeichneNeu();
}

void VideoSteuerung::zeigeSendung()
{
    if (m_sendewahl.bild == Videobild::Nichts && !eckeAn())
        m_gesendet = m_gestaltung;
    raeumeVideos();
    const Videoszene szene = sendungsszene();
    const Videogestaltung g = sendegestaltung();
    m_sendung->zeige(szene, g);
    if (m_ausgabe)
        m_ausgabe->zeige(szene, g);
    for (VideoSignalzeile *z : m_signale)
        z->zeige(szene, g);
    const bool belegt = m_sendewahl.bild != Videobild::Nichts;
    m_weg->setEnabled(belegt || m_testbild);
    const QString tafel = eckeAn() ? tr("Tafel %1").arg(m_ecke1) : QString();
    const QString name = m_testbild ? tr("TESTBILD")
        : belegt                    ? videobildName(m_sendewahl.bild) + (tafel.isEmpty() ? QString() : QStringLiteral(" + ") + tafel)
        : tafel.isEmpty()           ? tr("nichts")
                                    : tafel;
    // Rot nur, wenn wirklich jemand zusieht.
    const QString rahmen = monitorrahmen(ausgabeAktiv());
    if (m_sendekasten->styleSheet() != rahmen)
        m_sendekasten->setStyleSheet(rahmen);
    QString titel = ausgabeAktiv() ? tr("Auf Sendung: %1").arg(name) : tr("Ausgabe aus, Probe: %1").arg(name);
    if (m_autoAus->isActive())
        titel += tr(", noch %1 s").arg((m_autoAus->remainingTime() + 999) / 1000);
    if (m_ausgabe)
        titel += QStringLiteral(" (%1×%2)")
                     .arg(std::lround(m_ausgabe->width() * m_ausgabe->devicePixelRatio()))
                     .arg(std::lround(m_ausgabe->height() * m_ausgabe->devicePixelRatio()));
    m_sendetitel->setText(titel);
    m_sendetitel->setToolTip(titel); // falls der Platz nicht reicht
}

void VideoSteuerung::pruefeSendung()
{
    switch (m_sendewahl.bild) {
    case Videobild::Pause: // der Text bleibt, das Turnier bestimmt nur die Sprache
        if (const auto it = std::find_if(m_v.turniere.begin(), m_v.turniere.end(), [this](const Turnier &t) { return t.id == m_sendeturnierId; });
            m_sendeturnierId != 0 && it != m_v.turniere.end())
            m_sendewahl.turnier = static_cast<int>(it - m_v.turniere.begin());
        return;
    case Videobild::Nichts:
    case Videobild::Infotext:
    case Videobild::Uhr:
        return; // unabhängig vom Turnier
    default:
        break;
    }
    // Turnier wiederfinden; ohne Kennung (0) gilt der Index.
    if (m_sendeturnierId != 0) {
        const auto it = std::find_if(m_v.turniere.begin(), m_v.turniere.end(),
                                     [this](const Turnier &t) { return t.id == m_sendeturnierId; });
        if (it == m_v.turniere.end()) {
            leereSendung(tr("Das Turnier gibt es nicht mehr."));
            return;
        }
        m_sendewahl.turnier = static_cast<int>(it - m_v.turniere.begin());
    }
    const Videoszene neu = baueVideoszene(m_v, m_sendewahl);
    if (neu.form == Videoform::Leer) {
        leereSendung(neu.hinweis);
        return;
    }
    if (m_sendewahl.bild == Videobild::Paar || m_sendewahl.bild == Videobild::KissAndCry) {
        const Starter *st = starterMitNummer(m_v, m_v.turniere[static_cast<std::size_t>(m_sendewahl.turnier)],
                                             m_sendewahl.startnummer);
        if (!st || st->id != m_sendestarterId) {
            leereSendung(tr("Die Startnummer gehört jetzt zu jemand anderem. Bitte prüfen und neu senden."));
            return;
        }
    }
    if (m_sendewahl.bild == Videobild::KissAndCry) {
        // Der Platz gilt für den Augenblick des Aufdeckens. Kommt danach das nächste Paar
        // in die Wertung, bleibt er stehen; ändern sich die eigenen Punkte, geht alles weg.
        Videoszene alt = m_sendeszene, jetzt = neu;
        if (!alt.zeilen.isEmpty() && !jetzt.zeilen.isEmpty() && !alt.zeilen.last().rechtsUnten.isEmpty()) // „1 von 3“
            jetzt.zeilen.last() = alt.zeilen.last();
        // Offene Wertung: Mit der letzten Formation kommt der Platz als weiteres Feld dazu.
        if (!alt.zeilen.isEmpty() && alt.zeilen.last().rechts.isEmpty())
            jetzt.seiten = alt.seiten;
        if (jetzt == alt && neu.seiten > alt.seiten) {
            // Der Platz ist da: Er liegt als Nächstes in der Vorschau.
            m_sendeszene.seiten = neu.seiten;
            const Videowahl &a = m_sendewahl, &b = m_wahl;
            if (a.bild == b.bild && a.turnier == b.turnier && a.runde == b.runde && a.startnummer == b.startnummer && a.seite == b.seite) {
                const QSignalBlocker sperre(m_seite);
                m_seite->setRange(1, neu.seiten);
                m_seite->setSuffix(tr(" von %1").arg(neu.seiten));
                m_seite->setValue(a.seite + 2);
                m_wahl.seite = m_seite->value() - 1;
            }
        }
        if (!(jetzt == alt))
            leereSendung(tr("Die Punkte dieses Paars haben sich geändert. Bitte prüfen und neu senden."));
        return;
    }
    // Entscheidungen und Auslosung nicht vor den Augen der Zuschauer umschreiben: nach einer
    // Korrektur wegnehmen, der Bediener prüft und sendet neu.
    const bool entscheidung = verraetErgebnis(m_sendewahl.bild) || m_sendewahl.bild == Videobild::Zwischenstand
        || m_sendewahl.bild == Videobild::Tanzpunkte || m_sendewahl.bild == Videobild::Qualifizierte || m_sendewahl.bild == Videobild::Ausgeschiedene
        || m_sendewahl.bild == Videobild::Einteilung;
    if (entscheidung && !(neu == m_sendeszene)) {
        leereSendung(tr("Die Daten dazu haben sich geändert. Bitte prüfen und neu senden."));
        return;
    }
    m_sendeszene = neu;
}

// Nur die Uhrzeit neu und einmal je Minute der Zeitplan; der Rest der Szenen
// ändert sich nicht mit der Zeit.
void VideoSteuerung::uhrTakt()
{
    const auto mitUhrzeit = [](Videobild b) { return b == Videobild::Uhr || b == Videobild::Pause; };
    if (const int minute = QTime::currentTime().minute();
        minute != m_planMinute && (ausZeitplan(m_wahl.bild) || ausZeitplan(m_sendewahl.bild))) {
        m_planMinute = minute;
        if (ausZeitplan(m_sendewahl.bild))
            pruefeSendung();
        if (ausZeitplan(m_wahl.bild))
            zeichneNeu();
    }
    if (mitUhrzeit(m_wahl.bild))
        m_szene = baueVideoszene(m_v, m_wahl);
    if (mitUhrzeit(m_sendewahl.bild))
        m_sendeszene = baueVideoszene(m_v, m_sendewahl);
    m_vorschau->zeige(vorschauszene(), vorschaugestaltung());
    zeigeSendung();
    zeigeHinweise();
}

void VideoSteuerung::schritt(QComboBox *box, int d)
{
    if (box->count() == 0)
        return;
    box->setCurrentIndex(std::clamp(box->currentIndex() + d, 0, box->count() - 1));
}

bool VideoSteuerung::ausgabeAktiv() const
{
    return m_ausgabe || std::any_of(m_signale.begin(), m_signale.end(), [](const VideoSignalzeile *z) { return z->aktiv(); });
}

bool VideoSteuerung::ausgabeBewegt() const { return m_ausgabe && m_ausgabe->laeuft(); }

void VideoSteuerung::beginneErsteAusgabe()
{
    if (ausgabeAktiv())
        return; // kommt zu einer laufenden dazu und zeigt dasselbe
    leereSendung(); // eine Probe geht nicht von selbst hinaus
    schalteEcke(false);
    m_letzteSendung = Videowahl(); // „nächstes Paar“ überspringt das geprobte nicht
}

void VideoSteuerung::ausgabeGeaendert()
{
    const bool an = ausgabeAktiv();
    if (an && !m_wach)
        m_wach = std::make_unique<Wachhalter>();
    else if (!an)
        m_wach.reset();
    if (!an && m_testbild)
        setzeTestbild(false);
    zeigeSendung();
    zeigeHinweise();
}

void VideoSteuerung::setzeTestbild(bool an)
{
    m_testbild = an && ausgabeAktiv();
    m_testknopf->setChecked(m_testbild);
    if (m_ausgabe)
        m_ausgabe->setzeTestbild(m_testbild ? tr("Bildschirm %1×%2, %3 Hz")
                                                  .arg(std::lround(m_ausgabe->width() * m_ausgabe->devicePixelRatio()))
                                                  .arg(std::lround(m_ausgabe->height() * m_ausgabe->devicePixelRatio()))
                                                  .arg(m_ausgabe->screen()->refreshRate())
                                            : QString());
    for (VideoSignalzeile *z : m_signale)
        z->setzeTestbild(m_testbild);
    zeigeSendung();
}

void VideoSteuerung::fuelleBildschirme()
{
    const QVariant alt = m_bildschirm->currentData();
    const QSignalBlocker sperre(m_bildschirm);
    m_bildschirm->clear();
    m_bildschirm->addItem(tr("Fenster 1920×1080 (kleiner, wenn der Bildschirm nicht reicht)"), 1080);
    m_bildschirm->addItem(tr("Fenster 3840×2160 (kleiner, wenn der Bildschirm nicht reicht)"), 2160);
    const QList<QScreen *> schirme = QGuiApplication::screens();
    for (qsizetype i = 0; i < schirme.size(); ++i)
        m_bildschirm->addItem(tr("Vollbild auf %1").arg(schirmText(schirme.at(i), static_cast<int>(i) + 1)), schirmKennung(schirme.at(i)));
    m_bildschirm->setCurrentIndex(std::max(0, m_bildschirm->findData(alt)));
}

// Qt schöbe das Vollbild auf den nächsten Bildschirm, also über die Bedienung.
void VideoSteuerung::schirmWeg(QScreen *x)
{
    if (m_ausgabe && !m_ausgabeschirm.isEmpty() && schirmKennung(x) == m_ausgabeschirm) {
        m_ausgabe->hide();
        m_schirmhinweis = tr("Der Bildschirm der Ausgabe ist weg. Sobald er wieder da ist, geht es dort mit demselben Bild weiter.");
        zeigeHinweise();
    }
    QTimer::singleShot(0, this, [this] { fuelleBildschirme(); });
}

void VideoSteuerung::schirmDa()
{
    fuelleBildschirme();
    QScreen *x = m_ausgabe && !m_schirmhinweis.isEmpty() ? schirmMitKennung(m_ausgabeschirm) : nullptr;
    if (!x)
        return;
    m_ausgabe->setGeometry(x->geometry());
    m_ausgabe->showFullScreen();
    m_schirmhinweis.clear();
    raise();
    activateWindow();
    zeigeSendung();
    zeigeHinweise();
}

void VideoSteuerung::setzeAusgabeAktiv(bool an)
{
    if (!an) {
        if (m_ausgabe) {
            m_ausgabe->darfSchliessen = nullptr;
            m_ausgabe->close(); // closeEvent → geschlossen → Zeiger leeren
        }
        for (VideoSignalzeile *z : m_signale)
            z->beende();
        return;
    }
    if (m_ausgabe)
        return;
    beginneErsteAusgabe();
    m_ausgabe = new VideoAusgabe; // eigenes Fenster ohne Eltern
    m_ausgabe->setzeBewegt(true);
    m_ausgabe->setAttribute(Qt::WA_DeleteOnClose);
    m_ausgabe->setAttribute(Qt::WA_QuitOnClose, false);
    m_ausgabe->setWindowTitle(tr("Videoausgabe – Bild"));
    m_ausgabe->darfSchliessen = [this] { return darfEnden(); };
    connect(m_ausgabe, &VideoAusgabe::zeichenwegGefallen, this, [this](const QString &grund) { meldeZeichenwegGefallen(grund); });
    connect(m_ausgabe, &VideoAusgabe::geschlossen, this, [this] {
        m_ausgabe = nullptr;
        m_schirmhinweis.clear();
        m_ausgabeschirm.clear();
        m_start->setText(tr("Ausgabe &starten"));
        m_bildschirm->setEnabled(true);
        ausgabeGeaendert();
    });
    zeigeSendung();
    if (QScreen *schirm = schirmMitKennung(m_bildschirm->currentData().toString())) {
        m_ausgabeschirm = schirmKennung(schirm);
        m_ausgabe->setWindowFlag(Qt::FramelessWindowHint);
        m_ausgabe->setCursor(Qt::BlankCursor);
        m_ausgabe->setGeometry(schirm->geometry());
        m_ausgabe->showFullScreen();
    } else {
        // Echte Bildpunkte, auf hochauflösenden Schirmen also weniger Fensterpunkte.
        const QSize platz = screen()->availableSize() - QSize(0, 40); // Titelleiste
        const int h = datenInt(m_bildschirm, 1080);
        const QSize voll = QSize(h * 16 / 9, h) / screen()->devicePixelRatio();
        m_ausgabe->resize(voll.width() <= platz.width() && voll.height() <= platz.height()
                              ? voll
                              : QSize(16, 9).scaled(platz, Qt::KeepAspectRatio));
        m_ausgabe->show();
    }
    QSettings().setValue(QStringLiteral("video/bildschirm"), m_bildschirm->currentData());
    // Erst jetzt: Das Fenster steht schon mit dem Bild vom Prozessor.
    setzeZeichenweg(m_zeichenweg);
    m_start->setText(tr("Ausgabe b&eenden"));
    if (m_testbild)
        setzeTestbild(true);
    ausgabeGeaendert(); // jetzt steht die Größe fest
    m_bildschirm->setEnabled(false);
    // Bedienung bleibt im Steuerfenster.
    raise();
    activateWindow();
}

void VideoSteuerung::setzeZeichenweg(Zeichenweg w)
{
    m_zeichenhinweis.clear();
    m_zeichenweg = w;
    QString grund;
    if (m_ausgabe && !m_ausgabe->setzeZeichenweg(w, &grund)) {
        meldeZeichenwegGefallen(grund);
        return;
    }
    m_zeichenmit->setCurrentIndex(m_zeichenmit->findData(static_cast<int>(w)));
    speichereEinstellungen();
    zeigeHinweise();
}

// Beim Prozessor bleiben, bis der Bediener die Grafikkarte wieder wählt: Ein
// Treiber, der einmal ausfiel, soll die Sendung nicht noch einmal stören.
void VideoSteuerung::meldeZeichenwegGefallen(const QString &grund)
{
    m_zeichenweg = Zeichenweg::Prozessor;
    m_zeichenhinweis = tr("Die Ausgabe läuft wieder mit normaler Bewegung weiter. %1").arg(kernText(grund));
    m_zeichenmit->setCurrentIndex(m_zeichenmit->findData(static_cast<int>(m_zeichenweg)));
    speichereEinstellungen();
    zeigeHinweise();
}

void VideoSteuerung::ladeEinstellungen()
{
    QSettings s;
    s.beginGroup(QStringLiteral("video"));
    const int hg = s.value(QStringLiteral("hintergrund"), static_cast<int>(m_gestaltung.hintergrund)).toInt();
    if (hg >= static_cast<int>(Videohintergrund::Schwarz) && hg <= static_cast<int>(Videohintergrund::Bild))
        m_gestaltung.hintergrund = static_cast<Videohintergrund>(hg);
    const QColor farbe(s.value(QStringLiteral("keyfarbe"), m_gestaltung.keyfarbe.name()).toString());
    if (farbe.isValid())
        m_gestaltung.keyfarbe = farbe;
    m_gestaltung.bildPfad = s.value(QStringLiteral("bild")).toString();
    for (const auto &[name, feld] : {std::pair("balkenVon", &Videogestaltung::balkenVon), std::pair("balkenBis", &Videogestaltung::balkenBis),
                                     std::pair("akzent", &Videogestaltung::akzent)})
        if (const QColor c(s.value(QLatin1String(name)).toString()); c.isValid())
            m_gestaltung.*feld = c;
    m_gestaltung.logoPfad = s.value(QStringLiteral("logo")).toString();
    m_gestaltung.text = m_gestaltung.balkenVon.lightnessF() + m_gestaltung.balkenBis.lightnessF() > 1.2 ? QColor(16, 20, 28) : QColor(Qt::white);
    m_gestaltung.bewegung = s.value(QStringLiteral("bewegung"), true).toBool();
    m_videopfad = s.value(QStringLiteral("hintergrundvideo")).toString();
    if (const int was = s.value(QStringLiteral("vorlagengrund"), 0).toInt(); was > 0 && was <= static_cast<int>(Vorlagengrund::Video))
        m_vorlagengrund = static_cast<Vorlagengrund>(was);
    m_gestaltung.uhrZusatz = s.value(QStringLiteral("uhrZusatz"), false).toBool();
    if (s.value(QStringLiteral("zeichnenMit")).toString() == QLatin1String("grafikkarte"))
        m_zeichenweg = Zeichenweg::Grafikkarte;
    s.endGroup();
}

void VideoSteuerung::merkeFarben()
{
    // Auf hellen Balken dunkle Schrift.
    m_gestaltung.text = m_gestaltung.balkenVon.lightnessF() + m_gestaltung.balkenBis.lightnessF() > 1.2 ? QColor(16, 20, 28) : QColor(Qt::white);
    speichereEinstellungen();
    zeichneNeu();
}

void VideoSteuerung::speichereEinstellungen() const
{
    QSettings s;
    s.beginGroup(QStringLiteral("video"));
    s.setValue(QStringLiteral("hintergrund"), static_cast<int>(m_gestaltung.hintergrund));
    s.setValue(QStringLiteral("keyfarbe"), m_gestaltung.keyfarbe.name());
    s.setValue(QStringLiteral("bild"), m_gestaltung.bildPfad);
    s.setValue(QStringLiteral("balkenVon"), m_gestaltung.balkenVon.name());
    s.setValue(QStringLiteral("balkenBis"), m_gestaltung.balkenBis.name());
    s.setValue(QStringLiteral("akzent"), m_gestaltung.akzent.name());
    s.setValue(QStringLiteral("logo"), m_gestaltung.logoPfad);
    s.setValue(QStringLiteral("bewegung"), m_gestaltung.bewegung);
    s.setValue(QStringLiteral("uhrZusatz"), m_gestaltung.uhrZusatz);
    s.setValue(QStringLiteral("vorlagengrund"), static_cast<int>(m_vorlagengrund));
    s.setValue(QStringLiteral("hintergrundvideo"), m_videopfad);
    s.setValue(QStringLiteral("zeichnenMit"), m_zeichenweg == Zeichenweg::Grafikkarte ? QStringLiteral("grafikkarte")
                                                                                     : QStringLiteral("prozessor"));
    s.endGroup();
}

} // namespace tz
