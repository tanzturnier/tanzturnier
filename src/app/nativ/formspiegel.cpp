#include "formspiegel.h"

#include "nativformular.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDateEdit>
#include <QJsonArray>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QTimeEdit>

namespace tz {

namespace {

// „Nicht gesetzt“ ist bei Datum und Uhrzeit der Mindestwert mit Sondertext.
bool leer(const QDateTimeEdit *e)
{
    return !e->specialValueText().isEmpty() && e->dateTime() == e->minimumDateTime();
}

QString wahr(bool an) { return an ? QStringLiteral("1") : QStringLiteral("0"); }

} // namespace

FormSpiegel::FormSpiegel(NativFormular *formular, std::function<bool()> gesperrt, QObject *eltern)
    : QObject(eltern), m_formular(formular), m_gesperrt(std::move(gesperrt))
{
    connect(formular, &NativFormular::betreten, this, [this] {
        if (m_gesperrt)
            m_gesperrt(); // fordert den Bereich an, wie ein Klick ins Feld
    });
    connect(formular, &NativFormular::geaendert, this, &FormSpiegel::geaendert);
    connect(formular, &NativFormular::verlassen, this, &FormSpiegel::verlassen);
    connect(formular, &NativFormular::gedrueckt, this, &FormSpiegel::gedrueckt);
}

FormSpiegel *FormSpiegel::erzeuge(QWidget *seite, std::function<bool()> gesperrt)
{
    NativFormular *f = NativFormular::erzeuge(seite);
    return f ? new FormSpiegel(f, std::move(gesperrt), seite) : nullptr;
}

QWidget *FormSpiegel::ansicht() const { return m_formular->ansicht(); }

void FormSpiegel::ueberschrift(QLabel *kopf)
{
#ifdef Q_OS_MACOS
    m_ueberschrift = kopf->text();
    kopf->hide();
#else
    Q_UNUSED(kopf)
#endif
}

void FormSpiegel::gruppe(const QString &titel, std::function<QString()> fuss)
{
    m_gruppen.append({titel, std::move(fuss), {}});
}

void FormSpiegel::feld(const QString &titel, QWidget *w, const QStringList &texte, const QDateEdit *ab)
{
    m_gruppen.last().felder.append(static_cast<int>(m_felder.size()));
    m_felder.append({titel, w, texte, ab});
}

void FormSpiegel::ankreuzliste(QListWidget *liste) { feld(QString(), liste); }

void FormSpiegel::hinweis(const QLabel *text) { feld(QString(), const_cast<QLabel *>(text)); }

// Kennung: „f<Nummer>“, bei Listen „f<Nummer>_<Zeile>“.
QWidget *FormSpiegel::widget(const QString &id) const
{
    bool ok = false;
    const int i = id.mid(1).section(u'_', 0, 0).toInt(&ok);
    return ok && i >= 0 && i < m_felder.size() ? m_felder.at(i).w : nullptr;
}

void FormSpiegel::geaendert(const QString &id, const QString &wert)
{
    QWidget *w = widget(id);
    if (w && w->isEnabled() && !(m_gesperrt && m_gesperrt())) {
        m_bearbeitet = id;
        if (auto *e = qobject_cast<QLineEdit *>(w)) {
            e->setText(wert);
            emit e->textEdited(e->text());
        } else if (auto *d = qobject_cast<QDateEdit *>(w)) {
            d->setDate(QDate::fromString(wert, Qt::ISODate)); // meldet selbst
        } else if (auto *z = qobject_cast<QTimeEdit *>(w)) {
            z->setTime(QTime::fromString(wert, QStringLiteral("HH:mm")));
        } else if (auto *c = qobject_cast<QComboBox *>(w)) {
            const int i = wert.toInt();
            if (i >= 0 && i < c->count()) {
                c->setCurrentIndex(i);
                emit c->activated(i);
            }
        } else if (auto *k = qobject_cast<QCheckBox *>(w)) {
            if (wahr(k->isChecked()) != wert)
                k->click();
        } else if (auto *l = qobject_cast<QListWidget *>(w)) {
            if (QListWidgetItem *zeile = l->item(id.section(u'_', 1).toInt()))
                zeile->setCheckState(wert == u'1' ? Qt::Checked : Qt::Unchecked);
        }
    }
    spiegele(); // auch nach Ablehnung: nimmt die Eingabe zurück
}

void FormSpiegel::verlassen(const QString &id)
{
    if (id != m_bearbeitet)
        return; // nichts eingegeben, also auch keinen Sperrbereich anfordern
    m_bearbeitet.clear();
    if (QWidget *w = widget(id); w && !(m_gesperrt && m_gesperrt())) {
        if (auto *e = qobject_cast<QLineEdit *>(w))
            emit e->editingFinished();
        else if (auto *d = qobject_cast<QDateTimeEdit *>(w))
            emit d->editingFinished();
    }
    spiegele();
}

void FormSpiegel::gedrueckt(const QString &id)
{
    if (auto *b = qobject_cast<QPushButton *>(widget(id)); b && !(m_gesperrt && m_gesperrt()))
        b->click();
    spiegele();
}

void FormSpiegel::spiegele()
{
    QJsonArray gruppen;
    for (int g = 0; g < m_gruppen.size(); ++g) {
        QJsonArray felder;
        auto zeile = [&felder](const QString &id, const char *art, const QString &titel, const QString &wert, bool aktiv,
                               const QString &platzhalter = QString(), const QJsonArray &optionen = {}) {
            felder.append(QJsonObject{{QStringLiteral("id"), id},
                                      {QStringLiteral("art"), QLatin1String(art)},
                                      {QStringLiteral("titel"), titel},
                                      {QStringLiteral("wert"), wert},
                                      {QStringLiteral("aktiv"), aktiv},
                                      {QStringLiteral("platzhalter"), platzhalter},
                                      {QStringLiteral("optionen"), optionen}});
        };
        for (int i : m_gruppen.at(g).felder) {
            const Feld &f = m_felder.at(i);
            const QString id = QStringLiteral("f%1").arg(i);
            const bool aktiv = f.w->isEnabled();
            if (auto *e = qobject_cast<QLineEdit *>(f.w)) {
                zeile(id, "text", f.titel, e->text(), aktiv, e->placeholderText());
            } else if (auto *d = qobject_cast<QDateEdit *>(f.w)) {
                zeile(id, "datum", f.titel, leer(d) ? QString() : d->date().toString(Qt::ISODate), aktiv,
                      f.ab && !leer(f.ab) ? f.ab->date().toString(Qt::ISODate) : QString());
            } else if (auto *z = qobject_cast<QTimeEdit *>(f.w)) {
                zeile(id, "zeit", f.titel, leer(z) ? QString() : z->time().toString(QStringLiteral("HH:mm")), aktiv);
            } else if (auto *c = qobject_cast<QComboBox *>(f.w)) {
                QJsonArray o;
                for (int n = 0; n < c->count(); ++n)
                    o.append(QJsonObject{{QStringLiteral("wert"), QString::number(n)},
                                         {QStringLiteral("titel"), f.texte.value(n, c->itemText(n))}});
                zeile(id, "wahl", f.titel, QString::number(c->currentIndex()), aktiv, QString(), o);
            } else if (auto *k = qobject_cast<QCheckBox *>(f.w)) {
                zeile(id, "schalter", f.titel, wahr(k->isChecked()), aktiv);
            } else if (auto *b = qobject_cast<QPushButton *>(f.w)) {
                zeile(id, "knopf", f.titel, f.texte.value(0, b->text()), aktiv);
            } else if (auto *l = qobject_cast<QListWidget *>(f.w)) {
                for (int n = 0; n < l->count(); ++n)
                    zeile(QStringLiteral("%1_%2").arg(id).arg(n), "schalter", l->item(n)->text(),
                          wahr(l->item(n)->checkState() == Qt::Checked), aktiv);
            } else if (auto *t = qobject_cast<QLabel *>(f.w); t && !t->text().isEmpty()) {
                zeile(id, t->property("warnung").toBool() ? "warnung" : "hinweis", QString(), t->text(), true);
            }
        }
        const Gruppe &gr = m_gruppen.at(g);
        gruppen.append(QJsonObject{{QStringLiteral("id"), QString::number(g)},
                                   {QStringLiteral("titel"), gr.titel},
                                   {QStringLiteral("fuss"), gr.fuss ? gr.fuss() : QString()},
                                   {QStringLiteral("felder"), felder}});
    }
    m_formular->setzeInhalt({{QStringLiteral("ueberschrift"), m_ueberschrift}, {QStringLiteral("gruppen"), gruppen}});
}

} // namespace tz
