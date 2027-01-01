// Drummed v0.0.15.0 · Build 97 · 2027-01-01 · Pre-Alpha
// Eigene Datei, damit windows.h nicht mit JUCE zusammen eingebunden wird (siehe HostWindow.h)
#include "HostWindow.h"

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

namespace Drummed
{
    HostWindowInfo hostWindowInfo (void* nativeHandle)
    {
        HostWindowInfo i;
        const auto view = (HWND) nativeHandle;
        const auto root = view != nullptr ? GetAncestor (view, GA_ROOT) : nullptr;
        RECT c {}, r {};
        POINT o { 0, 0 };
        MONITORINFO m {};
        m.cbSize = sizeof (m);
        if (root == nullptr || ! GetClientRect (view, &c) || ! ClientToScreen (view, &o) || ! GetWindowRect (root, &r)
            || ! GetMonitorInfoW (MonitorFromWindow (root, MONITOR_DEFAULTTONEAREST), &m))
            return i;
        i.view = { (int) o.x, (int) o.y, (int) (o.x + c.right), (int) (o.y + c.bottom) };
        i.root = { (int) r.left, (int) r.top, (int) r.right, (int) r.bottom };
        i.work = { (int) m.rcWork.left, (int) m.rcWork.top, (int) m.rcWork.right, (int) m.rcWork.bottom };
        i.maximised = IsZoomed (root) != 0;
        i.valid = IsIconic (root) == 0 && i.view.w() > 0 && i.view.h() > 0;
        return i;
    }

    void keepAboveHost (void* ownWindow, void* drummedView)
    {
        const auto own = (HWND) ownWindow;
        const auto root = drummedView != nullptr ? GetAncestor ((HWND) drummedView, GA_ROOT) : nullptr;
        if (own != nullptr && root != nullptr && own != root && (HWND) GetWindowLongPtrW (own, GWLP_HWNDPARENT) != root)
            SetWindowLongPtrW (own, GWLP_HWNDPARENT, (LONG_PTR) root);
    }
}
#else
namespace Drummed
{
    HostWindowInfo hostWindowInfo (void*) { return {}; }
    void keepAboveHost (void*, void*) {}
}
#endif
