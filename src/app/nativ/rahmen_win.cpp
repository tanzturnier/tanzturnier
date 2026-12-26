// Windows: Seitenleiste als WinUI-3-NavigationView (XAML-Insel im Qt-Fenster)
// mit Mica-Hintergrund.
#include "winui.h"

#include <algorithm>

#include "nativrahmen.h"

#include "systemfarben.h"

#include <QCoreApplication>
#include <QGuiApplication>
#include <QHash>
#include <QStringList>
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
        {QStringLiteral("person.badge.clock"), L'\xE7EE'},
        {QStringLiteral("circle"), L'\xEA3A'},
        {QStringLiteral("circle.inset.filled"), L'\xECCB'},
        {QStringLiteral("checkmark.circle.fill"), L'\xEC61'},
        {QStringLiteral("xmark.circle"), L'\xEA39'},
        {QStringLiteral("macwindow"), L'\xE737'},
        {QStringLiteral("chart.bar"), L'\xE9D2'},
        {QStringLiteral("clock"), L'\xEC92'},
        {QStringLiteral("video"), L'\xE714'},
        {QStringLiteral("folder"), L'\xE8B7'},
        {QStringLiteral("checkmark"), L'\xE73E'},
    };
    return tabelle.value(symbol, L'\xE7C3');
}

ctl::FontIcon symbolbild(const QString &name)
{
    ctl::FontIcon bild;
    bild.Glyph(winrt::hstring(std::wstring(1, glyphe(name))));
    return bild;
}

// Farbe des Zustands wie in der Turnierliste; ohne Zustand bleibt die Textfarbe.
void faerbe(const ctl::FontIcon &bild, const QString &zustand)
{
    if (zustand.isEmpty())
        return;
    const QColor f = zustand == QLatin1String("laeuft")        ? farbe(Farbrolle::Aktiv)
                     : zustand == QLatin1String("erledigt")    ? farbe(Farbrolle::Erfolg)
                     : zustand == QLatin1String("ausgefallen") ? farbe(Farbrolle::Wartet)
                                                               : farbe(Farbrolle::Gedaempft);
    bild.Foreground(xaml::Media::SolidColorBrush(
        winrt::Windows::UI::Color{255, static_cast<uint8_t>(f.red()), static_cast<uint8_t>(f.green()), static_cast<uint8_t>(f.blue())}));
}

// Inhalt einer Zeile: Name links (wird bei Platzmangel gekürzt), Zusatz rechts.
ctl::Grid zeileninhalt()
{
    ctl::Grid g;
    g.ColumnSpacing(8);
    ctl::ColumnDefinition links, rechts;
    links.Width({1, xaml::GridUnitType::Star});
    rechts.Width({0, xaml::GridUnitType::Auto});
    g.ColumnDefinitions().Append(links);
    g.ColumnDefinitions().Append(rechts);
    ctl::TextBlock titel, zusatz;
    titel.TextTrimming(xaml::TextTrimming::CharacterEllipsis);
    zusatz.FontSize(12);
    zusatz.Opacity(0.7);
    zusatz.VerticalAlignment(xaml::VerticalAlignment::Center);
    ctl::Grid::SetColumn(zusatz, 1);
    g.Children().Append(titel);
    g.Children().Append(zusatz);
    return g;
}

// Aufbau der Liste ohne Beschriftungen und Klappstand: Nur wenn er sich ändert,
// muss die Liste neu gebaut werden.
QStringList geruest(const QJsonArray &abschnitte)
{
    QStringList l;
    for (const QJsonValue &av : abschnitte) {
        const QJsonObject a = av.toObject();
        l << a[QStringLiteral("id")].toString() + (a[QStringLiteral("klappbar")].toBool() ? u'k' : u'-')
                 + (a[QStringLiteral("fuss")].toBool() ? u'f' : u'-');
        for (const QJsonValue &e : a[QStringLiteral("eintraege")].toArray())
            l << e.toObject()[QStringLiteral("id")].toString();
    }
    return l;
}

// Benanntes Teil aus der Vorlage der NavigationView.
template<class T> T vorlagenteil(const xaml::DependencyObject &wurzel, std::wstring_view name)
{
    using Baum = xaml::Media::VisualTreeHelper;
    for (int i = 0, n = Baum::GetChildrenCount(wurzel); i < n; ++i) {
        const auto kind = Baum::GetChild(wurzel, i);
        if (const auto e = kind.try_as<xaml::FrameworkElement>(); e && e.Name() == name)
            return e.try_as<T>();
        if (const auto t = vorlagenteil<T>(kind, name))
            return t;
    }
    return nullptr;
}

// So viel bleibt der Turnierliste auch bei aufgeklappten Stammdaten (drei Zeilen).
constexpr double kMindesthoeheListe = 132;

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
                if (!m_zeilen.contains(id))
                    return; // Kopf einer klappbaren Gruppe
                // Erst nach dem XAML-Ereignis: Das Hauptfenster baut die Liste sofort neu.
                QTimer::singleShot(0, this, [this, id] { emit gewaehlt(id); });
            }
        });
        auto geklapptWurde = [this](const ctl::NavigationViewItemBase &i, bool offen) {
            if (!i)
                return;
            const QString id = qs(winrt::unbox_value_or<winrt::hstring>(i.Tag(), L""));
            // Das Hauptfenster übergeht Meldungen, die seinem Stand entsprechen.
            QTimer::singleShot(0, this, [this, id, offen] { emit geklappt(id, offen); });
        };
        m_nav.Expanding([geklapptWurde](auto &&, ctl::NavigationViewItemExpandingEventArgs const &a) {
            geklapptWurde(a.ExpandingItemContainer(), true);
        });
        m_nav.Collapsed([geklapptWurde](auto &&, ctl::NavigationViewItemCollapsedEventArgs const &a) {
            geklapptWurde(a.CollapsedItemContainer(), false);
        });
        m_nav.SizeChanged([this](auto &&, xaml::SizeChangedEventArgs const &a) { m_nav.OpenPaneLength(a.NewSize().Width); });
        m_nav.Loaded([this](auto &&, auto &&) { verbindeAufteilung(); });
        qCDebug(kRahmen, "Navigation bereit");
        m_leiste = new Insel(m_nav, fenster);
        m_leiste->setMinimumWidth(220);
        m_leiste->setMaximumWidth(380);
        setzeThema();
        connect(Farbschema::instanz(), &Farbschema::geaendert, this, [this] {
            setzeThema();
            beschrifteListe(); // Farben der Zustände
        });
    }

    QWidget *seitenleiste() override { return m_leiste; }

    void setzeStand(const QJsonObject &stand) override
    {
        const QString auswahl = stand[QStringLiteral("auswahl")].toString();
        const QJsonArray abschnitte = stand[QStringLiteral("abschnitte")].toArray();
        if (abschnitte != m_abschnitte) {
            const bool neu = geruest(abschnitte) != geruest(m_abschnitte);
            m_abschnitte = abschnitte;
            if (neu)
                baueListe();
            beschrifteListe();
            teileSpaeterAuf();
        }
        setzeFilter(stand[QStringLiteral("filter")].toArray());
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

    // Die NavigationView verteilt die Höhe nicht neu, wenn im unteren Bereich
    // etwas aufklappt (er behielte die alte Höhe und bekäme einen Rollbalken),
    // und teilt bei Platzmangel hälftig. Hier hat der untere Bereich Vorrang.
    void verbindeAufteilung()
    {
        const auto fuss = vorlagenteil<ctl::ItemsRepeater>(m_nav, L"FooterMenuItemsHost");
        const auto rahmen = vorlagenteil<ctl::Grid>(m_nav, L"ItemsContainerGrid");
        if (!fuss || !rahmen || fuss == m_fussliste)
            return;
        m_fussliste = fuss;
        m_listenrahmen = rahmen;
        fuss.SizeChanged([this](auto &&, auto &&) { teileSpaeterAuf(); });
        rahmen.SizeChanged([this](auto &&, auto &&) { teileSpaeterAuf(); });
        teileSpaeterAuf();
    }

    // Nach dem laufenden Layoutdurchgang und nach der eigenen Aufteilung der NavigationView.
    void teileSpaeterAuf()
    {
        if (m_teiltAuf || !m_fussliste)
            return;
        m_teiltAuf = true;
        QTimer::singleShot(0, this, [this] {
            m_teiltAuf = false;
            const double gesamt = m_listenrahmen.ActualHeight();
            const auto oben = vorlagenteil<ctl::ScrollViewer>(m_listenrahmen, L"MenuItemsScrollViewer");
            const auto unten = vorlagenteil<ctl::ScrollViewer>(m_listenrahmen, L"FooterItemsScrollViewer");
            if (gesamt <= 0 || !oben || !unten)
                return;
            unten.MaxHeight(std::clamp(m_fussliste.DesiredSize().Height + 0.0, 0.0, std::max(gesamt - kMindesthoeheListe, gesamt / 2)));
            oben.MaxHeight(gesamt); // begrenzt durch die Rasterzeile
        });
    }

    void baueListe()
    {
        const auto rollen = vorlagenteil<ctl::ScrollViewer>(m_nav, L"MenuItemsScrollViewer");
        const double stand = rollen ? rollen.VerticalOffset() : 0;
        m_zeilen.clear();
        m_koepfe.clear();
        m_nav.MenuItems().Clear();
        m_nav.FooterMenuItems().Clear();
        for (const QJsonValue &av : std::as_const(m_abschnitte)) {
            const QJsonObject a = av.toObject();
            const QString kopfId = a[QStringLiteral("id")].toString();
            auto ziel = a[QStringLiteral("fuss")].toBool() ? m_nav.FooterMenuItems() : m_nav.MenuItems();
            if (a[QStringLiteral("klappbar")].toBool()) {
                ctl::NavigationViewItem gruppe;
                gruppe.Tag(winrt::box_value(hs(kopfId)));
                gruppe.SelectsOnInvoked(false);
                gruppe.Icon(symbolbild(a[QStringLiteral("symbol")].toString()));
                ziel.Append(gruppe);
                m_koepfe.insert(kopfId, gruppe);
                ziel = gruppe.MenuItems();
            } else if (!a[QStringLiteral("titel")].toString().isEmpty()) {
                ctl::NavigationViewItemHeader kopf;
                ziel.Append(kopf);
                m_koepfe.insert(kopfId, kopf);
            }
            for (const QJsonValue &ev : a[QStringLiteral("eintraege")].toArray()) {
                const QString id = ev.toObject()[QStringLiteral("id")].toString();
                ctl::NavigationViewItem zeile;
                zeile.Tag(winrt::box_value(hs(id)));
                zeile.HorizontalContentAlignment(xaml::HorizontalAlignment::Stretch);
                zeile.Content(zeileninhalt());
                zeile.DoubleTapped([this, id](auto &&, auto &&) {
                    QTimer::singleShot(0, this, [this, id] { emit geoeffnet(id); });
                });
                ziel.Append(zeile);
                m_zeilen.insert(id, zeile);
            }
        }
        if (rollen && stand > 0)
            QTimer::singleShot(0, this, [rollen, stand] {
                rollen.UpdateLayout();
                rollen.ChangeView(nullptr, stand, nullptr, true);
            });
    }

    // Texte, Symbole und Klappstand; die Liste bleibt dabei an ihrer Stelle.
    void beschrifteListe()
    {
        for (const QJsonValue &av : std::as_const(m_abschnitte)) {
            const QJsonObject a = av.toObject();
            if (const auto kopf = m_koepfe.constFind(a[QStringLiteral("id")].toString()); kopf != m_koepfe.cend()) {
                kopf->Content(winrt::box_value(hs(a[QStringLiteral("titel")].toString())));
                const bool offen = a[QStringLiteral("offen")].toBool();
                if (const auto gruppe = kopf->try_as<ctl::NavigationViewItem>(); gruppe && gruppe.IsExpanded() != offen)
                    gruppe.IsExpanded(offen);
            }
            for (const QJsonValue &ev : a[QStringLiteral("eintraege")].toArray()) {
                const QJsonObject e = ev.toObject();
                const auto zeile = m_zeilen.value(e[QStringLiteral("id")].toString(), nullptr);
                if (!zeile)
                    continue;
                const QString titel = e[QStringLiteral("titel")].toString();
                const QString zusatz = e[QStringLiteral("zusatz")].toString();
                const QString hinweis = e[QStringLiteral("hinweis")].toString();
                const auto teile = zeile.Content().as<ctl::Grid>().Children();
                teile.GetAt(0).as<ctl::TextBlock>().Text(hs(titel));
                teile.GetAt(1).as<ctl::TextBlock>().Text(hs(zusatz));
                xaml::Automation::AutomationProperties::SetName(
                    zeile, hs(zusatz.isEmpty() ? titel : titel + QStringLiteral(", ") + zusatz));
                ctl::ToolTipService::SetToolTip(
                    zeile, winrt::box_value(hs(hinweis.isEmpty() ? titel : titel + QStringLiteral(": ") + hinweis)));
                const auto bild = symbolbild(e[QStringLiteral("symbol")].toString());
                faerbe(bild, e[QStringLiteral("zustand")].toString());
                zeile.Icon(bild);
            }
        }
    }

    // Auswahl nach Tag und Fläche unter dem Suchfeld.
    void setzeFilter(const QJsonArray &filter)
    {
        if (filter == m_filter)
            return;
        m_filter = filter;
        m_fuellt = true;
        ctl::Grid zeile;
        zeile.Margin({8, 4, 8, 4});
        zeile.ColumnSpacing(4);
        for (int spalte = 0; spalte < filter.size(); ++spalte) {
            const QJsonObject f = filter[spalte].toObject();
            const QString id = f[QStringLiteral("id")].toString();
            ctl::ColumnDefinition breite;
            breite.Width({1, xaml::GridUnitType::Star});
            zeile.ColumnDefinitions().Append(breite);
            ctl::ComboBox box;
            box.HorizontalAlignment(xaml::HorizontalAlignment::Stretch);
            box.Padding({8, 5, 0, 7}); // „Alle Flächen“ soll in die halbe Leistenbreite passen
            box.FontSize(13);
            for (const QJsonValue &o : f[QStringLiteral("optionen")].toArray())
                box.Items().Append(winrt::box_value(hs(o.toString())));
            box.SelectedIndex(f[QStringLiteral("wahl")].toInt());
            const auto name = hs(f[QStringLiteral("titel")].toString());
            ctl::ToolTipService::SetToolTip(box, winrt::box_value(name));
            xaml::Automation::AutomationProperties::SetName(box, name);
            box.SelectionChanged([this, id](winrt::Windows::Foundation::IInspectable const &quelle, auto &&) {
                const int i = quelle.as<ctl::ComboBox>().SelectedIndex();
                if (!m_fuellt && i >= 0)
                    QTimer::singleShot(0, this, [this, id, i] { emit gefiltert(id, i); });
            });
            ctl::Grid::SetColumn(box, spalte);
            zeile.Children().Append(box);
        }
        m_nav.PaneCustomContent(filter.isEmpty() ? xaml::UIElement{nullptr} : xaml::UIElement(zeile));
        m_fuellt = false;
    }

    QMainWindow *m_fenster;
    Insel *m_leiste = nullptr;
    ctl::NavigationView m_nav{nullptr};
    QHash<QString, ctl::NavigationViewItem> m_zeilen;
    QHash<QString, ctl::NavigationViewItemBase> m_koepfe; // Abschnitt -> Überschrift oder klappbare Gruppe
    QJsonArray m_filter;
    ctl::ItemsRepeater m_fussliste{nullptr};
    ctl::Grid m_listenrahmen{nullptr};
    bool m_teiltAuf = false;
    bool m_fuellt = false;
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
