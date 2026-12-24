// Windows: Seitenleiste als WinUI-3-NavigationView (XAML-Insel im Qt-Fenster)
// mit Mica-Hintergrund.
#include "winui.h"

#include "nativrahmen.h"

#include "systemfarben.h"

#include <QCoreApplication>
#include <QGuiApplication>
#include <QHash>
#include <QJsonArray>
#include <QMainWindow>
#include <QTimer>
#include <QWidget>

namespace tz {

namespace {

// Symbolnamen der Navigation (SF Symbols) -> Zeichen in „Segoe Fluent Icons“.
wchar_t glyphe(const QString &symbol)
{
    static const QHash<QString, wchar_t> tabelle{
        {QStringLiteral("calendar"), L'\xE787'},
        {QStringLiteral("trophy"), L'\xE7C1'},
        {QStringLiteral("square.dashed"), L'\xE740'},
        {QStringLiteral("checklist"), L'\xE9D5'},
        {QStringLiteral("person.badge.key"), L'\xE7EF'},
        {QStringLiteral("rectangle.3.group"), L'\xF0E2'},
        {QStringLiteral("person.2"), L'\xE716'},
        {QStringLiteral("circle"), L'\xEA3A'},
        {QStringLiteral("circle.inset.filled"), L'\xECCB'},
        {QStringLiteral("checkmark.circle.fill"), L'\xEC61'},
        {QStringLiteral("xmark.circle"), L'\xEA39'},
        {QStringLiteral("macwindow"), L'\xE737'},
    };
    return tabelle.value(symbol, L'\xE7C3');
}

class RahmenWin final : public NativRahmen {
public:
    explicit RahmenWin(QMainWindow *fenster) : NativRahmen(fenster), m_fenster(fenster)
    {
        m_nav = ctl::NavigationView();
        m_nav.PaneDisplayMode(ctl::NavigationViewPaneDisplayMode::Left);
        m_nav.IsSettingsVisible(false);
        m_nav.IsBackButtonVisible(ctl::NavigationViewBackButtonVisible::Collapsed);
        m_nav.IsPaneToggleButtonVisible(false);
        ctl::AutoSuggestBox suche;
        suche.PlaceholderText(L"Turniere suchen");
        suche.QueryIcon(ctl::SymbolIcon(ctl::Symbol::Find));
        suche.TextChanged([this](ctl::AutoSuggestBox const &b, auto &&) {
            const QString t = qs(b.Text());
            QTimer::singleShot(0, this, [this, t] { emit gesucht(t); });
        });
        m_nav.AutoSuggestBox(suche);
        m_nav.ItemInvoked([this](auto &&, ctl::NavigationViewItemInvokedEventArgs const &a) {
            if (const auto i = a.InvokedItemContainer()) {
                const QString id = qs(winrt::unbox_value_or<winrt::hstring>(i.Tag(), L""));
                // Erst nach dem XAML-Ereignis: Das Hauptfenster baut die Liste sofort neu.
                QTimer::singleShot(0, this, [this, id] { emit gewaehlt(id); });
            }
        });
        m_nav.SizeChanged([this](auto &&, xaml::SizeChangedEventArgs const &a) { m_nav.OpenPaneLength(a.NewSize().Width); });
        qCDebug(kRahmen, "Navigation bereit");
        m_leiste = new Insel(m_nav, fenster);
        m_leiste->setMinimumWidth(220);
        m_leiste->setMaximumWidth(380);
        setzeThema();
        connect(Farbschema::instanz(), &Farbschema::geaendert, this, [this] { setzeThema(); });
    }

    QWidget *seitenleiste() override { return m_leiste; }

    void setzeStand(const QJsonObject &stand) override
    {
        const QString auswahl = stand[QStringLiteral("auswahl")].toString();
        const QJsonArray abschnitte = stand[QStringLiteral("abschnitte")].toArray();
        if (abschnitte != m_abschnitte) {
            m_abschnitte = abschnitte;
            baueListe();
        }
        m_nav.PaneTitle(hs(stand[QStringLiteral("titel")].toString()));
        m_nav.SelectedItem(m_zeilen.contains(auswahl) ? winrt::Windows::Foundation::IInspectable(m_zeilen.value(auswahl))
                                                      : nullptr);
    }

    void richteFensterEin() override { setzeThema(); }

private:
    void setzeThema()
    {
        const bool dunkel = dunkelModus();
        m_nav.RequestedTheme(dunkel ? xaml::ElementTheme::Dark : xaml::ElementTheme::Light);
        // Titelleiste in der Grundfarbe von Mica, ohne Kante zum Inhalt.
        const HWND h = reinterpret_cast<HWND>(m_fenster->winId());
        const BOOL an = dunkel;
        const COLORREF grund = dunkel ? RGB(0x20, 0x20, 0x20) : RGB(0xF3, 0xF3, 0xF3);
        DwmSetWindowAttribute(h, DWMWA_USE_IMMERSIVE_DARK_MODE, &an, sizeof an);
        DwmSetWindowAttribute(h, DWMWA_CAPTION_COLOR, &grund, sizeof grund);
    }

    void baueListe()
    {
        m_zeilen.clear();
        auto ziel = m_nav.MenuItems();
        ziel.Clear();
        for (const QJsonValue &av : std::as_const(m_abschnitte)) {
            const QJsonObject a = av.toObject();
            ctl::NavigationViewItemHeader kopf;
            kopf.Content(winrt::box_value(hs(a[QStringLiteral("titel")].toString())));
            ziel.Append(kopf);
            for (const QJsonValue &ev : a[QStringLiteral("eintraege")].toArray()) {
                const QJsonObject e = ev.toObject();
                const QString id = e[QStringLiteral("id")].toString();
                const QString titel = e[QStringLiteral("titel")].toString();
                const QString zusatz = e[QStringLiteral("zusatz")].toString();
                ctl::NavigationViewItem zeile;
                zeile.Tag(winrt::box_value(hs(id)));
                ctl::TextBlock text;
                text.Text(hs(zusatz.isEmpty() ? titel : titel + QStringLiteral("  ·  ") + zusatz));
                text.TextTrimming(xaml::TextTrimming::CharacterEllipsis);
                zeile.Content(text);
                ctl::ToolTipService::SetToolTip(zeile, winrt::box_value(hs(titel)));
                ctl::FontIcon symbol;
                symbol.Glyph(winrt::hstring(std::wstring(1, glyphe(e[QStringLiteral("symbol")].toString()))));
                zeile.Icon(symbol);
                zeile.DoubleTapped([this, id](auto &&, auto &&) {
                    QTimer::singleShot(0, this, [this, id] { emit geoeffnet(id); });
                });
                ziel.Append(zeile);
                m_zeilen.insert(id, zeile);
            }
        }
    }

    QMainWindow *m_fenster;
    Insel *m_leiste = nullptr;
    ctl::NavigationView m_nav{nullptr};
    QHash<QString, ctl::NavigationViewItem> m_zeilen;
    QJsonArray m_abschnitte;
};

} // namespace

NativRahmen *NativRahmen::erzeuge(QMainWindow *fenster)
{
    if (QGuiApplication::platformName() != QLatin1String("windows")
        || QCoreApplication::arguments().contains(QStringLiteral("--selbsttest"))
        || qEnvironmentVariable("TANZTURNIER_OPTIK") == QLatin1String("qt"))
        return nullptr;
    if (!winuiBereit())
        return nullptr; // Laufzeit fehlt oder Windows zu alt: Die Qt-Navigation bleibt nutzbar.
    try {
        return new RahmenWin(fenster);
    } catch (const winrt::hresult_error &e) {
        qWarning("WinUI nicht verfügbar (0x%08x): %s", static_cast<unsigned>(e.code().value),
                 qPrintable(qs(e.message())));
        return nullptr;
    }
}

} // namespace tz
