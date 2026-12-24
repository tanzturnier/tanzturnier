// Gemeinsames der WinUI-3-Umsetzungen: Köpfe (WinRT vor Qt, wegen gleichnamiger
// Makros), Textwandlung und das Qt-Widget, das eine XAML-Insel trägt.
#pragma once

#include <windows.h>
#undef GetCurrentTime
#include <dwmapi.h>

#include <winrt/Microsoft.UI.Content.h>
#include <winrt/Microsoft.UI.Dispatching.h>
#include <winrt/Microsoft.UI.Interop.h>
#include <winrt/Microsoft.UI.Xaml.Automation.h>
#include <winrt/Microsoft.UI.Xaml.Controls.Primitives.h>
#include <winrt/Microsoft.UI.Xaml.Controls.h>
#include <winrt/Microsoft.UI.Xaml.Hosting.h>
#include <winrt/Microsoft.UI.Xaml.Input.h>
#include <winrt/Microsoft.UI.Xaml.Markup.h>
#include <winrt/Microsoft.UI.Xaml.Media.h>
#include <winrt/Microsoft.UI.Xaml.XamlTypeInfo.h>
#include <winrt/Microsoft.UI.Xaml.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Graphics.h>
#include <winrt/Windows.UI.Xaml.Interop.h>

#include <Microsoft.UI.Dispatching.Interop.h>

#include <QLoggingCategory>
#include <QString>
#include <QWidget>

namespace tz {

namespace xaml = winrt::Microsoft::UI::Xaml;
namespace ctl = winrt::Microsoft::UI::Xaml::Controls;

Q_DECLARE_LOGGING_CATEGORY(kRahmen)

inline winrt::hstring hs(const QString &s)
{
    return winrt::hstring(std::wstring_view(reinterpret_cast<const wchar_t *>(s.utf16()), static_cast<size_t>(s.size())));
}

inline QString qs(const winrt::hstring &s)
{
    return QString::fromWCharArray(s.c_str(), static_cast<qsizetype>(s.size()));
}

// Startet XAML im Hauptthread, einmal je Programmlauf; false ohne Laufzeit.
bool winuiBereit();

// Trägt eine XAML-Insel. Die Insel entsteht erst am sichtbaren Fenster, weil
// Qt das Fensterhandle beim Einhängen noch wechselt.
class Insel final : public QWidget {
public:
    Insel(const xaml::UIElement &inhalt, QWidget *eltern);
    ~Insel() override;

protected:
    void resizeEvent(QResizeEvent *e) override;
    void showEvent(QShowEvent *e) override;
    bool event(QEvent *e) override;

private:
    void lege();
    void passeAn();
    xaml::UIElement m_inhalt;
    xaml::Hosting::DesktopWindowXamlSource m_quelle{nullptr};
    HWND m_handle = nullptr;
};

} // namespace tz
