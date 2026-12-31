#include "esvausfaelle.h"

#include "anzeigenamen.h"
#include "esv/esv.h"
#include "esvzugang.h"
#include "exportdialoge.h"
#include "kern/ablauf.h"
#include "seiten.h"
#include "sprache.h"
#include "systemfarben.h"
#include "systemmeldung.h"

#include <QDate>
#include <QDialogButtonBox>
#include <QLabel>
#include <QListWidget>
#include <QPushButton>
#include <QVBoxLayout>

#include <algorithm>

namespace tz {

EsvAusfallDialog::EsvAusfallDialog(Veranstaltung &v, QWidget *eltern) : QDialog(eltern), m_v(v)
{
    setWindowTitle(tr("Ausgefallene Turniere an die ESV melden"));
    auto *l = new QVBoxLayout(this);
    auto *text = new QLabel(tr("Diese Turniere sind ausgefallen und der ESV noch nicht gemeldet:"), this);
    text->setWordWrap(true);
    l->addWidget(text);
    m_liste = new QListWidget(this);
    m_liste->setMinimumSize(520, 180);
    std::vector<int> offen = ungemeldeteAusfaelle(v);
    std::stable_sort(offen.begin(), offen.end(), [&](int a, int b) {
        return v.turniere[static_cast<size_t>(a)].datum < v.turniere[static_cast<size_t>(b)].datum;
    });
    for (int i : offen) {
        const Turnier &t = v.turniere[static_cast<size_t>(i)];
        const QDate tag = QDate::fromString(QString::fromStdString(t.datum), Qt::ISODate);
        auto *item = new QListWidgetItem(QStringLiteral("%1   %2").arg(tag.toString(datumsmuster(QStringLiteral("dd.MM.yyyy"))), anzeigeTitel(t, i)), m_liste);
        item->setFlags(Qt::ItemIsEnabled | Qt::ItemIsUserCheckable);
        item->setCheckState(Qt::Checked);
        item->setData(Qt::UserRole, t.id);
    }
    l->addWidget(m_liste, 1);
    m_meldung = new QLabel(this);
    m_meldung->setWordWrap(true);
    l->addWidget(m_meldung);
    auto *knoepfe = new QDialogButtonBox(QDialogButtonBox::Close, this);
    m_senden = knoepfe->addButton(tr("An die ESV melden"), QDialogButtonBox::ActionRole);
    l->addWidget(knoepfe);
    if (offen.empty())
        m_meldung->setText(tr("Es ist nichts zu melden."));
    else
        m_meldung->setText(esvTestsperre(v)); // sonst leer
    connect(m_senden, &QPushButton::clicked, this, &EsvAusfallDialog::sende);
    connect(m_liste, &QListWidget::itemChanged, this, &EsvAusfallDialog::aktualisiere);
    connect(knoepfe, &QDialogButtonBox::rejected, this, &EsvAusfallDialog::reject);
    aktualisiere();
}

Turnier *EsvAusfallDialog::turnier(int id)
{
    const auto it = std::find_if(m_v.turniere.begin(), m_v.turniere.end(), [id](const Turnier &t) { return t.id == id; });
    return it == m_v.turniere.end() ? nullptr : &*it;
}

void EsvAusfallDialog::aktualisiere()
{
    bool gewaehlt = false;
    for (int i = 0; i < m_liste->count(); ++i)
        gewaehlt = gewaehlt || m_liste->item(i)->checkState() == Qt::Checked;
    m_senden->setEnabled(gewaehlt && !m_laeuft && esvTestsperre(m_v).isEmpty());
    m_liste->setEnabled(!m_laeuft);
}

void EsvAusfallDialog::sende()
{
    if (m_laeuft)
        return;
    const auto fehler = [this](const QString &text) {
        m_meldung->setText(text);
        setzeTextrolle(m_meldung, Farbrolle::Fehler);
    };
    if (const QString sperre = esvTestsperre(m_v); !sperre.isEmpty())
        return fehler(sperre);
    m_offen.clear();
    for (int i = 0; i < m_liste->count(); ++i)
        if (m_liste->item(i)->checkState() == Qt::Checked)
            if (const Turnier *t = turnier(m_liste->item(i)->data(Qt::UserRole).toInt())) {
                if (const QDate tag = lizenztag(m_v, *t); !programmlizenzAm(tag).erlaubt(Lizenzmodul::Dtv))
                    return fehler(tr("Zum Senden an die ESV brauchen Sie eine Programmlizenz mit dem Modul DTV, die am Tag des Turniers gilt (%1).")
                                      .arg(tag.toString(datumsmuster(QStringLiteral("dd.MM.yyyy")))));
                m_offen << t->id;
            }
    QString grund;
    if (!richteEsvEin(m_client, true, &grund))
        return fehler(tr("Senden nicht möglich: %1").arg(grund));
    const QString frage = tr("%n Ausfallmeldung(en) an %1 senden?", nullptr, static_cast<int>(m_offen.size())).arg(esvAdresse());
    const bool ja = exportErsatz().rueckfrage ? exportErsatz().rueckfrage(windowTitle(), frage)
                                              : Systemmeldung::question(this, windowTitle(), frage) == QMessageBox::Yes;
    if (!ja)
        return;
    m_laeuft = true;
    m_gemeldet = 0;
    m_fehler.clear();
    m_meldung->setText(tr("Sende an die ESV …"));
    setzeTextrolle(m_meldung, Farbrolle::Keine);
    aktualisiere();
    naechstes();
}

void EsvAusfallDialog::naechstes()
{
    if (m_offen.isEmpty()) {
        m_laeuft = false;
        m_meldung->setText((QStringList{tr("%n Ausfallmeldung(en) von der ESV angenommen.", nullptr, m_gemeldet)} + m_fehler).join(QLatin1Char('\n')));
        setzeTextrolle(m_meldung, m_fehler.isEmpty() ? Farbrolle::Keine : Farbrolle::Fehler);
        aktualisiere();
        return;
    }
    const int id = m_offen.takeFirst();
    const auto it = std::find_if(m_v.turniere.begin(), m_v.turniere.end(), [id](const Turnier &t) { return t.id == id; });
    if (it == m_v.turniere.end())
        return naechstes();
    const int index = static_cast<int>(it - m_v.turniere.begin());
    const esv::Ergebnisdatei d = esv::erzeugeAusfallmeldung(m_v, index);
    const QString name = anzeigeTitel(*it, index);
    if (!d.turnierId) {
        m_fehler << tr("%1: Turniernummer der ESV fehlt.").arg(name);
        return naechstes();
    }
    m_client.sendeAusfall(*d.turnierId, d.daten, [this, id, name](const EsvErgebnis<EsvAntwort> &e) {
        if (e.ok()) {
            ++m_gemeldet;
            m_geaendert = true;
            if (Turnier *t = turnier(id))
                t->ablauf.esvErstellt = true;
            for (int i = 0; i < m_liste->count(); ++i)
                if (m_liste->item(i)->data(Qt::UserRole).toInt() == id) {
                    delete m_liste->takeItem(i);
                    break;
                }
        } else {
            m_fehler << QStringLiteral("%1: %2").arg(name, e.fehler.text);
        }
        naechstes();
    });
}

void EsvAusfallDialog::reject()
{
    if (!m_laeuft) // sonst wäre offen, was angekommen ist
        QDialog::reject();
}

} // namespace tz
