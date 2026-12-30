#include "aufzeichnungskasten.h"

#include "systemfarben.h"

#include <QCheckBox>
#include <QDesktopServices>
#include <QDir>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QUrl>
#include <QVBoxLayout>

namespace tz {

AufzeichnungsKasten::AufzeichnungsKasten(const QString &schalter, const QString &dazu, const QString &ordner, bool an, QWidget *eltern)
    : QGroupBox(eltern)
{
    setTitle(tr("Fehlersuche"));
    auto *layout = new QVBoxLayout(this);
    auto *zeile = new QHBoxLayout;
    m_schalter = new QCheckBox(schalter, this);
    m_schalter->setChecked(an);
    auto *oeffnen = new QPushButton(tr("Ordner öffnen"), this);
    oeffnen->setAutoDefault(false);
    zeile->addWidget(m_schalter, 1);
    zeile->addWidget(oeffnen);
    layout->addLayout(zeile);
    auto *text = new QLabel(dazu, this);
    text->setWordWrap(true);
    setzeTextrolle(text, Farbrolle::Gedaempft);
    layout->addWidget(text);
    connect(oeffnen, &QPushButton::clicked, this, [this, ordner] {
        if (!QDir().mkpath(ordner) || !QDesktopServices::openUrl(QUrl::fromLocalFile(ordner)))
            emit fehler(tr("Der Ordner ließ sich nicht öffnen: %1").arg(QDir::toNativeSeparators(ordner)));
    });
}

} // namespace tz
