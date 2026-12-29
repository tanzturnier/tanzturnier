#include "videotasten.h"

#include "freiesfenster.h"
#include "systemfarben.h"
#include "videovorlage.h"

#include <QCoreApplication>
#include <QDialogButtonBox>
#include <QGridLayout>
#include <QKeySequenceEdit>
#include <QLabel>
#include <QPushButton>
#include <QSettings>
#include <QVBoxLayout>

namespace tz {

namespace {

QString gruppe() { return QStringLiteral("video/tasten"); }

// Was das Steuerfenster selbst braucht oder das System abfängt.
bool vergeben(const QKeySequence &k)
{
    if (k.isEmpty())
        return false;
    const Qt::Key taste = k[0].key();
    const Qt::KeyboardModifiers mit = k[0].keyboardModifiers();
    // Alt+Buchstabe springt in die Felder, unter Windows auch ins Systemmenü.
    if (mit.testFlag(Qt::AltModifier) && !mit.testFlag(Qt::ControlModifier))
        return true;
    switch (taste) {
    case Qt::Key_Return:
    case Qt::Key_Enter:
    case Qt::Key_Escape:
    case Qt::Key_Tab:
    case Qt::Key_Backtab:
    case Qt::Key_Space:
    case Qt::Key_Left:
    case Qt::Key_Right:
    case Qt::Key_Up:
    case Qt::Key_Down:
        return true;
    default:
        break;
    }
    if (taste >= Qt::Key_0 && taste <= Qt::Key_9 && !mit.testFlag(Qt::ControlModifier)) // Startnummer
        return true;
    if (k == QKeySequence(Qt::CTRL | Qt::Key_F1)) // Problem melden
        return true;
    if (k == hauptfensterKuerzel())
        return true;
    for (const QKeySequence::StandardKey s : {QKeySequence::Copy, QKeySequence::Cut, QKeySequence::Paste, QKeySequence::SelectAll,
                                              QKeySequence::Undo, QKeySequence::Redo, QKeySequence::Close, QKeySequence::Quit})
        if (QKeySequence::keyBindings(s).contains(k))
            return true;
    return false;
}

} // namespace

QList<Videoknopfgruppe> videoknopfgruppen()
{
    // Je Reihe drei Knöpfe; in der Reihe steht nebeneinander, was zusammengehört.
    return {
        {Videotastendialog::tr("Vorstellung", "Gruppe von Einblendungen"),
         {Videobild::Eroeffnung, Videobild::Wertungsgericht, Videobild::Offizieller}},
        {Videotastendialog::tr("Runde", "Gruppe von Einblendungen"),
         {Videobild::Tanz, Videobild::Paar, Videobild::Einteilung,
          Videobild::Zwischenstand, Videobild::Qualifizierte, Videobild::Ausgeschiedene}},
        {Videotastendialog::tr("Finale und Siegerehrung", "Gruppe von Einblendungen"),
         {Videobild::Wertung, Videobild::Tanzpunkte, Videobild::KissAndCry,
          Videobild::Ergebnis, Videobild::Siegerehrung, Videobild::Podest}},
        {Videotastendialog::tr("Rahmen", "Gruppe von Einblendungen"),
         {Videobild::Pause, Videobild::Zeitplan, Videobild::AlsNaechstes,
          Videobild::Infotext, Videobild::Uhr}},
    };
}

QList<Videobild> videoknopfbilder()
{
    QList<Videobild> bilder;
    for (const Videoknopfgruppe &g : videoknopfgruppen())
        bilder << g.bilder;
    return bilder;
}

Videotasten vorgegebeneVideotasten()
{
    const QList<std::pair<Videobild, QString>> liste = {
        {Videobild::Tanz, Videotastendialog::tr("T", "Taste für Tanz")},
        {Videobild::Paar, Videotastendialog::tr("P", "Taste für Paar")},
        {Videobild::Offizieller, Videotastendialog::tr("O", "Taste für Offizielle")},
        {Videobild::Einteilung, Videotastendialog::tr("G", "Taste für Einteilung")},
        {Videobild::Qualifizierte, Videotastendialog::tr("Q", "Taste für Qualifizierte")},
        {Videobild::Ausgeschiedene, Videotastendialog::tr("A", "Taste für Ausgeschiedene")},
        {Videobild::Ergebnis, Videotastendialog::tr("E", "Taste für Ergebnis")},
        {Videobild::Wertung, Videotastendialog::tr("W", "Taste für Wertung")},
        {Videobild::Siegerehrung, Videotastendialog::tr("S", "Taste für Siegerehrung")},
        {Videobild::Pause, Videotastendialog::tr("Shift+P", "Taste für Pause")},
        {Videobild::Infotext, Videotastendialog::tr("I", "Taste für Infotext")},
        {Videobild::Uhr, Videotastendialog::tr("U", "Taste für Uhr")},
        {Videobild::Eroeffnung, Videotastendialog::tr("Shift+E", "Taste für Eröffnung")},
        {Videobild::Wertungsgericht, Videotastendialog::tr("Shift+W", "Taste für Wertungsgericht")},
        {Videobild::Zwischenstand, Videotastendialog::tr("Z", "Taste für Zwischenstand")},
        {Videobild::Podest, Videotastendialog::tr("D", "Taste für Podest")},
        {Videobild::Zeitplan, Videotastendialog::tr("Shift+Z", "Taste für Zeitplan")},
        {Videobild::AlsNaechstes, Videotastendialog::tr("N", "Taste für Als Nächstes")},
        {Videobild::KissAndCry, Videotastendialog::tr("K", "Taste für Kiss and Cry")},
        {Videobild::Tanzpunkte, Videotastendialog::tr("Shift+T", "Taste für Ergebnis nach Tanz")},
    };
    Videotasten t;
    for (const auto &[bild, taste] : liste)
        t.insert(bild, QKeySequence(taste, QKeySequence::PortableText));
    return t;
}

Videotasten ladeVideotasten()
{
    const Videotasten vorgabe = vorgegebeneVideotasten();
    QSettings s;
    s.beginGroup(gruppe());
    if (s.childKeys().isEmpty())
        return vorgabe;
    Videotasten t;
    QList<QKeySequence> benutzt;
    const QList<Videobild> bilder = videoknopfbilder();
    for (const Videobild b : bilder)
        if (s.contains(videobildKennung(b))) {
            const QKeySequence k(s.value(videobildKennung(b)).toString(), QKeySequence::PortableText);
            t.insert(b, k);
            benutzt << k;
        }
    // Einblendungen, die es beim Speichern noch nicht gab: Vorgabe, wenn sie noch frei ist.
    for (const Videobild b : bilder)
        if (!t.contains(b))
            t.insert(b, benutzt.contains(vorgabe.value(b)) ? QKeySequence() : vorgabe.value(b));
    return t;
}

void speichereVideotasten(const Videotasten &t)
{
    QSettings s;
    s.remove(gruppe());
    if (t == vorgegebeneVideotasten())
        return;
    s.beginGroup(gruppe());
    for (auto it = t.begin(); it != t.end(); ++it)
        s.setValue(videobildKennung(it.key()), it.value().toString(QKeySequence::PortableText));
}

QString kurztaste(const QKeySequence &k)
{
    if (!k.isEmpty() && k[0].keyboardModifiers() == Qt::ShiftModifier)
        return QStringLiteral("⇧") + QKeySequence(k[0].key()).toString(QKeySequence::NativeText);
    return k.toString(QKeySequence::NativeText);
}

QString videotastenfehler(const Videotasten &t)
{
    QHash<QKeySequence, Videobild> wer;
    for (const Videobild b : videoknopfbilder()) {
        const QKeySequence k = t.value(b);
        if (k.isEmpty())
            continue;
        const QString name = k.toString(QKeySequence::NativeText);
        if (vergeben(k))
            return Videotastendialog::tr("„%1“ braucht das Programm selbst. Bitte für „%2“ eine andere Taste wählen.").arg(name, videobildName(b));
        if (const auto it = wer.constFind(k); it != wer.constEnd())
            return Videotastendialog::tr("„%1“ ist doppelt belegt: %2 und %3.").arg(name, videobildName(it.value()), videobildName(b));
        wer.insert(k, b);
    }
    return {};
}

QLabel *videogruppentitel(const QString &name)
{
    auto *l = new QLabel(name);
    l->setObjectName(QStringLiteral("videogruppe"));
    setzeTextrolle(l, Farbrolle::Gedaempft, true);
    return l;
}

Videotastendialog::Videotastendialog(const Videotasten &t, QWidget *eltern)
    : QDialog(eltern)
{
    setWindowTitle(tr("Tastenkürzel der Einblendungen"));
    auto *l = new QVBoxLayout(this);
    auto *text = new QLabel(tr("In ein Feld klicken und die gewünschte Taste drücken, auch zusammen mit Umschalt. Ein leeres Feld heißt: "
                               "keine Taste. Die Belegung gilt nur an diesem Rechner."));
    text->setWordWrap(true);
    l->addWidget(text);
    auto *raster = new QGridLayout;
    // Gruppen wie im Steuerfenster: die erste Hälfte links, die zweite rechts.
    const QList<Videoknopfgruppe> gruppen = videoknopfgruppen();
    QKeySequenceEdit *davor = nullptr;
    int zeile = 0;
    for (qsizetype g = 0; g < gruppen.size(); ++g) {
        const int spalte = g < (gruppen.size() + 1) / 2 ? 0 : 3;
        if (g == (gruppen.size() + 1) / 2)
            zeile = 0;
        raster->addWidget(videogruppentitel(gruppen.at(g).name), zeile++, spalte, 1, 2);
        for (const Videobild b : gruppen.at(g).bilder) {
            auto *feld = new QKeySequenceEdit;
            feld->setMaximumSequenceLength(1);
            feld->setClearButtonEnabled(true);
            feld->setAccessibleName(videobildName(b));
            raster->addWidget(new QLabel(videobildName(b) + QLatin1Char(':')), zeile, spalte);
            raster->addWidget(feld, zeile++, spalte + 1);
            m_felder.insert(b, feld);
            if (davor)
                QWidget::setTabOrder(davor, feld);
            davor = feld;
            connect(feld, &QKeySequenceEdit::keySequenceChanged, this, [this] { pruefe(); });
        }
    }
    raster->setColumnMinimumWidth(2, 24);
    raster->setColumnStretch(1, 1);
    raster->setColumnStretch(4, 1);
    l->addLayout(raster);
    m_fehler = new QLabel;
    m_fehler->setObjectName(QStringLiteral("videotastenfehler"));
    m_fehler->setWordWrap(true);
    m_fehler->setAlignment(Qt::AlignLeft | Qt::AlignTop);
    m_fehler->setFixedHeight(fontMetrics().lineSpacing() * 2 + 4); // die Knöpfe bleiben stehen
    setzeTextrolle(m_fehler, Farbrolle::Fehler, false);
    l->addWidget(m_fehler);
    auto *knoepfe = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    m_ok = knoepfe->button(QDialogButtonBox::Ok);
    auto *vorgabe = knoepfe->addButton(tr("&Vorgabe"), QDialogButtonBox::ResetRole);
    vorgabe->setToolTip(tr("Alle Tasten auf die mitgelieferte Belegung zurücksetzen"));
    connect(vorgabe, &QPushButton::clicked, this, [this] { setze(vorgegebeneVideotasten()); });
    connect(knoepfe, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(knoepfe, &QDialogButtonBox::rejected, this, &QDialog::reject);
    l->addWidget(knoepfe);
    setze(t);
}

Videotasten Videotastendialog::tasten() const
{
    Videotasten t;
    for (auto it = m_felder.begin(); it != m_felder.end(); ++it)
        t.insert(it.key(), it.value()->keySequence());
    return t;
}

void Videotastendialog::setze(const Videotasten &t)
{
    for (auto it = m_felder.begin(); it != m_felder.end(); ++it)
        it.value()->setKeySequence(t.value(it.key()));
    pruefe();
}

void Videotastendialog::pruefe()
{
    const QString fehler = videotastenfehler(tasten());
    m_fehler->setText(fehler);
    m_ok->setEnabled(fehler.isEmpty());
}

} // namespace tz
