// Videoausgabe, dritte Schicht: Ausgabefenster und Steuerfenster (siehe
// videoausgabe.h). Das Steuerfenster liest das Modell nur; es ändert nichts
// und ist deshalb auch am Arbeitsplatz „nur Ansicht“ erreichbar.
#include "videoausgabe.h"
#include "seiten.h"
#include "systemfarben.h"
#include "videofernsteuerung.h"
#include "videogpu.h"

#include "kern/auswertung.h"
#include "kern/gesamtergebnis.h"
#include "kern/regelfassung.h"
#include "kern/rundenablauf.h"
#include "kern/stammdaten.h"
#include "kern/stichrunde.h"
#include "kern/verfahren.h"

#include <QAbstractButton>
#include <QAbstractSpinBox>
#include <QButtonGroup>
#include <QCheckBox>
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
#include <QSet>
#include <QSettings>
#include <QSignalBlocker>
#include <QSize>
#include <QSpinBox>
#include <QStringList>
#include <QStyle>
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
QString ergebnisstand(const Turnier &t)
{
    if (!videoErgebnisSteht(t))
        return QString();
    QStringList aus;
    for (const Ergebniszeile &z : gesamtergebnisImTurnier(t).zeilen) {
        int starter = 0;
        for (const Meldung &m : t.meldungen)
            if (m.startnummer == z.startnummer)
                starter = m.starterId;
        aus << QStringLiteral("%1/%2:%3-%4,%5,%6").arg(z.startnummer).arg(starter).arg(z.platz.von).arg(z.platz.bis)
                   .arg(static_cast<int>(z.status)).arg(z.letzteRunde);
    }
    for (const Runde &r : t.runden) {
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

// Einblendungen in der Reihenfolge der Knöpfe.
QList<Videobild> knopfbilder()
{
    return {Videobild::Tanz,          Videobild::Paar,     Videobild::Offizieller,  Videobild::Einteilung,
            Videobild::Qualifizierte, Videobild::Ausgeschiedene, Videobild::Ergebnis, Videobild::Wertung,
            Videobild::Siegerehrung,  Videobild::Pause,    Videobild::Infotext, Videobild::Uhr,
            Videobild::Zeitplan,      Videobild::AlsNaechstes};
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
}

void VideoAusgabe::zeige(const Videoszene &s, const Videogestaltung &g)
{
    m_gestaltung = g;
    fordereBild();
    const Videoszene &ziel = m_danach ? *m_danach : m_szene;
    if (s == ziel)
        return;
    if (!m_bewegt || !g.bewegung || !isVisible()) {
        setzeLaeuft(false);
        m_danach.reset();
        m_szene = s;
        return;
    }
    // Steht das Bild schon (fast), gilt die laufende Bewegung als beendet.
    if (m_laeuft && static_cast<double>(m_zeit.elapsed()) < 0.8 * videoaufbauDauer(m_von, m_szene)) {
        if (s.form != Videoform::Leer) {
            m_danach = s;
            return;
        }
        // Mitten im Auftritt weggenommen: vermutlich ein Fehlgriff, sofort weg.
        setzeLaeuft(false);
        m_danach.reset();
        m_szene = s;
        return;
    }
    setzeLaeuft(false);
    m_danach.reset();
    beginne(s);
}

void VideoAusgabe::beginne(const Videoszene &s)
{
    m_von = m_szene;
    m_szene = s;
    if (videouebergangDauer(m_von, m_szene) <= 0)
        return;
    m_zeit.start();
    setzeLaeuft(true);
}

void VideoAusgabe::setzeLaeuft(bool an)
{
    m_laeuft = an;
    if (!an || m_flaeche)
        m_takt.stop();
    else
        m_takt.start(16, Qt::PreciseTimer, this); // rund 60 Bilder je Sekunde
    if (an)
        fordereBild();
}

void VideoAusgabe::fordereBild()
{
    if (m_flaeche)
        m_flaeche->fordereBild();
    else
        update();
}

// Nach der Uhr, nicht nach Bildern: ein langsamer Rechner lässt Bilder aus,
// die Bewegung dauert trotzdem gleich lang.
void VideoAusgabe::schalteWeiter()
{
    if (!m_laeuft)
        return;
    const double ende = m_danach ? videoaufbauDauer(m_von, m_szene) : videouebergangDauer(m_von, m_szene);
    if (static_cast<double>(m_zeit.elapsed()) < ende)
        return;
    setzeLaeuft(false);
    if (m_danach) {
        const Videoszene naechste = *m_danach;
        m_danach.reset();
        beginne(naechste);
    }
}

void VideoAusgabe::timerEvent(QTimerEvent *e)
{
    if (e->timerId() == m_takt.timerId()) {
        schalteWeiter();
        update();
    } else if (e->timerId() == m_wacht.timerId()) {
        // Verdeckte Fenster bekommen keinen Bildwechsel; der Ablauf geht trotzdem weiter.
        if (m_laeuft) {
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
            if (m_laeuft)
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
    if (m_laeuft)
        setzeLaeuft(true); // Takt des neuen Wegs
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
    p.fillRect(rect(), Qt::black);
    // 16:9 eingepasst, Rest schwarz.
    int b = width();
    int h = b * 9 / 16;
    if (h > height()) {
        h = height();
        b = h * 16 / 9;
    }
    const QRect flaeche((width() - b) / 2, (height() - h) / 2, b, h);
    if (m_laeuft)
        zeichneVideouebergang(p, flaeche, m_von, m_szene, static_cast<double>(m_zeit.elapsed()), m_gestaltung);
    else
        zeichneVideoszene(p, flaeche, m_szene, m_gestaltung);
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
    emit geschlossen();
    QWidget::closeEvent(e);
}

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
    m_gruppe = new QSpinBox;
    m_paar = new QComboBox;
    m_offizieller = new QComboBox;
    m_platz = new QComboBox;
    m_platz->setPlaceholderText(tr("erst nach Auswertung der Endrunde"));
    m_seite = new QSpinBox;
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
    auto mitSchritten = [this](QComboBox *box) {
        auto *zeile = new QHBoxLayout;
        zeile->setContentsMargins(0, 0, 0, 0);
        auto *zurueck = new QToolButton;
        zurueck->setText(QStringLiteral("◀"));
        zurueck->setToolTip(tr("Vorheriger Eintrag"));
        auto *vor = new QToolButton;
        vor->setText(QStringLiteral("▶"));
        vor->setToolTip(tr("Nächster Eintrag"));
        connect(zurueck, &QToolButton::clicked, this, [this, box] { schritt(box, -1); });
        connect(vor, &QToolButton::clicked, this, [this, box] { schritt(box, 1); });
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
    reihe(tr("T&anz:"), m_tanz, mitSchritten(m_tanz));
    form->addRow(tr("&Gruppe:"), m_gruppe);
    reihe(tr("&Paar:"), m_paar, mitSchritten(m_paar));
    reihe(tr("&Offizieller:"), m_offizieller, mitSchritten(m_offizieller));
    reihe(tr("P&latz:"), m_platz, mitSchritten(m_platz));
    m_freigabe = new QCheckBox(tr("Ergebnis freigegeben"));
    m_freigabe->setToolTip(tr("Erst zur Siegerehrung ankreuzen. Vorher fragt „Auf Sendung“ bei Ergebnis, Wertung und Siegerehrung "
                              "dieses Turniers nach, und das Stream Deck sendet sie nicht. Nach einer Korrektur erlischt "
                              "der Haken."));
    form->addRow(QString(), m_freigabe);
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

    auto *knoepfe = new QGroupBox(tr("Einblendung in die Vorschau legen"));
    auto *raster = new QGridLayout(knoepfe);
    m_bilder = new QButtonGroup(this);
    m_bilder->setExclusive(false); // höchstens eine gewählt, aber abwählbar
    [[maybe_unused]] QFont fett = font();
    fett.setBold(true);
    fett.setPointSizeF(fett.pointSizeF() * 1.15);
    const QList<Videobild> bilder = knopfbilder();
    for (qsizetype i = 0; i < bilder.size(); ++i) {
        auto *k = new QPushButton(videobildName(bilder.at(i)));
        k->setCheckable(true);
#ifndef Q_OS_MACOS // höhere Knöpfe zeichnet macOS als alte Rechtecke
        k->setMinimumHeight(48);
        k->setFont(fett);
#endif
        m_bilder->addButton(k, static_cast<int>(bilder.at(i)));
        raster->addWidget(k, static_cast<int>(i / 3), static_cast<int>(i % 3));
    }
    links->addWidget(knoepfe);
    links->addStretch(1);
    m_linkeSpalte = linkeSpalte;
    m_linkerBereich = rollbar(linkeSpalte);
    haupt->addWidget(m_linkerBereich, 0);

    // --- rechts: Vorschau und Sendung, Hinweis, Hintergrund, Ausgabe ---
    auto *rechts = new QVBoxLayout;
    auto *monitore = new QGridLayout;
    auto monitor = [monitore](int spalte, QLabel *titel, VideoAusgabe *bild, QPushButton *k) {
        QFont f = titel->font();
        f.setBold(true);
        titel->setFont(f);
        bild->setMinimumSize(320, 180);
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
        monitore->addWidget(k, 2, spalte);
        monitore->setColumnStretch(spalte, 1);
        return kasten;
    };
    m_vorschau = new VideoAusgabe;
    m_sendung = new VideoAusgabe;
    m_sendung->setzeBewegt(true); // die Vorschau zeigt gleich das fertige Bild
    m_sendetitel = new QLabel;
    m_senden = new QPushButton(tr("Auf Sendung"));
    m_senden->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_Return));
    m_senden->setToolTip(tr("Vorschau in die Ausgabe übernehmen (%1)")
                             .arg(m_senden->shortcut().toString(QKeySequence::NativeText)));
    m_weg = new QPushButton(tr("Ausblenden"));
    m_weg->setShortcut(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_Return));
    m_weg->setToolTip(tr("Einblendung aus der Ausgabe nehmen, nur der Hintergrund bleibt (%1)")
                          .arg(m_weg->shortcut().toString(QKeySequence::NativeText)));
    monitor(0, new QLabel(tr("Vorschau")), m_vorschau, m_senden);
    m_sendekasten = monitor(1, m_sendetitel, m_sendung, m_weg);
    monitore->setRowStretch(1, 1);
    rechts->addLayout(monitore, 1);
    m_hinweis = new QLabel;
    m_hinweis->setWordWrap(true);
    setzeTextrolle(m_hinweis, Farbrolle::Fehler, true);
    rechts->addWidget(m_hinweis);

    auto *hg = new QGroupBox(tr("Darstellung"));
    auto *hgSpalte = new QVBoxLayout(hg);
    auto *hgZeile = new QHBoxLayout;
    hgSpalte->addLayout(hgZeile);
    m_hintergrund = new QComboBox;
    m_hintergrund->addItem(tr("Key-Farbe"), static_cast<int>(Videohintergrund::Keyfarbe));
    m_hintergrund->addItem(tr("Schwarz"), static_cast<int>(Videohintergrund::Schwarz));
    m_hintergrund->addItem(tr("Bild"), static_cast<int>(Videohintergrund::Bild));
    m_hintergrund->setCurrentIndex(m_hintergrund->findData(static_cast<int>(m_gestaltung.hintergrund)));
    m_farbe = new QPushButton(tr("&Farbe …"));
    m_bildwahl = new QPushButton(tr("&Bild …"));
    auto *uhrZusatz = new QCheckBox(tr("&Uhr immer zeigen"));
    uhrZusatz->setChecked(m_gestaltung.uhrZusatz);
    hgZeile->addWidget(m_hintergrund);
    hgZeile->addWidget(m_farbe);
    hgZeile->addWidget(m_bildwahl);
    hgZeile->addWidget(uhrZusatz);
    auto *bewegung = new QCheckBox(tr("Animatione&n"));
    bewegung->setToolTip(tr("Einblendungen bewegt ein- und ausblenden. Ausschalten, wenn der Rechner ruckelt."));
    bewegung->setChecked(m_gestaltung.bewegung);
    hgZeile->addWidget(bewegung);
    hgZeile->addStretch(1);
    auto *autoZeile = new QHBoxLayout;
    m_autoAn = new QCheckBox(tr("Bauchbinden von selbst ausblenden na&ch"));
    m_autoAn->setToolTip(tr("Gilt für Tanz, Paar, Offizielle und Infotext. Siegerehrung, Listen und Tafeln bleiben stehen."));
    m_autoSek = new QSpinBox;
    m_autoSek->setRange(2, 60);
    m_autoSek->setSuffix(tr(" s"));
    m_autoSek->setAccessibleName(tr("Sekunden bis zum Ausblenden"));
    autoZeile->addWidget(m_autoAn);
    autoZeile->addWidget(m_autoSek);
    autoZeile->addStretch(1);
    hgSpalte->addLayout(autoZeile);
    auto *wegZeile = new QHBoxLayout;
    m_zeichenmit = new QComboBox;
    m_zeichenmit->addItem(tr("Prozessor"), static_cast<int>(Zeichenweg::Prozessor));
    m_zeichenmit->addItem(tr("Grafikkarte"), static_cast<int>(Zeichenweg::Grafikkarte));
    m_zeichenmit->setCurrentIndex(m_zeichenmit->findData(static_cast<int>(m_zeichenweg)));
    m_zeichenmit->setToolTip(tr("Gilt nur für das Ausgabefenster und wirkt sofort. „Grafikkarte“ zeigt die Bilder im Takt des "
                                "Bildschirms, das macht Bewegungen gleichmäßiger. Das Bild ist auf beiden Wegen dasselbe. "
                                "Fällt die Grafikkarte aus, übernimmt der Prozessor."));
    auto *wegText = new QLabel(tr("&Zeichnen mit:"));
    wegText->setBuddy(m_zeichenmit);
    wegZeile->addWidget(wegText);
    wegZeile->addWidget(m_zeichenmit);
    wegZeile->addStretch(1);
    hgSpalte->addLayout(wegZeile);
    rechts->addWidget(hg);

    auto *ausgabeKasten = new QGroupBox(tr("Ausgabe"));
    auto *ausZeile = new QHBoxLayout(ausgabeKasten);
    m_bildschirm = new QComboBox;
    m_bildschirm->addItem(tr("Fenster 1920×1080 (kleiner, wenn der Bildschirm nicht reicht)"), -1);
    const QList<QScreen *> schirme = QGuiApplication::screens();
    for (qsizetype i = 0; i < schirme.size(); ++i) {
        const QRect g = schirme.at(i)->geometry();
        m_bildschirm->addItem(tr("Vollbild auf Bildschirm %1 (%2, %3×%4)")
                                  .arg(i + 1)
                                  .arg(schirme.at(i)->name())
                                  .arg(g.width())
                                  .arg(g.height()),
                              static_cast<int>(i));
    }
    // Vorgabe: zweiter Bildschirm, falls vorhanden, sonst Fenster.
    m_bildschirm->setCurrentIndex(schirme.size() > 1 ? 2 : 0);
    m_start = new QPushButton(tr("Ausgabe &starten"));
#ifndef Q_OS_MACOS // höhere Knöpfe zeichnet macOS als alte Rechtecke
    m_start->setMinimumHeight(40);
#endif
    ausZeile->addWidget(m_bildschirm, 1);
    ausZeile->addWidget(m_start);
    rechts->addWidget(ausgabeKasten);

    auto *fernKasten = new QGroupBox(tr("Fernsteuerung (Stream Deck)"));
    auto *fernZeile = new QHBoxLayout(fernKasten);
    m_fernAn = new QCheckBox(tr("&Einschalten"));
    m_fernAn->setToolTip(tr("Nimmt Befehle von Programmen auf diesem Rechner an, solange dieses Fenster offen ist."));
    m_fernAdressen = new QPushButton(tr("A&dressen für die Tasten …"));
    m_fernStand = new QLabel;
    m_fernStand->setWordWrap(true);
    fernZeile->addWidget(m_fernAn);
    fernZeile->addWidget(m_fernAdressen);
    fernZeile->addWidget(m_fernStand, 1);
    rechts->addWidget(fernKasten);
    haupt->addLayout(rechts, 1);

    m_uhrTakt = new QTimer(this);
    m_uhrTakt->setInterval(1000);
    connect(m_uhrTakt, &QTimer::timeout, this, [this] { uhrTakt(); });
    m_autoAus = new QTimer(this);
    m_autoAus->setSingleShot(true);
    connect(m_autoAus, &QTimer::timeout, this, [this] { nimmWeg(); });
    {
        QSettings s;
        m_autoAn->setChecked(s.value(QStringLiteral("video/autoAus"), false).toBool());
        m_autoSek->setValue(s.value(QStringLiteral("video/autoSekunden"), 6).toInt());
        m_autoSek->setEnabled(m_autoAn->isChecked());
        m_autoSekunden = m_autoAn->isChecked() ? m_autoSek->value() : 0;
    }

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
    for (QComboBox *box : {m_tanz, m_paar, m_offizieller, m_platz})
        connect(box, &QComboBox::currentIndexChanged, this, [this] { uebernehmeAuswahl(); });
    for (QSpinBox *box : {m_gruppe, m_seite})
        connect(box, &QSpinBox::valueChanged, this, [this] { uebernehmeAuswahl(); });
    for (QLineEdit *e : {m_text1, m_text2})
        connect(e, &QLineEdit::textChanged, this, [this] { uebernehmeAuswahl(); });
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
    connect(m_bilder, &QButtonGroup::idClicked, this, [this](int id) { schalte(static_cast<Videobild>(id)); });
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
    connect(m_freigabe, &QCheckBox::clicked, this, [this](bool an) { setzeErgebnisFreigabe(an); });
    connect(m_fernAdressen, &QPushButton::clicked, this, [this] { zeigeFernadressen(); });
    connect(m_start, &QPushButton::clicked, this, [this] { setzeAusgabeAktiv(!ausgabeAktiv()); });
    // Eingabetaste in einem Feld darf keine Einblendung auslösen: kein Standardknopf.
    for (QPushButton *k : findChildren<QPushButton *>()) {
        k->setAutoDefault(false);
        k->setDefault(false);
    }
    for (QComboBox *box : findChildren<QComboBox *>())
        box->installEventFilter(this);
    for (QAbstractSpinBox *box : findChildren<QAbstractSpinBox *>())
        box->installEventFilter(this);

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
    m_linkerBereich->setMinimumWidth(m_linkeSpalte->sizeHint().width()
                                     + style()->pixelMetric(QStyle::PM_ScrollBarExtent) + 12);
    layout()->activate(); // Fenster gleich auf die neue Mindestbreite bringen
    QDialog::showEvent(e);
}

void VideoSteuerung::keyPressEvent(QKeyEvent *e)
{
    if (e->key() == Qt::Key_Escape) {
        e->accept(); // nicht versehentlich Steuerung und Ausgabe schließen
        return;
    }
    QDialog::keyPressEvent(e);
}

bool VideoSteuerung::eventFilter(QObject *o, QEvent *e)
{
    if (e->type() == QEvent::Wheel) {
        e->ignore(); // geht an den Elternteil weiter, also an den Rollbereich
        return true;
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
    fuelleFilter();
    // Verlegt jemand das gewählte Turnier auf einen anderen Tag oder eine andere
    // Fläche, bleibt es gewählt; der Filter weicht.
    if (const Turnier *t = turnier(); t && !passtZumFilter(*t))
        hebeFilterAuf();
    fuelleTurniere();
    fuelleRunden();
    pruefeFreigaben();
    pruefeSendung();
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
            m_runde->addItem(q(rundenName(*t, static_cast<int>(i))), static_cast<int>(i));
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
            m_tanz->addItem(q(taenze[i]), static_cast<int>(i));
    }
    waehleNachDaten(m_tanz, altTanz, 0);

    // Gruppen der Auslosung.
    int gruppen = 1;
    if (r)
        for (const auto &g : r->auslosung.gruppen)
            gruppen = std::max(gruppen, static_cast<int>(g.size()));
    m_gruppe->setRange(1, gruppen);
    if (neueRunde)
        m_gruppe->setValue(1);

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
        for (int nr : nummern) {
            const QString name = videoStarterName(m_v, *t, nr);
            m_paar->addItem(name.isEmpty() ? QString::number(nr) : tr("%1 – %2").arg(nr).arg(name), nr);
        }
    }
    waehleNachDaten(m_paar, altPaar, 0);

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
        dazu(t->rollen.protokollId);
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
        if (t)
            for (int i = static_cast<int>(t->runden.size()) - 1; i >= 0; --i)
                m_pauseMit->addItem(videoTurnierName(*t) + QStringLiteral(" · ") + q(rundenName(*t, i)));
        for (const Turnier &x : m_v.turniere)
            m_pauseMit->addItem(videoTurnierName(x));
        m_pauseMit->setCurrentIndex(-1);
        m_pauseMit->setEditText(alt);
    }

    // Plätze nur, wenn das Ergebnis feststeht – sonst verriete schon die Liste es.
    // Reihenfolge der Siegerehrung: schlechtester Platz zuerst, der Sieger zuletzt.
    // Vorgabe ist der letzte Platz der Endrunde, ▶ geht zum nächstbesseren.
    const QVariant altPlatz = neuesTurnier ? QVariant() : m_platz->currentData();
    int platzVorgabe = 0;
    m_platz->clear();
    if (t && videoErgebnisSteht(*t)) {
        const Gesamtergebnis g = gesamtergebnisImTurnier(*t);
        const int endrunde = indexDerPlatzierungsrunde(*t);
        bool gefunden = false;
        for (std::size_t i = g.zeilen.size(); i-- > 0;) {
            const Ergebniszeile &z = g.zeilen[i];
            if (z.status == Ergebnisstatus::Disqualifiziert || z.platz.ohnePlatz())
                continue;
            if (!gefunden && z.letzteRunde == endrunde) {
                platzVorgabe = m_platz->count();
                gefunden = true;
            }
            m_platz->addItem(tr("%1 – %2").arg(q(platzText(z.platz)), videoStarterName(m_v, *t, z.startnummer)),
                             static_cast<int>(i));
        }
    }
    waehleNachDaten(m_platz, altPlatz, platzVorgabe);
    m_fuellt = vorher;
}

void VideoSteuerung::uebernehmeAuswahl()
{
    if (m_fuellt)
        return;
    m_wahl.turnier = datenInt(m_turnier, -1);
    m_wahl.runde = datenInt(m_runde, -1);
    m_wahl.tanz = datenInt(m_tanz, 0);
    m_wahl.gruppe = m_gruppe->value() - 1;
    m_wahl.startnummer = datenInt(m_paar, 0);
    m_wahl.offizieller = datenInt(m_offizieller, 0);
    m_wahl.platz = datenInt(m_platz, -1);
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

void VideoSteuerung::zeichneNeu()
{
    // Seitenzahl der Liste ermitteln und die Seitenwahl begrenzen.
    if (m_wahl.bild == Videobild::Ergebnis || m_wahl.bild == Videobild::Wertung
        || m_wahl.bild == Videobild::Ausgeschiedene || m_wahl.bild == Videobild::Zeitplan) {
        Videowahl erste = m_wahl;
        erste.seite = 0;
        const int seiten = std::max(1, baueVideoszene(m_v, erste).seiten);
        if (m_seite->maximum() != seiten || m_wahl.seite >= seiten) {
            const QSignalBlocker sperre(m_seite);
            m_seite->setRange(1, seiten);
            m_wahl.seite = m_seite->value() - 1;
        }
    }
    m_szene = baueVideoszene(m_v, m_wahl);
    m_vorschau->zeige(m_szene, m_gestaltung);
    m_senden->setEnabled(m_szene.form != Videoform::Leer);
    {
        const Turnier *t = turnier();
        const bool steht = t && videoErgebnisSteht(*t);
        const QSignalBlocker sperre(m_freigabe);
        m_freigabe->setEnabled(steht);
        m_freigabe->setChecked(steht && ergebnisFreigegeben());
    }
    zeigeSendung();
    m_zumTurnier->setVisible(anderesLaufendesTurnier() >= 0);
    if (const int i = anderesLaufendesTurnier(); i >= 0)
        m_zumTurnier->setToolTip(tr("Es läuft: %1").arg(videoTurnierName(m_v.turniere[static_cast<std::size_t>(i)])));
    const int laufend = andereLaufendeRunde();
    m_zurRunde->setVisible(laufend >= 0);
    if (laufend >= 0) {
        const QString name = q(rundenName(*turnier(), laufend));
        m_zurRunde->setText(tr("Zur %1").arg(name));
        m_zurRunde->setToolTip(tr("Im Turnier läuft jetzt: %1").arg(name));
    }
    for (QAbstractButton *k : m_bilder->buttons()) {
        const QSignalBlocker sperre(k);
        k->setChecked(m_bilder->id(k) == static_cast<int>(m_wahl.bild));
    }
    zeigeHinweise();
    QPixmap muster(16, 16);
    muster.fill(m_gestaltung.keyfarbe);
    m_farbe->setIcon(QIcon(muster));
    m_bildwahl->setToolTip(m_gestaltung.bildPfad);
    const bool taktNoetig =
        m_wahl.bild == Videobild::Uhr || m_sendewahl.bild == Videobild::Uhr || m_gestaltung.uhrZusatz
        || m_wahl.bild == Videobild::Pause || m_sendewahl.bild == Videobild::Pause || m_autoAus->isActive()
        || ausZeitplan(m_wahl.bild) || ausZeitplan(m_sendewahl.bild);
    if (taktNoetig && !m_uhrTakt->isActive())
        m_uhrTakt->start();
    else if (!taktNoetig && m_uhrTakt->isActive())
        m_uhrTakt->stop();
}
void VideoSteuerung::zeigeHinweise()
{
    QStringList hinweise;
    if (!m_zeichenhinweis.isEmpty())
        hinweise << m_zeichenhinweis;
    if (!m_sendehinweis.isEmpty())
        hinweise << tr("Von der Sendung genommen: %1").arg(m_sendehinweis);
    if (!m_freigabehinweis.isEmpty())
        hinweise << m_freigabehinweis;
    // Nur bei Einblendungen, die zum laufenden Tanzen gehören; Qualifizierte und
    // Ausgeschiedene zeigt man gewollt aus der Runde davor.
    if (m_wahl.bild == Videobild::Tanz || m_wahl.bild == Videobild::Paar || m_wahl.bild == Videobild::Einteilung) {
        if (const int i = anderesLaufendesTurnier(); i >= 0)
            hinweise << tr("Dieses Turnier läuft nicht. Es läuft: %1.")
                            .arg(videoTurnierName(m_v.turniere[static_cast<std::size_t>(i)]));
        else if (const int r = andereLaufendeRunde(); r >= 0)
            hinweise << tr("Gewählt ist: %1. Im Turnier läuft jetzt: %2.")
                            .arg(m_runde->currentText(), q(rundenName(*turnier(), r)));
    }
    if (verraetErgebnis(m_wahl.bild) && m_szene.form != Videoform::Leer)
        if (const Turnier *t = turnier(); t && stichrundeUmPlatzEins(*t, regelnDesTurniers(m_v, *t)).moeglich)
            hinweise << tr("Platz 1 ist geteilt. Eine Stichrunde ist möglich und noch nicht angesetzt.");
    if (m_szene.form == Videoform::Leer && !m_szene.hinweis.isEmpty() && m_szene.hinweis != m_sendehinweis)
        hinweise << tr("Lässt sich nicht senden: %1").arg(m_szene.hinweis);
    if (!m_szene.herkunftHinweis.isEmpty())
        hinweise << tr("„%1“ ist als Nation oder LTV nicht bekannt, deshalb fehlt eine Flagge.").arg(m_szene.herkunftHinweis);
    // Verstrichene Uhrzeit auf der Pausentafel (über Mitternacht: höchstens zwölf Stunden voraus).
    const QTime eben = QTime::currentTime().addSecs(-59);
    auto vorbei = [&eben](const Videowahl &w) {
        return w.bild == Videobild::Pause && w.pauseBis.isValid() && (eben.secsTo(w.pauseBis) + 86400) % 86400 > 43200;
    };
    if (vorbei(m_sendewahl))
        hinweise << tr("Auf Sendung steht noch „Weiter um %1 Uhr“, die Zeit ist vorbei.")
                        .arg(m_sendewahl.pauseBis.toString(QStringLiteral("HH:mm")));
    else if (vorbei(m_wahl))
        hinweise << tr("Die Uhrzeit für das Ende der Pause ist schon vorbei.");
    // Grüner Key und Flaggen vertragen sich nicht (ältere gespeicherte Einstellung).
    const bool mitFlagge = !m_szene.flagge.isEmpty()
        || std::any_of(m_szene.zeilen.begin(), m_szene.zeilen.end(), [](const Videozeile &z) { return !z.flagge.isEmpty(); });
    const int ton = m_gestaltung.keyfarbe.hsvHue();
    if (mitFlagge && m_gestaltung.hintergrund == Videohintergrund::Keyfarbe && ton >= 75 && ton <= 170)
        hinweise << tr("Die grüne Key-Farbe stanzt auch das Grün aus Flaggen. Besser Magenta wählen, hier und im "
                       "Bildmischer oder in OBS.");
    m_hinweis->setText(hinweise.join(QLatin1Char('\n')));
}

void VideoSteuerung::waehle(Videobild bild)
{
    if (bild != m_wahl.bild)
        seiteZurueck(); // eine neue Liste beginnt vorn
    m_wahl.bild = bild;
    zeichneNeu();
}

void VideoSteuerung::seiteZurueck()
{
    const QSignalBlocker sperre(m_seite);
    m_seite->setValue(1);
    m_wahl.seite = 0;
}

int VideoSteuerung::freigabeSchluessel(int i) const
{
    const bool gibt = i >= 0 && static_cast<std::size_t>(i) < m_v.turniere.size();
    const int id = gibt ? m_v.turniere[static_cast<std::size_t>(i)].id : 0;
    return id != 0 ? id : -1 - i; // ohne Kennung der Index
}

bool VideoSteuerung::ergebnisFreigegeben() const
{
    const Turnier *t = turnier();
    const auto it = m_freigegeben.constFind(freigabeSchluessel(m_wahl.turnier));
    return t && it != m_freigegeben.constEnd() && it.value() == ergebnisstand(*t);
}

// Freigaben aller Turniere, nicht nur des gewählten: Eine Korrektur hebt sie auf.
void VideoSteuerung::pruefeFreigaben()
{
    QHash<int, QString> gueltig;
    for (std::size_t i = 0; i < m_v.turniere.size(); ++i) {
        const Turnier &t = m_v.turniere[i];
        const int k = freigabeSchluessel(static_cast<int>(i));
        const auto it = m_freigegeben.constFind(k);
        if (it == m_freigegeben.constEnd())
            continue;
        if (it.value() == ergebnisstand(t))
            gueltig.insert(k, it.value());
        else
            m_freigabehinweis = tr("Freigabe erloschen, das Ergebnis hat sich geändert: %1. Bitte prüfen und neu freigeben.")
                                    .arg(videoTurnierName(t));
    }
    m_freigegeben = gueltig;
}

int VideoSteuerung::andereLaufendeRunde() const
{
    const Turnier *t = turnier();
    if (!t || turnierstand(*t).zustand != Turnierzustand::Laeuft)
        return -1;
    const int r = t->ablauf.runde;
    return r >= 0 && r < static_cast<int>(t->runden.size()) && r != m_wahl.runde ? r : -1;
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

void VideoSteuerung::setzeErgebnisFreigabe(bool an)
{
    const Turnier *t = turnier();
    m_freigabehinweis.clear();
    if (an && t && videoErgebnisSteht(*t))
        m_freigegeben.insert(freigabeSchluessel(m_wahl.turnier), ergebnisstand(*t));
    else
        m_freigegeben.remove(freigabeSchluessel(m_wahl.turnier));
    zeichneNeu();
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
    if (m_autoSekunden > 0 && m_sendeszene.form == Videoform::Bauchbinde && m_sendewahl.bild != Videobild::Siegerehrung)
        m_autoAus->start(m_autoSekunden * 1000);
    else
        m_autoAus->stop();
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
        if (m_fern->starte()) {
            text = tr("Bereit, nur auf diesem Rechner erreichbar.");
        } else {
            delete m_fern;
            m_fern = nullptr;
            text = tr("Port %1 ist belegt. Läuft das Programm zweimal?").arg(VideoFernsteuerung::kPort);
        }
    }
    setzeTextrolle(m_fernStand, an && !m_fern ? Farbrolle::Fehler : Farbrolle::Gedaempft, false);
    m_fernStand->setText(text);
    m_fernAdressen->setEnabled(m_fern != nullptr);
}

void VideoSteuerung::zeigeFernadressen()
{
    if (!m_fern)
        return;
    QDialog d(this);
    d.setWindowTitle(tr("Adressen für das Stream Deck"));
    auto *l = new QVBoxLayout(&d);
    auto *text = new QLabel(tr("Im Stream Deck je Taste die Aktion „System: Website“ anlegen, die Adresse einfügen und "
                               "„GET-Anfrage im Hintergrund“ ankreuzen. Die Adressen enthalten einen Schlüssel und gelten "
                               "nur auf diesem Rechner."));
    text->setWordWrap(true);
    l->addWidget(text);
    const auto adressen = m_fern->adressen();
    auto *tabelle = new QTableWidget(static_cast<int>(adressen.size()), 2);
    tabelle->setHorizontalHeaderLabels({tr("Taste"), tr("Adresse")});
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
    m_sendewahl = m_wahl;
    m_sendeszene = m_szene;
    const Turnier *t = turnier();
    m_sendeturnierId = t ? t->id : 0;
    const Starter *st = t && m_wahl.bild == Videobild::Paar ? starterMitNummer(m_v, *t, m_wahl.startnummer) : nullptr;
    m_sendestarterId = st ? st->id : 0;
    m_sendehinweis.clear();
    m_freigabehinweis.clear();
    m_letzteSendung = m_wahl;
    starteAutoAus();
    zeichneNeu();
    return true;
}

bool VideoSteuerung::sendeMitRueckfrage()
{
    zeichneNeu();
    // Ohne laufende Ausgabe sieht es niemand: proben ohne Rückfrage und ohne Freigabe.
    if (!m_ausgabe || !verraetErgebnis(m_wahl.bild) || m_szene.form == Videoform::Leer || ergebnisFreigegeben())
        return sende();
    const Turnier *t = turnier();
    const QString stand = ergebnisstand(*t);
    const Videoszene gefragt = m_szene;
    QMessageBox frage(QMessageBox::Question, tr("Ergebnis zeigen"),
                      tr("Ergebnis jetzt öffentlich zeigen?\n%1").arg(videoTurnierName(*t)), QMessageBox::NoButton, this);
    frage.setInformativeText(tr("Aus der Videoausgabe wurde dieses Ergebnis noch nicht freigegeben. Danach senden auch die "
                                "Stream-Deck-Tasten Ergebnis, Wertung und Siegerehrung dieses Turniers."));
    QPushButton *ja = frage.addButton(tr("&Jetzt zeigen"), QMessageBox::AcceptRole);
    QPushButton *nein = frage.addButton(tr("&Abbrechen"), QMessageBox::RejectRole);
    frage.setDefaultButton(nein);
    frage.setEscapeButton(nein);
    frage.exec();
    if (frage.clickedButton() != ja)
        return false;
    // Netz und Stream Deck laufen während der Frage weiter: nur senden, wonach gefragt wurde.
    zeichneNeu();
    t = turnier();
    if (!t || !(m_szene == gefragt) || ergebnisstand(*t) != stand) {
        m_freigabehinweis = tr("Nicht gesendet: Während der Rückfrage hat sich die Vorschau geändert. Bitte prüfen.");
        zeigeHinweise();
        return false;
    }
    setzeErgebnisFreigabe(true);
    return sende();
}

void VideoSteuerung::nimmWeg(const QString &grund)
{
    m_sendewahl = Videowahl();
    m_sendeszene = Videoszene();
    m_sendeturnierId = 0;
    m_sendehinweis = grund;
    m_autoAus->stop();
    zeichneNeu();
}

void VideoSteuerung::zeigeSendung()
{
    m_sendung->zeige(m_sendeszene, m_gestaltung);
    if (m_ausgabe)
        m_ausgabe->zeige(m_sendeszene, m_gestaltung);
    const bool belegt = m_sendewahl.bild != Videobild::Nichts;
    m_weg->setEnabled(belegt);
    const QString name = belegt ? videobildName(m_sendewahl.bild) : tr("nichts");
    // Rot nur, wenn wirklich jemand zusieht.
    const QString rahmen = monitorrahmen(m_ausgabe != nullptr);
    if (m_sendekasten->styleSheet() != rahmen)
        m_sendekasten->setStyleSheet(rahmen);
    QString titel = m_ausgabe ? tr("Auf Sendung: %1").arg(name) : tr("Ausgabe aus, Probe: %1").arg(name);
    if (m_autoAus->isActive())
        titel += tr(", noch %1 s").arg((m_autoAus->remainingTime() + 999) / 1000);
    if (m_ausgabe)
        titel += QStringLiteral(" (%1×%2)")
                     .arg(std::lround(m_ausgabe->width() * m_ausgabe->devicePixelRatio()))
                     .arg(std::lround(m_ausgabe->height() * m_ausgabe->devicePixelRatio()));
    m_sendetitel->setText(titel);
}

void VideoSteuerung::pruefeSendung()
{
    switch (m_sendewahl.bild) {
    case Videobild::Nichts:
    case Videobild::Pause:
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
            nimmWeg(tr("Das Turnier gibt es nicht mehr."));
            return;
        }
        m_sendewahl.turnier = static_cast<int>(it - m_v.turniere.begin());
    }
    const Videoszene neu = baueVideoszene(m_v, m_sendewahl);
    if (neu.form == Videoform::Leer) {
        nimmWeg(neu.hinweis);
        return;
    }
    if (m_sendewahl.bild == Videobild::Paar) {
        const Starter *st = starterMitNummer(m_v, m_v.turniere[static_cast<std::size_t>(m_sendewahl.turnier)],
                                             m_sendewahl.startnummer);
        if (!st || st->id != m_sendestarterId) {
            nimmWeg(tr("Die Startnummer gehört jetzt zu jemand anderem. Bitte prüfen und neu senden."));
            return;
        }
    }
    // Entscheidungen und Auslosung nicht vor den Augen der Zuschauer umschreiben: nach einer
    // Korrektur wegnehmen, der Bediener prüft und sendet neu.
    const bool entscheidung = verraetErgebnis(m_sendewahl.bild)
        || m_sendewahl.bild == Videobild::Qualifizierte || m_sendewahl.bild == Videobild::Ausgeschiedene
        || m_sendewahl.bild == Videobild::Einteilung;
    if (entscheidung && !(neu == m_sendeszene)) {
        nimmWeg(tr("Die Daten dazu haben sich geändert. Bitte prüfen und neu senden."));
        return;
    }
    m_sendeszene = neu;
}

// Nur die Uhrzeit neu und einmal je Minute der Zeitplan; der Rest der Szenen
// ändert sich nicht mit der Zeit.
void VideoSteuerung::uhrTakt()
{
    if (const int minute = QTime::currentTime().minute();
        minute != m_planMinute && (ausZeitplan(m_wahl.bild) || ausZeitplan(m_sendewahl.bild))) {
        m_planMinute = minute;
        if (ausZeitplan(m_sendewahl.bild))
            pruefeSendung();
        if (ausZeitplan(m_wahl.bild))
            zeichneNeu();
    }
    if (m_wahl.bild == Videobild::Uhr)
        m_szene = baueVideoszene(m_v, m_wahl);
    if (m_sendewahl.bild == Videobild::Uhr)
        m_sendeszene = baueVideoszene(m_v, m_sendewahl);
    m_vorschau->zeige(m_szene, m_gestaltung);
    zeigeSendung();
    zeigeHinweise();
}

void VideoSteuerung::schritt(QComboBox *box, int d)
{
    if (box->count() == 0)
        return;
    box->setCurrentIndex(std::clamp(box->currentIndex() + d, 0, box->count() - 1));
}

void VideoSteuerung::setzeAusgabeAktiv(bool an)
{
    if (an && !m_ausgabe) {
        nimmWeg(); // eine Probe geht nicht von selbst hinaus
        m_letzteSendung = Videowahl(); // „nächstes Paar“ überspringt das geprobte nicht
        m_ausgabe = new VideoAusgabe; // eigenes Fenster ohne Eltern
        m_ausgabe->setzeBewegt(true);
        m_ausgabe->setAttribute(Qt::WA_DeleteOnClose);
        m_ausgabe->setAttribute(Qt::WA_QuitOnClose, false);
        m_ausgabe->setWindowTitle(tr("Videoausgabe – Bild"));
        connect(m_ausgabe, &VideoAusgabe::zeichenwegGefallen, this,
                [this](const QString &grund) { meldeZeichenwegGefallen(grund); });
        connect(m_ausgabe, &VideoAusgabe::geschlossen, this, [this] {
            m_ausgabe = nullptr;
            m_start->setText(tr("Ausgabe &starten"));
            m_bildschirm->setEnabled(true);
            zeigeSendung();
        });
        zeigeSendung();
        const int nr = datenInt(m_bildschirm, -1);
        const QList<QScreen *> schirme = QGuiApplication::screens();
        if (nr >= 0 && nr < static_cast<int>(schirme.size())) {
            QScreen *schirm = schirme.at(nr);
            m_ausgabe->setWindowFlag(Qt::FramelessWindowHint);
            m_ausgabe->setCursor(Qt::BlankCursor);
            m_ausgabe->setGeometry(schirm->geometry());
            m_ausgabe->showFullScreen();
        } else {
            // 1920×1080 echte Bildpunkte, auf hochauflösenden Schirmen also weniger Fensterpunkte.
            const QSize platz = screen()->availableSize() - QSize(0, 40); // Titelleiste
            const QSize voll = QSize(1920, 1080) / screen()->devicePixelRatio();
            m_ausgabe->resize(voll.width() <= platz.width() && voll.height() <= platz.height()
                                  ? voll
                                  : QSize(16, 9).scaled(platz, Qt::KeepAspectRatio));
            m_ausgabe->show();
        }
        // Erst jetzt: Das Fenster steht schon mit dem Bild vom Prozessor.
        setzeZeichenweg(m_zeichenweg);
        m_start->setText(tr("Ausgabe b&eenden"));
        zeigeSendung(); // jetzt steht die Größe fest
        m_bildschirm->setEnabled(false);
        // Bedienung bleibt im Steuerfenster.
        raise();
        activateWindow();
    } else if (!an && m_ausgabe) {
        m_ausgabe->close(); // closeEvent → geschlossen → Zeiger leeren
    }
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
    m_zeichenhinweis = tr("Die Ausgabe zeichnet jetzt mit dem Prozessor. %1").arg(grund);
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
    m_gestaltung.bewegung = s.value(QStringLiteral("bewegung"), true).toBool();
    m_gestaltung.uhrZusatz = s.value(QStringLiteral("uhrZusatz"), false).toBool();
    if (s.value(QStringLiteral("zeichnenMit")).toString() == QLatin1String("grafikkarte"))
        m_zeichenweg = Zeichenweg::Grafikkarte;
    s.endGroup();
}

void VideoSteuerung::speichereEinstellungen() const
{
    QSettings s;
    s.beginGroup(QStringLiteral("video"));
    s.setValue(QStringLiteral("hintergrund"), static_cast<int>(m_gestaltung.hintergrund));
    s.setValue(QStringLiteral("keyfarbe"), m_gestaltung.keyfarbe.name());
    s.setValue(QStringLiteral("bild"), m_gestaltung.bildPfad);
    s.setValue(QStringLiteral("bewegung"), m_gestaltung.bewegung);
    s.setValue(QStringLiteral("uhrZusatz"), m_gestaltung.uhrZusatz);
    s.setValue(QStringLiteral("zeichnenMit"), m_zeichenweg == Zeichenweg::Grafikkarte ? QStringLiteral("grafikkarte")
                                                                                     : QStringLiteral("prozessor"));
    s.endGroup();
}

} // namespace tz
