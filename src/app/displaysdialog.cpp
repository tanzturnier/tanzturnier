#include "displaysdialog.h"

#include "sprache.h"
#include "server/zeitplananzeige.h"
#include "systemfarben.h"

#include <QCheckBox>
#include <QDateTimeEdit>
#include <QDialogButtonBox>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QGridLayout>
#include <QGroupBox>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QScrollArea>
#include <QSettings>
#include <QVBoxLayout>

#include <algorithm>

namespace tz {

namespace {

constexpr qint64 kMaxBildBytes = 5 * 1024 * 1024;
constexpr std::size_t kHinweiszeilen = 3;

QString praefix(const Veranstaltung &v)
{
    return QStringLiteral("displays/veranstaltung/%1/").arg(QString::fromStdString(v.kennung));
}

} // namespace

Anzeigebilder ladeAnzeigebilder(const Veranstaltung &v)
{
    if (v.kennung.empty())
        return {};
    const QSettings s;
    return {s.value(praefix(v) + QStringLiteral("logo")).toString(),
            s.value(praefix(v) + QStringLiteral("sponsoren")).toStringList().mid(0, kMaxSponsoren)};
}

void speichereAnzeigebilder(const Veranstaltung &v, const Anzeigebilder &b)
{
    if (v.kennung.empty())
        return;
    QSettings s;
    s.setValue(praefix(v) + QStringLiteral("logo"), b.logo);
    s.setValue(praefix(v) + QStringLiteral("sponsoren"), b.sponsoren);
}

QByteArray leseAnzeigebild(const QString &pfad, QString *grund)
{
    const auto ohne = [&](const QString &g) {
        if (grund)
            *grund = g;
        return QByteArray();
    };
    const QString name = QFileInfo(pfad).fileName();
    QFile f(pfad);
    if (!f.open(QIODevice::ReadOnly))
        return ohne(DisplaysDialog::tr("„%1“ ist nicht lesbar.").arg(name));
    if (f.size() > kMaxBildBytes)
        return ohne(DisplaysDialog::tr("„%1“ ist größer als 5 MB.").arg(name));
    const QByteArray b = f.readAll();
    return bildtyp(b).isEmpty() ? ohne(DisplaysDialog::tr("„%1“ ist kein PNG-, JPEG-, GIF- oder WebP-Bild.").arg(name)) : b;
}

DisplaysDialog::DisplaysDialog(const Veranstaltung &v, const QString &adresse, const Anzeigebilder &bilder, QWidget *eltern)
    : QDialog(eltern)
{
    setWindowTitle(tr("Displays im Saal"));
    auto *inhalt = new QWidget; // rollt auf kleinen Bildschirmen, Meldung und Knöpfe bleiben stehen
    auto *layout = new QVBoxLayout(inhalt);
    layout->setContentsMargins(0, 0, 0, 0);

    baueAdressen(v, adresse, layout);
    baueHinweise(v, layout);
    baueBilder(v, bilder, layout);

    m_fehler = new QLabel(this);
    m_fehler->setWordWrap(true);
    setzeTextrolle(m_fehler, Farbrolle::Fehler);
    auto *aussen = new QVBoxLayout(this);
    aussen->addWidget(rollbar(inhalt, true), 1);
    aussen->addWidget(m_fehler);
    auto *knoepfe = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    connect(knoepfe, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(knoepfe, &QDialogButtonBox::rejected, this, &QDialog::reject);
    aussen->addWidget(knoepfe);
    pruefe();
}

void DisplaysDialog::baueAdressen(const Veranstaltung &v, const QString &adresse, QVBoxLayout *layout)
{
    // Adressen: im Browser des Displays aufrufen.
    auto *adressen = new QGroupBox(tr("Adressen"), this);
    auto *av = new QVBoxLayout(adressen);
    auto *af = new QFormLayout;
    if (adresse.isEmpty()) {
        af->addRow(new QLabel(tr("Der Webserver läuft nicht."), adressen));
    } else {
        auto *hilfe = new QLabel(tr("Im Browser des Displays öffnen und mit F11 auf Vollbild stellen. Gezeigt wird erst, was veröffentlicht ist."), adressen);
        hilfe->setWordWrap(true);
        av->addWidget(hilfe);
        const auto zeile = [&](const QString &name, const QString &pfad) {
            auto *l = new QLabel(QStringLiteral("<a href=\"%1%2\">%1%2</a>").arg(adresse.toHtmlEscaped(), pfad.toHtmlEscaped()), adressen);
            l->setTextInteractionFlags(Qt::TextBrowserInteraction | Qt::TextSelectableByKeyboard);
            l->setOpenExternalLinks(true);
            l->setAccessibleName(name);
            af->addRow(name, l);
        };
        zeile(v.flaechen.size() > 1 ? tr("Alle Flächen") : tr("Zeitplan"), QStringLiteral("/zeitplan"));
        if (v.flaechen.size() > 1)
            for (const Flaeche &f : v.flaechen)
                zeile(tr("Fläche %1").arg(QString::fromStdString(f.kuerzel)), QStringLiteral("/zeitplan?flaeche=%1").arg(f.id));
        zeile(tr("Englisch"), QStringLiteral("/zeitplan?sprache=en"));
    }
    av->addLayout(af);
    layout->addWidget(adressen);
}

// Felder der Hinweiszeile `z` (ab 1).
DisplaysDialog::Zeile DisplaysDialog::baueZeile(int z, const Zeitplanhinweis &h, const Veranstaltung &v, QWidget *texte)
{
    Zeile r{new QLineEdit(QString::fromStdString(h.text), texte), new QLineEdit(QString::fromStdString(h.textEn), texte),
            new QCheckBox(texte), new QDateTimeEdit(texte)};
    r.text->setMaxLength(120);
    r.en->setMaxLength(120);
    r.text->setMinimumWidth(260);
    r.en->setMinimumWidth(260);
    if (z == 1)
        r.text->setPlaceholderText(tr("z. B. Eintanzen Fläche B ab 14 Uhr"));
    r.text->setAccessibleName(tr("Hinweis %1").arg(z));
    r.en->setAccessibleName(tr("Hinweis %1, englisch").arg(z));
    r.endet->setAccessibleName(tr("Hinweis %1 endet").arg(z));
    r.bis->setAccessibleName(tr("Hinweis %1 zeigen bis").arg(z));
    r.bis->setDisplayFormat(datumsmuster(QStringLiteral("dd.MM.yyyy HH:mm")));
    r.bis->setCalendarPopup(true);
    const QDateTime bis = QDateTime::fromString(QString::fromStdString(h.bis), Qt::ISODate);
    r.endet->setChecked(bis.isValid());
    if (bis.isValid()) {
        r.bis->setDateTime(bis);
    } else { // Vorschlag: volle Stunde in ein bis zwei Stunden, vor der Veranstaltung ihr erster Tag
        const QDateTime jetzt = QDateTime::currentDateTime();
        const QDate erster = QDate::fromString(QString::fromStdString(v.datumVon), Qt::ISODate);
        const QDateTime vorschlag = jetzt.addSecs(2 * 3600 - jetzt.time().minute() * 60 - jetzt.time().second());
        r.bis->setDateTime(erster.isValid() && erster > jetzt.date() ? QDateTime(erster, QTime(12, 0)) : vorschlag);
    }
    r.bis->setEnabled(r.endet->isChecked());
    connect(r.endet, &QCheckBox::toggled, r.bis, &QWidget::setEnabled);
    return r;
}

void DisplaysDialog::baueHinweise(const Veranstaltung &v, QVBoxLayout *layout)
{
    auto *texte = new QGroupBox(tr("Hinweise"), this);
    auto *g = new QGridLayout(texte);
    g->addWidget(new QLabel(tr("Text"), texte), 0, 0);
    g->addWidget(new QLabel(tr("Englisch (leer: wie Text)"), texte), 0, 1);
    g->addWidget(new QLabel(tr("Zeigen bis"), texte), 0, 2, 1, 2);
    g->setColumnStretch(0, 1);
    g->setColumnStretch(1, 1);
    const auto &alt = v.zeitplan.hinweise;
    for (std::size_t i = 0; i < std::max(kHinweiszeilen, alt.size()); ++i) {
        const Zeitplanhinweis h = i < alt.size() ? alt[i] : Zeitplanhinweis{};
        const int z = static_cast<int>(i) + 1;
        const Zeile r = baueZeile(z, h, v, texte);
        g->addWidget(r.text, z, 0);
        g->addWidget(r.en, z, 1);
        g->addWidget(r.endet, z, 2);
        g->addWidget(r.bis, z, 3);
        m_zeilen.push_back(r);
    }
    layout->addWidget(texte);
}

void DisplaysDialog::baueBilder(const Veranstaltung &v, const Anzeigebilder &bilder, QVBoxLayout *layout)
{
    auto *kasten = new QGroupBox(tr("Logo und Sponsoren"), this);
    auto *b = new QGridLayout(kasten);
    m_logo = new QLineEdit(QDir::toNativeSeparators(bilder.logo), kasten);
    m_logo->setReadOnly(true);
    m_logo->setPlaceholderText(tr("kein Logo"));
    m_logo->setAccessibleName(tr("Logo"));
    auto *logoWahl = new QPushButton(tr("Auswählen …"), kasten);
    auto *logoWeg = new QPushButton(tr("Entfernen"), kasten);
    b->addWidget(new QLabel(tr("Logo"), kasten), 0, 0);
    b->addWidget(m_logo, 0, 1);
    b->addWidget(logoWahl, 0, 2);
    b->addWidget(logoWeg, 0, 3);
    m_sponsoren = new QListWidget(kasten);
    m_sponsoren->setAccessibleName(tr("Sponsoren"));
    m_sponsoren->setDragDropMode(QAbstractItemView::InternalMove);
    m_sponsoren->setMaximumHeight(110);
    for (const QString &p : bilder.sponsoren)
        m_sponsoren->addItem(QDir::toNativeSeparators(p));
    auto *spDazu = new QPushButton(tr("Hinzufügen …"), kasten);
    auto *spWeg = new QPushButton(tr("Entfernen"), kasten);
    b->addWidget(new QLabel(tr("Sponsoren"), kasten), 1, 0, Qt::AlignTop);
    b->addWidget(m_sponsoren, 1, 1);
    b->addWidget(spDazu, 1, 2, Qt::AlignTop);
    b->addWidget(spWeg, 1, 3, Qt::AlignTop);
    auto *ort = new QLabel(v.kennung.empty()
                               ? tr("Bilder lassen sich wählen, sobald die Veranstaltung einmal gespeichert ist.")
                               : tr("PNG, JPEG, GIF oder WebP, höchstens %1 Sponsoren. Die Auswahl gilt auf diesem Rechner.").arg(kMaxSponsoren),
                           kasten);
    ort->setWordWrap(true);
    b->addWidget(ort, 2, 1, 1, 3);
    for (QWidget *w : std::initializer_list<QWidget *>{logoWahl, logoWeg, spDazu, spWeg})
        w->setEnabled(!v.kennung.empty());
    layout->addWidget(kasten);
    connect(logoWahl, &QPushButton::clicked, this, [this] {
        if (const QStringList l = waehleBilder(false); !l.isEmpty())
            m_logo->setText(QDir::toNativeSeparators(l.first()));
        pruefe();
    });
    connect(logoWeg, &QPushButton::clicked, this, [this] { m_logo->clear(); pruefe(); });
    connect(spDazu, &QPushButton::clicked, this, [this] {
        for (const QString &p : waehleBilder(true))
            m_sponsoren->addItem(QDir::toNativeSeparators(p));
        pruefe();
    });
    connect(spWeg, &QPushButton::clicked, this, [this] { delete m_sponsoren->takeItem(m_sponsoren->currentRow()); pruefe(); });
}

QStringList DisplaysDialog::waehleBilder(bool mehrere)
{
    const QString filter = tr("Bilder (*.png *.jpg *.jpeg *.gif *.webp)");
    const QString start = QFileInfo(m_logo->text()).absolutePath();
    if (mehrere)
        return QFileDialog::getOpenFileNames(this, tr("Sponsoren auswählen"), start, filter);
    const QString p = QFileDialog::getOpenFileName(this, tr("Logo auswählen"), start, filter);
    return p.isEmpty() ? QStringList() : QStringList{p};
}

// Unbrauchbare Bilder nennen; sie bleiben auf dem Display einfach weg.
void DisplaysDialog::pruefe()
{
    QStringList gruende;
    const Anzeigebilder b = bilder();
    for (const QString &p : QStringList{b.logo} + b.sponsoren) {
        QString grund;
        if (!p.isEmpty() && leseAnzeigebild(p, &grund).isEmpty())
            gruende << grund;
    }
    if (m_sponsoren->count() > kMaxSponsoren)
        gruende << tr("Gezeigt werden nur die ersten %1 Sponsoren.").arg(kMaxSponsoren);
    m_fehler->setText(gruende.join(QLatin1Char('\n')));
    m_fehler->setVisible(!gruende.isEmpty());
}

std::vector<Zeitplanhinweis> DisplaysDialog::hinweise() const
{
    std::vector<Zeitplanhinweis> l;
    for (const Zeile &z : m_zeilen)
        if (const QString t = z.text->text().trimmed(); !t.isEmpty())
            l.push_back({t.toStdString(), z.en->text().trimmed().toStdString(),
                         z.endet->isChecked() ? z.bis->dateTime().toString(QStringLiteral("yyyy-MM-ddTHH:mm:00")).toStdString() : std::string()});
    return l;
}

Anzeigebilder DisplaysDialog::bilder() const
{
    Anzeigebilder b{QDir::fromNativeSeparators(m_logo->text()), {}};
    for (int i = 0; i < std::min(m_sponsoren->count(), kMaxSponsoren); ++i)
        b.sponsoren << QDir::fromNativeSeparators(m_sponsoren->item(i)->text());
    return b;
}

} // namespace tz
