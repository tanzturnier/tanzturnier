#include "kopierdialog.h"

#include "seiten.h"

#include <QCheckBox>
#include <QDialogButtonBox>
#include <QLabel>
#include <QListWidget>
#include <QPushButton>
#include <QVBoxLayout>

namespace tz {

Kopierdialog::Kopierdialog(const Turnierkopie &inhalt, bool leitung, QWidget *eltern)
    : QDialog(eltern), m_leitung(leitung), m_besetzt(inhalt.besetzt())
{
    setWindowTitle(inhalt.titel());
    auto *l = new QVBoxLayout(this);
    auto *kopf = new QLabel(inhalt.kopf(), this);
    kopf->setWordWrap(true);
    l->addWidget(kopf);
    if (leitung)
        baueRollen(inhalt, l);
    baueZiele(inhalt, l);
    if (!leitung && !m_besetzt.empty()) {
        m_mit = new QCheckBox(inhalt.mitLeitung(), this);
        l->addWidget(m_mit);
    }
    if (inhalt.rolleFehlt()) {
        auto *hinweis = new QLabel(TurnierSeite::tr("Aufgaben, die der Verband eines Turniers nicht kennt (z. B. Beisitzer bei der WDSF), werden dort nicht eingetragen."), this);
        hinweis->setObjectName(QStringLiteral("hinweis"));
        hinweis->setWordWrap(true);
        l->addWidget(hinweis);
    }
    auto *knoepfe = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    l->addWidget(knoepfe);
    QPushButton *ok = knoepfe->button(QDialogButtonBox::Ok);
    ok->setText(TurnierSeite::tr("Kopieren"));
    const auto aktualisiere = [this, ok] { ok->setEnabled(!ziele().empty() && (!m_leitung || !rollen().empty())); };
    connect(m_liste, &QListWidget::itemChanged, this, aktualisiere);
    for (const auto &[rolle, h] : m_haken)
        connect(h, &QCheckBox::toggled, this, aktualisiere);
    aktualisiere();
    connect(knoepfe, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(knoepfe, &QDialogButtonBox::rejected, this, &QDialog::reject);
}

void Kopierdialog::baueRollen(const Turnierkopie &inhalt, QVBoxLayout *l)
{
    for (const Turnierkopie::Rolle &r : inhalt.rollen()) {
        const QString voll = QStringLiteral("%1: %2").arg(r.name, r.personen.join(QStringLiteral(", ")));
        const QString kurz = fontMetrics().elidedText(voll, Qt::ElideRight, 480);
        auto *h = new QCheckBox(QString(kurz).replace(u'&', QStringLiteral("&&")), this);
        h->setChecked(true);
        if (kurz != voll)
            h->setToolTip(voll);
        l->addWidget(h);
        m_haken.emplace_back(r.rolle, h);
    }
    if (m_haken.empty()) {
        auto *leer = new QLabel(TurnierSeite::tr("In diesem Turnier ist noch niemand eingetragen."), this);
        leer->setWordWrap(true);
        l->addWidget(leer);
    }
    l->addWidget(new QLabel(TurnierSeite::tr("In diese Turniere:"), this));
}

void Kopierdialog::baueZiele(const Turnierkopie &inhalt, QVBoxLayout *l)
{
    m_liste = new QListWidget(this);
    m_liste->setAccessibleName(TurnierSeite::tr("Turniere"));
    for (const Turnierkopie::Ziel &z : inhalt.ziele()) {
        auto *item = new QListWidgetItem(z.text, m_liste);
        item->setFlags(z.begonnen ? Qt::NoItemFlags : Qt::ItemIsEnabled | Qt::ItemIsUserCheckable);
        item->setCheckState(Qt::Unchecked);
        item->setData(Qt::UserRole, z.turnierId);
        if (!z.hinweis.isEmpty())
            item->setToolTip(z.hinweis);
    }
    l->addWidget(m_liste);
}

std::vector<int> Kopierdialog::ziele() const
{
    std::vector<int> ids;
    for (int i = 0; i < m_liste->count(); ++i)
        if (m_liste->item(i)->checkState() == Qt::Checked)
            ids.push_back(m_liste->item(i)->data(Qt::UserRole).toInt());
    return ids;
}

std::vector<Planrolle> Kopierdialog::rollen() const
{
    if (!m_leitung)
        return m_mit && m_mit->isChecked() ? m_besetzt : std::vector<Planrolle>{};
    std::vector<Planrolle> r;
    for (const auto &[rolle, h] : m_haken)
        if (h->isChecked())
            r.push_back(rolle);
    return r;
}

} // namespace tz
