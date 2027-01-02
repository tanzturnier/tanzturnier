#include "videosignalzeile.h"
#include "anzeigenamen.h"
#include "systemfarben.h"
#include "umbruchzeile.h"
#include "videobrowser.h"
#include "videofernsteuerung.h"

#include <QClipboard>
#include <QComboBox>
#include <QHBoxLayout>
#include <QGuiApplication>
#include <QHash>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QPushButton>
#include <QScreen>
#include <QSettings>
#include <QSignalBlocker>
#include <QTimer>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>

namespace tz {

QString schirmKennung(const QScreen *s)
{
    return s ? s->name() + QLatin1Char('|') + s->model() + QLatin1Char('|') + s->serialNumber() : QString();
}

QScreen *schirmMitKennung(const QString &kennung)
{
    for (QScreen *s : QGuiApplication::screens())
        if (schirmKennung(s) == kennung)
            return s;
    return nullptr;
}

QString schirmText(const QScreen *s, int nummer)
{
    const QSize g = (QSizeF(s->geometry().size()) * s->devicePixelRatio()).toSize();
    return QObject::tr("Bildschirm %1 (%2, %3×%4, %5 Hz)").arg(nummer).arg(s->name()).arg(g.width()).arg(g.height())
        .arg(QLocale().toString(s->refreshRate(), 'f', std::abs(s->refreshRate() - std::round(s->refreshRate())) < 0.01 ? 0 : 2));
}

bool VideoSignalzeile::mitAlpha() const { return m_inhalt && m_inhalt->currentData().toBool(); }

QString VideoSignalzeile::titel(Art a)
{
    switch (a) {
    case Art::Ndi: return tr("NDI (Netzwerk)");
    case Art::Omt: return tr("OMT (Netzwerk)");
    case Art::Sdi: return tr("SDI (DeckLink, UltraStudio)");
    case Art::Schirme: return tr("Key und Fill auf zwei Bildschirmen");
    case Art::Browser: return tr("Browserquelle (OBS, vMix)");
    }
    return {};
}

namespace {
QString schluessel(VideoSignalzeile::Art a, const char *was)
{
    const char *teil = a == VideoSignalzeile::Art::Ndi ? "ndi" : a == VideoSignalzeile::Art::Omt ? "omt" : a == VideoSignalzeile::Art::Sdi ? "sdi"
        : a == VideoSignalzeile::Art::Browser                            ? "browser" : "schirme";
    return QStringLiteral("video/signal/%1/%2").arg(QLatin1String(teil), QLatin1String(was));
}

// Einmal erzeugt und behalten, sonst müsste die Quelle im Mischer neu angelegt werden.
QString quellschluessel()
{
    QSettings s;
    const QString name = schluessel(VideoSignalzeile::Art::Browser, "schluessel");
    QString k = s.value(name).toString();
    if (k.isEmpty()) {
        k = VideoFernsteuerung::neuerSchluessel();
        s.setValue(name, k);
    }
    return k;
}
} // namespace

VideoSignalzeile::VideoSignalzeile(Art art, QWidget *eltern)
    : QWidget(eltern)
    , m_art(art)
{
    auto *spalte = new QVBoxLayout(this);
    spalte->setContentsMargins(0, 0, 0, 0);
    auto *oben = new QHBoxLayout;
    spalte->addLayout(oben);
    auto *l = new Umbruchzeile; // bricht um, statt den Reiter breiter als das Fenster zu machen
    spalte->addLayout(l);
    auto *kopf = new QLabel(titel(art));
    QFont f = kopf->font();
    f.setBold(true);
    kopf->setFont(f);
    m_text = new QLabel;
    m_text->setWordWrap(true);
    oben->addWidget(kopf, 0, Qt::AlignTop);
    oben->addWidget(m_text, 1);

    baueQuelle(l);
    baueFormat(l);
    m_knopf = new QPushButton;
    m_knopf->setAutoDefault(false);
    l->addWidget(m_knopf);

    connect(m_knopf, &QPushButton::clicked, this, [this] {
        if (m_soll)
            emit endeGewuenscht();
        else
            starte();
    });
    m_takt = new QTimer(this);
    m_takt->setInterval(1000);
    connect(m_takt, &QTimer::timeout, this, [this] {
        if (!m_signal && m_soll && --m_warten <= 0)
            oeffne();
        zeigeStand();
    });
    sucheGeraete();
}

// Woher oder wohin: Name, Gerät, Bildschirme oder Reichweite.
void VideoSignalzeile::baueQuelle(QLayout *l)
{
    const QSettings s;
    if (m_art == Art::Ndi || m_art == Art::Omt) {
        m_name = new QLineEdit(s.value(schluessel(m_art, "name"), QStringLiteral("Tanzturnier")).toString());
        m_name->setToolTip(tr("Unter diesem Namen erscheint das Signal am Bildmischer."));
        m_name->setAccessibleName(m_art == Art::Ndi ? tr("NDI-Name") : tr("OMT-Name"));
        l->addWidget(m_name);
    } else if (m_art == Art::Browser) {
        m_reichweite = new QComboBox;
        m_reichweite->setAccessibleName(tr("Erreichbar"));
        m_reichweite->addItem(tr("nur auf diesem Rechner"), false);
        m_reichweite->addItem(tr("auch aus dem Netz"), true);
        m_reichweite->setCurrentIndex(m_reichweite->findData(s.value(schluessel(m_art, "netz"), false).toBool()));
        m_reichweite->setToolTip(tr("„Auch aus dem Netz“, wenn OBS oder vMix auf einem anderen Rechner läuft. Wer die Adresse kennt, "
                                    "sieht das Sendebild, kann aber nichts steuern. Die Übertragung ist nicht verschlüsselt."));
        auto *kopieren = new QPushButton(tr("Adresse kopieren"));
        kopieren->setAutoDefault(false);
        kopieren->setToolTip(tr("Diese Adresse in OBS als „Browser“ oder in vMix als „Web Browser“ einfügen, Größe wie das Bildformat."));
        connect(kopieren, &QPushButton::clicked, this, [this] { kopiereAdresse(); });
        l->addWidget(m_reichweite);
        l->addWidget(kopieren);
    } else {
        auto auswahl = [this](const QString &name) {
            auto *b = new QComboBox;
            b->setMinimumContentsLength(14);
            b->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
            b->setAccessibleName(name);
            b->setToolTip(name);
            connect(b, &QComboBox::currentIndexChanged, this, [this] { bedienbar(); });
            return b;
        };
        m_geraet = auswahl(m_art == Art::Sdi ? tr("Gerät") : tr("Bildschirm für das Bild (Fill)"));
        if (m_art == Art::Schirme) {
            m_zweiter = auswahl(tr("Bildschirm für die Maske (Key)"));
            l->addWidget(m_geraet);
            l->addWidget(m_zweiter);
        } else {
            auto *suchen = new QPushButton(tr("Neu suchen"));
            suchen->setAutoDefault(false);
            connect(suchen, &QPushButton::clicked, this, [this] { sucheGeraete(); });
            l->addWidget(m_geraet);
            l->addWidget(suchen);
        }
    }
}

// Bildformat und Transparenz
void VideoSignalzeile::baueFormat(QLayout *l)
{
    const QSettings s;
    m_format = new QComboBox;
    m_format->setAccessibleName(tr("Bildformat"));
    for (const Videoformat &x : videoformate())
        if ((m_art != Art::Schirme && m_art != Art::Browser) || !x.halbbilder)
            m_format->addItem(x.name);
    m_format->setCurrentText(s.value(schluessel(m_art, "format"), QStringLiteral("1080p50")).toString());
    m_format->setToolTip(tr("Muss zum Format der Produktion passen."));
    l->addWidget(m_format);
    m_inhalt = new QComboBox;
    m_inhalt->setAccessibleName(tr("Transparenz"));
    if (m_art == Art::Sdi) {
        m_inhalt->addItem(tr("Key und Fill getrennt"), true);
        m_inhalt->addItem(tr("nur Bild, mit Hintergrund"), false);
        m_inhalt->setToolTip(tr("„Key und Fill getrennt“ belegt zwei SDI-Ausgänge: Fill auf dem ersten, Key auf dem zweiten."));
    } else {
        m_inhalt->addItem(tr("mit Transparenz"), true);
        if (m_art == Art::Ndi || m_art == Art::Omt || m_art == Art::Browser)
            m_inhalt->addItem(tr("mit Hintergrund"), false);
    }
    m_inhalt->setCurrentIndex(std::max(0, m_inhalt->findData(s.value(schluessel(m_art, "durchsichtig"), true).toBool())));
    l->addWidget(m_inhalt);
}

VideoSignalzeile::~VideoSignalzeile() = default;

namespace {

void fuelleGeraete(QComboBox *box, QString &grund)
{
    QHash<QString, int> gleiche; // zwei gleiche Geräte: „Name“ und „Name (2)“
    for (const Decklinkgeraet &g : decklinkGeraete(&grund)) {
        const int n = ++gleiche[g.name];
        const QString name = n > 1 ? QStringLiteral("%1 (%2)").arg(g.name).arg(n) : g.name;
        box->addItem(name, name);
        box->setItemData(box->count() - 1, g.keyFill, Qt::UserRole + 1);
    }
}

} // namespace

// Füllt eine Auswahl und behält den gewählten, sonst den zuletzt gespeicherten Eintrag `was`.
void VideoSignalzeile::fuelle(const QSettings &s, QComboBox *box, const char *was, QString &grund)
{
    const QVariant alt = box->currentIndex() >= 0 ? box->currentData() : s.value(schluessel(m_art, was));
    const QSignalBlocker sperre(box);
    box->clear();
    if (m_art == Art::Sdi) {
        fuelleGeraete(box, grund);
    } else {
        const QList<QScreen *> schirme = QGuiApplication::screens();
        for (qsizetype i = 0; i < schirme.size(); ++i)
            box->addItem(schirmText(schirme.at(i), static_cast<int>(i) + 1), schirmKennung(schirme.at(i)));
        if (schirme.size() < 3)
            grund = tr("Braucht zwei Bildschirme zusätzlich zu diesem.");
    }
    // Fehlt ein zuletzt gewählter Bildschirm, wird nichts gewählt: Sonst läge die Matte
    // vielleicht bildfüllend über der Bedienung.
    const int ersatz = box->count() > 0 && (m_art == Art::Sdi || !alt.isValid()) ? 0 : -1;
    box->setCurrentIndex(std::max(ersatz, box->findData(alt)));
}

void VideoSignalzeile::sucheGeraete()
{
    if (m_soll)
        return;
    QString grund;
    if (m_art == Art::Ndi) {
        ndiVorhanden(&grund);
    } else if (m_art == Art::Omt) {
        omtVorhanden(&grund);
    } else if (m_art != Art::Browser) {
        const QSettings s;
        fuelle(s, m_geraet, "geraet", grund);
        if (m_zweiter)
            fuelle(s, m_zweiter, "zweiter", grund);
    }
    setzeTextrolle(m_text, Farbrolle::Gedaempft);
    m_text->setText(kernText(grund));
    bedienbar();
}

void VideoSignalzeile::bedienbar()
{
    if (!m_knopf)
        return;
    bool geht = m_art == Art::Browser || (m_art == Art::Ndi ? ndiVorhanden() : m_art == Art::Omt ? omtVorhanden() : m_geraet->currentIndex() >= 0);
    if (m_zweiter)
        geht = geht && m_zweiter->currentIndex() >= 0 && m_zweiter->currentData() != m_geraet->currentData();
    // Geräte ohne getrennten Key: nur das Bild mit Hintergrund.
    if (m_art == Art::Sdi && m_geraet->currentIndex() >= 0 && !m_geraet->currentData(Qt::UserRole + 1).toBool()) {
        m_inhalt->setCurrentIndex(m_inhalt->findData(false));
        if (!m_soll)
            m_text->setText(tr("Dieses Gerät gibt Key und Fill nicht getrennt aus. Als Hintergrund Key-Farbe oder Schwarz wählen."));
        m_inhalt->setEnabled(false);
    } else {
        m_inhalt->setEnabled(!m_soll);
    }
    for (QWidget *w : {static_cast<QWidget *>(m_name), static_cast<QWidget *>(m_geraet), static_cast<QWidget *>(m_zweiter),
                       static_cast<QWidget *>(m_reichweite), static_cast<QWidget *>(m_format)})
        if (w)
            w->setEnabled(!m_soll);
    m_knopf->setEnabled(m_soll || geht);
    m_knopf->setText(m_soll ? tr("Beenden") : tr("Starten"));
}

QString VideoSignalzeile::testtext() const
{
    return QStringLiteral("%1 · %2 · %3").arg(m_name ? m_name->text() : (m_geraet ? m_geraet : m_reichweite)->currentText(), m_format->currentText(), titel(m_art));
}

bool VideoSignalzeile::imNetz() const { return m_reichweite && m_reichweite->currentData().toBool(); }

void VideoSignalzeile::kopiereAdresse()
{
    QGuiApplication::clipboard()->setText(browserAdresse(quellschluessel(), imNetz()));
    if (m_soll)
        return; // die Zeile zeigt den Stand
    setzeTextrolle(m_text, Farbrolle::Gedaempft);
    m_text->setText(tr("Adresse kopiert. Erst hier starten, dann in OBS oder vMix einfügen."));
}

void VideoSignalzeile::starte()
{
    emit beginnt();
    QSettings s;
    if (m_name)
        s.setValue(schluessel(m_art, "name"), m_name->text());
    if (m_geraet)
        s.setValue(schluessel(m_art, "geraet"), m_geraet->currentData());
    if (m_zweiter)
        s.setValue(schluessel(m_art, "zweiter"), m_zweiter->currentData());
    if (m_reichweite)
        s.setValue(schluessel(m_art, "netz"), m_reichweite->currentData());
    s.setValue(schluessel(m_art, "format"), m_format->currentText());
    s.setValue(schluessel(m_art, "durchsichtig"), m_inhalt->currentData());
    m_soll = true;
    m_lief = false;
    m_stoerung.clear();
    bedienbar();
    m_takt->start();
    oeffne();
    emit geaendert();
}

bool VideoSignalzeile::oeffne()
{
    const Videoformat f = videoformat(m_format->currentText());
    const bool durchsichtig = m_inhalt->currentData().toBool();
    std::unique_ptr<Videosenke> senke;
    if (m_art == Art::Ndi || m_art == Art::Omt) {
        const QString name = m_name->text().trimmed().isEmpty() ? QStringLiteral("Tanzturnier") : m_name->text().trimmed();
        senke = m_art == Art::Ndi ? ndiSenke(name) : omtSenke(name, durchsichtig);
    } else if (m_art == Art::Browser) {
        senke = browserSenke(quellschluessel(), imNetz());
    } else if (m_art == Art::Sdi) {
        // Nach dem Namen suchen: Nach dem Wiederanstecken kann die Reihenfolge anders sein.
        QHash<QString, int> gleiche;
        const QList<Decklinkgeraet> alle = decklinkGeraete();
        for (int i = 0; i < alle.size() && !senke; ++i) {
            const int n = ++gleiche[alle.at(i).name];
            if ((n > 1 ? QStringLiteral("%1 (%2)").arg(alle.at(i).name).arg(n) : alle.at(i).name) == m_geraet->currentData().toString())
                senke = decklinkSenke(i, durchsichtig);
        }
        if (!senke) {
            gefallen(tr("„%1“ ist nicht angeschlossen.").arg(m_geraet->currentText()));
            return false;
        }
    } else {
        QScreen *fill = schirmMitKennung(m_geraet->currentData().toString());
        QScreen *key = schirmMitKennung(m_zweiter->currentData().toString());
        if (!fill || !key) {
            gefallen(tr("Einer der beiden Bildschirme fehlt."));
            return false;
        }
        senke = schirmSenke(fill, key);
    }
    m_signal = std::make_unique<Videosignal>(std::move(senke), f, durchsichtig);
    connect(m_signal.get(), &Videosignal::begonnen, this, [this] {
        m_lief = true;
        m_stoerung.clear();
        zeigeStand();
        emit geaendert();
    });
    // Aus dem Faden des Bildgebers: erst hier in der Oberfläche aufräumen.
    connect(m_signal.get(), &Videosignal::gefallen, this, [this](const QString &g) { gefallen(g); }, Qt::QueuedConnection);
    m_signal->setzeTestbild(m_testbild, testtext());
    m_signal->zeige(m_szene, m_gestaltung);
    m_signal->start(QThread::TimeCriticalPriority);
    return true;
}

void VideoSignalzeile::gefallen(const QString &grund)
{
    if (!m_soll)
        return; // inzwischen beendet
    m_signal.reset();
    m_stoerung = grund;
    if (m_lief) {
        m_warten = 2;
    } else {
        // Gar nicht erst angelaufen: Einstellung falsch, nicht endlos versuchen.
        m_soll = false;
        m_takt->stop();
        bedienbar();
    }
    zeigeStand();
    emit geaendert();
}

bool VideoSignalzeile::schalteEin(QString *grund)
{
    if (m_soll)
        return true;
    sucheGeraete();
    if (!m_knopf->isEnabled()) {
        *grund = m_text->text().isEmpty() ? tr("%1 ist nicht bereit.").arg(titel(m_art)) : m_text->text();
        return false;
    }
    // Aus der Ferne nie auf ein anderes Gerät als das zuletzt benutzte ausweichen.
    const auto anderes = [this](const QComboBox *box, const char *was) {
        const QString benutzt = box ? QSettings().value(schluessel(m_art, was)).toString() : QString();
        return !benutzt.isEmpty() && benutzt != box->currentData().toString();
    };
    if (anderes(m_geraet, "geraet") || anderes(m_zweiter, "zweiter")) {
        *grund = tr("Das zuletzt benutzte Gerät fehlt. Bitte im Steuerfenster wählen und starten.");
        return false;
    }
    starte();
    if (!m_soll)
        *grund = m_stoerung;
    return m_soll;
}

void VideoSignalzeile::beende()
{
    m_soll = false;
    m_takt->stop();
    m_signal.reset();
    m_stoerung.clear();
    m_text->clear();
    bedienbar();
    emit geaendert();
}

void VideoSignalzeile::zeige(const Videoszene &s, const Videogestaltung &g)
{
    m_szene = s;
    m_gestaltung = g;
    if (m_signal)
        m_signal->zeige(s, g);
}

void VideoSignalzeile::setzeTestbild(bool an)
{
    m_testbild = an;
    if (m_signal)
        m_signal->setzeTestbild(an, testtext());
}

void VideoSignalzeile::zeigeStand()
{
    if (!m_stoerung.isEmpty()) {
        setzeTextrolle(m_text, Farbrolle::Fehler, true);
        m_text->setText(m_soll ? tr("Unterbrochen: %1 Neuer Versuch läuft.").arg(m_stoerung) : m_stoerung);
        return;
    }
    if (!m_signal)
        return;
    const Videosignal::Stand s = m_signal->stand();
    QStringList teile{tr("läuft")};
    if (!s.senke.isEmpty())
        teile << s.senke;
    if (s.aufSendung == 1)
        teile << tr("vom Bildmischer gesendet");
    if (s.ausgefallen > 0)
        teile << tr("%1 von %2 Bildern ausgefallen").arg(s.ausgefallen).arg(s.bilder + s.ausgefallen);
    if (s.abweichungMs > 4.0) // ein Viertel eines Bilds bei 60 Hz
        teile << tr("Takt schwankt um %1 ms").arg(std::lround(s.abweichungMs));
    // Mehr als eins von tausend sieht man als Ruckeln.
    const bool ruckelt = s.bilder > 500 && s.ausgefallen * 1000 > s.bilder;
    setzeTextrolle(m_text, ruckelt ? Farbrolle::Wartet : Farbrolle::Erfolg, true);
    m_text->setText(teile.join(QStringLiteral(", ")));
}

} // namespace tz
