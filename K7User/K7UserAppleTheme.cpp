/*
 * PROJECT:    NanaZip Platform User Library (K7User)
 * FILE:       K7UserAppleTheme.cpp
 * PURPOSE:    Apple Human Interface Guidelines inspired visual theme for
 *             NanaZip (main file manager chrome, options dialog pages and
 *             the add-to-archive dialog).
 */

#define NOMINMAX
#include "K7UserPrivate.h"

#include <windows.h>
#include <windowsx.h>
#include <commctrl.h>
#include <dwmapi.h>
#include <objidl.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
#include <string>
#include <unordered_map>
#include <vector>

using std::min;
using std::max;

// The GDI+ headers pass NULL as an integer ARGB argument; newer MSVC
// standard headers define NULL as nullptr, which does not convert to
// ULONG_PTR. Restore the integer definition for this translation unit.
#undef NULL
#define NULL 0
#include <gdiplus.h>
#undef NULL
#define NULL nullptr

#pragma comment(lib, "gdiplus.lib")
#pragma comment(lib, "comctl32.lib")
#pragma comment(lib, "dwmapi.lib")

#ifndef DWMWA_WINDOW_CORNER_PREFERENCE
#define DWMWA_WINDOW_CORNER_PREFERENCE 33
#endif
#ifndef DWMWA_BORDER_COLOR
#define DWMWA_BORDER_COLOR 34
#endif
#ifndef DWMWA_CAPTION_COLOR
#define DWMWA_CAPTION_COLOR 35
#endif
#ifndef DWMWA_TEXT_COLOR
#define DWMWA_TEXT_COLOR 36
#endif

namespace
{
    // ---------------------------------------------------------------------
    // Constants / basic helpers
    // ---------------------------------------------------------------------

    const wchar_t* const kDataProp = L"NanaZipAppleThemeData";
    const wchar_t* const kToolbarClass = L"NanaZipApple::Toolbar";
    const wchar_t* const kStatusClass = L"NanaZipApple::Status";
    const wchar_t* const kTreeClass = L"NanaZipApple::Tree";
    const wchar_t* const kBorderOverlayClass = L"NanaZipApple::BorderOverlay";
    const wchar_t* const kBorderOverlayProp = L"NanaZipAppleBorderOverlay";
    void EnsureWindowClasses();
    void SyncBorderOverlay(HWND root, bool force = false);
    const UINT_PTR kSubclassId = 0x4E5A4150; // 'NZAP'
    const UINT_PTR kTimerId = 0x41A1;
    const UINT kMsgSync = WM_APP + 0x41;
    const UINT kMsgTreeRefresh = WM_APP + 0x42;
    const UINT kInitRetryIntervalMs = 25;
    const int kInitMaxRetries = 40;

    const COLORREF kText = RGB(29, 29, 31);
    const COLORREF kText2 = RGB(110, 110, 115);
    const COLORREF kText3 = RGB(150, 150, 156);
    const COLORREF kAccent = RGB(0, 122, 255);
    const COLORREF kSurface = RGB(252, 252, 254);
    const COLORREF kWhite = RGB(255, 255, 255);
    const COLORREF kDialogBg = RGB(243, 244, 248);

    inline Gdiplus::Color GA(BYTE a, COLORREF c)
    {
        return Gdiplus::Color(
            a,
            static_cast<BYTE>(GetRValue(c)),
            static_cast<BYTE>(GetGValue(c)),
            static_cast<BYTE>(GetBValue(c)));
    }

    inline Gdiplus::Color GC(BYTE a, BYTE r, BYTE g, BYTE b)
    {
        return Gdiplus::Color(a, r, g, b);
    }

    inline int DpiOf(HWND h)
    {
        UINT dpi = h ? ::GetDpiForWindow(h) : 0;
        if (!dpi) dpi = 96;
        return static_cast<int>(dpi);
    }

    inline int DP(HWND h, int v)
    {
        return ::MulDiv(v, DpiOf(h), 96);
    }

    inline float DPF(HWND h, float v)
    {
        return v * static_cast<float>(DpiOf(h)) / 96.0f;
    }

    std::wstring GetClassNameStr(HWND h)
    {
        wchar_t buf[256] = {};
        int n = ::GetClassNameW(h, buf, 255);
        return std::wstring(buf, n > 0 ? n : 0);
    }

    bool ClassEquals(HWND h, const wchar_t* expected)
    {
        if (!h || !expected) return false;
        wchar_t buf[128] = {};
        int n = ::GetClassNameW(h, buf, 127);
        if (n <= 0) return false;
        buf[n] = L'\0';
        return wcscmp(buf, expected) == 0;
    }

    std::wstring GetTextOf(HWND h)
    {
        wchar_t buf[1024] = {};
        int n = ::GetWindowTextW(h, buf, 1023);
        if (n <= 0) return std::wstring();
        return std::wstring(buf, n);
    }

    std::wstring GetDlgItemTextStr(HWND dlg, int id)
    {
        wchar_t buf[1024] = {};
        int n = ::GetDlgItemTextW(dlg, id, buf, 1023);
        if (n <= 0) return std::wstring();
        return std::wstring(buf, n);
    }

    void GetChildRectInParent(HWND child, HWND parent, RECT& rc)
    {
        ::GetWindowRect(child, &rc);
        ::MapWindowPoints(nullptr, parent, reinterpret_cast<LPPOINT>(&rc), 2);
    }

    HBRUSH GetSurfaceBrush()
    {
        static HBRUSH b = ::CreateSolidBrush(kSurface);
        return b;
    }

    HBRUSH GetWhiteBrush()
    {
        static HBRUSH b = ::CreateSolidBrush(kWhite);
        return b;
    }

    HBRUSH GetDialogBgBrush()
    {
        static HBRUSH b = ::CreateSolidBrush(kDialogBg);
        return b;
    }

    HBRUSH GetMenuBarBrush()
    {
        static HBRUSH b = ::CreateSolidBrush(RGB(246, 246, 248));
        return b;
    }

    // ---------------------------------------------------------------------
    // GDI+ helpers
    // ---------------------------------------------------------------------

    void GdiplusStartupOnce()
    {
        static bool started = false;
        if (!started)
        {
            Gdiplus::GdiplusStartupInput input;
            ULONG_PTR token = 0;
            Gdiplus::GdiplusStartup(&token, &input, nullptr);
            started = true;
        }
    }

    void AddRoundPath(Gdiplus::GraphicsPath& path, const Gdiplus::RectF& r, float rad)
    {
        if (r.Width <= 0 || r.Height <= 0) return;
        float maxRad = std::min(r.Width, r.Height) / 2.0f;
        if (rad > maxRad) rad = maxRad;
        if (rad <= 0.05f)
        {
            path.AddRectangle(r);
            return;
        }
        float d = rad * 2.0f;
        path.AddArc(r.X, r.Y, d, d, 180.0f, 90.0f);
        path.AddArc(r.X + r.Width - d, r.Y, d, d, 270.0f, 90.0f);
        path.AddArc(r.X + r.Width - d, r.Y + r.Height - d, d, d, 0.0f, 90.0f);
        path.AddArc(r.X, r.Y + r.Height - d, d, d, 90.0f, 90.0f);
        path.CloseFigure();
    }

    void FillRoundRect(Gdiplus::Graphics& g, const Gdiplus::RectF& r, float rad, Gdiplus::Brush& b)
    {
        Gdiplus::GraphicsPath p;
        AddRoundPath(p, r, rad);
        g.FillPath(&b, &p);
    }

    void DrawRoundRect(Gdiplus::Graphics& g, const Gdiplus::RectF& r, float rad, const Gdiplus::Pen& pen)
    {
        Gdiplus::GraphicsPath p;
        AddRoundPath(p, r, rad);
        g.DrawPath(&pen, &p);
    }

    void DrawSoftShadow(Gdiplus::Graphics& g, const Gdiplus::RectF& r, float rad, int blur, int strength)
    {
        int denom = blur * (blur + 1) / 2;
        if (denom <= 0) return;
        for (int i = blur; i >= 1; --i)
        {
            float e = static_cast<float>(i);
            Gdiplus::RectF rr(r.X - e, r.Y - e + blur * 0.35f, r.Width + 2 * e, r.Height + 2 * e);
            int a = strength * (blur - i + 1) / denom + 1;
            if (a > 48) a = 48;
            Gdiplus::SolidBrush b(Gdiplus::Color(static_cast<BYTE>(a), 22, 26, 42));
            FillRoundRect(g, rr, rad + e, b);
        }
    }

    void DrawRadialBlob(Gdiplus::Graphics& g, float cx, float cy, float rx, float ry, BYTE centerAlpha, COLORREF c)
    {
        const int n = 16;
        (void)n;
        Gdiplus::GraphicsPath path;
        path.AddEllipse(cx - rx, cy - ry, 2.0f * rx, 2.0f * ry);
        Gdiplus::PathGradientBrush pbr(&path);
        pbr.SetCenterPoint(Gdiplus::PointF(cx, cy));
        pbr.SetCenterColor(Gdiplus::Color(centerAlpha, GetRValue(c), GetGValue(c), GetBValue(c)));
        Gdiplus::Color surround[1] = {
            Gdiplus::Color(0, GetRValue(c), GetGValue(c), GetBValue(c))
        };
        int count = 1;
        pbr.SetSurroundColors(surround, &count);
        g.FillPath(&pbr, &path);
    }

    void DrawAmbientShapes(Gdiplus::Graphics& g, float w, float h)
    {
        if (w <= 0 || h <= 0) return;
        Gdiplus::LinearGradientBrush bg(
            Gdiplus::PointF(0, 0), Gdiplus::PointF(w * 0.18f, h),
            GC(255, 247, 247, 250), GC(255, 232, 235, 244));
        g.FillRectangle(&bg, 0.0f, 0.0f, w, h);

        DrawRadialBlob(g, w * 0.14f, h * 0.07f, w * 0.62f, h * 0.56f, 105, RGB(96, 172, 255));
        DrawRadialBlob(g, w * 0.93f, h * 0.08f, w * 0.50f, h * 0.46f, 62, RGB(188, 142, 255));
        DrawRadialBlob(g, w * 0.84f, h * 0.96f, w * 0.54f, h * 0.50f, 52, RGB(90, 205, 250));
        DrawRadialBlob(g, w * 0.05f, h * 0.96f, w * 0.46f, h * 0.42f, 40, RGB(255, 198, 142));

        Gdiplus::LinearGradientBrush sheen(
            Gdiplus::PointF(0, 0), Gdiplus::PointF(0, h * 0.38f),
            GC(46, 255, 255, 255), GC(0, 255, 255, 255));
        g.FillRectangle(&sheen, 0.0f, 0.0f, w, h * 0.38f);
    }

    // A 32-bit top-down DIB canvas used for double buffered control painting.
    struct Canvas
    {
        HDC dc = nullptr;
        HBITMAP bmp = nullptr;
        HGDIOBJ old = nullptr;
        int w = 0;
        int h = 0;

        Canvas(HDC target, int width, int height)
        {
            w = width > 0 ? width : 1;
            h = height > 0 ? height : 1;
            dc = ::CreateCompatibleDC(target);
            BITMAPINFO bi = {};
            bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
            bi.bmiHeader.biWidth = w;
            bi.bmiHeader.biHeight = -h;
            bi.bmiHeader.biPlanes = 1;
            bi.bmiHeader.biBitCount = 32;
            bi.bmiHeader.biCompression = BI_RGB;
            void* bits = nullptr;
            bmp = ::CreateDIBSection(target, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
            if (!bmp)
            {
                bmp = ::CreateCompatibleBitmap(target, w, h);
            }
            else if (bits)
            {
                // Opaque white base so GDI+ alpha blending works on this DIB.
                memset(bits, 0xFF, static_cast<size_t>(w) * static_cast<size_t>(h) * 4);
            }
            old = ::SelectObject(dc, bmp);
        }

        ~Canvas()
        {
            if (old) ::SelectObject(dc, old);
            if (bmp) ::DeleteObject(bmp);
            if (dc) ::DeleteDC(dc);
        }

        void Blit(HDC target)
        {
            ::BitBlt(target, 0, 0, w, h, dc, 0, 0, SRCCOPY);
        }
    };

    void FillCanvasRect(Canvas& cv, COLORREF c)
    {
        RECT rc = { 0, 0, cv.w, cv.h };
        HBRUSH br = (c == kSurface || c == RGB(252, 252, 253)) ? GetSurfaceBrush() : ::CreateSolidBrush(c);
        ::FillRect(cv.dc, &rc, br);
        if (br != GetSurfaceBrush()) ::DeleteObject(br);
    }

    // ---------------------------------------------------------------------
    // Fonts
    // ---------------------------------------------------------------------

    int CALLBACK EnumFontExProc(
        const LOGFONTW*, const TEXTMETRICW*, DWORD, LPARAM lp)
    {
        *reinterpret_cast<bool*>(lp) = true;
        return 0;
    }

    bool IsFontInstalled(HDC dc, const wchar_t* face)
    {
        LOGFONTW lf = {};
        lf.lfCharSet = DEFAULT_CHARSET;
        wcscpy_s(lf.lfFaceName, face);
        bool found = false;
        ::EnumFontFamiliesExW(dc, &lf, EnumFontExProc, reinterpret_cast<LPARAM>(&found), 0);
        return found;
    }

    const std::wstring& GetUiFaceName()
    {
        static std::wstring face;
        static bool init = false;
        if (!init)
        {
            init = true;
            HDC dc = ::GetDC(nullptr);
            const wchar_t* candidates[] = {
                L"Segoe UI Variable Text",
                L"Segoe UI Variable Display",
                L"Segoe UI",
                L"SF Pro Text",
                L"SF Pro Display",
                L"Microsoft YaHei UI",
            };
            for (const wchar_t* c : candidates)
            {
                if (IsFontInstalled(dc, c))
                {
                    face = c;
                    break;
                }
            }
            if (face.empty()) face = L"Segoe UI";
            ::ReleaseDC(nullptr, dc);
        }
        return face;
    }

    HFONT GetUiFont(HWND h, int px, int weight)
    {
        int dpi = DpiOf(h);
        int hpx = -::MulDiv(px, dpi, 96);
        static std::map<std::pair<int, int>, HFONT> cache;
        auto key = std::make_pair(hpx, weight);
        auto it = cache.find(key);
        if (it != cache.end()) return it->second;
        HFONT f = ::CreateFontW(
            hpx, 0, 0, 0, weight, FALSE, FALSE, FALSE,
            DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
            CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE,
            GetUiFaceName().c_str());
        cache[key] = f;
        return f;
    }

    void SetControlFont(HWND h, int px, int weight)
    {
        HFONT f = GetUiFont(h, px, weight);
        if (reinterpret_cast<HFONT>(::SendMessageW(h, WM_GETFONT, 0, 0)) == f) return;
        ::SendMessageW(h, WM_SETFONT, reinterpret_cast<WPARAM>(f), TRUE);
    }

    // ---------------------------------------------------------------------
    // Data structures
    // ---------------------------------------------------------------------

    enum class AppleKind
    {
        None = 0,
        Root,
        OrigToolbar,
        OrigStatus,
        Panel,
        ListViewMain,
        ReBar,
        DialogSheet,
        DialogPage,
        DialogCompress,
        ButtonPush,
        ButtonCheck,
        ButtonRadio,
        ButtonGroup,
        Static,
        EditCtl,
        ComboCtl,
        PathCombo,
        PathComboInner,
        PathEdit,
        Tab,
        ListViewPage,
    };

    struct RootState;
    struct AppleData;

    struct ToolbarHit
    {
        RECT rc;
        int cmd;
        bool enabled;
        int group;
        int defIndex;
        int textW;
    };

    struct ToolbarRuntime
    {
        RootState* rs = nullptr;
        std::vector<ToolbarHit> hits;
        int hoverCmd = 0;
        int pressedCmd = 0;
        bool tracking = false;
    };

    struct RootState
    {
        HWND root = nullptr;
        HWND origToolbar = nullptr;
        HWND origStatus = nullptr;
        HWND customToolbar = nullptr;
        HWND customStatus = nullptr;
        HWND treePane = nullptr;
        HWND panel = nullptr;
        HWND listView = nullptr;
        HWND rebar = nullptr;
        HWND pathTip = nullptr;
        unsigned long long tbSig = ~0ULL;
        std::wstring statusText;
        bool settingUp = false;
        bool timerArmed = false;
        int initRetryCount = 0;
        bool chromeReady = false;
        bool forceTreeRefresh = false;
        bool syncPosted = false;
    };

    struct AppleData
    {
        AppleKind kind = AppleKind::None;
        HWND root = nullptr;
        HFONT font = nullptr;
        RootState* rs = nullptr;
        bool forcePrimary = false;
        bool tracking = false;
        int hover = 0;
        int regionW = 0;
        int regionH = 0;
        int regionR = 0;
    };

    AppleData* GetData(HWND h)
    {
        if (!h) return nullptr;
        return reinterpret_cast<AppleData*>(::GetPropW(h, kDataProp));
    }

    void RequestRootSync(HWND root)
    {
        if (!root) return;
        AppleData* rd = GetData(root);
        if (!rd || !rd->rs) return;
        if (rd->rs->syncPosted) return;
        rd->rs->syncPosted = true;
        if (!::PostMessageW(root, kMsgSync, 0, 0)) rd->rs->syncPosted = false;
    }

    AppleData* EnsureData(HWND h, AppleKind kind)
    {
        AppleData* d = GetData(h);
        if (d)
        {
            if (d->kind == AppleKind::None) d->kind = kind;
            return d;
        }
        d = new AppleData();
        d->kind = kind;
        ::SetPropW(h, kDataProp, d);
        return d;
    }

    LRESULT CALLBACK AppleSubclassProc(
        HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam,
        UINT_PTR uIdSubclass, DWORD_PTR dwRefData);

    AppleData* AttachSub(HWND h, AppleKind kind)
    {
        AppleData* d = EnsureData(h, kind);
        ::SetWindowSubclass(h, AppleSubclassProc, kSubclassId, 0);
        return d;
    }

    AppleData* GetRootData(HWND h)
    {
        if (!h) return nullptr;
        HWND root = ::GetAncestor(h, GA_ROOT);
        return GetData(root);
    }

    // ---------------------------------------------------------------------
    // DWM helpers
    // ---------------------------------------------------------------------

    void ApplyDwmApple(HWND h)
    {
        if (!h) return;
        LONG_PTR style = ::GetWindowLongPtrW(h, GWL_STYLE);
        bool topLevel = (style & WS_CHILD) == 0;
        if (!topLevel) return;

        BOOL dark = FALSE;
        ::DwmSetWindowAttribute(h, 20, &dark, sizeof(dark));

        DWORD corner = 2; // DWMWCP_ROUND
        ::DwmSetWindowAttribute(h, DWMWA_WINDOW_CORNER_PREFERENCE, &corner, sizeof(corner));

        COLORREF caption = RGB(246, 246, 248);
        ::DwmSetWindowAttribute(h, DWMWA_CAPTION_COLOR, &caption, sizeof(caption));
        COLORREF text = RGB(29, 29, 31);
        ::DwmSetWindowAttribute(h, DWMWA_TEXT_COLOR, &text, sizeof(text));
        COLORREF border = RGB(216, 217, 226);
        ::DwmSetWindowAttribute(h, DWMWA_BORDER_COLOR, &border, sizeof(border));
    }

    // ---------------------------------------------------------------------
    // Main window ambient cache / backdrop
    // ---------------------------------------------------------------------

    HBITMAP g_AmbBmp = nullptr;
    HDC g_AmbDC = nullptr;
    int g_AmbW = 0;
    int g_AmbH = 0;
    int g_AmbScale = 1;

    int ChooseAmbientScale(int w, int h)
    {
        // The backdrop is a soft multi-stop gradient: rendering it at half
        // resolution and upscaling with HALFTONE is visually identical while
        // cutting the first-paint DIB fill and GDI+ work to a quarter.
        return (w >= 800 || h >= 600) ? 2 : 1;
    }

    void EnsureAmbient(int w, int h)
    {
        if (w <= 0 || h <= 0) return;
        if (g_AmbBmp && g_AmbW == w && g_AmbH == h) return;
        int scale = ChooseAmbientScale(w, h);
        int sw = (w + scale - 1) / scale;
        int sh = (h + scale - 1) / scale;
        if (sw <= 0 || sh <= 0) return;
        if (g_AmbDC)
        {
            ::DeleteDC(g_AmbDC);
            g_AmbDC = nullptr;
        }
        if (g_AmbBmp)
        {
            ::DeleteObject(g_AmbBmp);
            g_AmbBmp = nullptr;
        }

        HDC screen = ::GetDC(nullptr);
        // Render the soft gradient at reduced resolution first, then upscale
        // once into a full-size DIB so every later paint is a plain BitBlt.
        HDC lowDC = ::CreateCompatibleDC(screen);
        BITMAPINFO bi = {};
        bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        bi.bmiHeader.biWidth = sw;
        bi.bmiHeader.biHeight = -sh;
        bi.bmiHeader.biPlanes = 1;
        bi.bmiHeader.biBitCount = 32;
        bi.bmiHeader.biCompression = BI_RGB;
        void* lowBits = nullptr;
        HBITMAP lowBmp = ::CreateDIBSection(screen, &bi, DIB_RGB_COLORS, &lowBits, nullptr, 0);
        if (!lowBmp || !lowDC)
        {
            if (lowBmp) ::DeleteObject(lowBmp);
            if (lowDC) ::DeleteDC(lowDC);
            ::ReleaseDC(nullptr, screen);
            return;
        }
        if (lowBits)
        {
            // Start from opaque white so GDI+ alpha blending composes correctly
            // on the 32-bit DIB surface (all-zero pixels would render as black).
            memset(lowBits, 0xFF, static_cast<size_t>(sw) * static_cast<size_t>(sh) * 4);
        }
        HGDIOBJ lowOld = ::SelectObject(lowDC, lowBmp);
        {
            GdiplusStartupOnce();
            Gdiplus::Graphics g(lowDC);
            g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
            g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHighQuality);
            DrawAmbientShapes(g, static_cast<float>(sw), static_cast<float>(sh));
            g.Flush();
        }

        bi.bmiHeader.biWidth = w;
        bi.bmiHeader.biHeight = -h;
        void* bits = nullptr;
        g_AmbDC = ::CreateCompatibleDC(screen);
        g_AmbBmp = ::CreateDIBSection(screen, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
        ::ReleaseDC(nullptr, screen);
        if (!g_AmbBmp || !g_AmbDC)
        {
            if (g_AmbDC) { ::DeleteDC(g_AmbDC); g_AmbDC = nullptr; }
            if (g_AmbBmp) { ::DeleteObject(g_AmbBmp); g_AmbBmp = nullptr; }
            ::DeleteObject(lowBmp);
            ::DeleteDC(lowDC);
            return;
        }
        HGDIOBJ old = ::SelectObject(g_AmbDC, g_AmbBmp);
        if (scale <= 1)
        {
            ::BitBlt(g_AmbDC, 0, 0, w, h, lowDC, 0, 0, SRCCOPY);
        }
        else
        {
            int oldMode = ::SetStretchBltMode(g_AmbDC, HALFTONE);
            POINT oldOrg = {};
            ::SetBrushOrgEx(g_AmbDC, 0, 0, &oldOrg);
            ::StretchBlt(g_AmbDC, 0, 0, w, h, lowDC, 0, 0, sw, sh, SRCCOPY);
            ::SetBrushOrgEx(g_AmbDC, oldOrg.x, oldOrg.y, nullptr);
            ::SetStretchBltMode(g_AmbDC, oldMode);
        }
        ::SelectObject(lowDC, lowOld);
        ::DeleteObject(lowBmp);
        ::DeleteDC(lowDC);
        // Keep g_AmbBmp selected in g_AmbDC: BlitAmbient reads from this DC later.
        (void)old;
        g_AmbW = w;
        g_AmbH = h;
        g_AmbScale = 1;
    }

    void GetRootClientOffset(HWND h, HWND root, int& ox, int& oy)
    {
        POINT p = { 0, 0 };
        POINT r = { 0, 0 };
        ::ClientToScreen(h, &p);
        ::ClientToScreen(root, &r);
        ox = p.x - r.x;
        oy = p.y - r.y;
    }

    void BlitAmbient(HDC target, HWND root, HWND targetWindow, int w, int h)
    {
        RECT rr = {};
        ::GetClientRect(root, &rr);
        int rw = rr.right - rr.left;
        int rh = rr.bottom - rr.top;
        if (rw <= 0 || rh <= 0) return;
        EnsureAmbient(rw, rh);
        if (!g_AmbDC) return;
        int ox = 0, oy = 0;
        GetRootClientOffset(targetWindow, root, ox, oy);
        if (g_AmbScale <= 1)
        {
            ::BitBlt(target, 0, 0, w, h, g_AmbDC, ox, oy, SRCCOPY);
        }
        else
        {
            int scale = g_AmbScale;
            int sx0 = ox / scale;
            int sy0 = oy / scale;
            int sx1 = (ox + w + scale - 1) / scale;
            int sy1 = (oy + h + scale - 1) / scale;
            int oldMode = ::SetStretchBltMode(target, HALFTONE);
            POINT oldOrg = {};
            ::SetBrushOrgEx(target, 0, 0, &oldOrg);
            ::StretchBlt(target, 0, 0, w, h, g_AmbDC, sx0, sy0,
                sx1 - sx0, sy1 - sy0, SRCCOPY);
            ::SetBrushOrgEx(target, oldOrg.x, oldOrg.y, nullptr);
            ::SetStretchBltMode(target, oldMode);
        }
    }

    // Paints user wallpaper (when configured) or Apple ambient backdrop.
    void PaintMainBackdrop(HWND h, HDC dc)
    {
        if (!h || !dc) return;
        RECT cr = {};
        ::GetClientRect(h, &cr);
        int w = cr.right - cr.left;
        int hh = cr.bottom - cr.top;
        if (w <= 0 || hh <= 0) return;

        if (::K7UserWallpaperPaintWindow(h, dc))
        {
            // Photo wallpapers make list rows unreadable when text is painted
            // directly over them. The main list view is transparent and shows
            // the panel backdrop, so paint a translucent frosted reading card
            // on the panel behind the list (leaving a thin wallpaper rim), so
            // the wallpaper stays present while every column stays legible.
            RECT card = {};
            bool hasCard = false;
            int inset = DP(h, 6);
            if (ClassEquals(h, L"NanaZip::Panel"))
            {
                for (HWND c = ::GetWindow(h, GW_CHILD); c; c = ::GetWindow(c, GW_HWNDNEXT))
                {
                    if (!ClassEquals(c, L"SysListView32")) continue;
                    RECT lr = {};
                    ::GetWindowRect(c, &lr);
                    POINT pts[2] = { { lr.left, lr.top }, { lr.right, lr.bottom } };
                    ::MapWindowPoints(HWND_DESKTOP, h, pts, 2);
                    card.left = (std::max)(static_cast<int>(cr.left), static_cast<int>(pts[0].x) + inset);
                    card.top = (std::max)(static_cast<int>(cr.top), static_cast<int>(pts[0].y) + inset);
                    card.right = (std::min)(static_cast<int>(cr.right), static_cast<int>(pts[1].x) - inset);
                    card.bottom = (std::min)(static_cast<int>(cr.bottom), static_cast<int>(pts[1].y) - inset);
                    hasCard = card.right > card.left && card.bottom > card.top;
                    break;
                }
            }
            else if (ClassEquals(h, L"SysListView32"))
            {
                card = { cr.left + inset, cr.top + inset, cr.right - inset, cr.bottom - inset };
                hasCard = card.right > card.left && card.bottom > card.top;
            }
            if (hasCard)
            {
                int opacity = ::K7UserWallpaperGetVeilOpacity();
                if (opacity < 0) opacity = 0;
                if (opacity > 100) opacity = 100;
                if (opacity > 0)
                {
                    float scale = static_cast<float>(DpiOf(h)) / 96.0f;
                    Gdiplus::Graphics g(dc);
                    g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
                    Gdiplus::RectF rf(
                        static_cast<float>(card.left), static_cast<float>(card.top),
                        static_cast<float>(card.right - card.left),
                        static_cast<float>(card.bottom - card.top));
                    BYTE fillAlpha = static_cast<BYTE>(
                        (opacity * 255 + 50) / 100);
                    BYTE edgeAlpha = static_cast<BYTE>(
                        (std::min)(170, 40 + opacity * 110 / 100));
                    Gdiplus::SolidBrush veil(Gdiplus::Color(fillAlpha, 251, 252, 254));
                    FillRoundRect(g, rf, 12.0f * scale, veil);
                    Gdiplus::Pen edge(Gdiplus::Color(edgeAlpha, 255, 255, 255), 1.0f * scale);
                    DrawRoundRect(g, rf, 12.0f * scale, edge);
                }
            }
            return;
        }

        HWND root = ::GetAncestor(h, GA_ROOT);
        if (!root) root = h;
        BlitAmbient(dc, root, h, w, hh);
    }

    // The file list owns its backdrop as an opaque bitmap instead of using
    // LVS_EX_TRANSPARENTBKGND. The transparent-background path asks the parent
    // panel to paint through WM_PRINTCLIENT while scrolling; combined with the
    // transparent item background this duplicates wallpaper strips row by row
    // and briefly blanks all rows during fast scrolling. Keeping a cached
    // backdrop bitmap on the list view lets the native ListView scroll rows
    // atomically over a stable background.
    struct ListBackdropEntry
    {
        HBITMAP bitmap = nullptr;
        int width = 0;
        int height = 0;
        int opacity = -1;
        bool wallpaper = false;
        POINT origin = {};
        std::wstring path;
        HDC scratchDc = nullptr;
        HBITMAP scratchBitmap = nullptr;
        HGDIOBJ scratchOldBitmap = nullptr;
        int scratchWidth = 0;
        int scratchHeight = 0;
        HDC fillDc = nullptr;
        HBITMAP fillBitmap = nullptr;
        HGDIOBJ fillOldBitmap = nullptr;
    };
    std::map<HWND, ListBackdropEntry> g_ListBackdrops;

    void ReleaseListBackdropImage(HWND listView)
    {
        auto it = g_ListBackdrops.find(listView);
        if (it == g_ListBackdrops.end()) return;
        if (listView && ::IsWindow(listView))
        {
            LVBKIMAGE clearImage = {};
            clearImage.ulFlags = LVBKIF_SOURCE_NONE;
            ::SendMessageW(listView, LVM_SETBKIMAGE, 0, reinterpret_cast<LPARAM>(&clearImage));
        }
        if (it->second.scratchDc)
        {
            if (it->second.scratchOldBitmap)
            {
                ::SelectObject(it->second.scratchDc, it->second.scratchOldBitmap);
            }
            ::DeleteDC(it->second.scratchDc);
        }
        if (it->second.scratchBitmap)
        {
            ::DeleteObject(it->second.scratchBitmap);
        }
        if (it->second.fillDc)
        {
            if (it->second.fillOldBitmap)
            {
                ::SelectObject(it->second.fillDc, it->second.fillOldBitmap);
            }
            ::DeleteDC(it->second.fillDc);
        }
        if (it->second.fillBitmap)
        {
            ::DeleteObject(it->second.fillBitmap);
        }
        if (it->second.bitmap)
        {
            ::DeleteObject(it->second.bitmap);
        }
        g_ListBackdrops.erase(it);
    }

    void SyncListBackdropImage(HWND listView)
    {
        if (!listView || !::IsWindow(listView)) return;
        RECT cr = {};
        if (!::GetClientRect(listView, &cr)) return;
        int w = cr.right - cr.left;
        int h = cr.bottom - cr.top;
        if (w <= 0 || h <= 0) return;

        HWND root = ::GetAncestor(listView, GA_ROOT);
        if (!root) root = listView;
        POINT origin = { 0, 0 };
        ::MapWindowPoints(listView, root, &origin, 1);

        bool hasWallpaper = ::K7UserWallpaperIsEnabled() != FALSE;
        int opacity = ::K7UserWallpaperGetVeilOpacity();
        wchar_t pathBuf[4096] = {};
        if (hasWallpaper)
        {
            ::K7UserWallpaperGet(pathBuf, 4096);
        }
        std::wstring path(pathBuf);

        auto& entry = g_ListBackdrops[listView];
        if (entry.bitmap && entry.width == w && entry.height == h &&
            entry.opacity == opacity && entry.wallpaper == hasWallpaper &&
            entry.origin.x == origin.x && entry.origin.y == origin.y &&
            entry.path == path)
        {
            return;
        }

        HDC screenDc = ::GetDC(nullptr);
        HDC memDc = screenDc ? ::CreateCompatibleDC(screenDc) : nullptr;
        HBITMAP bitmap = screenDc ? ::CreateCompatibleBitmap(screenDc, w, h) : nullptr;
        if (screenDc) ::ReleaseDC(nullptr, screenDc);
        if (!memDc || !bitmap)
        {
            if (memDc) ::DeleteDC(memDc);
            if (bitmap) ::DeleteObject(bitmap);
            return;
        }

        HGDIOBJ oldBitmap = ::SelectObject(memDc, bitmap);
        PaintMainBackdrop(listView, memDc);
        ::GdiFlush();

        // Keep a second copy selected in a DC for fast per-frame prefill.
        // The HBITMAP handed to LVM_SETBKIMAGE must stay unselected so the
        // list view can use it freely.
        HDC newFillDc = ::CreateCompatibleDC(memDc);
        HBITMAP newFillBitmap = newFillDc ? ::CreateCompatibleBitmap(memDc, w, h) : nullptr;
        HGDIOBJ newFillOld = nullptr;
        if (newFillDc && newFillBitmap)
        {
            newFillOld = ::SelectObject(newFillDc, newFillBitmap);
            ::BitBlt(newFillDc, 0, 0, w, h, memDc, 0, 0, SRCCOPY);
            ::GdiFlush();
        }
        else
        {
            if (newFillDc) ::DeleteDC(newFillDc);
            if (newFillBitmap) ::DeleteObject(newFillBitmap);
            newFillDc = nullptr;
            newFillBitmap = nullptr;
        }

        ::SelectObject(memDc, oldBitmap);
        ::DeleteDC(memDc);

        LVBKIMAGE clearImage = {};
        clearImage.ulFlags = LVBKIF_SOURCE_NONE;
        ::SendMessageW(listView, LVM_SETBKIMAGE, 0, reinterpret_cast<LPARAM>(&clearImage));
        if (entry.fillDc)
        {
            if (entry.fillOldBitmap)
            {
                ::SelectObject(entry.fillDc, entry.fillOldBitmap);
            }
            ::DeleteDC(entry.fillDc);
        }
        if (entry.fillBitmap)
        {
            ::DeleteObject(entry.fillBitmap);
        }
        if (entry.bitmap)
        {
            ::DeleteObject(entry.bitmap);
        }

        entry.fillDc = newFillDc;
        entry.fillBitmap = newFillBitmap;
        entry.fillOldBitmap = newFillOld;
        entry.bitmap = bitmap;
        entry.width = w;
        entry.height = h;
        entry.opacity = opacity;
        entry.wallpaper = hasWallpaper;
        entry.origin = origin;
        entry.path = path;

        LVBKIMAGE image = {};
        image.ulFlags = LVBKIF_SOURCE_HBITMAP | LVBKIF_STYLE_NORMAL;
        image.hbm = bitmap;
        image.xOffsetPercent = 0;
        image.yOffsetPercent = 0;
        ::SendMessageW(listView, LVM_SETBKIMAGE, 0, reinterpret_cast<LPARAM>(&image));
    }

    // ---------------------------------------------------------------------
    // Decorative window border overlay (per-pixel alpha, click-through)
    // ---------------------------------------------------------------------

    struct BorderOverlayState
    {
        HWND root = nullptr;
        HWND overlay = nullptr;
        int x = 0;
        int y = 0;
        int w = 0;
        int h = 0;
        int dpi = 0;
        int style = -1;
        COLORREF custom = 0;
        bool rendered = false;
    };

    struct BorderPalette
    {
        Gdiplus::Color c1;
        Gdiplus::Color c2;
        Gdiplus::Color c3;
        Gdiplus::Color glow;
        bool gold = false;
    };

    COLORREF BorderBlendColor(COLORREF a, COLORREF b, float t)
    {
        auto mix = [t](BYTE x, BYTE y) -> BYTE
        {
            float v = x + (static_cast<float>(y) - x) * t;
            if (v < 0.0f) v = 0.0f;
            if (v > 255.0f) v = 255.0f;
            return static_cast<BYTE>(v + 0.5f);
        };
        return RGB(
            mix(GetRValue(a), GetRValue(b)),
            mix(GetGValue(a), GetGValue(b)),
            mix(GetBValue(a), GetBValue(b)));
    }

    void BuildBorderPalette(int style, COLORREF custom, BorderPalette& p)
    {
        switch (style)
        {
        case 1: // Apple blue
            p.c1 = GC(255, 100, 210, 255);
            p.c2 = GC(255, 10, 132, 255);
            p.c3 = GC(255, 94, 92, 230);
            p.glow = GC(255, 10, 132, 255);
            break;
        case 2: // Violet aurora
            p.c1 = GC(255, 218, 143, 255);
            p.c2 = GC(255, 191, 90, 242);
            p.c3 = GC(255, 94, 92, 230);
            p.glow = GC(255, 191, 90, 242);
            break;
        case 3: // Sakura pink
            p.c1 = GC(255, 255, 179, 200);
            p.c2 = GC(255, 255, 100, 130);
            p.c3 = GC(255, 255, 159, 10);
            p.glow = GC(255, 255, 100, 130);
            break;
        case 4: // Mint green
            p.c1 = GC(255, 124, 240, 208);
            p.c2 = GC(255, 48, 209, 88);
            p.c3 = GC(255, 10, 132, 255);
            p.glow = GC(255, 48, 209, 88);
            break;
        case 5: // Warm sunset
            p.c1 = GC(255, 255, 224, 102);
            p.c2 = GC(255, 255, 159, 10);
            p.c3 = GC(255, 255, 94, 58);
            p.glow = GC(255, 255, 159, 10);
            break;
        case 6: // Obsidian gold
            p.c1 = GC(255, 255, 238, 187);
            p.c2 = GC(255, 212, 169, 74);
            p.c3 = GC(255, 247, 215, 116);
            p.glow = GC(255, 230, 184, 74);
            p.gold = true;
            break;
        default: // custom color (style 7)
        {
            COLORREF light = BorderBlendColor(custom, RGB(255, 255, 255), 0.42f);
            COLORREF deep = BorderBlendColor(custom, RGB(24, 32, 84), 0.38f);
            p.c1 = GA(255, light);
            p.c2 = GA(255, custom);
            p.c3 = GA(255, deep);
            p.glow = GA(255, custom);
            break;
        }
        }
    }

    LRESULT CALLBACK BorderOverlayWndProc(
        HWND h, UINT msg, WPARAM wParam, LPARAM lParam)
    {
        switch (msg)
        {
        case WM_NCHITTEST:
            return HTTRANSPARENT;
        case WM_NCDESTROY:
        {
            BorderOverlayState* st = reinterpret_cast<BorderOverlayState*>(
                ::GetWindowLongPtrW(h, GWLP_USERDATA));
            if (st)
            {
                delete st;
                ::SetWindowLongPtrW(h, GWLP_USERDATA, 0);
            }
            break;
        }
        default:
            break;
        }
        return ::DefWindowProcW(h, msg, wParam, lParam);
    }

    bool RenderBorderOverlay(BorderOverlayState* st, int w, int h)
    {
        if (!st || !st->overlay || w <= 0 || h <= 0) return false;
        GdiplusStartupOnce();

        BorderPalette p;
        BuildBorderPalette(st->style, st->custom, p);

        Gdiplus::Bitmap bmp(w, h, PixelFormat32bppARGB);
        if (bmp.GetLastStatus() != Gdiplus::Ok) return false;
        Gdiplus::Graphics g(&bmp);
        g.Clear(Gdiplus::Color(0, 0, 0, 0));
        g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
        g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHighQuality);
        g.SetCompositingMode(Gdiplus::CompositingModeSourceOver);
        g.SetCompositingQuality(Gdiplus::CompositingQualityHighQuality);

        float scale = static_cast<float>(st->dpi) / 96.0f;
        if (scale < 1.0f) scale = 1.0f;

        Gdiplus::REAL pos[3] = { 0.0f, 0.5f, 1.0f };
        Gdiplus::PointF dirStart(0.0f, 0.0f);
        Gdiplus::PointF dirEnd(static_cast<float>(w), static_cast<float>(h));

        // Keep every stroke inside a thin outer rim (about 3.5 logical px at
        // 100% DPI) so the decoration never covers the title-bar caption text
        // or the content along the window edges.
        float inset = 1.3f * scale;
        float rad = 8.0f * scale;
        Gdiplus::RectF outer(
            inset, inset,
            static_cast<float>(w) - inset * 2.0f,
            static_cast<float>(h) - inset * 2.0f);
        if (outer.Width <= 4.0f || outer.Height <= 4.0f) return false;

        // Soft outer aura made from the gradient colours.
        {
            BYTE ga = static_cast<BYTE>(p.gold ? 64 : 46);
            Gdiplus::Color cols[3] = {
                Gdiplus::Color(ga, p.c1.GetR(), p.c1.GetG(), p.c1.GetB()),
                Gdiplus::Color(ga, p.c2.GetR(), p.c2.GetG(), p.c2.GetB()),
                Gdiplus::Color(ga, p.c3.GetR(), p.c3.GetG(), p.c3.GetB()) };
            Gdiplus::LinearGradientBrush auraBrush(dirStart, dirEnd, cols[0], cols[2]);
            auraBrush.SetInterpolationColors(cols, pos, 3);
            Gdiplus::Pen auraPen(&auraBrush, 4.0f * scale);
            DrawRoundRect(g, outer, rad, auraPen);
        }

        // Obsidian-gold style gets a dark glass backing stroke.
        if (p.gold)
        {
            Gdiplus::Pen backing(Gdiplus::Color(140, 20, 22, 28), 3.2f * scale);
            backing.SetLineJoin(Gdiplus::LineJoinRound);
            DrawRoundRect(g, outer, rad, backing);
        }

        Gdiplus::Color mainCols[3] = { p.c1, p.c2, p.c3 };
        Gdiplus::LinearGradientBrush mainBrush(dirStart, dirEnd, mainCols[0], mainCols[2]);
        mainBrush.SetInterpolationColors(mainCols, pos, 3);

        // Main gradient frame line.
        {
            Gdiplus::Pen mainPen(&mainBrush, 2.0f * scale);
            mainPen.SetLineJoin(Gdiplus::LineJoinRound);
            DrawRoundRect(g, outer, rad, mainPen);
        }

        // Fine inner hairline for a layered, jewellery-like finish.
        {
            BYTE ha = static_cast<BYTE>(p.gold ? 90 : 70);
            Gdiplus::Pen hairPen(
                Gdiplus::Color(ha, p.c1.GetR(), p.c1.GetG(), p.c1.GetB()),
                0.8f * scale);
            Gdiplus::RectF inner(
                2.9f * scale, 2.9f * scale,
                static_cast<float>(w) - 5.8f * scale,
                static_cast<float>(h) - 5.8f * scale);
            if (inner.Width > 4.0f && inner.Height > 4.0f)
            {
                DrawRoundRect(g, inner, (std::max)(2.0f * scale, rad - 1.6f * scale), hairPen);
            }
        }

        // Highlighted corner arcs.
        {
            float d = rad * 2.0f;
            float x0 = inset;
            float y0 = inset;
            float x1 = static_cast<float>(w) - inset - d;
            float y1 = static_cast<float>(h) - inset - d;
            Gdiplus::GraphicsPath corners;
            corners.AddArc(x0, y0, d, d, 180.0f, 34.0f);
            corners.AddArc(x1, y0, d, d, 270.0f, 34.0f);
            corners.AddArc(x1, y1, d, d, 0.0f, 34.0f);
            corners.AddArc(x0, y1, d, d, 90.0f, 34.0f);
            Gdiplus::Pen cornerPen(&mainBrush, 2.6f * scale);
            cornerPen.SetLineJoin(Gdiplus::LineJoinRound);
            cornerPen.SetStartCap(Gdiplus::LineCapRound);
            cornerPen.SetEndCap(Gdiplus::LineCapRound);
            g.DrawPath(&cornerPen, &corners);
        }

        // Small pearl beads seated on the corner arcs.
        {
            const float pi = 3.14159265358979323846f;
            float cxL = inset + rad;
            float cxR = static_cast<float>(w) - inset - rad;
            float cyT = inset + rad;
            float cyB = static_cast<float>(h) - inset - rad;
            struct { float cx, cy, deg; } beads[4] = {
                { cxL, cyT, 197.0f },
                { cxR, cyT, 287.0f },
                { cxR, cyB, 17.0f },
                { cxL, cyB, 107.0f } };
            for (int i = 0; i < 4; ++i)
            {
                float a = beads[i].deg * pi / 180.0f;
                float bx = beads[i].cx + rad * std::cos(a);
                float by = beads[i].cy + rad * std::sin(a);
                Gdiplus::SolidBrush halo(Gdiplus::Color(225, 255, 255, 255));
                g.FillEllipse(&halo, bx - 2.0f * scale, by - 2.0f * scale,
                    4.0f * scale, 4.0f * scale);
                Gdiplus::SolidBrush core(Gdiplus::Color(
                    255, p.c2.GetR(), p.c2.GetG(), p.c2.GetB()));
                g.FillEllipse(&core, bx - 1.3f * scale, by - 1.3f * scale,
                    2.6f * scale, 2.6f * scale);
                Gdiplus::SolidBrush spark(Gdiplus::Color(240, 255, 255, 255));
                g.FillEllipse(&spark, bx - 0.5f * scale, by - 0.5f * scale,
                    1.0f * scale, 1.0f * scale);
            }
        }

        g.Flush();

        Gdiplus::Rect lockRect(0, 0, w, h);
        Gdiplus::BitmapData bd = {};
        if (bmp.LockBits(
            &lockRect,
            Gdiplus::ImageLockModeRead,
            PixelFormat32bppARGB,
            &bd) != Gdiplus::Ok || !bd.Scan0)
        {
            return false;
        }

        HDC screenDC = ::GetDC(nullptr);
        HDC memDC = screenDC ? ::CreateCompatibleDC(screenDC) : nullptr;
        BITMAPINFO bi = {};
        bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        bi.bmiHeader.biWidth = w;
        bi.bmiHeader.biHeight = -h;
        bi.bmiHeader.biPlanes = 1;
        bi.bmiHeader.biBitCount = 32;
        bi.bmiHeader.biCompression = BI_RGB;
        void* dibBits = nullptr;
        HBITMAP dib = memDC
            ? ::CreateDIBSection(memDC, &bi, DIB_RGB_COLORS, &dibBits, nullptr, 0)
            : nullptr;
        bool ok = false;
        if (screenDC && memDC && dib && dibBits)
        {
            // Convert straight ARGB to premultiplied BGRA for ULW_ALPHA.
            const BYTE* src = static_cast<const BYTE*>(bd.Scan0);
            BYTE* dst = static_cast<BYTE*>(dibBits);
            for (int row = 0; row < h; ++row)
            {
                const BYTE* s = src + static_cast<size_t>(row) * bd.Stride;
                BYTE* d = dst + static_cast<size_t>(row) * w * 4;
                for (int col = 0; col < w; ++col)
                {
                    BYTE b = s[0];
                    BYTE gch = s[1];
                    BYTE r = s[2];
                    BYTE a = s[3];
                    d[0] = static_cast<BYTE>((b * a + 127) / 255);
                    d[1] = static_cast<BYTE>((gch * a + 127) / 255);
                    d[2] = static_cast<BYTE>((r * a + 127) / 255);
                    d[3] = a;
                    s += 4;
                    d += 4;
                }
            }

            HGDIOBJ old = ::SelectObject(memDC, dib);
            POINT ptSrc = { 0, 0 };
            POINT ptDst = { st->x, st->y };
            SIZE size = { w, h };
            BLENDFUNCTION blend = {};
            blend.BlendOp = AC_SRC_OVER;
            blend.SourceConstantAlpha = 255;
            blend.AlphaFormat = AC_SRC_ALPHA;
            ok = FALSE != ::UpdateLayeredWindow(
                st->overlay,
                screenDC,
                &ptDst,
                &size,
                memDC,
                &ptSrc,
                0,
                &blend,
                ULW_ALPHA);
            ::SelectObject(memDC, old);
        }
        bmp.UnlockBits(&bd);
        if (dib) ::DeleteObject(dib);
        if (memDC) ::DeleteDC(memDC);
        if (screenDC) ::ReleaseDC(nullptr, screenDC);
        return ok;
    }

    bool GetRootFrameBounds(HWND root, RECT& bounds)
    {
        bounds = {};
        if (!root) return false;
        if (SUCCEEDED(::DwmGetWindowAttribute(
            root,
            DWMWA_EXTENDED_FRAME_BOUNDS,
            &bounds,
            sizeof(bounds))))
        {
            return bounds.right > bounds.left && bounds.bottom > bounds.top;
        }
        return FALSE != ::GetWindowRect(root, &bounds);
    }

    void SyncBorderOverlay(HWND root, bool force)
    {
        if (!root || !::IsWindow(root)) return;
        if (GetClassNameStr(root) != L"FM") return;

        HWND ov = reinterpret_cast<HWND>(::GetPropW(root, kBorderOverlayProp));
        if (::IsIconic(root) || !::IsWindowVisible(root))
        {
            if (ov && ::IsWindow(ov) && ::IsWindowVisible(ov))
            {
                ::ShowWindow(ov, SW_HIDE);
            }
            return;
        }

        int style = ::K7UserWindowDecorationGetStyle();
        if (style < 0) style = 0;
        if (style > 7) style = 7;
        if (style == 0)
        {
            if (ov && ::IsWindow(ov) && ::IsWindowVisible(ov))
            {
                ::ShowWindow(ov, SW_HIDE);
            }
            return;
        }

        RECT bounds = {};
        if (!GetRootFrameBounds(root, bounds)) return;
        int x = bounds.left;
        int y = bounds.top;
        int w = bounds.right - bounds.left;
        int h = bounds.bottom - bounds.top;
        if (w <= 0 || h <= 0) return;

        int dpi = DpiOf(root);
        COLORREF custom = ::K7UserWindowDecorationGetCustomColor();
        BorderOverlayState* st = (ov && ::IsWindow(ov))
            ? reinterpret_cast<BorderOverlayState*>(::GetWindowLongPtrW(ov, GWLP_USERDATA))
            : nullptr;

        if (!ov || !::IsWindow(ov) || !st)
        {
            EnsureWindowClasses();
            ov = ::CreateWindowExW(
                WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
                kBorderOverlayClass,
                L"",
                WS_POPUP,
                x, y, w, h,
                root,
                nullptr,
                ::GetModuleHandleW(nullptr),
                nullptr);
            if (!ov) return;
            // Ensure Mica / system backdrop is disabled on this transparent
            // layered overlay even if global theming touched it.
            DWORD backdropNone = 1; // DWMSBT_NONE
            ::DwmSetWindowAttribute(ov, 38, &backdropNone, sizeof(backdropNone));
            st = new BorderOverlayState();
            st->root = root;
            st->overlay = ov;
            st->x = x;
            st->y = y;
            ::SetWindowLongPtrW(ov, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(st));
            ::SetPropW(root, kBorderOverlayProp, ov);
            force = true;
        }

        bool sizeOrLookChanged =
            !st->rendered || st->w != w || st->h != h ||
            st->dpi != dpi || st->style != style || st->custom != custom;
        bool posChanged = st->x != x || st->y != y;

        if (!force && !sizeOrLookChanged && !posChanged)
        {
            if (!::IsWindowVisible(ov)) ::ShowWindow(ov, SW_SHOWNOACTIVATE);
            return;
        }

        st->x = x;
        st->y = y;
        st->w = w;
        st->h = h;
        st->dpi = dpi;
        st->style = style;
        st->custom = custom;

        if (sizeOrLookChanged || force)
        {
            if (RenderBorderOverlay(st, w, h))
            {
                st->rendered = true;
                if (!::IsWindowVisible(ov))
                {
                    ::ShowWindow(ov, SW_SHOWNOACTIVATE);
                }
            }
            else
            {
                st->rendered = false;
            }
        }
        else if (posChanged)
        {
            ::SetWindowPos(
                ov,
                HWND_TOP,
                x, y, w, h,
                SWP_NOACTIVATE | SWP_SHOWWINDOW);
        }
    }

    // ---------------------------------------------------------------------
    // Painting helpers for controls / cards
    // ---------------------------------------------------------------------

    void DrawTextGdi(HDC dc, HFONT font, const std::wstring& s, RECT rc, COLORREF color, UINT flags)
    {
        HGDIOBJ old = ::SelectObject(dc, font);
        int oldMode = ::SetBkMode(dc, TRANSPARENT);
        COLORREF oldColor = ::SetTextColor(dc, color);
        ::DrawTextW(dc, s.c_str(), static_cast<int>(s.size()), &rc, flags);
        ::SetTextColor(dc, oldColor);
        ::SetBkMode(dc, oldMode);
        ::SelectObject(dc, old);
    }

    int MeasureTextW(HDC dc, HFONT font, const std::wstring& s)
    {
        HGDIOBJ old = ::SelectObject(dc, font);
        SIZE sz = {};
        if (!s.empty())
        {
            ::GetTextExtentPoint32W(dc, s.c_str(), static_cast<int>(s.size()), &sz);
        }
        ::SelectObject(dc, old);
        return sz.cx;
    }

    void DrawInputFrame(Gdiplus::Graphics& g, const RECT& rc, float scale)
    {
        float pad = 2.0f * scale;
        Gdiplus::RectF f(
            rc.left - pad, rc.top - pad,
            (rc.right - rc.left) + pad * 2.0f, (rc.bottom - rc.top) + pad * 2.0f);
        float rad = 7.0f * scale;
        Gdiplus::SolidBrush fill(GC(255, 255, 255, 255));
        FillRoundRect(g, f, rad, fill);
        Gdiplus::Pen pen(GC(255, 199, 201, 213), 1.1f * scale);
        DrawRoundRect(g, f, rad, pen);
    }

    void DrawListFrame(Gdiplus::Graphics& g, const RECT& rc, float scale)
    {
        float pad = 3.0f * scale;
        Gdiplus::RectF f(
            rc.left - pad, rc.top - pad,
            (rc.right - rc.left) + pad * 2.0f, (rc.bottom - rc.top) + pad * 2.0f);
        float rad = 10.0f * scale;
        Gdiplus::SolidBrush fill(GC(255, 255, 255, 255));
        FillRoundRect(g, f, rad, fill);
        Gdiplus::Pen pen(GC(255, 206, 208, 220), 1.1f * scale);
        DrawRoundRect(g, f, rad, pen);
    }

    void DrawCard(Gdiplus::Graphics& g, const Gdiplus::RectF& r, float rad, int blur, bool shadow)
    {
        if (shadow)
        {
            DrawSoftShadow(g, r, rad, blur, 20);
        }
        Gdiplus::SolidBrush fill(GA(255, kSurface));
        FillRoundRect(g, r, rad, fill);
        Gdiplus::Pen pen(GC(255, 214, 215, 226), 1.0f);
        DrawRoundRect(g, r, rad, pen);
    }

    void UpdateRoundRegion(HWND h, AppleData* d, int radiusDip)
    {
        if (!h || radiusDip <= 0) return;
        RECT cr = {};
        ::GetClientRect(h, &cr);
        int w = cr.right - cr.left;
        int hh = cr.bottom - cr.top;
        if (w <= 0 || hh <= 0) return;
        int r = std::min(DP(h, radiusDip), std::min(w, hh) / 2);
        if (r < 1) r = 1;
        if (d && d->regionW == w && d->regionH == hh && d->regionR == r) return;
        HRGN rgn = ::CreateRoundRectRgn(0, 0, w + 1, hh + 1, r * 2, r * 2);
        if (rgn)
        {
            ::SetWindowRgn(h, rgn, TRUE);
            if (d)
            {
                d->regionW = w;
                d->regionH = hh;
                d->regionR = r;
            }
        }
    }

    void DrawDialogCard(Gdiplus::Graphics& g, const RECT& rc, float scale)
    {
        if (rc.right <= rc.left || rc.bottom <= rc.top) return;
        Gdiplus::RectF card(
            static_cast<float>(rc.left), static_cast<float>(rc.top),
            static_cast<float>(rc.right - rc.left), static_cast<float>(rc.bottom - rc.top));
        float rad = 14.0f * scale;
        int blur = std::max(2, static_cast<int>(8.0f * scale));
        DrawSoftShadow(g, card, rad, blur, 14);
        Gdiplus::SolidBrush fill(GC(255, 255, 255, 255));
        FillRoundRect(g, card, rad, fill);
        Gdiplus::Pen pen(GC(255, 222, 225, 235), 1.0f * scale);
        DrawRoundRect(g, card, rad, pen);
    }

    bool IsCompressGroupBox(HWND c)
    {
        if (!c || !ClassEquals(c, L"Button")) return false;
        LONG_PTR style = ::GetWindowLongPtrW(c, GWL_STYLE);
        return (static_cast<UINT>(style) & BS_TYPEMASK) == BS_GROUPBOX;
    }

    struct CompressCards
    {
        bool hasTop = false;
        bool hasAdv = false;
        RECT top = {};
        RECT adv = {};
    };

    CompressCards GetCompressCardRects(HWND h)
    {
        CompressCards out;
        if (!h) return out;
        RECT cr = {};
        ::GetClientRect(h, &cr);
        int W = cr.right - cr.left;
        int H = cr.bottom - cr.top;
        if (W <= 0 || H <= 0) return out;

        struct ChildBox
        {
            RECT rc;
            int id;
            bool group;
            bool pushButton;
        };
        std::vector<ChildBox> boxes;
        std::vector<RECT> groups;
        RECT folder = {};
        bool hasFolder = false;
        int firstGroupTop = INT_MAX;
        int lastGroupBottom = 0;
        int bottomButtonsTop = 0;
        for (HWND c = ::GetWindow(h, GW_CHILD); c; c = ::GetWindow(c, GW_HWNDNEXT))
        {
            if (::GetParent(c) != h || !::IsWindowVisible(c)) continue;
            RECT r = {};
            GetChildRectInParent(c, h, r);
            if (r.right <= r.left || r.bottom <= r.top) continue;
            std::wstring cls = GetClassNameStr(c);
            LONG_PTR style = ::GetWindowLongPtrW(c, GWL_STYLE);
            UINT type = static_cast<UINT>(style & BS_TYPEMASK);
            bool isButton = (cls == L"Button");
            bool isGroup = isButton && type == BS_GROUPBOX;
            int id = ::GetDlgCtrlID(c);
            if (id == 130)
            {
                folder = r;
                hasFolder = true;
                continue;
            }
            if (isGroup)
            {
                groups.push_back(r);
                firstGroupTop = std::min(firstGroupTop, static_cast<int>(r.top));
                lastGroupBottom = std::max(lastGroupBottom, static_cast<int>(r.bottom));
                continue;
            }
            if (isButton && (id == IDOK || id == IDCANCEL))
            {
                if (bottomButtonsTop == 0 || r.top < bottomButtonsTop) bottomButtonsTop = r.top;
                continue;
            }
            boxes.push_back({ r, id, false, isButton && (type == BS_PUSHBUTTON || type == BS_DEFPUSHBUTTON) });
        }

        RECT topB = {};
        RECT advB = {};
        bool topInit = false;
        bool advInit = false;
        for (const ChildBox& b : boxes)
        {
            POINT center = { (b.rc.left + b.rc.right) / 2, (b.rc.top + b.rc.bottom) / 2 };
            bool inGroup = false;
            for (const RECT& gr : groups)
            {
                if (::PtInRect(&gr, center)) { inGroup = true; break; }
            }
            if (inGroup) continue;
            bool isTop = (firstGroupTop != INT_MAX && center.y < firstGroupTop);
            bool isAdv = (lastGroupBottom > 0 && center.y > lastGroupBottom);
            if (!isTop && !isAdv) continue;
            RECT& bnd = isTop ? topB : advB;
            bool& init = isTop ? topInit : advInit;
            if (!init)
            {
                bnd = b.rc;
                init = true;
            }
            else
            {
                bnd.left = std::min(bnd.left, b.rc.left);
                bnd.top = std::min(bnd.top, b.rc.top);
                bnd.right = std::max(bnd.right, b.rc.right);
                bnd.bottom = std::max(bnd.bottom, b.rc.bottom);
            }
        }

        auto buildCard = [&](const RECT& bnd, RECT& card, int clampTop, int clampBottom)
        {
            int padX = DP(h, 7);
            int padY = DP(h, 5);
            int gap = DP(h, 2);
            card.left = std::max(DP(h, 4), static_cast<int>(bnd.left) - padX);
            card.right = std::min(W - DP(h, 4), static_cast<int>(bnd.right) + padX);
            card.top = std::max(clampTop, static_cast<int>(bnd.top) - padY);
            card.bottom = static_cast<int>(bnd.bottom) + padY;
            if (clampBottom > 0) card.bottom = std::min(static_cast<int>(card.bottom), clampBottom - gap);
            if (card.bottom <= card.top + DP(h, 6)) card.bottom = card.top + DP(h, 6);
            if (card.right <= card.left + DP(h, 20)) card.right = card.left + DP(h, 20);
        };

        if (topInit)
        {
            int start = 0;
            if (hasFolder) start = folder.bottom + DP(h, 1);
            int limit = (firstGroupTop != INT_MAX) ? firstGroupTop : 0;
            buildCard(topB, out.top, start, limit);
            out.hasTop = true;
        }
        if (advInit)
        {
            int start = (lastGroupBottom > 0) ? (lastGroupBottom + DP(h, 1)) : 0;
            buildCard(advB, out.adv, start, bottomButtonsTop);
            out.hasAdv = true;
        }
        return out;
    }

    COLORREF GetDialogChildBackground(HWND child)
    {
        HWND parent = ::GetParent(child);
        AppleData* pd = GetData(parent);
        if (!pd) return kSurface;
        if (pd->kind == AppleKind::DialogCompress)
        {
            RECT r = {};
            GetChildRectInParent(child, parent, r);
            POINT center = { (r.left + r.right) / 2, (r.top + r.bottom) / 2 };
            if (::GetDlgCtrlID(child) == 130) return kDialogBg;
            for (HWND s = ::GetWindow(parent, GW_CHILD); s; s = ::GetWindow(s, GW_HWNDNEXT))
            {
                if (!IsCompressGroupBox(s)) continue;
                RECT gr = {};
                GetChildRectInParent(s, parent, gr);
                if (::PtInRect(&gr, center)) return kWhite;
            }
            CompressCards cards = GetCompressCardRects(parent);
            if (cards.hasTop && ::PtInRect(&cards.top, center)) return kWhite;
            if (cards.hasAdv && ::PtInRect(&cards.adv, center)) return kWhite;
            return kDialogBg;
        }
        return kSurface;
    }

    // ---------------------------------------------------------------------
    // Icons (vector, drawn with GDI+)
    // ---------------------------------------------------------------------

    enum class TbIcon
    {
        Add = 0,
        Extract,
        Test,
        Copy,
        Move,
        Delete,
        Info,
        Settings,
    };

    void DrawTbIcon(Gdiplus::Graphics& g, TbIcon icon, Gdiplus::RectF r, Gdiplus::Color color, float scale)
    {
        using namespace Gdiplus;
        float x = r.X, y = r.Y, w = r.Width, h = r.Height;
        auto px = [&](float fx) { return x + w * fx; };
        auto py = [&](float fy) { return y + h * fy; };
        Pen pen(color, 1.7f * scale);
        pen.SetStartCap(LineCapRound);
        pen.SetEndCap(LineCapRound);
        pen.SetLineJoin(LineJoinRound);
        SolidBrush brush(color);

        switch (icon)
        {
        case TbIcon::Add:
            g.DrawLine(&pen, px(0.5f), py(0.18f), px(0.5f), py(0.82f));
            g.DrawLine(&pen, px(0.18f), py(0.5f), px(0.82f), py(0.5f));
            break;
        case TbIcon::Extract:
            g.DrawLine(&pen, px(0.5f), py(0.12f), px(0.5f), py(0.62f));
            g.DrawLine(&pen, px(0.28f), py(0.42f), px(0.5f), py(0.64f));
            g.DrawLine(&pen, px(0.72f), py(0.42f), px(0.5f), py(0.64f));
            g.DrawLine(&pen, px(0.16f), py(0.60f), px(0.16f), py(0.86f));
            g.DrawLine(&pen, px(0.16f), py(0.86f), px(0.84f), py(0.86f));
            g.DrawLine(&pen, px(0.84f), py(0.86f), px(0.84f), py(0.60f));
            break;
        case TbIcon::Test:
            g.DrawLine(&pen, px(0.15f), py(0.53f), px(0.40f), py(0.78f));
            g.DrawLine(&pen, px(0.40f), py(0.78f), px(0.86f), py(0.22f));
            break;
        case TbIcon::Copy:
        {
            float rr = 2.2f * scale;
            Pen p1(color, 1.5f * scale);
            DrawRoundRect(g, RectF(px(0.10f), py(0.10f), w * 0.52f, h * 0.52f), rr, p1);
            SolidBrush hole(GC(0, 0, 0, 0));
            RectF front(px(0.34f), py(0.34f), w * 0.54f, h * 0.54f);
            DrawRoundRect(g, front, rr, p1);
            g.DrawLine(&pen, px(0.34f), py(0.36f), px(0.62f), py(0.36f));
            g.DrawLine(&pen, px(0.36f), py(0.34f), px(0.36f), py(0.62f));
            break;
        }
        case TbIcon::Move:
            g.DrawLine(&pen, px(0.12f), py(0.50f), px(0.84f), py(0.50f));
            g.DrawLine(&pen, px(0.60f), py(0.26f), px(0.86f), py(0.50f));
            g.DrawLine(&pen, px(0.60f), py(0.74f), px(0.86f), py(0.50f));
            break;
        case TbIcon::Delete:
            g.DrawLine(&pen, px(0.16f), py(0.27f), px(0.84f), py(0.27f));
            g.DrawLine(&pen, px(0.38f), py(0.17f), px(0.62f), py(0.17f));
            g.DrawLine(&pen, px(0.25f), py(0.27f), px(0.30f), py(0.84f));
            g.DrawLine(&pen, px(0.30f), py(0.84f), px(0.70f), py(0.84f));
            g.DrawLine(&pen, px(0.70f), py(0.84f), px(0.75f), py(0.27f));
            g.DrawLine(&pen, px(0.42f), py(0.42f), px(0.42f), py(0.70f));
            g.DrawLine(&pen, px(0.58f), py(0.42f), px(0.58f), py(0.70f));
            break;
        case TbIcon::Info:
            g.DrawEllipse(&pen, px(0.12f), py(0.12f), w * 0.76f, h * 0.76f);
            g.FillEllipse(&brush, px(0.455f), py(0.29f), w * 0.09f, h * 0.09f);
            g.DrawLine(&pen, px(0.5f), py(0.46f), px(0.5f), py(0.69f));
            break;
        case TbIcon::Settings:
        {
            g.DrawEllipse(&pen, px(0.29f), py(0.29f), w * 0.42f, h * 0.42f);
            g.FillEllipse(&brush, px(0.44f), py(0.44f), w * 0.12f, h * 0.12f);
            for (int i = 0; i < 8; ++i)
            {
                double a = i * 3.14159265358979 / 4.0;
                float c = std::cos(static_cast<float>(a));
                float s = std::sin(static_cast<float>(a));
                g.DrawLine(&pen,
                    px(0.5f + 0.34f * c), py(0.5f + 0.34f * s),
                    px(0.5f + 0.46f * c), py(0.5f + 0.46f * s));
            }
            break;
        }
        default:
            break;
        }
    }

    // ---------------------------------------------------------------------
    // Toolbar items & painting
    // ---------------------------------------------------------------------

    struct TbDef
    {
        int cmd;
        TbIcon icon;
        const wchar_t* label;
        bool primary;
        int group;
    };

    const TbDef kTbDefs[] = {
        { 1070, TbIcon::Add, L"添加到压缩包", true, 0 },
        { 1071, TbIcon::Extract, L"解压", false, 0 },
        { 1072, TbIcon::Test, L"测试", false, 0 },
        { 546, TbIcon::Copy, L"复制到", false, 1 },
        { 547, TbIcon::Move, L"移动到", false, 1 },
        { 548, TbIcon::Delete, L"删除", false, 1 },
        { 551, TbIcon::Info, L"属性", false, 1 },
        { 900, TbIcon::Settings, L"", false, 2 },
    };

    int QueryOrigTbState(RootState* rs, int cmd)
    {
        if (!rs || !rs->origToolbar || !::IsWindow(rs->origToolbar)) return -1;
        return static_cast<int>(::SendMessageW(rs->origToolbar, TB_GETSTATE, static_cast<WPARAM>(cmd), 0));
    }

    void PaintMainToolbar(HWND h, HDC target, ToolbarRuntime* rt)
    {
        if (!rt || !rt->rs || !::IsWindow(rt->rs->root)) return;
        RootState* rs = rt->rs;
        RECT cr = {};
        ::GetClientRect(h, &cr);
        int w = cr.right - cr.left;
        int hh = cr.bottom - cr.top;
        if (w <= 0 || hh <= 0) return;

        GdiplusStartupOnce();
        Canvas cv(target, w, hh);

        // Frosted glass: sample the root ambient backdrop, then lay white glass on top.
        BlitAmbient(cv.dc, rs->root, h, w, hh);
        {
            Gdiplus::Graphics g(cv.dc);
            g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
            Gdiplus::SolidBrush glass(GC(178, 255, 255, 255));
            g.FillRectangle(&glass, 0, 0, w, hh);
            Gdiplus::LinearGradientBrush sheen(
                Gdiplus::PointF(0, 0), Gdiplus::PointF(0, static_cast<float>(hh)),
                GC(60, 255, 255, 255), GC(0, 255, 255, 255));
            g.FillRectangle(&sheen, 0, 0, w, hh);
            Gdiplus::Pen line(GC(110, 206, 208, 220), 1.0f);
            g.DrawLine(&line, 0.0f, static_cast<float>(hh) - 0.5f, static_cast<float>(w), static_cast<float>(hh) - 0.5f);
        }

        auto font = GetUiFont(h, 15, 600);
        float scale = static_cast<float>(DpiOf(h)) / 96.0f;
        int marginX = DP(h, 18);
        int gap = DP(h, 10);
        int groupGap = DP(h, 8);
        int btnH = std::min(hh - DP(h, 16), DP(h, 48));
        if (btnH < DP(h, 30)) btnH = hh - DP(h, 6);
        int btnY = (hh - btnH) / 2;
        const int iconSz = DP(h, 22);

        rt->hits.clear();
        rt->hits.reserve(static_cast<size_t>(sizeof(kTbDefs) / sizeof(kTbDefs[0])));

        // Right-aligned settings button.
        int gearW = btnH;
        RECT gearRc = { w - marginX - gearW, btnY, w - marginX, btnY + btnH };

        struct PendingTb { const TbDef* def; int defIndex; int pref; int textW; bool enabled; };
        std::vector<PendingTb> pending;
        pending.reserve(static_cast<size_t>(sizeof(kTbDefs) / sizeof(kTbDefs[0])));
        int totalPref = 0;
        int groupChanges = 0;
        int prevGroup = -1;
        const int tbDefCount = static_cast<int>(sizeof(kTbDefs) / sizeof(kTbDefs[0]));
        for (int di = 0; di < tbDefCount; ++di)
        {
            const TbDef& def = kTbDefs[di];
            if (def.group == 2) continue; // settings handled separately
            int state = QueryOrigTbState(rs, def.cmd);
            if (state < 0) continue; // not present in current toolbar
            if (state & TBSTATE_HIDDEN) continue;
            bool enabled = (state & TBSTATE_ENABLED) != 0;
            int tw = MeasureTextW(cv.dc, font, def.label);
            int pref = tw + iconSz + DP(h, 34) + DP(h, 8);
            if (def.primary) pref += DP(h, 4);
            if (prevGroup != -1 && def.group != prevGroup) ++groupChanges;
            prevGroup = def.group;
            pending.push_back({ &def, di, pref, tw, enabled });
            totalPref += pref;
        }

        int n = static_cast<int>(pending.size());
        totalPref += gap * (n > 1 ? n - 1 : 0) + groupGap * groupChanges;
        int avail = gearRc.left - gap - marginX;
        int extra = (n > 0 && avail > totalPref) ? (avail - totalPref) / n : 0;

        int x = marginX;
        prevGroup = -1;
        for (const PendingTb& p : pending)
        {
            if (prevGroup != -1 && p.def->group != prevGroup) x += groupGap;
            int bw = p.pref + extra;
            RECT rc = { x, btnY, x + bw, btnY + btnH };
            rt->hits.push_back({ rc, p.def->cmd, p.enabled, p.def->group, p.defIndex, p.textW });
            x += bw + gap;
            prevGroup = p.def->group;
        }

        // Draw separators between groups.
        int lastGroup = -1;
        int lastRight = marginX;
        for (size_t i = 0; i < rt->hits.size(); ++i)
        {
            const ToolbarHit& hit = rt->hits[i];
            if (lastGroup != -1 && hit.group != lastGroup)
            {
                int sx = lastRight + gap / 2;
                Gdiplus::Graphics g(cv.dc);
                Gdiplus::Pen sep(GC(70, 60, 60, 67), 1.0f);
                g.DrawLine(&sep, static_cast<float>(sx), static_cast<float>(btnY + btnH * 0.22f),
                    static_cast<float>(sx), static_cast<float>(btnY + btnH * 0.78f));
            }
            lastGroup = hit.group;
            lastRight = hit.rc.right;
        }

        // Draw buttons.
        for (const ToolbarHit& hit : rt->hits)
        {
            if (hit.defIndex < 0 || hit.defIndex >= tbDefCount) continue;
            const TbDef& def = kTbDefs[hit.defIndex];
            bool hover = (rt->hoverCmd == hit.cmd) && hit.enabled;
            bool pressed = (rt->pressedCmd == hit.cmd) && hit.enabled;
            Gdiplus::RectF r(
                static_cast<float>(hit.rc.left), static_cast<float>(hit.rc.top),
                static_cast<float>(hit.rc.right - hit.rc.left),
                static_cast<float>(hit.rc.bottom - hit.rc.top));
            float rad = static_cast<float>(btnH) * 0.44f;

            int labelW = hit.textW;
            int iconTextGap = def.label[0] ? DP(h, 10) : 0;
            float contentW = static_cast<float>(iconSz + iconTextGap + labelW);
            float contentX = r.X + (r.Width - contentW) / 2.0f;

            Gdiplus::Color iconColor = GA(255, kText);
            COLORREF textColor = kText;

            {
                Gdiplus::Graphics g(cv.dc);
                g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
                g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHighQuality);

                if (!hit.enabled)
                {
                    Gdiplus::SolidBrush b(GC(90, 255, 255, 255));
                    FillRoundRect(g, r, rad, b);
                    iconColor = GA(105, kText2);
                    textColor = kText3;
                }
                else if (def.primary)
                {
                    COLORREF c1 = pressed ? RGB(0, 92, 205) : (hover ? RGB(36, 146, 255) : RGB(18, 134, 255));
                    COLORREF c2 = pressed ? RGB(0, 78, 180) : (hover ? RGB(12, 124, 250) : RGB(0, 110, 238));
                    Gdiplus::LinearGradientBrush bg(
                        Gdiplus::PointF(0, r.Y), Gdiplus::PointF(0, r.Y + r.Height),
                        GA(255, c1), GA(255, c2));
                    // soft accent shadow drawn inside/under pill
                    Gdiplus::SolidBrush shadow(GC(36, 0, 100, 220));
                    Gdiplus::RectF sr(r.X, r.Y + 1.5f * scale, r.Width, r.Height);
                    FillRoundRect(g, sr, rad, shadow);
                    FillRoundRect(g, r, rad, bg);
                    Gdiplus::Pen hi(GC(70, 255, 255, 255), 1.0f);
                    DrawRoundRect(g, Gdiplus::RectF(r.X + 0.6f, r.Y + 0.6f, r.Width - 1.2f, r.Height - 1.2f), rad - 0.6f, hi);
                    iconColor = GC(255, 255, 255, 255);
                    textColor = RGB(255, 255, 255);
                }
                else
                {
                    COLORREF fillC = hover ? (pressed ? RGB(226, 236, 250) : RGB(244, 248, 255)) : RGB(255, 255, 255);
                    Gdiplus::SolidBrush b(GA(hover ? 245 : 205, fillC));
                    FillRoundRect(g, r, rad, b);
                    Gdiplus::Pen border(
                        hover ? GC(255, 120, 170, 245) : GC(150, 205, 207, 220), 1.0f);
                    DrawRoundRect(g, Gdiplus::RectF(r.X + 0.5f, r.Y + 0.5f, r.Width - 1.0f, r.Height - 1.0f), rad, border);
                    iconColor = def.cmd == 1071 ? GA(255, kAccent) : GA(255, kText);
                    textColor = kText;
                }

                Gdiplus::RectF ir(contentX, r.Y + (r.Height - iconSz) / 2.0f,
                    static_cast<float>(iconSz), static_cast<float>(iconSz));
                DrawTbIcon(g, def.icon, ir, iconColor, scale);
                g.Flush();
            }

            // Label text (centered with icon like a large toolbar control).
            if (def.label[0] != 0)
            {
                RECT tr = hit.rc;
                tr.left = static_cast<LONG>(contentX) + iconSz + iconTextGap;
                tr.right = hit.rc.right - DP(h, 6);
                DrawTextGdi(cv.dc, font, def.label, tr, textColor,
                    DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
            }
        }

        // Settings gear (right side).
        {
            int state = 0; // always enabled
            (void)state;
            bool hover = (rt->hoverCmd == 900);
            bool pressed = (rt->pressedCmd == 900);
            rt->hits.push_back({ gearRc, 900, true, 2, -1, 0 });
            Gdiplus::RectF r(
                static_cast<float>(gearRc.left), static_cast<float>(gearRc.top),
                static_cast<float>(gearRc.right - gearRc.left),
                static_cast<float>(gearRc.bottom - gearRc.top));
            float rad = static_cast<float>(btnH) * 0.48f;
            {
                Gdiplus::Graphics g(cv.dc);
                g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
                g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHighQuality);
                COLORREF fillC = hover ? (pressed ? RGB(226, 236, 250) : RGB(244, 248, 255)) : RGB(255, 255, 255);
                Gdiplus::SolidBrush b(GA(hover ? 245 : 205, fillC));
                FillRoundRect(g, r, rad, b);
                Gdiplus::Pen border(hover ? GC(255, 120, 170, 245) : GC(150, 205, 207, 220), 1.0f);
                DrawRoundRect(g, Gdiplus::RectF(r.X + 0.5f, r.Y + 0.5f, r.Width - 1.0f, r.Height - 1.0f), rad, border);
                float isz = iconSz * 1.05f;
                Gdiplus::RectF ir(r.X + (r.Width - isz) / 2.0f, r.Y + (r.Height - isz) / 2.0f, isz, isz);
                DrawTbIcon(g, TbIcon::Settings, ir, GA(255, kText), scale);
                g.Flush();
            }
        }

        cv.Blit(target);
    }

    int HitToolbar(ToolbarRuntime* rt, int x, int y)
    {
        if (!rt) return 0;
        POINT pt = { x, y };
        for (const ToolbarHit& h : rt->hits)
        {
            if (::PtInRect(&h.rc, pt)) return h.cmd;
        }
        return 0;
    }

    void PaintStatusBar(HWND h, HDC target, RootState* rs)
    {
        if (!rs || !::IsWindow(rs->root)) return;
        RECT cr = {};
        ::GetClientRect(h, &cr);
        int w = cr.right - cr.left;
        int hh = cr.bottom - cr.top;
        if (w <= 0 || hh <= 0) return;

        GdiplusStartupOnce();
        Canvas cv(target, w, hh);
        BlitAmbient(cv.dc, rs->root, h, w, hh);
        {
            Gdiplus::Graphics g(cv.dc);
            g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
            Gdiplus::SolidBrush glass(GC(170, 255, 255, 255));
            g.FillRectangle(&glass, 0, 0, w, hh);
            Gdiplus::Pen line(GC(100, 206, 208, 220), 1.0f);
            g.DrawLine(&line, 0.0f, 0.5f, static_cast<float>(w), 0.5f);
        }

        // Left: small accent dot + native status text.
        int dot = DP(h, 8);
        int left = DP(h, 16);
        {
            Gdiplus::Graphics g(cv.dc);
            g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
            Gdiplus::SolidBrush dotBrush(GA(255, kAccent));
            g.FillEllipse(&dotBrush, static_cast<float>(left), static_cast<float>((hh - dot) / 2), static_cast<float>(dot), static_cast<float>(dot));
        }
        std::wstring text = rs->statusText.empty() ? std::wstring(L"就绪") : rs->statusText;
        auto font = GetUiFont(h, 13, 400);
        RECT tr = { left + dot + DP(h, 10), 0, w - DP(h, 150), hh };
        DrawTextGdi(cv.dc, font, text, tr, kText2,
            DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);

        // Right: subtle brand tag.
        auto fontR = GetUiFont(h, 13, 600);
        std::wstring brand = L"FelixZip";
        RECT br = { w - DP(h, 120), 0, w - DP(h, 14), hh };
        DrawTextGdi(cv.dc, fontR, brand, br, kText3,
            DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);

        cv.Blit(target);
    }

    // ---------------------------------------------------------------------
    // Dialog painting
    // ---------------------------------------------------------------------

    bool IsPageDialogChild(HWND h, HWND parent)
    {
        if (!h || !parent) return false;
        if (!ClassEquals(h, L"#32770")) return false;
        return ::GetWindow(h, GW_OWNER) == parent || ::GetParent(h) == parent;
    }

    void PaintSheetDialog(HWND h, HDC target)
    {
        RECT cr = {};
        ::GetClientRect(h, &cr);
        int w = cr.right - cr.left;
        int hh = cr.bottom - cr.top;
        if (w <= 0 || hh <= 0) return;

        GdiplusStartupOnce();
        Canvas cv(target, w, hh);
        {
            Gdiplus::Graphics g(cv.dc);
            g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
            g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHighQuality);
            Gdiplus::LinearGradientBrush bg(
                Gdiplus::PointF(0, 0), Gdiplus::PointF(0, static_cast<float>(hh)),
                GC(255, 244, 245, 249), GC(255, 235, 238, 244));
            g.FillRectangle(&bg, 0, 0, w, hh);

            Gdiplus::RectF card(12.0f, 54.0f, w - 24.0f, hh - 64.0f);
            bool found = false;
            for (HWND c = ::GetWindow(h, GW_CHILD); c; c = ::GetWindow(c, GW_HWNDNEXT))
            {
                if (!IsPageDialogChild(c, h)) continue;
                RECT r = {};
                GetChildRectInParent(c, h, r);
                if (r.right - r.left > 100 && r.bottom - r.top > 100)
                {
                    card = Gdiplus::RectF(
                        static_cast<float>(r.left) - 8.0f,
                        static_cast<float>(r.top) - 12.0f,
                        static_cast<float>(r.right - r.left) + 16.0f,
                        static_cast<float>(r.bottom - r.top) + 20.0f);
                    found = true;
                    break;
                }
            }
            if (!found)
            {
                card = Gdiplus::RectF(12.0f, 54.0f, w - 24.0f, hh - 64.0f);
            }
            DrawCard(g, card, 16.0f, 14, true);
            g.Flush();
        }
        cv.Blit(target);
    }

    void PaintPageDialog(HWND h, HDC target)
    {
        RECT cr = {};
        ::GetClientRect(h, &cr);
        int w = cr.right - cr.left;
        int hh = cr.bottom - cr.top;
        if (w <= 0 || hh <= 0) return;

        GdiplusStartupOnce();
        Canvas cv(target, w, hh);
        FillCanvasRect(cv, kSurface);

        {
            Gdiplus::Graphics g(cv.dc);
            g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
            g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHighQuality);
            float scale = static_cast<float>(DpiOf(h)) / 96.0f;

            for (HWND c = ::GetWindow(h, GW_CHILD); c; c = ::GetWindow(c, GW_HWNDNEXT))
            {
                if (::GetParent(c) != h) continue;
                if (ClassEquals(c, L"Edit") || ClassEquals(c, L"ComboBox"))
                {
                    RECT r = {};
                    GetChildRectInParent(c, h, r);
                    DrawInputFrame(g, r, scale);
                }
                else if (ClassEquals(c, L"SysListView32"))
                {
                    RECT r = {};
                    GetChildRectInParent(c, h, r);
                    DrawListFrame(g, r, scale);
                }
            }
            g.Flush();
        }
        cv.Blit(target);
    }

    void PaintCompressDialog(HWND h, HDC target)
    {
        RECT cr = {};
        ::GetClientRect(h, &cr);
        int w = cr.right - cr.left;
        int hh = cr.bottom - cr.top;
        if (w <= 0 || hh <= 0) return;

        GdiplusStartupOnce();
        Canvas cv(target, w, hh);
        FillCanvasRect(cv, kDialogBg);
        {
            Gdiplus::Graphics g(cv.dc);
            g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
            g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHighQuality);
            float scale = static_cast<float>(DpiOf(h)) / 96.0f;

            // Cards are derived from the actual control bounds so every label
            // and field sits inside its card with no mismatched pasted patches.
            CompressCards cards = GetCompressCardRects(h);
            if (cards.hasTop) DrawDialogCard(g, cards.top, scale);
            if (cards.hasAdv) DrawDialogCard(g, cards.adv, scale);

            // Rounded input frames for all direct Edit and ComboBox children.
            // Group-box children are drawn by the group box painter instead.
            for (HWND c = ::GetWindow(h, GW_CHILD); c; c = ::GetWindow(c, GW_HWNDNEXT))
            {
                if (::GetParent(c) != h) continue;
                if (ClassEquals(c, L"Edit") || ClassEquals(c, L"ComboBox"))
                {
                    RECT r = {};
                    GetChildRectInParent(c, h, r);
                    DrawInputFrame(g, r, scale);
                }
            }
            g.Flush();
        }
        cv.Blit(target);
    }

    LRESULT HandleListCustomDraw(LPARAM lParam, bool& handled)
    {
        handled = false;
        NMHDR* hdr = reinterpret_cast<NMHDR*>(lParam);
        if (!hdr || hdr->code != NM_CUSTOMDRAW) return 0;
        // Only ListView notifications use NMLVCUSTOMDRAW. Other controls
        // (for example the trackbar slider in Settings) also send
        // NM_CUSTOMDRAW with a shorter NMCUSTOMDRAW payload; casting and
        // writing clrTextBk there would corrupt the stack.
        if (!ClassEquals(hdr->hwndFrom, L"SysListView32")) return 0;
        NMLVCUSTOMDRAW* cd = reinterpret_cast<NMLVCUSTOMDRAW*>(lParam);
        if (cd->nmcd.dwDrawStage == CDDS_PREPAINT)
        {
            handled = true;
            return CDRF_NOTIFYITEMDRAW;
        }
        if (cd->nmcd.dwDrawStage == CDDS_ITEMPREPAINT)
        {
            handled = true;
            // The custom frosted backdrop replaces the native focus rectangle.
            cd->nmcd.uItemState &= ~CDIS_FOCUS;
            bool selected = (cd->nmcd.uItemState & CDIS_SELECTED) != 0;
            if (selected)
            {
                cd->clrText = kText;
                cd->clrTextBk = RGB(0, 122, 255);
            }
            else
            {
                cd->clrText = kText;
            }
            return CDRF_NEWFONT;
        }
        return 0;
    }

    LRESULT HandleListOwnCustomDraw(HWND listView, LPARAM lParam, bool& handled)
    {
        handled = false;
        NMHDR* hdr = reinterpret_cast<NMHDR*>(lParam);
        if (!hdr || hdr->code != NM_CUSTOMDRAW || hdr->hwndFrom != listView) return 0;
        NMLVCUSTOMDRAW* cd = reinterpret_cast<NMLVCUSTOMDRAW*>(lParam);
        if (cd->nmcd.dwDrawStage == CDDS_PREPAINT)
        {
            // Keep the cached backdrop bitmap aligned with the current
            // wallpaper/opacity/size (cheap when unchanged). The native list
            // view paints this bitmap itself, so rows stay intact while
            // scrolling and no parent-panel WM_PRINTCLIENT is involved.
            SyncListBackdropImage(listView);
            handled = true;
            return CDRF_NOTIFYITEMDRAW;
        }
        if (cd->nmcd.dwDrawStage == CDDS_ITEMPREPAINT)
        {
            handled = true;
            cd->nmcd.uItemState &= ~CDIS_FOCUS;
            bool selected = (cd->nmcd.uItemState & CDIS_SELECTED) != 0;
            if (selected)
            {
                cd->clrText = kText;
                cd->clrTextBk = RGB(0, 122, 255);
            }
            else
            {
                cd->clrText = kText;
                cd->clrTextBk = CLR_NONE;
            }
            if (cd->nmcd.hdc)
            {
                ::SelectObject(cd->nmcd.hdc, GetUiFont(listView, 14, 400));
            }
            return CDRF_NEWFONT;
        }
        return 0;
    }

    LRESULT HandleListViewOwnNotify(HWND listView, LPARAM lParam, bool& handled)
    {
        handled = false;
        NMHDR* hdr = reinterpret_cast<NMHDR*>(lParam);
        if (!hdr || hdr->code != NM_CUSTOMDRAW) return 0;
        HWND header = reinterpret_cast<HWND>(::SendMessageW(listView, LVM_GETHEADER, 0, 0));
        if (!header || hdr->hwndFrom != header)
        {
            handled = false;
            return 0;
        }
        NMCUSTOMDRAW* cd = reinterpret_cast<NMCUSTOMDRAW*>(lParam);
        if (cd->dwDrawStage == CDDS_PREPAINT)
        {
            if (cd->hdc)
            {
                RECT hr = {};
                ::GetClientRect(header, &hr);
                static HBRUSH hb = ::CreateSolidBrush(RGB(243, 244, 248));
                if (hb) ::FillRect(cd->hdc, &hr, hb);
            }
            handled = true;
            return CDRF_NOTIFYITEMDRAW;
        }
        if (cd->dwDrawStage == CDDS_ITEMPREPAINT)
        {
            handled = true;
            if (cd->hdc)
            {
                ::SetTextColor(cd->hdc, RGB(110, 110, 115));
                ::SetBkColor(cd->hdc, RGB(246, 246, 249));
                ::SelectObject(cd->hdc, GetUiFont(listView, 13, 600));
            }
            return CDRF_NEWFONT;
        }
        return 0;
    }

    // ---- GroupBox --------------------------------------------------------

    void PaintGroupBox(HWND h, HDC target)
    {
        RECT cr = {};
        ::GetClientRect(h, &cr);
        int w = cr.right - cr.left;
        int hh = cr.bottom - cr.top;
        if (w <= 0 || hh <= 0) return;

        GdiplusStartupOnce();
        Canvas cv(target, w, hh);
        {
            Gdiplus::Graphics g(cv.dc);
            g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
            g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHighQuality);
            float scale = static_cast<float>(DpiOf(h)) / 96.0f;
            float rad = 11.0f * scale;
            Gdiplus::RectF card(0.5f, 0.5f, w - 1.0f, hh - 1.0f);
            Gdiplus::SolidBrush fill(GC(255, 255, 255, 255));
            FillRoundRect(g, card, rad, fill);
            Gdiplus::Pen border(GC(255, 222, 225, 235), 1.0f * scale);
            DrawRoundRect(g, card, rad, border);

            // Small accent marker for a clean Apple-style section caption.
            if (!GetTextOf(h).empty())
            {
                Gdiplus::SolidBrush accent(GC(255, 0, 122, 255));
                Gdiplus::RectF mark(
                    DP(h, 13) * 1.0f, DP(h, 9) * 1.0f,
                    std::max(2.0f, 3.0f * scale), std::max(8.0f, 9.0f * scale));
                FillRoundRect(g, mark, 1.5f * scale, accent);
            }

            // Draw rounded frames behind sibling Edit / ComboBox controls that
            // live inside this group, so inputs and drop-downs share one style.
            HWND parent = ::GetParent(h);
            if (parent)
            {
                for (HWND c = ::GetWindow(parent, GW_CHILD); c; c = ::GetWindow(c, GW_HWNDNEXT))
                {
                    if (!ClassEquals(c, L"Edit") && !ClassEquals(c, L"ComboBox")) continue;
                    RECT r = {};
                    GetChildRectInParent(c, parent, r);
                    POINT center = { (r.left + r.right) / 2, (r.top + r.bottom) / 2 };
                    RECT my = {};
                    GetChildRectInParent(h, parent, my);
                    if (center.x >= my.left && center.x <= my.right &&
                        center.y >= my.top && center.y <= my.bottom)
                    {
                        ::OffsetRect(&r, -my.left, -my.top);
                        DrawInputFrame(g, r, scale);
                    }
                }
            }
            g.Flush();
        }

        // Caption.
        std::wstring text = GetTextOf(h);
        if (!text.empty())
        {
            HFONT font = GetUiFont(h, 12, 600);
            RECT tr = { DP(h, 21), DP(h, 5), w - DP(h, 10), DP(h, 23) };
            DrawTextGdi(cv.dc, font, text, tr, kText2,
                DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
        }
        cv.Blit(target);
    }

    // ---- Static ----------------------------------------------------------

    void PaintStatic(HWND h, HDC target, AppleData* d)
    {
        RECT cr = {};
        ::GetClientRect(h, &cr);
        int w = cr.right - cr.left;
        int hh = cr.bottom - cr.top;
        if (w <= 0 || hh <= 0) return;

        Canvas cv(target, w, hh);
        FillCanvasRect(cv, GetDialogChildBackground(h));

        std::wstring text = GetTextOf(h);
        // Clean Apple-style caption: drop accelerator hints such as "(M)：".
        {
            size_t n = text.size();
            while (n > 0 && (text[n - 1] == L' ' || text[n - 1] == L'\t')) --n;
            if (n > 0 && (text[n - 1] == L'：' || text[n - 1] == L':'))
            {
                size_t rp = text.rfind(L')', n - 2);
                size_t lp = (rp != std::wstring::npos && rp + 1 < n) ? text.rfind(L'(', rp) : std::wstring::npos;
                if (lp != std::wstring::npos && rp - lp <= 4)
                {
                    text.erase(lp, rp - lp + 1);
                }
                if (text == L"固实数据大小：") text = L"固实数据：";
            }
        }
        HFONT font = (d && d->font) ? d->font : GetUiFont(h, 12, 400);
        LONG_PTR style = ::GetWindowLongPtrW(h, GWL_STYLE);
        UINT fmt = DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS;
        if ((style & SS_CENTER) == SS_CENTER) fmt |= DT_CENTER;
        else if (style & SS_RIGHT) fmt |= DT_RIGHT;
        else fmt |= DT_LEFT;
        if (style & SS_NOPREFIX) fmt |= DT_NOPREFIX;

        COLORREF color = kText2;
        int id = ::GetDlgCtrlID(h);
        if (id == 130 || id == 2511 || text.size() > 28)
        {
            color = kText;
            if (text.size() > 28)
            {
                fmt &= ~DT_END_ELLIPSIS;
                fmt |= DT_END_ELLIPSIS;
            }
        }
        if (!::IsWindowEnabled(h)) color = kText3;

        // A bit of left visual breathing room for label columns.
        RECT tr = { 0, 0, w, hh };
        DrawTextGdi(cv.dc, font, text, tr, color, fmt);
        cv.Blit(target);
    }

    void UpdateButtonRegion(HWND h, AppleData* d)
    {
        if (!h || !d) return;
        RECT cr = {};
        ::GetClientRect(h, &cr);
        int w = cr.right - cr.left;
        int hh = cr.bottom - cr.top;
        if (w <= 0 || hh <= 0) return;
        int r = DP(h, 8);
        if (d->kind == AppleKind::ButtonPush)
        {
            // Full pill shape, matching the large pill buttons in the toolbar.
            r = std::min(hh / 2, DP(h, 16));
            if (r < 4) r = 4;
        }
        else if (d->kind == AppleKind::ButtonGroup)
        {
            r = DP(h, 11);
            if (r < 5) r = 5;
        }
        else
        {
            r = DP(h, 12);
        }
        if (d->regionW == w && d->regionH == hh && d->regionR == r) return;
        HRGN rgn = ::CreateRoundRectRgn(0, 0, w + 1, hh + 1, r * 2, r * 2);
        if (rgn)
        {
            ::SetWindowRgn(h, rgn, TRUE);
            d->regionW = w;
            d->regionH = hh;
            d->regionR = r;
        }
    }

    // ---- Push / checkbox / radio buttons --------------------------------

    void PaintPushButton(HWND h, HDC target, AppleData* d)
    {
        RECT cr = {};
        ::GetClientRect(h, &cr);
        int w = cr.right - cr.left;
        int hh = cr.bottom - cr.top;
        if (w <= 0 || hh <= 0) return;

        UpdateButtonRegion(h, d);
        GdiplusStartupOnce();
        Canvas cv(target, w, hh);

        LONG_PTR style = ::GetWindowLongPtrW(h, GWL_STYLE);
        UINT type = static_cast<UINT>(style & BS_TYPEMASK);
        bool primary = d->forcePrimary || type == BS_DEFPUSHBUTTON || ::GetDlgCtrlID(h) == IDOK;
        bool disabled = !::IsWindowEnabled(h);
        bool hover = d->hover != 0;
        UINT state = static_cast<UINT>(::SendMessageW(h, BM_GETSTATE, 0, 0));
        bool pressed = (state & BST_PUSHED) != 0;
        bool focused = (::GetFocus() == h);

        {
            Gdiplus::Graphics g(cv.dc);
            g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
            g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHighQuality);
            Gdiplus::RectF r(0.0f, 0.0f, static_cast<float>(w), static_cast<float>(hh));
            float rad = static_cast<float>(std::min(hh / 2, DP(h, 16)));
            if (rad < 4.0f) rad = 4.0f;

            if (disabled)
            {
                Gdiplus::SolidBrush b(GC(255, 236, 237, 242));
                FillRoundRect(g, r, rad, b);
                Gdiplus::Pen pen(GC(255, 223, 224, 230), 1.0f);
                DrawRoundRect(g, Gdiplus::RectF(0.5f, 0.5f, r.Width - 1.0f, r.Height - 1.0f), rad - 0.5f, pen);
            }
            else if (primary)
            {
                COLORREF c1 = pressed ? RGB(0, 96, 210) : (hover ? RGB(44, 152, 255) : RGB(16, 138, 255));
                COLORREF c2 = pressed ? RGB(0, 78, 180) : (hover ? RGB(0, 116, 240) : RGB(0, 108, 236));
                Gdiplus::LinearGradientBrush bg(
                    Gdiplus::PointF(0, 0), Gdiplus::PointF(0, static_cast<float>(hh)),
                    GA(255, c1), GA(255, c2));
                FillRoundRect(g, r, rad, bg);
                Gdiplus::Pen hi(GC(72, 255, 255, 255), 1.0f);
                DrawRoundRect(g, Gdiplus::RectF(0.6f, 0.6f, r.Width - 1.2f, r.Height - 1.2f), rad - 0.6f, hi);
                Gdiplus::Pen bd(GC(255, 0, 92, 200), 1.0f);
                DrawRoundRect(g, Gdiplus::RectF(0.5f, 0.5f, r.Width - 1.0f, r.Height - 1.0f), rad - 0.5f, bd);
                Gdiplus::Pen shade(pressed ? GC(120, 0, 54, 140) : GC(80, 0, 74, 170), 1.0f);
                g.DrawLine(&shade, rad, static_cast<float>(hh) - 1.0f, static_cast<float>(w) - rad, static_cast<float>(hh) - 1.0f);
            }
            else
            {
                COLORREF cTop = pressed ? RGB(229, 237, 249) : (hover ? RGB(245, 249, 255) : RGB(255, 255, 255));
                COLORREF cBot = pressed ? RGB(220, 230, 246) : (hover ? RGB(238, 245, 255) : RGB(247, 248, 252));
                Gdiplus::LinearGradientBrush bg(
                    Gdiplus::PointF(0, 0), Gdiplus::PointF(0, static_cast<float>(hh)),
                    GA(255, cTop), GA(255, cBot));
                FillRoundRect(g, r, rad, bg);
                Gdiplus::Pen pen(hover ? GC(255, 128, 170, 240) : GC(255, 201, 204, 216), 1.0f);
                DrawRoundRect(g, Gdiplus::RectF(0.5f, 0.5f, r.Width - 1.0f, r.Height - 1.0f), rad - 0.5f, pen);
                Gdiplus::Pen hi(GC(180, 255, 255, 255), 1.0f);
                g.DrawLine(&hi, rad, 1.2f, static_cast<float>(w) - rad, 1.2f);
            }

            if (focused && !disabled)
            {
                Gdiplus::Pen ring(primary ? GC(140, 255, 255, 255) : GC(140, 0, 122, 255), 1.5f);
                DrawRoundRect(g, Gdiplus::RectF(2.0f, 2.0f, r.Width - 4.0f, r.Height - 4.0f), std::max(1.0f, rad - 2.0f), ring);
            }
            g.Flush();
        }

        // Text: shrink font if needed to fit.
        std::wstring text = GetTextOf(h);
        int px = (hh >= DP(h, 27)) ? 13 : 12;
        HFONT font = nullptr;
        int maxTextW = w - DP(h, 10);
        for (; px >= 10; --px)
        {
            font = GetUiFont(h, px, 600);
            if (MeasureTextW(cv.dc, font, text) <= maxTextW) break;
        }
        if (!font) font = GetUiFont(h, 12, 600);
        COLORREF tc = disabled ? RGB(166, 167, 173) : (primary ? RGB(255, 255, 255) : kText);
        RECT tr = { DP(h, 8), 0, w - DP(h, 8), hh };
        if (primary && !disabled)
        {
            RECT sh = tr;
            ::OffsetRect(&sh, 0, std::max(1, DP(h, 1)));
            DrawTextGdi(cv.dc, font, text, sh, RGB(0, 74, 168),
                DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        }
        DrawTextGdi(cv.dc, font, text, tr, tc,
            DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        cv.Blit(target);
    }

    void PaintCheckOrRadio(HWND h, HDC target, AppleData* d, bool radio)
    {
        RECT cr = {};
        ::GetClientRect(h, &cr);
        int w = cr.right - cr.left;
        int hh = cr.bottom - cr.top;
        if (w <= 0 || hh <= 0) return;

        GdiplusStartupOnce();
        Canvas cv(target, w, hh);
        FillCanvasRect(cv, GetDialogChildBackground(h));
        float scale = static_cast<float>(DpiOf(h)) / 96.0f;

        bool disabled = !::IsWindowEnabled(h);
        bool hover = d && d->hover != 0;
        bool focused = (::GetFocus() == h);
        UINT check = static_cast<UINT>(::SendMessageW(h, BM_GETCHECK, 0, 0));
        bool checked = (check == BST_CHECKED);

        int box = std::min(DP(h, 15), hh - 1);
        if (box < 10) box = 10;
        int bx = 1;
        int by = (hh - box) / 2;
        Gdiplus::RectF br(static_cast<float>(bx), static_cast<float>(by), static_cast<float>(box), static_cast<float>(box));

        {
            Gdiplus::Graphics g(cv.dc);
            g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
            g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHighQuality);

            if (focused)
            {
                Gdiplus::Pen ring(GC(120, 0, 122, 255), 1.5f * scale);
                if (radio)
                {
                    g.DrawEllipse(&ring, br.X - 2.0f * scale, br.Y - 2.0f * scale, br.Width + 4.0f * scale, br.Height + 4.0f * scale);
                }
                else
                {
                    DrawRoundRect(g, Gdiplus::RectF(br.X - 2.0f * scale, br.Y - 2.0f * scale, br.Width + 4.0f * scale, br.Height + 4.0f * scale), 6.0f * scale, ring);
                }
            }

            if (radio)
            {
                Gdiplus::RectF cr2 = br;
                if (checked)
                {
                    COLORREF c1 = disabled ? RGB(199, 199, 204) : (hover ? RGB(44, 152, 255) : RGB(18, 136, 255));
                    COLORREF c2 = disabled ? RGB(180, 180, 186) : (hover ? RGB(10, 124, 248) : RGB(0, 110, 238));
                    Gdiplus::LinearGradientBrush bg(
                        Gdiplus::PointF(cr2.X, cr2.Y), Gdiplus::PointF(cr2.X, cr2.Y + cr2.Height),
                        GA(255, c1), GA(255, c2));
                    if (disabled) { Gdiplus::SolidBrush sb(GA(255, c2)); g.FillEllipse(&sb, cr2); }
                    else g.FillEllipse(&bg, cr2);
                    Gdiplus::SolidBrush dot(GC(255, 255, 255, 255));
                    float dd = cr2.Width * 0.38f;
                    g.FillEllipse(&dot, cr2.X + (cr2.Width - dd) / 2.0f, cr2.Y + (cr2.Height - dd) / 2.0f, dd, dd);
                }
                else
                {
                    Gdiplus::SolidBrush fill(GC(255, 255, 255, 255));
                    g.FillEllipse(&fill, cr2);
                    Gdiplus::Pen pen(disabled ? GC(255, 216, 217, 223) : (hover ? GA(255, kAccent) : GC(255, 192, 194, 204)), 1.2f * scale);
                    g.DrawEllipse(&pen, cr2.X + 0.6f, cr2.Y + 0.6f, cr2.Width - 1.2f, cr2.Height - 1.2f);
                }
            }
            else
            {
                float rad = 4.2f * scale;
                if (checked)
                {
                    COLORREF c1 = disabled ? RGB(199, 199, 204) : (hover ? RGB(44, 152, 255) : RGB(18, 136, 255));
                    COLORREF c2 = disabled ? RGB(180, 180, 186) : (hover ? RGB(10, 124, 248) : RGB(0, 110, 238));
                    Gdiplus::LinearGradientBrush bg(
                        Gdiplus::PointF(br.X, br.Y), Gdiplus::PointF(br.X, br.Y + br.Height),
                        GA(255, c1), GA(255, c2));
                    if (disabled)
                    {
                        Gdiplus::SolidBrush sb(GA(255, c2));
                        FillRoundRect(g, br, rad, sb);
                    }
                    else
                    {
                        FillRoundRect(g, br, rad, bg);
                    }
                    Gdiplus::Pen tick(GC(255, 255, 255, 255), 2.0f * scale);
                    tick.SetStartCap(Gdiplus::LineCapRound);
                    tick.SetEndCap(Gdiplus::LineCapRound);
                    tick.SetLineJoin(Gdiplus::LineJoinRound);
                    float x0 = br.X + br.Width * 0.24f;
                    float y0 = br.Y + br.Height * 0.52f;
                    float x1 = br.X + br.Width * 0.43f;
                    float y1 = br.Y + br.Height * 0.71f;
                    float x2 = br.X + br.Width * 0.77f;
                    float y2 = br.Y + br.Height * 0.31f;
                    g.DrawLine(&tick, x0, y0, x1, y1);
                    g.DrawLine(&tick, x1, y1, x2, y2);
                }
                else
                {
                    Gdiplus::SolidBrush fill(GC(255, 255, 255, 255));
                    FillRoundRect(g, br, rad, fill);
                    Gdiplus::Pen pen(disabled ? GC(255, 216, 217, 223) : (hover ? GA(255, kAccent) : GC(255, 192, 194, 204)), 1.2f * scale);
                    DrawRoundRect(g, Gdiplus::RectF(br.X + 0.6f, br.Y + 0.6f, br.Width - 1.2f, br.Height - 1.2f), rad - 0.6f, pen);
                }
            }
            g.Flush();
        }

        std::wstring text = GetTextOf(h);
        HFONT font = (d && d->font) ? d->font : GetUiFont(h, 12, 400);
        RECT tr = { bx + box + DP(h, 8), 0, w, hh };
        COLORREF tc = disabled ? kText3 : kText;
        DrawTextGdi(cv.dc, font, text, tr, tc,
            DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        cv.Blit(target);
    }

    // ---- Tab control as Apple segmented control -------------------------

    void UpdateTabRegion(HWND h, AppleData* d)
    {
        RECT cr = {};
        ::GetClientRect(h, &cr);
        int w = cr.right - cr.left;
        if (w <= 0) return;
        int hgt = DP(h, 26);
        if (d && d->regionW == w && d->regionH == hgt) return;
        HRGN rgn = ::CreateRoundRectRgn(0, 0, w + 1, hgt + 1, DP(h, 18), DP(h, 18));
        if (rgn)
        {
            ::SetWindowRgn(h, rgn, TRUE);
            if (d) { d->regionW = w; d->regionH = hgt; }
        }
    }

    void GetTabLabel(HWND h, int index, std::wstring& out)
    {
        wchar_t buf[128] = {};
        TCITEMW ti = {};
        ti.mask = TCIF_TEXT;
        ti.pszText = buf;
        ti.cchTextMax = 127;
        if (::SendMessageW(h, TCM_GETITEMW, static_cast<WPARAM>(index), reinterpret_cast<LPARAM>(&ti)))
        {
            out.assign(buf);
        }
        else
        {
            out.clear();
        }
    }

    void PaintTab(HWND h, HDC target, AppleData* d)
    {
        RECT cr = {};
        ::GetClientRect(h, &cr);
        int w = cr.right - cr.left;
        int hh = cr.bottom - cr.top;
        int trackH = std::min(hh, DP(h, 26));
        if (w <= 0 || trackH <= 0) return;

        UpdateTabRegion(h, d);
        GdiplusStartupOnce();
        Canvas cv(target, w, trackH);

        int count = static_cast<int>(::SendMessageW(h, TCM_GETITEMCOUNT, 0, 0));
        if (count <= 0) count = 4;
        int current = static_cast<int>(::SendMessageW(h, TCM_GETCURSEL, 0, 0));
        float scale = static_cast<float>(DpiOf(h)) / 96.0f;

        {
            Gdiplus::Graphics g(cv.dc);
            g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
            g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHighQuality);
            Gdiplus::RectF r(0.0f, 0.0f, static_cast<float>(w), static_cast<float>(trackH));
            Gdiplus::LinearGradientBrush bg(
                Gdiplus::PointF(0, 0), Gdiplus::PointF(0, static_cast<float>(trackH)),
                GC(255, 236, 237, 243), GC(255, 226, 228, 236));
            g.FillRectangle(&bg, r);
            Gdiplus::Pen border(GC(255, 207, 209, 220), 1.0f);
            DrawRoundRect(g, Gdiplus::RectF(0.5f, 0.5f, r.Width - 1.0f, r.Height - 1.0f), DP(h, 9) - 0.5f, border);

            float pad = 2.0f * scale;
            float segW = (r.Width - 2.0f * pad) / static_cast<float>(count);
            for (int i = 0; i < count; ++i)
            {
                Gdiplus::RectF sr(r.X + pad + i * segW + 0.5f, r.Y + pad, segW - 1.0f, r.Height - pad * 2.0f);
                bool sel = (i == current);
                bool hov = (d && d->hover == i + 1);
                float rad = 7.0f * scale;
                if (sel)
                {
                    Gdiplus::SolidBrush sh(GC(30, 20, 24, 40));
                    FillRoundRect(g, Gdiplus::RectF(sr.X, sr.Y + 1.0f, sr.Width, sr.Height), rad, sh);
                    Gdiplus::SolidBrush wf(GC(255, 255, 255, 255));
                    FillRoundRect(g, sr, rad, wf);
                    Gdiplus::Pen bp(GC(255, 218, 220, 230), 1.0f);
                    DrawRoundRect(g, Gdiplus::RectF(sr.X + 0.5f, sr.Y + 0.5f, sr.Width - 1.0f, sr.Height - 1.0f), rad, bp);
                }
                else if (hov)
                {
                    Gdiplus::SolidBrush hb(GC(90, 255, 255, 255));
                    FillRoundRect(g, sr, rad, hb);
                }
            }
            g.Flush();
        }

        float pad = 2.0f * scale;
        float segW = (static_cast<float>(w) - 2.0f * pad) / static_cast<float>(count);
        for (int i = 0; i < count; ++i)
        {
            std::wstring label;
            GetTabLabel(h, i, label);
            HFONT font = (i == current) ? GetUiFont(h, 12, 600) : GetUiFont(h, 12, 400);
            COLORREF tc = (i == current) ? kText : ((d && d->hover == i + 1) ? kText : kText2);
            RECT tr = {
                static_cast<int>(pad + i * segW + 0.5f),
                static_cast<int>(pad),
                static_cast<int>(pad + (i + 1) * segW - 0.5f),
                trackH - static_cast<int>(pad)
            };
            DrawTextGdi(cv.dc, font, label, tr, tc,
                DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
        }
        cv.Blit(target);
    }

    void PaintPathBarChrome(HWND rebar, HDC target)
    {
        if (!rebar || !target) return;
        HWND combo = nullptr;
        for (HWND c = ::GetWindow(rebar, GW_CHILD); c; c = ::GetWindow(c, GW_HWNDNEXT))
        {
            if (ClassEquals(c, L"ComboBoxEx32")) { combo = c; break; }
        }
        if (!combo || !::IsWindowVisible(combo)) return;
        RECT r = {};
        GetChildRectInParent(combo, rebar, r);
        if (r.right <= r.left || r.bottom <= r.top) return;

        GdiplusStartupOnce();
        Gdiplus::Graphics g(target);
        g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
        g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHighQuality);
        float rad = (r.bottom - r.top) * 0.5f + 1.0f;
        Gdiplus::RectF outer(
            static_cast<float>(r.left) - 1.0f, static_cast<float>(r.top) - 1.0f,
            static_cast<float>(r.right - r.left) + 2.0f, static_cast<float>(r.bottom - r.top) + 2.0f);
        Gdiplus::SolidBrush fill(GC(120, 255, 255, 255));
        FillRoundRect(g, outer, rad, fill);
        Gdiplus::Pen pen(GC(210, 188, 196, 214), 1.0f);
        DrawRoundRect(g, Gdiplus::RectF(outer.X + 0.5f, outer.Y + 0.5f, outer.Width - 1.0f, outer.Height - 1.0f), rad, pen);
        g.Flush();
    }

    // ---------------------------------------------------------------------
    // Menu bar painting (UAH)
    // ---------------------------------------------------------------------

    void PaintMenuBar(HDC dc, HWND root, const RECT& mr)
    {
        RECT fill = { mr.left, mr.top - 1, mr.right, mr.bottom };
        ::FillRect(dc, &fill, GetMenuBarBrush());
        GdiplusStartupOnce();
        Gdiplus::Graphics g(dc);
        Gdiplus::Pen line(GC(255, 214, 215, 226), 1.0f);
        g.DrawLine(&line, static_cast<float>(mr.left), static_cast<float>(mr.bottom) - 0.5f,
            static_cast<float>(mr.right), static_cast<float>(mr.bottom) - 0.5f);
        g.Flush();
        (void)root;
    }

    void PaintMenuItem(HWND root, PUAHDRAWMENUITEM item)
    {
        if (!item) return;
        DRAWITEMSTRUCT* dis = &item->dis;
        RECT rc = dis->rcItem;
        HDC targetDc = item->um.hdc ? item->um.hdc : dis->hDC;
        if (!targetDc) return;

        ::FillRect(targetDc, &rc, GetMenuBarBrush());

        bool selected = (dis->itemState & ODS_SELECTED) != 0;
        bool hot = selected || ((dis->itemState & ODS_HOTLIGHT) != 0);
        bool disabled = (dis->itemState & (ODS_GRAYED | ODS_DISABLED)) != 0;

        if (hot)
        {
            GdiplusStartupOnce();
            Gdiplus::Graphics g(targetDc);
            g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
            float scale = static_cast<float>(DpiOf(root)) / 96.0f;
            Gdiplus::RectF pr(
                static_cast<float>(rc.left) + 1.0f, static_cast<float>(rc.top) + 2.0f,
                static_cast<float>(rc.right - rc.left) - 2.0f, static_cast<float>(rc.bottom - rc.top) - 4.0f);
            Gdiplus::SolidBrush b(selected ? GA(255, kAccent) : GC(255, 232, 240, 253));
            FillRoundRect(g, pr, 7.0f * scale, b);
            g.Flush();
        }

        wchar_t buf[256] = {};
        if (::GetMenuStringW(item->um.hmenu, static_cast<UINT>(item->umi.iPosition), buf, 255, MF_BYPOSITION) > 0)
        {
            HFONT font = GetUiFont(root, 12, 600);
            COLORREF tc = disabled ? kText3 : (selected ? RGB(255, 255, 255) : kText);
            UINT fmt = DT_CENTER | DT_VCENTER | DT_SINGLELINE;
            if (dis->itemState & ODS_NOACCEL) fmt |= DT_HIDEPREFIX;
            DrawTextGdi(targetDc, font, buf, rc, tc, fmt);
        }
    }

    void FixMenuBarLine(HWND root)
    {
        MENUBARINFO mbi = {};
        mbi.cbSize = sizeof(mbi);
        if (!::GetMenuBarInfo(root, OBJID_MENU, 0, &mbi)) return;
        RECT cr = {};
        ::GetClientRect(root, &cr);
        ::MapWindowPoints(root, nullptr, reinterpret_cast<LPPOINT>(&cr), 2);
        RECT wr = {};
        ::GetWindowRect(root, &wr);
        ::OffsetRect(&cr, -wr.left, -wr.top);
        RECT line = cr;
        line.bottom = line.top;
        --line.top;
        HDC dc = ::GetWindowDC(root);
        if (dc)
        {
            ::FillRect(dc, &line, GetMenuBarBrush());
            ::ReleaseDC(root, dc);
        }
    }

    // ---------------------------------------------------------------------
    // Custom child window classes
    // ---------------------------------------------------------------------

    LRESULT CALLBACK AppleToolbarWndProc(HWND h, UINT msg, WPARAM wParam, LPARAM lParam)
    {
        ToolbarRuntime* rt = reinterpret_cast<ToolbarRuntime*>(::GetWindowLongPtrW(h, GWLP_USERDATA));
        if (!rt || !rt->rs)
        {
            return ::DefWindowProcW(h, msg, wParam, lParam);
        }
        RootState* rs = rt->rs;

        switch (msg)
        {
        case WM_ERASEBKGND:
            return 1;
        case WM_SIZE:
        case WM_DPICHANGED:
            // Toolbar layout depends on the current client width/DPI. A resize
            // only invalidates newly exposed pixels by default, which would
            // leave stale buttons from the previous width next to the new
            // layout. Force a complete repaint so no fragments survive after
            // maximize/restore or drag-resizing.
            rt->hoverCmd = 0;
            if (rt->pressedCmd && ::GetCapture() != h) rt->pressedCmd = 0;
            ::InvalidateRect(h, nullptr, FALSE);
            return 0;
        case WM_PAINT:
        {
            PAINTSTRUCT ps;
            HDC dc = ::BeginPaint(h, &ps);
            PaintMainToolbar(h, dc, rt);
            ::EndPaint(h, &ps);
            return 0;
        }
        case WM_MOUSEMOVE:
        {
            if (!rt->tracking)
            {
                TRACKMOUSEEVENT t = { sizeof(t), TME_LEAVE, h, 0 };
                ::TrackMouseEvent(&t);
                rt->tracking = true;
            }
            int cmd = HitToolbar(rt, GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam));
            if (cmd != rt->hoverCmd)
            {
                rt->hoverCmd = cmd;
                ::InvalidateRect(h, nullptr, FALSE);
            }
            return 0;
        }
        case WM_MOUSELEAVE:
        {
            rt->tracking = false;
            if (rt->hoverCmd)
            {
                rt->hoverCmd = 0;
                ::InvalidateRect(h, nullptr, FALSE);
            }
            return 0;
        }
        case WM_LBUTTONDOWN:
        {
            int cmd = HitToolbar(rt, GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam));
            if (cmd)
            {
                rt->pressedCmd = cmd;
                rt->hoverCmd = cmd;
                ::SetCapture(h);
                ::InvalidateRect(h, nullptr, FALSE);
            }
            return 0;
        }
        case WM_LBUTTONUP:
        {
            if (rt->pressedCmd)
            {
                int cmd = rt->pressedCmd;
                rt->pressedCmd = 0;
                if (::GetCapture() == h) ::ReleaseCapture();
                int up = HitToolbar(rt, GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam));
                ::InvalidateRect(h, nullptr, FALSE);
                if (up == cmd)
                {
                    bool enabled = true;
                    for (const ToolbarHit& hit : rt->hits)
                    {
                        if (hit.cmd == cmd) { enabled = hit.enabled; break; }
                    }
                    if (enabled && ::IsWindow(rs->root))
                    {
                        // 1071 解压 / 1072 测试：无选中项时面板本身已有语义
                        // （压缩包根目录解压/测试整个压缩包，文件系统目录测试全部条目），
                        // 不能在这里提前拦截；仅复制到/移动到/删除要求先选中。
                        bool needsSelection =
                            (cmd == 546 || cmd == 547 || cmd == 548);
                        if (needsSelection && rs->listView && ::IsWindow(rs->listView) &&
                            0 == ::SendMessageW(rs->listView, LVM_GETSELECTEDCOUNT, 0, 0))
                        {
                            ::MessageBoxW(rs->root,
                                L"请先选中要操作的文件或文件夹，再点击工具栏按钮。\n\n提示：在文件列表中单击文件即可选中，按 Ctrl+A 可全选。",
                                L"FelixZip", MB_OK | MB_ICONINFORMATION);
                        }
                        else
                        {
                            ::SendMessageW(rs->root, WM_COMMAND, static_cast<WPARAM>(cmd), 0);
                        }
                    }
                }
            }
            return 0;
        }
        case WM_CAPTURECHANGED:
        {
            if (rt->pressedCmd)
            {
                rt->pressedCmd = 0;
                ::InvalidateRect(h, nullptr, FALSE);
            }
            return 0;
        }
        case WM_NCDESTROY:
        {
            ::SetWindowLongPtrW(h, GWLP_USERDATA, 0);
            delete rt;
            return ::DefWindowProcW(h, msg, wParam, lParam);
        }
        default:
            break;
        }
        return ::DefWindowProcW(h, msg, wParam, lParam);
    }

    LRESULT CALLBACK AppleStatusWndProc(HWND h, UINT msg, WPARAM wParam, LPARAM lParam)
    {
        RootState* rs = reinterpret_cast<RootState*>(::GetWindowLongPtrW(h, GWLP_USERDATA));
        if (!rs)
        {
            return ::DefWindowProcW(h, msg, wParam, lParam);
        }
        switch (msg)
        {
        case WM_ERASEBKGND:
            return 1;
        case WM_SIZE:
        case WM_DPICHANGED:
            // Status text is right-aligned and the glass strip spans the full
            // width; repaint the whole strip after any resize/DPI change.
            ::InvalidateRect(h, nullptr, FALSE);
            return 0;
        case WM_PAINT:
        {
            PAINTSTRUCT ps;
            HDC dc = ::BeginPaint(h, &ps);
            PaintStatusBar(h, dc, rs);
            ::EndPaint(h, &ps);
            return 0;
        }
        default:
            break;
        }
        return ::DefWindowProcW(h, msg, wParam, lParam);
    }

    LRESULT CALLBACK AppleTreeWndProc(HWND h, UINT msg, WPARAM wParam, LPARAM lParam);

    void EnsureWindowClasses()
    {
        static bool done = false;
        if (done) return;
        done = true;
        HINSTANCE inst = ::GetModuleHandleW(nullptr);
        WNDCLASSEXW wc = {};
        wc.cbSize = sizeof(wc);
        wc.lpfnWndProc = AppleToolbarWndProc;
        wc.hInstance = inst;
        wc.hCursor = ::LoadCursorW(nullptr, IDC_ARROW);
        wc.lpszClassName = kToolbarClass;
        ::RegisterClassExW(&wc);

        wc = {};
        wc.cbSize = sizeof(wc);
        wc.lpfnWndProc = AppleStatusWndProc;
        wc.hInstance = inst;
        wc.hCursor = ::LoadCursorW(nullptr, IDC_ARROW);
        wc.lpszClassName = kStatusClass;
        ::RegisterClassExW(&wc);

        wc = {};
        wc.cbSize = sizeof(wc);
        wc.lpfnWndProc = AppleTreeWndProc;
        wc.hInstance = inst;
        wc.hCursor = ::LoadCursorW(nullptr, IDC_ARROW);
        wc.lpszClassName = kTreeClass;
        ::RegisterClassExW(&wc);

        wc = {};
        wc.cbSize = sizeof(wc);
        wc.lpfnWndProc = BorderOverlayWndProc;
        wc.hInstance = inst;
        wc.hCursor = ::LoadCursorW(nullptr, IDC_ARROW);
        wc.lpszClassName = kBorderOverlayClass;
        ::RegisterClassExW(&wc);
    }

    // ---------------------------------------------------------------------
    // Main window chrome management
    // ---------------------------------------------------------------------

    bool IsOurCustomWindow(HWND h)
    {
        if (!h) return false;
        std::wstring c = GetClassNameStr(h);
        return c == kToolbarClass || c == kStatusClass || c == kTreeClass;
    }

    void EnsureRootChrome(HWND root);
    void AttachMainChild(HWND h, HWND root);

    void EnsurePathTooltip(HWND root, HWND target)
    {
        if (!root || !target) return;
        AppleData* rd = GetData(root);
        if (!rd || !rd->rs) return;
        if (::GetPropW(target, L"NanaZipApplePathTip")) return;
        if (!rd->rs->pathTip || !::IsWindow(rd->rs->pathTip))
        {
            rd->rs->pathTip = ::CreateWindowExW(
                WS_EX_TOPMOST, TOOLTIPS_CLASSW, nullptr,
                WS_POPUP | TTS_NOPREFIX | TTS_ALWAYSTIP,
                0, 0, 0, 0, root, nullptr, ::GetModuleHandleW(nullptr), nullptr);
            if (rd->rs->pathTip)
            {
                ::SendMessageW(rd->rs->pathTip, TTM_SETMAXTIPWIDTH, 0, 460);
                ::SendMessageW(rd->rs->pathTip, TTM_SETDELAYTIME, TTDT_INITIAL, 450);
            }
        }
        if (!rd->rs->pathTip) return;
        TOOLINFOW ti = {};
        ti.cbSize = sizeof(ti);
        ti.uFlags = TTF_IDISHWND | TTF_SUBCLASS;
        ti.hwnd = root;
        ti.uId = reinterpret_cast<UINT_PTR>(target);
        ti.lpszText = const_cast<LPWSTR>(L"点击路径栏输入文件夹或压缩包路径，按回车直达（快捷键 Ctrl+L）");
        ::SendMessageW(rd->rs->pathTip, TTM_ADDTOOLW, 0, reinterpret_cast<LPARAM>(&ti));
        ::SetPropW(target, L"NanaZipApplePathTip", reinterpret_cast<HANDLE>(1));
    }

    void DiscoverMainDescendants(HWND parent, HWND root)
    {
        for (HWND c = ::GetWindow(parent, GW_CHILD); c; c = ::GetWindow(c, GW_HWNDNEXT))
        {
            if (!GetData(c))
            {
                std::wstring cls = GetClassNameStr(c);
                HWND p = ::GetParent(c);
                std::wstring pcls = p ? GetClassNameStr(p) : std::wstring();
                if (cls == L"msctls_statusbar32" && ::GetDlgCtrlID(c) == 1004)
                {
                    AttachMainChild(c, root);
                }
                else if (cls == L"NanaZip::Panel" && p == root)
                {
                    AttachMainChild(c, root);
                }
                else if (cls == L"SysListView32" && pcls == L"NanaZip::Panel")
                {
                    AttachMainChild(c, root);
                }
                else if (cls == L"ReBarWindow32" && pcls == L"NanaZip::Panel")
                {
                    AttachMainChild(c, root);
                }
                else if (cls == L"SysHeader32")
                {
                    SetControlFont(c, 11, 600);
                }
                else if (cls == L"ComboBoxEx32")
                {
                    AttachMainChild(c, root);
                }
                else if (cls == L"ComboBox" && pcls == L"ComboBoxEx32")
                {
                    AttachMainChild(c, root);
                }
                else if (cls == L"Edit" && pcls == L"ComboBox")
                {
                    HWND gp = ::GetParent(p);
                    if (gp && ClassEquals(gp, L"ComboBoxEx32")) AttachMainChild(c, root);
                }
            }
            DiscoverMainDescendants(c, root);
        }
    }

    void RefreshStatusText(RootState* rs)
    {
        std::wstring s;
        if (rs->origStatus && ::IsWindow(rs->origStatus))
        {
            int parts = static_cast<int>(::SendMessageW(rs->origStatus, SB_GETPARTS, 0, 0));
            if (parts < 1) parts = 1;
            for (int i = 0; i < parts; ++i)
            {
                wchar_t buf[512] = {};
                LRESULT r = ::SendMessageW(rs->origStatus, SB_GETTEXTW, static_cast<WPARAM>(i), reinterpret_cast<LPARAM>(buf));
                int len = static_cast<int>(r & 0xFFFF);
                if (len > 0 && buf[0])
                {
                    if (!s.empty()) s += L"   ·   ";
                    s.append(buf, std::min<int>(len, 500));
                }
            }
            if (s.empty())
            {
                wchar_t buf[512] = {};
                ::GetWindowTextW(rs->origStatus, buf, 511);
                if (buf[0]) s = buf;
            }
        }
        if (s.empty()) s = L"就绪";
        rs->statusText = s;
    }

    // ---------------------------------------------------------------------
    // Archive / folder navigation tree (Bandizip-style left pane)
    // ---------------------------------------------------------------------

    struct TreeItem
    {
        std::wstring label;
        std::wstring lowerLabel;
        std::wstring target;
        int depth = 0;
        bool isDir = true;
        bool isArchive = false;
        bool isDrive = false;
        bool expanded = false;
        bool enumerated = false;
        std::vector<int> children;
        std::unordered_map<std::wstring, int> childMap;
    };

    struct TreeRow
    {
        int index = -1;
        RECT rc = {};
        RECT arrow = {};
    };

    struct TreeRuntime
    {
        RootState* rs = nullptr;
        std::wstring pathKey;
        std::wstring structureKey;
        std::vector<TreeItem> items;
        int rootIndex = 0;
        int selectedIndex = -1;
        std::vector<TreeRow> rows;
        int scroll = 0;
        int hoverIndex = -1;
        bool tracking = false;
        bool needReveal = false;
    };

    struct NavPathInfo
    {
        bool valid = false;
        bool archive = false;
        std::wstring fsPath;
        std::wstring archiveBase;
        std::wstring archiveName;
        std::wstring archiveRoot;
        std::wstring inner;
    };

    std::wstring TreeLower(std::wstring s)
    {
        for (wchar_t& ch : s)
        {
            if (ch >= L'A' && ch <= L'Z') ch = static_cast<wchar_t>(ch - L'A' + L'a');
        }
        return s;
    }

    inline wchar_t TreeLowerChar(wchar_t ch)
    {
        return (ch >= L'A' && ch <= L'Z') ? static_cast<wchar_t>(ch - L'A' + L'a') : ch;
    }

    // Case-insensitive (ASCII A-Z) comparison without allocating temporary strings.
    int TreeCompareLower(const std::wstring& a, const std::wstring& b)
    {
        const size_t n = (std::min)(a.size(), b.size());
        for (size_t i = 0; i < n; ++i)
        {
            wchar_t ca = TreeLowerChar(a[i]);
            wchar_t cb = TreeLowerChar(b[i]);
            if (ca != cb) return ca < cb ? -1 : 1;
        }
        if (a.size() == b.size()) return 0;
        return a.size() < b.size() ? -1 : 1;
    }

    std::wstring TreeNormalizeSlash(std::wstring s)
    {
        for (wchar_t& ch : s)
        {
            if (ch == L'/') ch = L'\\';
        }
        if (!s.empty() && s.back() != L'\\') s += L'\\';
        return s;
    }

    std::vector<std::wstring> TreeSplitSegments(const std::wstring& s)
    {
        std::vector<std::wstring> out;
        std::wstring cur;
        for (wchar_t ch : s)
        {
            if (ch == L'\\' || ch == L'/')
            {
                if (!cur.empty()) { out.push_back(cur); cur.clear(); }
            }
            else
            {
                cur += ch;
            }
        }
        if (!cur.empty()) out.push_back(cur);
        return out;
    }

    bool TreeIsArchiveName(const std::wstring& seg)
    {
        static const wchar_t* const exts[] = {
            L".zip", L".7z", L".rar", L".tar", L".gz", L".bz2", L".xz",
            L".tgz", L".cab", L".iso", L".wim", L".zipx", L".zst", L".lz4"
        };
        for (const wchar_t* ext : exts)
        {
            size_t n = wcslen(ext);
            if (seg.size() > n &&
                _wcsicmp(seg.c_str() + seg.size() - n, ext) == 0) return true;
        }
        return false;
    }

    bool TreeReadExactAt(HANDLE f, LONGLONG off, DWORD n, BYTE* dst)
    {
        if (n == 0) return true;
        LARGE_INTEGER li = {};
        li.QuadPart = off;
        if (!::SetFilePointerEx(f, li, nullptr, FILE_BEGIN)) return false;
        DWORD total = 0;
        while (total < n)
        {
            DWORD got = 0;
            if (!::ReadFile(f, dst + total, n - total, &got, nullptr) || got == 0)
                return false;
            total += got;
        }
        return true;
    }

    inline WORD TreeU16(const BYTE* p) { return static_cast<WORD>(p[0] | (p[1] << 8)); }
    inline DWORD TreeU32(const BYTE* p)
    {
        return static_cast<DWORD>(p[0]) | (static_cast<DWORD>(p[1]) << 8) |
            (static_cast<DWORD>(p[2]) << 16) | (static_cast<DWORD>(p[3]) << 24);
    }

    std::wstring TreeDecodeZipName(const BYTE* p, size_t n, bool utf8)
    {
        if (n == 0) return std::wstring();
        UINT cp = CP_ACP;
        DWORD flags = 0;
        if (utf8)
        {
            cp = CP_UTF8;
        }
        else
        {
            flags = MB_ERR_INVALID_CHARS;
        }
        int need = ::MultiByteToWideChar(cp, flags, reinterpret_cast<LPCCH>(p), static_cast<int>(n), nullptr, 0);
        if (need <= 0 && !utf8)
        {
            need = ::MultiByteToWideChar(CP_ACP, 0, reinterpret_cast<LPCCH>(p), static_cast<int>(n), nullptr, 0);
        }
        if (need <= 0) return std::wstring();
        std::wstring out(static_cast<size_t>(need), L'\0');
        ::MultiByteToWideChar(cp, flags, reinterpret_cast<LPCCH>(p), static_cast<int>(n), &out[0], need);
        return out;
    }

    std::wstring TreeFileStamp(const std::wstring& path)
    {
        WIN32_FILE_ATTRIBUTE_DATA fad = {};
        if (!::GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &fad))
            return std::wstring();
        ULARGE_INTEGER sz = {};
        sz.LowPart = fad.nFileSizeLow;
        sz.HighPart = fad.nFileSizeHigh;
        ULARGE_INTEGER mt = {};
        mt.LowPart = fad.ftLastWriteTime.dwLowDateTime;
        mt.HighPart = fad.ftLastWriteTime.dwHighDateTime;
        wchar_t buf[80] = {};
        swprintf_s(buf, L"%llu:%llu:%08X", sz.QuadPart, mt.QuadPart, fad.dwFileAttributes);
        return std::wstring(buf);
    }

    struct TreeZipCacheEntry
    {
        std::wstring stamp;
        std::vector<std::wstring> dirs;
    };

    std::map<std::wstring, TreeZipCacheEntry> g_TreeZipCache;
    std::vector<std::wstring> g_TreeZipCacheOrder;

    bool TreeReadZipDirectoriesUncached(const std::wstring& zipPath, std::vector<std::wstring>& dirs);

    bool TreeReadZipDirectoriesCached(const std::wstring& zipPath, std::vector<std::wstring>& dirs)
    {
        std::wstring key = TreeLower(zipPath);
        std::wstring stamp = TreeFileStamp(zipPath);
        if (!stamp.empty())
        {
            auto it = g_TreeZipCache.find(key);
            if (it != g_TreeZipCache.end() && it->second.stamp == stamp)
            {
                dirs = it->second.dirs;
                return true;
            }
        }
        bool ok = TreeReadZipDirectoriesUncached(zipPath, dirs);
        if (ok && !stamp.empty())
        {
            auto it = g_TreeZipCache.find(key);
            if (it != g_TreeZipCache.end())
            {
                it->second.stamp = stamp;
                it->second.dirs = dirs;
            }
            else
            {
                const size_t kMaxZipCacheEntries = 8;
                while (g_TreeZipCache.size() >= kMaxZipCacheEntries && !g_TreeZipCacheOrder.empty())
                {
                    std::wstring oldest = g_TreeZipCacheOrder.front();
                    g_TreeZipCacheOrder.erase(g_TreeZipCacheOrder.begin());
                    g_TreeZipCache.erase(oldest);
                }
                TreeZipCacheEntry e;
                e.stamp = stamp;
                e.dirs = dirs;
                g_TreeZipCache[key] = e;
                g_TreeZipCacheOrder.push_back(key);
            }
        }
        return ok;
    }

    bool TreeReadZipDirectoriesUncached(const std::wstring& zipPath, std::vector<std::wstring>& dirs)
    {
        dirs.clear();
        HANDLE f = ::CreateFileW(zipPath.c_str(), GENERIC_READ,
            FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
            nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (f == INVALID_HANDLE_VALUE) return false;
        bool ok = false;
        LARGE_INTEGER sz = {};
        if (::GetFileSizeEx(f, &sz) && sz.QuadPart >= 22)
        {
            LONGLONG tailLen = min<LONGLONG>(sz.QuadPart, 65557);
            std::vector<BYTE> tail(static_cast<size_t>(tailLen));
            if (TreeReadExactAt(f, sz.QuadPart - tailLen, static_cast<DWORD>(tailLen), tail.data()))
            {
                long long eocd = -1;
                for (long long i = static_cast<long long>(tail.size()) - 22; i >= 0; --i)
                {
                    if (tail[static_cast<size_t>(i)] == 0x50 &&
                        tail[static_cast<size_t>(i) + 1] == 0x4b &&
                        tail[static_cast<size_t>(i) + 2] == 0x05 &&
                        tail[static_cast<size_t>(i) + 3] == 0x06)
                    {
                        eocd = i;
                        break;
                    }
                }
                if (eocd >= 0)
                {
                    const BYTE* ep = tail.data() + eocd;
                    WORD entries = TreeU16(ep + 10);
                    DWORD cdSize = TreeU32(ep + 12);
                    DWORD cdOff = TreeU32(ep + 16);
                    if (entries != 0xFFFF && cdSize != 0xFFFFFFFF && cdOff != 0xFFFFFFFF &&
                        cdSize <= 64u * 1024u * 1024u &&
                        static_cast<LONGLONG>(cdOff) + static_cast<LONGLONG>(cdSize) <= sz.QuadPart)
                    {
                        std::vector<BYTE> cd(cdSize);
                        if (TreeReadExactAt(f, static_cast<LONGLONG>(cdOff), cdSize, cd.data()))
                        {
                            ok = true;
                            size_t pos = 0;
                            while (pos + 46 <= cd.size())
                            {
                                const BYTE* p = cd.data() + pos;
                                if (p[0] != 0x50 || p[1] != 0x4b || p[2] != 0x01 || p[3] != 0x02) break;
                                WORD flags = TreeU16(p + 8);
                                WORD nameLen = TreeU16(p + 28);
                                WORD extraLen = TreeU16(p + 30);
                                WORD commentLen = TreeU16(p + 32);
                                DWORD extAttr = TreeU32(p + 38);
                                size_t total = 46u + nameLen + extraLen + commentLen;
                                if (pos + total > cd.size()) break;
                                std::wstring raw = TreeDecodeZipName(p + 46, nameLen, (flags & 0x0800) != 0);
                                for (wchar_t& ch : raw)
                                {
                                    if (ch == L'\\') ch = L'/';
                                }
                                while (!raw.empty() && raw[0] == L'/') raw.erase(raw.begin());
                                bool isDir = (!raw.empty() && raw.back() == L'/') || ((extAttr & 0x10u) != 0);
                                while (!raw.empty() && raw.back() == L'/') raw.pop_back();
                                if (!raw.empty())
                                {
                                    if (isDir)
                                    {
                                        dirs.push_back(raw + L"/");
                                    }
                                    else
                                    {
                                        size_t s = 0;
                                        for (;;)
                                        {
                                            size_t sl = raw.find(L'/', s);
                                            if (sl == std::wstring::npos) break;
                                            dirs.push_back(raw.substr(0, sl + 1));
                                            s = sl + 1;
                                        }
                                    }
                                }
                                pos += total;
                            }
                            std::sort(dirs.begin(), dirs.end());
                            dirs.erase(std::unique(dirs.begin(), dirs.end()), dirs.end());
                        }
                    }
                }
            }
        }
        ::CloseHandle(f);
        return ok;
    }

    int TreeAddItem(TreeRuntime* tr, int parent, const std::wstring& label,
        const std::wstring& target, bool isArchive, bool isDrive)
    {
        const bool hasParent = parent >= 0 && parent < static_cast<int>(tr->items.size());
        TreeItem it;
        it.label = label;
        it.lowerLabel = TreeLower(label);
        it.target = target;
        it.depth = hasParent ? tr->items[parent].depth + 1 : 0;
        it.isArchive = isArchive;
        it.isDrive = isDrive;
        int idx = static_cast<int>(tr->items.size());
        tr->items.push_back(std::move(it));
        if (hasParent)
        {
            tr->items[parent].children.push_back(idx);
            tr->items[parent].childMap.emplace(tr->items[idx].lowerLabel, idx);
        }
        return idx;
    }

    int TreeFindChild(TreeRuntime* tr, int parent, const std::wstring& label)
    {
        if (!tr || parent < 0 || parent >= static_cast<int>(tr->items.size())) return -1;
        const TreeItem& node = tr->items[parent];
        const std::wstring key = TreeLower(label);
        auto it = node.childMap.find(key);
        if (it != node.childMap.end()) return it->second;
        return -1;
    }

    void TreeSortChildren(TreeRuntime* tr, int idx)
    {
        if (!tr || idx < 0 || idx >= static_cast<int>(tr->items.size())) return;
        std::vector<int> stack;
        stack.push_back(idx);
        while (!stack.empty())
        {
            int cur = stack.back();
            stack.pop_back();
            if (cur < 0 || cur >= static_cast<int>(tr->items.size())) continue;
            std::vector<int>& kids = tr->items[cur].children;
            std::sort(kids.begin(), kids.end(), [tr](int a, int b) {
                return TreeCompareLower(tr->items[a].lowerLabel, tr->items[b].lowerLabel) < 0;
            });
            for (size_t i = kids.size(); i > 0; --i)
                stack.push_back(kids[i - 1]);
        }
    }

    void TreeEnumerateFsChildren(TreeRuntime* tr, int idx)
    {
        if (idx < 0 || idx >= static_cast<int>(tr->items.size())) return;
        if (tr->items[idx].enumerated || tr->items[idx].isArchive || !tr->items[idx].isDir) return;
        tr->items[idx].enumerated = true;
        std::wstring base = TreeNormalizeSlash(tr->items[idx].target);
        if (base.empty()) return;
        std::wstring spec = base + L"*";
        WIN32_FIND_DATAW fd = {};
        HANDLE fh = ::FindFirstFileW(spec.c_str(), &fd);
        if (fh == INVALID_HANDLE_VALUE) return;
        std::vector<std::wstring> names;
        do
        {
            if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) == 0) continue;
            if (wcscmp(fd.cFileName, L".") == 0 || wcscmp(fd.cFileName, L"..") == 0) continue;
            if ((fd.dwFileAttributes & (FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM)) != 0) continue;
            names.push_back(fd.cFileName);
        } while (::FindNextFileW(fh, &fd));
        ::FindClose(fh);
        std::sort(names.begin(), names.end(), [](const std::wstring& a, const std::wstring& b) {
            return TreeCompareLower(a, b) < 0;
        });
        for (const std::wstring& name : names)
        {
            TreeAddItem(tr, idx, name, base + name + L"\\", false, false);
        }
    }

    NavPathInfo TreeParseNavPath(HWND root)
    {
        NavPathInfo info;
        wchar_t buf[1024] = {};
        ::GetWindowTextW(root, buf, 1023);
        std::wstring t = buf;
        if (t.size() < 3 || t[1] != L':' || (t[2] != L'\\' && t[2] != L'/')) return info;
        for (wchar_t& ch : t)
        {
            if (ch == L'/') ch = L'\\';
        }
        if (t.back() != L'\\') t += L'\\';
        size_t segStart = 3;
        size_t pos = 3;
        while (pos < t.size())
        {
            size_t bs = t.find(L'\\', pos);
            if (bs == std::wstring::npos) break;
            std::wstring seg = t.substr(segStart, bs - segStart);
            if (!seg.empty() && TreeIsArchiveName(seg))
            {
                info.valid = true;
                info.archive = true;
                info.archiveBase = t.substr(0, segStart);
                info.archiveName = seg;
                info.archiveRoot = t.substr(0, bs + 1);
                info.inner = t.substr(bs + 1);
                return info;
            }
            segStart = bs + 1;
            pos = bs + 1;
        }
        info.valid = true;
        info.archive = false;
        info.fsPath = t;
        return info;
    }

    void TreeBuildArchiveStructure(TreeRuntime* tr, const NavPathInfo& info)
    {
        tr->items.clear();
        std::vector<std::wstring> dirs;
        const bool haveDirs = TreeReadZipDirectoriesCached(info.archiveBase + info.archiveName, dirs);
        // Avoid repeated reallocation while inserting a large directory tree.
        if (haveDirs && dirs.size() < 100000)
            tr->items.reserve(dirs.size() + 1);
        tr->rootIndex = TreeAddItem(tr, -1, info.archiveName, info.archiveRoot, true, false);
        if (tr->rootIndex < 0) return;
        tr->items[tr->rootIndex].expanded = true;
        tr->items[tr->rootIndex].enumerated = true;
        if (haveDirs)
        {
            for (const std::wstring& d : dirs)
            {
                std::vector<std::wstring> segs = TreeSplitSegments(d);
                int parent = tr->rootIndex;
                std::wstring rel;
                for (const std::wstring& seg : segs)
                {
                    rel += seg + L"\\";
                    int child = TreeFindChild(tr, parent, seg);
                    if (child < 0)
                    {
                        child = TreeAddItem(tr, parent, seg, info.archiveRoot + rel, false, false);
                    }
                    parent = child;
                }
            }
            TreeSortChildren(tr, tr->rootIndex);
        }
    }

    void TreeRevealArchivePath(TreeRuntime* tr, const NavPathInfo& info)
    {
        if (!tr || tr->items.empty()) return;
        std::vector<std::wstring> innerSegs = TreeSplitSegments(info.inner);
        int cur = tr->rootIndex;
        tr->items[cur].expanded = true;
        for (const std::wstring& seg : innerSegs)
        {
            int child = TreeFindChild(tr, cur, seg);
            if (child < 0)
            {
                std::wstring target = tr->items[cur].target;
                if (!target.empty() && target.back() != L'\\') target += L'\\';
                child = TreeAddItem(tr, cur, seg, target + seg + L"\\", false, false);
                TreeSortChildren(tr, cur);
            }
            cur = child;
            tr->items[cur].expanded = true;
        }
        tr->selectedIndex = cur;
    }

    void TreeBuildFilesystemRoot(TreeRuntime* tr, const NavPathInfo& info)
    {
        tr->items.clear();
        std::wstring path = TreeNormalizeSlash(info.fsPath);
        if (path.size() < 3 || path[1] != L':') return;
        std::wstring drive = path.substr(0, 2);
        tr->rootIndex = TreeAddItem(tr, -1, drive, drive + L"\\", false, true);
        if (tr->rootIndex < 0) return;
        tr->items[tr->rootIndex].expanded = true;
        TreeEnumerateFsChildren(tr, tr->rootIndex);
    }

    void TreeRevealFilesystemPath(TreeRuntime* tr, const NavPathInfo& info)
    {
        if (!tr || tr->items.empty()) return;
        std::wstring path = TreeNormalizeSlash(info.fsPath);
        if (path.size() < 3)
        {
            tr->selectedIndex = tr->rootIndex;
            return;
        }
        std::vector<std::wstring> segs = TreeSplitSegments(path.substr(3));
        int cur = tr->rootIndex;
        tr->items[cur].expanded = true;
        for (const std::wstring& seg : segs)
        {
            int child = TreeFindChild(tr, cur, seg);
            if (child < 0)
            {
                std::wstring target = tr->items[cur].target;
                if (!target.empty() && target.back() != L'\\') target += L'\\';
                child = TreeAddItem(tr, cur, seg, target + seg + L"\\", false, false);
                TreeSortChildren(tr, cur);
            }
            tr->items[cur].expanded = true;
            cur = child;
            tr->items[cur].expanded = true;
            TreeEnumerateFsChildren(tr, cur);
        }
        tr->selectedIndex = cur;
    }

    std::wstring TreeArchiveStructureKey(const NavPathInfo& info)
    {
        std::wstring zipPath = info.archiveBase + info.archiveName;
        std::wstring key = L"arc|" + TreeLower(info.archiveRoot);
        std::wstring stamp = TreeFileStamp(zipPath);
        if (!stamp.empty())
        {
            key += L"|";
            key += stamp;
        }
        return key;
    }

    bool TreeSyncContent(TreeRuntime* tr, bool forceRefresh)
    {
        if (!tr || !tr->rs || !::IsWindow(tr->rs->root)) return false;
        NavPathInfo info = TreeParseNavPath(tr->rs->root);
        if (!info.valid) return false;
        wchar_t buf[1024] = {};
        ::GetWindowTextW(tr->rs->root, buf, 1023);
        std::wstring key = buf;
        if (!forceRefresh && key == tr->pathKey) return false;
        if (forceRefresh)
        {
            tr->structureKey.clear();
            tr->pathKey.clear();
        }
        tr->pathKey = key;
        tr->scroll = 0;
        tr->hoverIndex = -1;
        tr->needReveal = true;
        if (info.archive)
        {
            std::wstring structureKey = TreeArchiveStructureKey(info);
            if (structureKey != tr->structureKey || tr->items.empty())
            {
                TreeBuildArchiveStructure(tr, info);
                tr->structureKey = structureKey;
            }
            TreeRevealArchivePath(tr, info);
        }
        else
        {
            std::wstring path = TreeNormalizeSlash(info.fsPath);
            if (path.size() < 3 || path[1] != L':') return false;
            std::wstring structureKey = L"fs|" + TreeLower(path.substr(0, 2));
            if (structureKey != tr->structureKey || tr->items.empty())
            {
                TreeBuildFilesystemRoot(tr, info);
                tr->structureKey = structureKey;
            }
            TreeRevealFilesystemPath(tr, info);
        }
        return true;
    }

    void TreeCollectVisible(TreeRuntime* tr, int idx, std::vector<int>& out)
    {
        if (!tr || idx < 0 || idx >= static_cast<int>(tr->items.size())) return;
        // Iterative pre-order walk: deeply nested archives cannot overflow the stack.
        std::vector<int> stack;
        stack.push_back(idx);
        while (!stack.empty())
        {
            int cur = stack.back();
            stack.pop_back();
            if (cur < 0 || cur >= static_cast<int>(tr->items.size())) continue;
            out.push_back(cur);
            if (!tr->items[cur].expanded) continue;
            const std::vector<int>& kids = tr->items[cur].children;
            for (size_t i = kids.size(); i > 0; --i)
                stack.push_back(kids[i - 1]);
        }
    }

    void TreeLayoutRows(HWND h, TreeRuntime* tr)
    {
        tr->rows.clear();
        RECT cr = {};
        ::GetClientRect(h, &cr);
        int w = cr.right - cr.left;
        int hh = cr.bottom - cr.top;
        if (w <= 0 || hh <= 0) return;
        std::vector<int> vis;
        vis.reserve(tr->items.size());
        TreeCollectVisible(tr, tr->rootIndex, vis);
        int rowH = DP(h, 32);
        int indent = DP(h, 16);
        int arrowSz = DP(h, 16);
        int top = DP(h, 14);
        int bottomPad = DP(h, 10);
        int contentH = top + static_cast<int>(vis.size()) * rowH + bottomPad;
        int maxScroll = max(0, contentH - hh + DP(h, 4));
        if (tr->needReveal)
        {
            tr->needReveal = false;
            int pos = -1;
            for (size_t i = 0; i < vis.size(); ++i)
            {
                if (vis[i] == tr->selectedIndex) { pos = static_cast<int>(i); break; }
            }
            if (pos >= 0)
            {
                int desired = top + pos * rowH + rowH / 2 - hh / 2;
                tr->scroll = max(0, min(desired, maxScroll));
            }
        }
        tr->scroll = max(0, min(tr->scroll, maxScroll));
        tr->rows.reserve(vis.size());
        int y = top - tr->scroll;
        int left = DP(h, 14);
        int right = w - DP(h, 16);
        for (int idx : vis)
        {
            TreeRow row;
            row.index = idx;
            row.rc.left = left;
            row.rc.right = right;
            row.rc.top = y;
            row.rc.bottom = y + rowH;
            int ax = row.rc.left + tr->items[idx].depth * indent;
            int ay = row.rc.top + (rowH - arrowSz) / 2;
            row.arrow.left = ax;
            row.arrow.top = ay;
            row.arrow.right = ax + arrowSz;
            row.arrow.bottom = ay + arrowSz;
            tr->rows.push_back(row);
            y += rowH;
        }
    }

    void TreeDrawChevron(Gdiplus::Graphics& g, const RECT& r, bool expanded, float scale)
    {
        float cx = (static_cast<float>(r.left) + static_cast<float>(r.right)) / 2.0f;
        float cy = (static_cast<float>(r.top) + static_cast<float>(r.bottom)) / 2.0f;
        float dx = 3.6f * scale;
        float dy = 4.4f * scale;
        Gdiplus::Pen pen(GA(255, RGB(110, 110, 115)), 1.5f * scale);
        pen.SetStartCap(Gdiplus::LineCapRound);
        pen.SetEndCap(Gdiplus::LineCapRound);
        pen.SetLineJoin(Gdiplus::LineJoinRound);
        Gdiplus::PointF pts[3];
        if (expanded)
        {
            pts[0] = Gdiplus::PointF(cx - dy, cy - dx * 0.5f);
            pts[1] = Gdiplus::PointF(cx, cy + dx * 0.7f);
            pts[2] = Gdiplus::PointF(cx + dy, cy - dx * 0.5f);
        }
        else
        {
            pts[0] = Gdiplus::PointF(cx - dx * 0.4f, cy - dy);
            pts[1] = Gdiplus::PointF(cx + dx * 0.8f, cy);
            pts[2] = Gdiplus::PointF(cx - dx * 0.4f, cy + dy);
        }
        g.DrawLines(&pen, pts, 3);
    }

    void TreeDrawFolderIcon(Gdiplus::Graphics& g, float x, float y, float s, bool archive, bool drive)
    {
        if (archive)
        {
            Gdiplus::RectF box(x, y, s, s);
            Gdiplus::SolidBrush blue(GC(255, 0, 122, 255));
            FillRoundRect(g, box, s * 0.26f, blue);
            Gdiplus::Pen white(GC(235, 255, 255, 255), 1.3f * s / 16.0f);
            float cx = x + s * 0.5f;
            g.DrawLine(&white, cx, y + s * 0.20f, cx, y + s * 0.80f);
            for (int i = 0; i < 3; ++i)
            {
                float yy = y + s * (0.30f + 0.16f * i);
                g.DrawLine(&white, cx - s * 0.16f, yy, cx + s * 0.16f, yy + (i % 2 == 0 ? s * 0.06f : -s * 0.06f));
            }
            return;
        }
        Gdiplus::SolidBrush tab(GC(255, 245, 190, 62));
        FillRoundRect(g, Gdiplus::RectF(x + s * 0.04f, y + s * 0.10f, s * 0.50f, s * 0.34f), s * 0.09f, tab);
        Gdiplus::SolidBrush body(drive ? GC(255, 144, 192, 255) : GC(255, 250, 199, 72));
        FillRoundRect(g, Gdiplus::RectF(x + s * 0.04f, y + s * 0.28f, s * 0.92f, s * 0.60f), s * 0.11f, body);
        Gdiplus::SolidBrush hi(GC(75, 255, 255, 255));
        FillRoundRect(g, Gdiplus::RectF(x + s * 0.14f, y + s * 0.35f, s * 0.62f, s * 0.09f), s * 0.045f, hi);
    }

    void TreePaint(HWND h, HDC target, TreeRuntime* tr)
    {
        if (!tr || !tr->rs || !::IsWindow(tr->rs->root)) return;
        RECT cr = {};
        ::GetClientRect(h, &cr);
        int w = cr.right - cr.left;
        int hh = cr.bottom - cr.top;
        if (w <= 0 || hh <= 0) return;
        GdiplusStartupOnce();
        Canvas cv(target, w, hh);
        BlitAmbient(cv.dc, tr->rs->root, h, w, hh);
        int rowH = DP(h, 32);
        int iconSz = DP(h, 16);
        int mx = DP(h, 6);
        int my = DP(h, 4);
        {
            Gdiplus::Graphics g(cv.dc);
            g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
            g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHighQuality);
            Gdiplus::RectF card(static_cast<float>(mx), static_cast<float>(my),
                static_cast<float>(w - mx * 2), static_cast<float>(hh - my * 2));
            float rad = static_cast<float>(DP(h, 14));
            Gdiplus::SolidBrush fill(GC(235, 252, 252, 254));
            FillRoundRect(g, card, rad, fill);
            Gdiplus::Pen border(GC(135, 205, 207, 220), 1.0f);
            DrawRoundRect(g, Gdiplus::RectF(card.X + 0.5f, card.Y + 0.5f, card.Width - 1.0f, card.Height - 1.0f), rad, border);

            float scale = static_cast<float>(DpiOf(h)) / 96.0f;
            for (const TreeRow& row : tr->rows)
            {
                if (row.rc.bottom < 0 || row.rc.top > hh) continue;
                const TreeItem& node = tr->items[row.index];
                bool selected = row.index == tr->selectedIndex;
                bool hover = row.index == tr->hoverIndex;
                if (selected || hover)
                {
                    Gdiplus::RectF rr(static_cast<float>(row.rc.left - DP(h, 2)), static_cast<float>(row.rc.top + 2),
                        static_cast<float>(row.rc.right - row.rc.left + DP(h, 4)), static_cast<float>(rowH - 4));
                    Gdiplus::SolidBrush bb(selected ? GC(42, 0, 122, 255) : GC(18, 0, 0, 0));
                    FillRoundRect(g, rr, static_cast<float>(DP(h, 9)), bb);
                    if (selected)
                    {
                        Gdiplus::Pen sp(GC(60, 0, 122, 255), 1.0f);
                        DrawRoundRect(g, rr, static_cast<float>(DP(h, 9)), sp);
                    }
                }
                TreeDrawChevron(g, row.arrow, node.expanded, scale);
                float ix = static_cast<float>(row.arrow.right + DP(h, 4));
                float iy = static_cast<float>(row.rc.top + (rowH - iconSz) / 2);
                TreeDrawFolderIcon(g, ix, iy, static_cast<float>(iconSz), node.isArchive, node.isDrive);
            }
            // Slim scroll indicator when content exceeds pane height.
            int contentBottom = tr->rows.empty() ? 0 : (tr->rows.back().rc.bottom - DP(h, 10));
            int totalH = contentBottom + tr->scroll + DP(h, 12);
            if (totalH > hh && !tr->rows.empty())
            {
                float pad = static_cast<float>(DP(h, 3));
                float trackH = static_cast<float>(hh) - pad * 2.0f;
                float thumbH = max(28.0f, trackH * static_cast<float>(hh) / static_cast<float>(max(hh, totalH)));
                int maxScroll = max(1, totalH - hh + DP(h, 8));
                float thumbY = pad + (trackH - thumbH) * static_cast<float>(tr->scroll) / static_cast<float>(maxScroll);
                float sx = static_cast<float>(w - DP(h, 7));
                Gdiplus::SolidBrush thumb(GC(110, 60, 60, 67));
                FillRoundRect(g, Gdiplus::RectF(sx, thumbY, static_cast<float>(DP(h, 4)), thumbH), 2.0f * scale, thumb);
            }
            g.Flush();
        }
        HFONT normalFont = GetUiFont(h, 13, 400);
        HFONT boldFont = GetUiFont(h, 13, 600);
        for (const TreeRow& row : tr->rows)
        {
            if (row.rc.bottom < 0 || row.rc.top > hh) continue;
            const TreeItem& node = tr->items[row.index];
            bool selected = row.index == tr->selectedIndex;
            HFONT font = (selected || (row.index == tr->rootIndex && node.isArchive)) ? boldFont : normalFont;
            RECT lr = row.rc;
            lr.left = row.arrow.right + DP(h, 22);
            lr.top += 1;
            DrawTextGdi(cv.dc, font, node.label, lr, selected ? kAccent : kText,
                DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
        }
        cv.Blit(target);
    }

    BOOL CALLBACK TreeFindEditProc(HWND h, LPARAM lp)
    {
        wchar_t cls[64] = {};
        ::GetClassNameW(h, cls, 63);
        if (wcscmp(cls, L"Edit") == 0 && ::GetDlgCtrlID(h) == 1003)
        {
            *reinterpret_cast<HWND*>(lp) = h;
            return FALSE;
        }
        return TRUE;
    }

    HWND TreeFindAddressEdit(HWND root)
    {
        HWND edit = nullptr;
        ::EnumChildWindows(root, TreeFindEditProc, reinterpret_cast<LPARAM>(&edit));
        return edit;
    }

    void TreeNavigateTo(TreeRuntime* tr, int idx)
    {
        if (!tr || idx < 0 || idx >= static_cast<int>(tr->items.size())) return;
        const std::wstring target = tr->items[idx].target;
        if (target.empty()) return;
        HWND edit = TreeFindAddressEdit(tr->rs->root);
        if (!edit) return;
        ::SendMessageW(edit, WM_SETTEXT, 0, reinterpret_cast<LPARAM>(target.c_str()));
        ::PostMessageW(edit, WM_KEYDOWN, VK_RETURN, 0x001C0001);
        ::PostMessageW(edit, WM_KEYUP, VK_RETURN, 0xC01C0001);
        tr->pathKey.clear();
    }

    void TreeToggleRow(HWND h, TreeRuntime* tr, int idx, bool forceExpand)
    {
        if (idx < 0 || idx >= static_cast<int>(tr->items.size())) return;
        bool expand = forceExpand || !tr->items[idx].expanded;
        if (expand)
        {
            if (!tr->items[idx].isArchive)
            {
                if (tr->items[idx].children.empty() && !tr->items[idx].enumerated)
                {
                    TreeEnumerateFsChildren(tr, idx);
                }
            }
            tr->items[idx].expanded = true;
        }
        else
        {
            tr->items[idx].expanded = false;
        }
        TreeLayoutRows(h, tr);
        ::InvalidateRect(h, nullptr, FALSE);
    }

    TreeRow* TreeHitRow(TreeRuntime* tr, int x, int y)
    {
        POINT pt = { x, y };
        for (TreeRow& row : tr->rows)
        {
            if (::PtInRect(&row.rc, pt)) return &row;
        }
        return nullptr;
    }

    LRESULT CALLBACK AppleTreeWndProc(HWND h, UINT msg, WPARAM wParam, LPARAM lParam)
    {
        TreeRuntime* tr = reinterpret_cast<TreeRuntime*>(::GetWindowLongPtrW(h, GWLP_USERDATA));
        switch (msg)
        {
        case WM_PAINT:
        {
            PAINTSTRUCT ps = {};
            HDC dc = ::BeginPaint(h, &ps);
            if (tr) TreePaint(h, dc, tr);
            ::EndPaint(h, &ps);
            return 0;
        }
        case WM_ERASEBKGND:
            return 1;
        case WM_SIZE:
            if (tr)
            {
                TreeLayoutRows(h, tr);
                ::InvalidateRect(h, nullptr, FALSE);
            }
            return 0;
        case WM_MOUSEMOVE:
        {
            if (!tr) return 0;
            int x = GET_X_LPARAM(lParam);
            int y = GET_Y_LPARAM(lParam);
            TreeRow* row = TreeHitRow(tr, x, y);
            int idx = row ? row->index : -1;
            if (idx != tr->hoverIndex)
            {
                tr->hoverIndex = idx;
                ::InvalidateRect(h, nullptr, FALSE);
            }
            if (!tr->tracking)
            {
                TRACKMOUSEEVENT tme = {};
                tme.cbSize = sizeof(tme);
                tme.dwFlags = TME_LEAVE;
                tme.hwndTrack = h;
                if (::TrackMouseEvent(&tme)) tr->tracking = true;
            }
            return 0;
        }
        case WM_MOUSELEAVE:
            if (tr)
            {
                tr->tracking = false;
                tr->hoverIndex = -1;
                ::InvalidateRect(h, nullptr, FALSE);
            }
            return 0;
        case WM_MOUSEWHEEL:
            if (tr)
            {
                int delta = GET_WHEEL_DELTA_WPARAM(wParam);
                tr->scroll -= (delta / WHEEL_DELTA) * DP(h, 32) * 2;
                TreeLayoutRows(h, tr);
                ::InvalidateRect(h, nullptr, FALSE);
            }
            return 0;
        case WM_LBUTTONUP:
        {
            if (!tr) return 0;
            int x = GET_X_LPARAM(lParam);
            int y = GET_Y_LPARAM(lParam);
            TreeRow* row = TreeHitRow(tr, x, y);
            if (!row) return 0;
            int idx = row->index;
            POINT pt = { x, y };
            if (::PtInRect(&row->arrow, pt))
            {
                TreeToggleRow(h, tr, idx, false);
            }
            else
            {
                TreeNavigateTo(tr, idx);
            }
            return 0;
        }
        case WM_NCDESTROY:
            if (tr)
            {
                delete tr;
                ::SetWindowLongPtrW(h, GWLP_USERDATA, 0);
            }
            break;
        default:
            break;
        }
        return ::DefWindowProcW(h, msg, wParam, lParam);
    }

    bool ChildRectInParentDiffers(HWND child, HWND parent, int x, int y, int w, int h)
    {
        if (!child || !::IsWindow(child)) return true;
        RECT r = {};
        GetChildRectInParent(child, parent, r);
        return r.left != x || r.top != y ||
            (r.right - r.left) != w || (r.bottom - r.top) != h;
    }

    void EnsureTreePane(HWND root, RootState* rs, bool forceTreeRefresh)
    {
        if (!rs || !rs->panel || !rs->listView) return;
        if (!::IsWindow(rs->panel) || !::IsWindow(rs->listView)) return;
        RECT pc = {};
        ::GetClientRect(rs->panel, &pc);
        int panelW = pc.right - pc.left;
        if (panelW <= 0) return;
        RECT lr = {};
        GetChildRectInParent(rs->listView, rs->panel, lr);
        int listH = lr.bottom - lr.top;
        if (listH <= 0) return;
        int treeW = DP(root, 246);
        NavPathInfo info = TreeParseNavPath(root);
        bool wantTree = info.valid && panelW >= treeW + DP(root, 360);
        if (!wantTree)
        {
            if (rs->treePane && ::IsWindow(rs->treePane) && ::IsWindowVisible(rs->treePane))
            {
                ::ShowWindow(rs->treePane, SW_HIDE);
            }
            if (ChildRectInParentDiffers(rs->listView, rs->panel, 0, lr.top, panelW, listH))
            {
                ::SetWindowPos(rs->listView, nullptr, 0, lr.top, panelW, listH,
                    SWP_NOZORDER | SWP_NOACTIVATE);
                ::InvalidateRect(rs->listView, nullptr, FALSE);
            }
            return;
        }
        bool created = false;
        if (!rs->treePane || !::IsWindow(rs->treePane))
        {
            EnsureWindowClasses();
            HWND tree = ::CreateWindowExW(0, kTreeClass, L"", WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS,
                0, 0, treeW, listH, rs->panel, nullptr, ::GetModuleHandleW(nullptr), nullptr);
            if (!tree) return;
            TreeRuntime* tr = new TreeRuntime();
            tr->rs = rs;
            ::SetWindowLongPtrW(tree, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(tr));
            rs->treePane = tree;
            created = true;
        }
        bool treeChanged = created;
        if (!::IsWindowVisible(rs->treePane))
        {
            ::ShowWindow(rs->treePane, SW_SHOWNOACTIVATE);
            treeChanged = true;
        }
        if (ChildRectInParentDiffers(rs->listView, rs->panel, treeW, lr.top, panelW - treeW, listH))
        {
            ::SetWindowPos(rs->listView, nullptr, treeW, lr.top, panelW - treeW, listH,
                SWP_NOZORDER | SWP_NOACTIVATE);
            ::InvalidateRect(rs->listView, nullptr, FALSE);
        }
        if (ChildRectInParentDiffers(rs->treePane, rs->panel, 0, lr.top, treeW, listH))
        {
            ::SetWindowPos(rs->treePane, HWND_TOP, 0, lr.top, treeW, listH,
                SWP_NOACTIVATE);
            treeChanged = true;
        }
        TreeRuntime* tr = reinterpret_cast<TreeRuntime*>(::GetWindowLongPtrW(rs->treePane, GWLP_USERDATA));
        if (!tr) return;
        tr->rs = rs;
        bool synced = TreeSyncContent(tr, forceTreeRefresh);
        if (treeChanged || synced)
        {
            TreeLayoutRows(rs->treePane, tr);
            ::InvalidateRect(rs->treePane, nullptr, FALSE);
        }
    }

    void EnsureListTimeColumnWidths(HWND root, RootState* rs)
    {
        if (!rs || !rs->listView || !::IsWindow(rs->listView)) return;
        HWND header = reinterpret_cast<HWND>(::SendMessageW(rs->listView, LVM_GETHEADER, 0, 0));
        if (!header) return;
        int count = static_cast<int>(::SendMessageW(header, HDM_GETITEMCOUNT, 0, 0));
        if (count <= 0) return;
        int minW = DP(root, 172);
        for (int i = 0; i < count; ++i)
        {
            wchar_t text[64] = {};
            LVCOLUMNW col = {};
            col.mask = LVCF_TEXT | LVCF_WIDTH;
            col.pszText = text;
            col.cchTextMax = 63;
            if (!::SendMessageW(rs->listView, LVM_GETCOLUMNW, static_cast<WPARAM>(i), reinterpret_cast<LPARAM>(&col)))
                continue;
            bool isTimeCol = (wcsstr(text, L"时间") != nullptr) || (wcsstr(text, L"Time") != nullptr);
            if (isTimeCol && col.cx < minW)
            {
                LVCOLUMNW set = {};
                set.mask = LVCF_WIDTH;
                set.cx = minW;
                ::SendMessageW(rs->listView, LVM_SETCOLUMNW, static_cast<WPARAM>(i), reinterpret_cast<LPARAM>(&set));
            }
        }
    }

    unsigned long long ComputeToolbarSignature(RootState* rs)
    {
        unsigned long long sig = 0x9E3779B97F4A7C15ULL;
        for (const TbDef& def : kTbDefs)
        {
            int st = QueryOrigTbState(rs, def.cmd);
            unsigned long long v = static_cast<unsigned int>(st + 2);
            sig = (sig * 1315423911ULL) ^ (v + 0x9E3779B97F4A7C15ULL + (sig << 6) + (sig >> 2));
        }
        return sig;
    }

    void UpdateInitRetryTimer(HWND root, RootState* rs)
    {
        if (!root || !rs) return;
        bool coreReady =
            rs->panel && ::IsWindow(rs->panel) &&
            rs->listView && ::IsWindow(rs->listView) &&
            rs->customToolbar && ::IsWindow(rs->customToolbar) &&
            rs->customStatus && ::IsWindow(rs->customStatus);
        rs->chromeReady = coreReady;
        if (coreReady)
        {
            if (rs->timerArmed)
            {
                ::KillTimer(root, kTimerId);
                rs->timerArmed = false;
            }
            rs->initRetryCount = 0;
            return;
        }
        if (!rs->timerArmed && rs->initRetryCount < kInitMaxRetries)
        {
            rs->timerArmed = ::SetTimer(root, kTimerId, kInitRetryIntervalMs, nullptr) != 0;
        }
    }

    void EnsureRootChrome(HWND root)
    {
        AppleData* rd = GetData(root);
        if (!rd || !rd->rs) return;
        RootState* rs = rd->rs;
        if (rs->settingUp) return;
        if (!::IsWindow(root)) return;
        rs->settingUp = true;
        bool forceTreeRefresh = rs->forceTreeRefresh;
        rs->forceTreeRefresh = false;

        DiscoverMainDescendants(root, root);

        RECT rootClient = {};
        ::GetClientRect(root, &rootClient);
        int cw = rootClient.right - rootClient.left;
        int ch = rootClient.bottom - rootClient.top;

        // Discover the native toolbar and status bar if needed.
        HWND firstToolbar = nullptr;
        for (HWND c = ::GetWindow(root, GW_CHILD); c; c = ::GetWindow(c, GW_HWNDNEXT))
        {
            std::wstring cls = GetClassNameStr(c);
            int id = ::GetDlgCtrlID(c);
            if (cls == L"ToolbarWindow32" && id == 0 && ::GetParent(c) == root)
            {
                if (!firstToolbar) firstToolbar = c;
                if (::IsWindowVisible(c)) ::ShowWindow(c, SW_HIDE);
            }
            else if (cls == L"msctls_statusbar32" && ::GetParent(c) == root)
            {
                if (!rs->origStatus || !::IsWindow(rs->origStatus)) rs->origStatus = c;
                if (::IsWindowVisible(c)) ::ShowWindow(c, SW_HIDE);
            }
            else if (cls == L"NanaZip::Panel" && ::GetParent(c) == root)
            {
                rs->panel = c;
            }
        }
        if ((!rs->origToolbar || !::IsWindow(rs->origToolbar)) && firstToolbar)
        {
            rs->origToolbar = firstToolbar;
            AppleData* td = GetData(firstToolbar);
            if (!td)
            {
                AttachSub(firstToolbar, AppleKind::OrigToolbar);
            }
            ::ShowWindow(firstToolbar, SW_HIDE);
        }
        if (rs->origToolbar && !::IsWindow(rs->origToolbar)) rs->origToolbar = nullptr;
        if (rs->origStatus && !::IsWindow(rs->origStatus)) rs->origStatus = nullptr;

        if (cw <= 0 || ch <= 0)
        {
            rs->settingUp = false;
            UpdateInitRetryTimer(root, rs);
            return;
        }

        EnsureWindowClasses();

        if (!rs->customToolbar || !::IsWindow(rs->customToolbar))
        {
            HWND tb = ::CreateWindowExW(
                0, kToolbarClass, L"",
                WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS,
                0, 0, cw, DP(root, 68), root, nullptr, ::GetModuleHandleW(nullptr), nullptr);
            if (tb)
            {
                ToolbarRuntime* rt = new ToolbarRuntime();
                rt->rs = rs;
                ::SetWindowLongPtrW(tb, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(rt));
                rs->customToolbar = tb;
            }
        }
        if (!rs->customStatus || !::IsWindow(rs->customStatus))
        {
            HWND sb = ::CreateWindowExW(
                0, kStatusClass, L"",
                WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS,
                0, 0, cw, DP(root, 34), root, nullptr, ::GetModuleHandleW(nullptr), nullptr);
            if (sb)
            {
                ::SetWindowLongPtrW(sb, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(rs));
                rs->customStatus = sb;
            }
        }

        // Position custom toolbar across the entire client width (large Apple-style controls).
        int tbTop = DP(root, 32);
        int tbH = DP(root, 68);
        if (rs->origToolbar && ::IsWindow(rs->origToolbar))
        {
            RECT r = {};
            GetChildRectInParent(rs->origToolbar, root, r);
            tbTop = r.top;
        }
        if (rs->customToolbar && ::IsWindow(rs->customToolbar) &&
            (ChildRectInParentDiffers(rs->customToolbar, root, 0, tbTop, cw, tbH) ||
             !::IsWindowVisible(rs->customToolbar)))
        {
            ::SetWindowPos(rs->customToolbar, HWND_TOP, 0, tbTop, cw, tbH,
                SWP_NOACTIVATE | SWP_SHOWWINDOW);
            ::InvalidateRect(rs->customToolbar, nullptr, FALSE);
        }

        // Position custom status bar (taller and easier to read).
        int sbH = DP(root, 34);
        int sbTop = ch - sbH;
        if (rs->customStatus && ::IsWindow(rs->customStatus) &&
            (ChildRectInParentDiffers(rs->customStatus, root, 0, sbTop, cw, sbH) ||
             !::IsWindowVisible(rs->customStatus)))
        {
            ::SetWindowPos(rs->customStatus, HWND_TOP, 0, sbTop, cw, sbH,
                SWP_NOACTIVATE | SWP_SHOWWINDOW);
            ::InvalidateRect(rs->customStatus, nullptr, FALSE);
        }

        // Shrink the native panel to fit between the larger toolbar and status bar.
        if (rs->panel && ::IsWindow(rs->panel))
        {
            int panelTop = tbTop + tbH;
            int panelH = sbTop - panelTop;
            if (panelH > DP(root, 120))
            {
                RECT pr = {};
                ::GetWindowRect(rs->panel, &pr);
                POINT pt = { pr.left, pr.top };
                ::ScreenToClient(root, &pt);
                int pw = pr.right - pr.left;
                int ph = pr.bottom - pr.top;
                if (std::abs(pt.y - panelTop) > 1 || std::abs(ph - panelH) > 1 || std::abs(pw - cw) > 1)
                {
                    ::SetWindowPos(rs->panel, nullptr, 0, panelTop, cw, panelH,
                        SWP_NOZORDER | SWP_NOACTIVATE);
                    ::InvalidateRect(rs->panel, nullptr, FALSE);
                }
            }
        }

        // Keep main list view transparent so ambient/wallpaper shows through.
        if (rs->listView && ::IsWindow(rs->listView))
        {
            DWORD_PTR ex = static_cast<DWORD_PTR>(::SendMessageW(rs->listView, LVM_GETEXTENDEDLISTVIEWSTYLE, 0, 0));
            DWORD_PTR want = (ex & ~static_cast<DWORD_PTR>(LVS_EX_TRANSPARENTBKGND | LVS_EX_DOUBLEBUFFER)) |
                LVS_EX_FULLROWSELECT;
            if (want != ex)
            {
                ::SendMessageW(rs->listView, LVM_SETEXTENDEDLISTVIEWSTYLE, 0, static_cast<LPARAM>(want));
                ::InvalidateRect(rs->listView, nullptr, TRUE);
            }
            SyncListBackdropImage(rs->listView);
        }

        // Bandizip-style navigation tree pane on the left of the file list.
        EnsureTreePane(root, rs, forceTreeRefresh);
        // Keep complete date+time strings (YYYY-MM-DD HH:MM:SS) visible.
        EnsureListTimeColumnWidths(root, rs);

        unsigned long long sig = ComputeToolbarSignature(rs);
        if (sig != rs->tbSig)
        {
            rs->tbSig = sig;
            if (rs->customToolbar && ::IsWindow(rs->customToolbar))
            {
                ::InvalidateRect(rs->customToolbar, nullptr, FALSE);
            }
        }

        RefreshStatusText(rs);
        if (rs->customStatus && ::IsWindow(rs->customStatus))
        {
            std::wstring* prev = reinterpret_cast<std::wstring*>(::GetPropW(root, L"NanaZipAppleLastStatus"));
            if (!prev)
            {
                prev = new std::wstring();
                ::SetPropW(root, L"NanaZipAppleLastStatus", prev);
            }
            if (*prev != rs->statusText)
            {
                *prev = rs->statusText;
                ::InvalidateRect(rs->customStatus, nullptr, FALSE);
            }
        }

        SyncBorderOverlay(root);
        rs->settingUp = false;
        UpdateInitRetryTimer(root, rs);
    }

    // Keep the path box inside the 24-DIP ReBar band. The native layout only
    // sizes the band height, so a combo font change can make the edit spill
    // past the band and get clipped by the file panes below.
    void LayoutPathBar(HWND rebar)
    {
        if (!rebar || !::IsWindow(rebar)) return;
        RECT rc = {};
        ::GetClientRect(rebar, &rc);
        int bandH = rc.bottom - rc.top;
        if (bandH <= 0) return;
        HWND combo = nullptr;
        for (HWND c = ::GetWindow(rebar, GW_CHILD); c; c = ::GetWindow(c, GW_HWNDNEXT))
        {
            if (ClassEquals(c, L"ComboBoxEx32")) { combo = c; break; }
        }
        if (!combo) return;
        RECT wr = {};
        ::GetWindowRect(combo, &wr);
        POINT pt = { wr.left, wr.top };
        ::ScreenToClient(rebar, &pt);
        int w = wr.right - wr.left;
        if (w <= 0) return;
        int margin = bandH >= 18 ? 1 : 0;
        int targetH = bandH - margin * 2;
        if (targetH < 16) { margin = 0; targetH = bandH; }
        if (pt.y != margin || (wr.bottom - wr.top) != targetH)
        {
            ::SetWindowPos(combo, nullptr, pt.x, margin, w, targetH,
                SWP_NOZORDER | SWP_NOACTIVATE);
        }
        if (AppleData* d = GetData(combo)) UpdateRoundRegion(combo, d, 64);
        for (HWND c = ::GetWindow(combo, GW_CHILD); c; c = ::GetWindow(c, GW_HWNDNEXT))
        {
            if (AppleData* d2 = GetData(c)) UpdateRoundRegion(c, d2, 64);
        }
    }

    void AttachMainChild(HWND h, HWND root)
    {
        AppleData* rd = GetData(root);
        RootState* rs = rd ? rd->rs : nullptr;
        std::wstring cls = GetClassNameStr(h);
        HWND parent = ::GetParent(h);

        if (cls == L"ToolbarWindow32")
        {
            if (parent == root && ::GetDlgCtrlID(h) == 0)
            {
                AttachSub(h, AppleKind::OrigToolbar);
                if (rs) rs->origToolbar = h;
                ::ShowWindow(h, SW_HIDE);
                if (root) RequestRootSync(root);
            }
            else
            {
                SetControlFont(h, 12, 400);
            }
            return;
        }
        if (cls == L"msctls_statusbar32" && ::GetDlgCtrlID(h) == 1004)
        {
            AttachSub(h, AppleKind::OrigStatus);
            if (rs) rs->origStatus = h;
            ::ShowWindow(h, SW_HIDE);
            if (root) RequestRootSync(root);
            return;
        }
        if (cls == L"NanaZip::Panel" && parent == root)
        {
            AttachSub(h, AppleKind::Panel);
            if (rs) rs->panel = h;
            if (root) RequestRootSync(root);
            return;
        }
        if (cls == L"SysListView32")
        {
            std::wstring pcls = parent ? GetClassNameStr(parent) : std::wstring();
            if (pcls == L"NanaZip::Panel")
            {
                AttachSub(h, AppleKind::ListViewMain);
                LONG_PTR ex = ::GetWindowLongPtrW(h, GWL_EXSTYLE);
                ex &= ~(WS_EX_CLIENTEDGE | WS_EX_STATICEDGE);
                ::SetWindowLongPtrW(h, GWL_EXSTYLE, ex);
                DWORD_PTR lex = static_cast<DWORD_PTR>(::SendMessageW(h, LVM_GETEXTENDEDLISTVIEWSTYLE, 0, 0));
                lex &= ~static_cast<DWORD_PTR>(LVS_EX_TRANSPARENTBKGND | LVS_EX_DOUBLEBUFFER);
                lex |= LVS_EX_FULLROWSELECT;
                ::SendMessageW(h, LVM_SETEXTENDEDLISTVIEWSTYLE, 0, static_cast<LPARAM>(lex));
                SetControlFont(h, 14, 400);
                ::SendMessageW(h, LVM_SETTEXTCOLOR, 0, static_cast<LPARAM>(kText));
                if (rs) rs->listView = h;
                SyncListBackdropImage(h);
                return;
            }
            return;
        }
        if (cls == L"SysHeader32")
        {
            SetControlFont(h, 13, 600);
            return;
        }
        if (cls == L"ReBarWindow32" && parent && GetClassNameStr(parent) == L"NanaZip::Panel")
        {
            AttachSub(h, AppleKind::ReBar);
            if (rs) rs->rebar = h;
            return;
        }
        if (cls == L"ComboBoxEx32")
        {
            AppleData* d = AttachSub(h, AppleKind::PathCombo);
            LONG_PTR st = ::GetWindowLongPtrW(h, GWL_STYLE);
            st &= ~WS_BORDER;
            ::SetWindowLongPtrW(h, GWL_STYLE, st);
            LONG_PTR ex = ::GetWindowLongPtrW(h, GWL_EXSTYLE);
            ex &= ~WS_EX_CLIENTEDGE;
            ::SetWindowLongPtrW(h, GWL_EXSTYLE, ex);
#ifndef CBES_EX_NOEDITIMAGE
#define CBES_EX_NOEDITIMAGE 0x00000001
#endif
#ifndef CBES_EX_NOEDITIMAGEINDENT
#define CBES_EX_NOEDITIMAGEINDENT 0x00000002
#endif
            DWORD exStyle = CBES_EX_NOEDITIMAGE | CBES_EX_NOEDITIMAGEINDENT;
            ::SendMessageW(h, CBEM_SETEXTENDEDSTYLE, exStyle, exStyle);
            d->font = GetUiFont(h, 13, 400);
            ::SendMessageW(h, WM_SETFONT, reinterpret_cast<WPARAM>(d->font), TRUE);
            UpdateRoundRegion(h, d, 64);
            EnsurePathTooltip(root, h);
            // The inner ComboBox and Edit are owned by ComboBoxEx and are not
            // always seen as independent top-level children; attach them here
            // so the whole path bar shares the same styling and input logic.
            for (HWND cc = ::GetWindow(h, GW_CHILD); cc; cc = ::GetWindow(cc, GW_HWNDNEXT))
            {
                AttachMainChild(cc, root);
                for (HWND gc = ::GetWindow(cc, GW_CHILD); gc; gc = ::GetWindow(gc, GW_HWNDNEXT))
                    AttachMainChild(gc, root);
            }
            if (parent && ClassEquals(parent, L"ReBarWindow32")) LayoutPathBar(parent);
            return;
        }
        if (cls == L"ComboBox")
        {
            for (HWND c = ::GetWindow(h, GW_CHILD); c; c = ::GetWindow(c, GW_HWNDNEXT))
            {
                SetControlFont(c, 13, 400);
            }
            if (parent && ClassEquals(parent, L"ComboBoxEx32"))
            {
                AppleData* d = AttachSub(h, AppleKind::PathComboInner);
                LONG_PTR st = ::GetWindowLongPtrW(h, GWL_STYLE);
                st &= ~WS_BORDER;
                ::SetWindowLongPtrW(h, GWL_STYLE, st);
                LONG_PTR ex = ::GetWindowLongPtrW(h, GWL_EXSTYLE);
                ex &= ~WS_EX_CLIENTEDGE;
                ::SetWindowLongPtrW(h, GWL_EXSTYLE, ex);
                d->font = GetUiFont(h, 13, 400);
                ::SendMessageW(h, WM_SETFONT, reinterpret_cast<WPARAM>(d->font), TRUE);
                UpdateRoundRegion(h, d, 64);
                EnsurePathTooltip(root, h);
                return;
            }
            SetControlFont(h, 14, 400);
            return;
        }
        if (cls == L"Edit")
        {
            if (parent && ClassEquals(parent, L"ComboBox"))
            {
                HWND gp = ::GetParent(parent);
                if (gp && ClassEquals(gp, L"ComboBoxEx32"))
                {
                    AppleData* d = AttachSub(h, AppleKind::PathEdit);
                    LONG_PTR st = ::GetWindowLongPtrW(h, GWL_STYLE);
                    st &= ~WS_BORDER;
                    ::SetWindowLongPtrW(h, GWL_STYLE, st);
                    LONG_PTR ex = ::GetWindowLongPtrW(h, GWL_EXSTYLE);
                    ex &= ~WS_EX_CLIENTEDGE;
                    ::SetWindowLongPtrW(h, GWL_EXSTYLE, ex);
                    d->font = GetUiFont(h, 13, 400);
                    ::SendMessageW(h, WM_SETFONT, reinterpret_cast<WPARAM>(d->font), TRUE);
                    ::SendMessageW(h, EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN,
                        MAKELPARAM(DP(h, 8), DP(h, 4)));
                    ::SendMessageW(h, EM_SETCUEBANNER, TRUE,
                        reinterpret_cast<LPARAM>(L"输入文件夹或压缩包路径，按回车直达"));
                    EnsurePathTooltip(root, h);
                    return;
                }
            }
            SetControlFont(h, 14, 400);
            return;
        }
    }

    // ---------------------------------------------------------------------
    // Dialog attachments
    // ---------------------------------------------------------------------

    bool HasOptionsTab(HWND h)
    {
        if (!h) return false;
        HWND tab = ::GetDlgItem(h, 12320);
        return tab && GetClassNameStr(tab) == L"SysTabControl32";
    }

    bool IsCompressDialogWindow(HWND h)
    {
        if (!h) return false;
        if (::GetDlgItem(h, 4001) && ::GetDlgItem(h, 130)) return true;
        std::wstring title = GetTextOf(h);
        return title == L"添加到压缩包" || title == L"Add to Archive";
    }

    bool IsOptionsSheetWindow(HWND h)
    {
        return HasOptionsTab(h);
    }

    void AttachDialogControl(HWND c)
    {
        if (!c) return;
        std::wstring cls = GetClassNameStr(c);
        if (cls == L"#32770") return;

        if (cls == L"Button")
        {
            LONG_PTR style = ::GetWindowLongPtrW(c, GWL_STYLE);
            UINT type = static_cast<UINT>(style & BS_TYPEMASK);
            AppleKind kind = AppleKind::ButtonPush;
            if (type == BS_GROUPBOX) kind = AppleKind::ButtonGroup;
            else if (type == BS_RADIOBUTTON || type == BS_AUTORADIOBUTTON) kind = AppleKind::ButtonRadio;
            else if (type == BS_CHECKBOX || type == BS_AUTOCHECKBOX ||
                     type == BS_3STATE || type == BS_AUTO3STATE) kind = AppleKind::ButtonCheck;

            AppleData* d = AttachSub(c, kind);
            if (d->kind == AppleKind::None) d->kind = kind;

            if (d->kind == AppleKind::ButtonGroup)
            {
                UpdateButtonRegion(c, d);
            }
            else if (d->kind == AppleKind::ButtonPush)
            {
                if (::GetDlgCtrlID(c) == 2512) d->forcePrimary = true;
                UpdateButtonRegion(c, d);
                d->font = GetUiFont(c, 13, 600);
            }
            else
            {
                d->font = GetUiFont(c, 12, 400);
            }
            return;
        }
        if (cls == L"Static")
        {
            LONG_PTR style = ::GetWindowLongPtrW(c, GWL_STYLE);
            if (style & (SS_ICON | SS_BITMAP | SS_OWNERDRAW)) return;
            AppleData* d = AttachSub(c, AppleKind::Static);
            int weight = (::GetDlgCtrlID(c) == 65535) ? 600 : 400;
            d->font = GetUiFont(c, 11, weight);
            return;
        }
        if (cls == L"Edit")
        {
            AppleData* d = AttachSub(c, AppleKind::EditCtl);
            LONG_PTR style = ::GetWindowLongPtrW(c, GWL_STYLE);
            style &= ~WS_BORDER;
            ::SetWindowLongPtrW(c, GWL_STYLE, style);
            LONG_PTR ex = ::GetWindowLongPtrW(c, GWL_EXSTYLE);
            ex &= ~WS_EX_CLIENTEDGE;
            ::SetWindowLongPtrW(c, GWL_EXSTYLE, ex);
            ::SendMessageW(c, EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN,
                MAKELPARAM(DP(c, 6), DP(c, 6)));
            d->font = GetUiFont(c, 13, 400);
            ::SendMessageW(c, WM_SETFONT, reinterpret_cast<WPARAM>(d->font), TRUE);
            UpdateRoundRegion(c, d, 6);
            return;
        }
        if (cls == L"SysTabControl32")
        {
            AppleData* d = AttachSub(c, AppleKind::Tab);
            d->font = GetUiFont(c, 12, 400);
            UpdateTabRegion(c, d);
            return;
        }
        if (cls == L"SysListView32")
        {
            AppleData* d = AttachSub(c, AppleKind::ListViewPage);
            LONG_PTR ex = ::GetWindowLongPtrW(c, GWL_EXSTYLE);
            ex &= ~(WS_EX_CLIENTEDGE | WS_EX_STATICEDGE);
            ::SetWindowLongPtrW(c, GWL_EXSTYLE, ex);
            LONG_PTR st = ::GetWindowLongPtrW(c, GWL_STYLE);
            st &= ~WS_BORDER;
            ::SetWindowLongPtrW(c, GWL_STYLE, st);
            DWORD_PTR lex = static_cast<DWORD_PTR>(::SendMessageW(c, LVM_GETEXTENDEDLISTVIEWSTYLE, 0, 0));
            lex |= LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER;
            ::SendMessageW(c, LVM_SETEXTENDEDLISTVIEWSTYLE, 0, static_cast<LPARAM>(lex));
            SetControlFont(c, 12, 400);
            ::SendMessageW(c, LVM_SETBKCOLOR, 0, static_cast<LPARAM>(kWhite));
            ::SendMessageW(c, LVM_SETTEXTCOLOR, 0, static_cast<LPARAM>(kText));
            UpdateRoundRegion(c, d, 8);
            return;
        }
        if (cls == L"SysHeader32")
        {
            SetControlFont(c, 11, 600);
            return;
        }
        if (cls == L"ComboBox" || cls == L"ComboBoxEx32")
        {
            AppleData* d = AttachSub(c, AppleKind::ComboCtl);
            LONG_PTR st = ::GetWindowLongPtrW(c, GWL_STYLE);
            st &= ~WS_BORDER;
            ::SetWindowLongPtrW(c, GWL_STYLE, st);
            LONG_PTR ex = ::GetWindowLongPtrW(c, GWL_EXSTYLE);
            ex &= ~WS_EX_CLIENTEDGE;
            ::SetWindowLongPtrW(c, GWL_EXSTYLE, ex);
            d->font = GetUiFont(c, 12, 400);
            ::SendMessageW(c, WM_SETFONT, reinterpret_cast<WPARAM>(d->font), TRUE);
            for (HWND cc = ::GetWindow(c, GW_CHILD); cc; cc = ::GetWindow(cc, GW_HWNDNEXT))
            {
                ::SendMessageW(cc, WM_SETFONT, reinterpret_cast<WPARAM>(d->font), TRUE);
                if (ClassEquals(cc, L"Edit"))
                {
                    LONG_PTR cst = ::GetWindowLongPtrW(cc, GWL_STYLE);
                    cst &= ~WS_BORDER;
                    ::SetWindowLongPtrW(cc, GWL_STYLE, cst);
                    ::SendMessageW(cc, EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN,
                        MAKELPARAM(DP(cc, 6), DP(cc, 2)));
                }
            }
            UpdateRoundRegion(c, d, 7);
            return;
        }
    }

    void AttachDialogCommon(HWND h, AppleKind kind)
    {
        EnsureData(h, kind);
        LONG_PTR style = ::GetWindowLongPtrW(h, GWL_STYLE);
        if (!(style & WS_CLIPCHILDREN))
        {
            ::SetWindowLongPtrW(h, GWL_STYLE, style | WS_CLIPCHILDREN);
        }
        ApplyDwmApple(h);
        for (HWND c = ::GetWindow(h, GW_CHILD); c; c = ::GetWindow(c, GW_HWNDNEXT))
        {
            if (::GetParent(c) == h) AttachDialogControl(c);
        }
    }

    // ---------------------------------------------------------------------
    // Subclass proc
    // ---------------------------------------------------------------------

    LRESULT CALLBACK AppleSubclassProc(
        HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam,
        UINT_PTR uIdSubclass, DWORD_PTR dwRefData)
    {
        AppleData* d = GetData(hWnd);
        if (!d)
        {
            return ::DefSubclassProc(hWnd, uMsg, wParam, lParam);
        }

        AppleKind kind = d->kind;

        // ---- Direct-path input helpers (path bar) ----
        // A single click on the path bar focuses the edit box and selects the
        // whole current path, so the user can immediately type/paste a folder
        // or archive path and press Enter to jump there.
        if (kind == AppleKind::PathEdit && uMsg == WM_SETFOCUS)
        {
            LRESULT res = ::DefSubclassProc(hWnd, uMsg, wParam, lParam);
            ::SendMessageW(hWnd, EM_SETSEL, 0, -1);
            return res;
        }
        if (uMsg == WM_KEYDOWN && wParam == L'L' && (::GetKeyState(VK_CONTROL) & 0x8000) &&
            (kind == AppleKind::PathEdit || kind == AppleKind::ListViewMain))
        {
            if (kind == AppleKind::PathEdit)
            {
                ::SendMessageW(hWnd, EM_SETSEL, 0, -1);
                return 0;
            }
            HWND root = ::GetAncestor(hWnd, GA_ROOT);
            HWND edit = TreeFindAddressEdit(root);
            if (edit)
            {
                ::SetFocus(edit);
                ::SendMessageW(edit, EM_SETSEL, 0, -1);
                return 0;
            }
        }
        if (uMsg == WM_LBUTTONDOWN &&
            (kind == AppleKind::PathEdit || kind == AppleKind::PathCombo || kind == AppleKind::PathComboInner))
        {
            bool onArrow = false;
            if (kind == AppleKind::PathComboInner)
            {
                RECT cr = {};
                ::GetClientRect(hWnd, &cr);
                onArrow = GET_X_LPARAM(lParam) >= cr.right - DP(hWnd, 22);
            }
            if (!onArrow)
            {
                if (kind == AppleKind::PathEdit)
                {
                    if (::GetFocus() != hWnd)
                    {
                        ::SetFocus(hWnd);
                        ::SendMessageW(hWnd, EM_SETSEL, 0, -1);
                        return 0;
                    }
                }
                else
                {
                    HWND root = ::GetAncestor(hWnd, GA_ROOT);
                    HWND edit = TreeFindAddressEdit(root);
                    if (edit && ::GetFocus() != edit)
                    {
                        ::SetFocus(edit);
                        ::SendMessageW(edit, EM_SETSEL, 0, -1);
                        return 0;
                    }
                }
            }
        }
        if (kind == AppleKind::PathEdit && uMsg == WM_KEYDOWN && wParam == VK_RETURN)
        {
            // Explorer's "Copy as path" wraps paths in quotes; trim spaces and
            // surrounding quotes before the panel's normal Enter navigation.
            wchar_t buf[4096] = {};
            int n = ::GetWindowTextW(hWnd, buf, 4095);
            if (n > 0)
            {
                std::wstring s(buf, n);
                auto isSpace = [](wchar_t ch)
                {
                    return ch == L' ' || ch == L'\t' || ch == L'\r' || ch == L'\n' || ch == L'\u3000';
                };
                size_t a = 0;
                while (a < s.size() && isSpace(s[a])) ++a;
                size_t b = s.size();
                while (b > a && isSpace(s[b - 1])) --b;
                s = s.substr(a, b - a);
                if (s.size() >= 2 &&
                    ((s.front() == L'"' && s.back() == L'"') ||
                     (s.front() == L'\'' && s.back() == L'\'')))
                {
                    s = s.substr(1, s.size() - 2);
                }
                if (!s.empty() && s != std::wstring(buf, n))
                {
                    // Update the outer ComboBoxEx so its internal text (used by
                    // the CBN_SELENDOK notification) matches the cleaned path.
                    HWND combo = ::GetParent(hWnd);
                    HWND outer = combo ? ::GetParent(combo) : nullptr;
                    if (outer && ClassEquals(outer, L"ComboBoxEx32"))
                        ::SetWindowTextW(outer, s.c_str());
                    else
                        ::SetWindowTextW(hWnd, s.c_str());
                }
            }
        }

        // ---- Messages handled before the original window proc ----
        switch (uMsg)
        {
        case WM_ERASEBKGND:
            if (kind == AppleKind::ListViewMain)
            {
                // The list view paints its cached backdrop bitmap natively;
                // avoid an extra GDI+ pass on the window DC during scrolling.
                SyncListBackdropImage(hWnd);
                return 1;
            }
            switch (kind)
            {
            case AppleKind::Root:
            case AppleKind::Panel:
            case AppleKind::ReBar:
                PaintMainBackdrop(hWnd, reinterpret_cast<HDC>(wParam));
                return 1;
            case AppleKind::DialogSheet:
            case AppleKind::DialogPage:
            case AppleKind::DialogCompress:
            case AppleKind::ButtonPush:
            case AppleKind::ButtonCheck:
            case AppleKind::ButtonRadio:
            case AppleKind::ButtonGroup:
            case AppleKind::Static:
            case AppleKind::Tab:
                return 1;
            default:
                break;
            }
            break;

        case WM_PRINTCLIENT:
            if (kind == AppleKind::Root || kind == AppleKind::Panel ||
                kind == AppleKind::ReBar)
            {
                HDC pdc = reinterpret_cast<HDC>(wParam);
                PaintMainBackdrop(hWnd, pdc);
                if (kind == AppleKind::ReBar) PaintPathBarChrome(hWnd, pdc);
                return 1;
            }
            if (kind == AppleKind::ListViewMain)
            {
                // The list prints its LVM_SETBKIMAGE backdrop and items itself.
                return DefSubclassProc(hWnd, uMsg, wParam, lParam);
            }
            break;

        case WM_PAINT:
            switch (kind)
            {
            case AppleKind::Root:
            case AppleKind::Panel:
            {
                PAINTSTRUCT ps;
                HDC dc = ::BeginPaint(hWnd, &ps);
                PaintMainBackdrop(hWnd, dc);
                ::EndPaint(hWnd, &ps);
                if (kind == AppleKind::Root)
                {
                    SyncBorderOverlay(hWnd);
                }
                return 0;
            }
            case AppleKind::ReBar:
            {
                PAINTSTRUCT ps;
                HDC dc = ::BeginPaint(hWnd, &ps);
                PaintMainBackdrop(hWnd, dc);
                PaintPathBarChrome(hWnd, dc);
                ::EndPaint(hWnd, &ps);
                return 0;
            }
            case AppleKind::ListViewMain:
            {
                // LVS_EX_DOUBLEBUFFER makes the native ListView skip its
                // LVM_SETBKIMAGE backdrop in the back buffer (rows turn white
                // while scrolling). Double-buffer the whole client here
                // instead: paint the cached backdrop, let the native list
                // draw items over it, then blit the finished frame at once.
                PAINTSTRUCT ps;
                HDC dc = ::BeginPaint(hWnd, &ps);
                SyncListBackdropImage(hWnd);
                RECT cr = {};
                ::GetClientRect(hWnd, &cr);
                int w = cr.right - cr.left;
                int hh = cr.bottom - cr.top;
                if (w > 0 && hh > 0)
                {
                    auto& entry = g_ListBackdrops[hWnd];
                    if (!entry.scratchDc || entry.scratchWidth != w || entry.scratchHeight != hh)
                    {
                        if (entry.scratchDc)
                        {
                            if (entry.scratchOldBitmap)
                            {
                                ::SelectObject(entry.scratchDc, entry.scratchOldBitmap);
                            }
                            ::DeleteDC(entry.scratchDc);
                            entry.scratchDc = nullptr;
                        }
                        if (entry.scratchBitmap)
                        {
                            ::DeleteObject(entry.scratchBitmap);
                            entry.scratchBitmap = nullptr;
                        }
                        entry.scratchOldBitmap = nullptr;
                        entry.scratchWidth = 0;
                        entry.scratchHeight = 0;
                        HDC mem = ::CreateCompatibleDC(dc);
                        HBITMAP bmp = mem ? ::CreateCompatibleBitmap(dc, w, hh) : nullptr;
                        if (mem && bmp)
                        {
                            entry.scratchDc = mem;
                            entry.scratchBitmap = bmp;
                            entry.scratchOldBitmap = ::SelectObject(mem, bmp);
                            entry.scratchWidth = w;
                            entry.scratchHeight = hh;
                        }
                        else
                        {
                            if (mem) ::DeleteDC(mem);
                            if (bmp) ::DeleteObject(bmp);
                        }
                    }
                    HDC mem = entry.scratchDc;
                    if (mem)
                    {
                        if (entry.fillDc)
                        {
                            ::BitBlt(mem, 0, 0, w, hh, entry.fillDc, 0, 0, SRCCOPY);
                        }
                        else
                        {
                            PaintMainBackdrop(hWnd, mem);
                        }
                        DefSubclassProc(
                            hWnd, WM_PRINTCLIENT, reinterpret_cast<WPARAM>(mem),
                            PRF_CLIENT | PRF_ERASEBKGND);
                        HWND header = reinterpret_cast<HWND>(
                            ::SendMessageW(hWnd, LVM_GETHEADER, 0, 0));
                        RECT hdr = {};
                        if (header)
                        {
                            ::GetWindowRect(header, &hdr);
                            ::MapWindowPoints(HWND_DESKTOP, hWnd, reinterpret_cast<POINT*>(&hdr), 2);
                        }
                        int saved = ::SaveDC(dc);
                        if (header)
                        {
                            ::ExcludeClipRect(dc, hdr.left, hdr.top, hdr.right, hdr.bottom);
                        }
                        ::IntersectClipRect(dc, ps.rcPaint.left, ps.rcPaint.top,
                            ps.rcPaint.right, ps.rcPaint.bottom);
                        ::BitBlt(dc, ps.rcPaint.left, ps.rcPaint.top,
                            ps.rcPaint.right - ps.rcPaint.left,
                            ps.rcPaint.bottom - ps.rcPaint.top,
                            mem, ps.rcPaint.left, ps.rcPaint.top, SRCCOPY);
                        ::RestoreDC(dc, saved);
                    }
                }
                ::EndPaint(hWnd, &ps);
                return 0;
            }
            case AppleKind::DialogSheet:
            {
                PAINTSTRUCT ps;
                HDC dc = ::BeginPaint(hWnd, &ps);
                PaintSheetDialog(hWnd, dc);
                ::EndPaint(hWnd, &ps);
                return 0;
            }
            case AppleKind::DialogPage:
            {
                PAINTSTRUCT ps;
                HDC dc = ::BeginPaint(hWnd, &ps);
                PaintPageDialog(hWnd, dc);
                ::EndPaint(hWnd, &ps);
                return 0;
            }
            case AppleKind::DialogCompress:
            {
                PAINTSTRUCT ps;
                HDC dc = ::BeginPaint(hWnd, &ps);
                PaintCompressDialog(hWnd, dc);
                ::EndPaint(hWnd, &ps);
                return 0;
            }
            case AppleKind::ButtonGroup:
            {
                PAINTSTRUCT ps;
                HDC dc = ::BeginPaint(hWnd, &ps);
                PaintGroupBox(hWnd, dc);
                ::EndPaint(hWnd, &ps);
                return 0;
            }
            case AppleKind::Static:
            {
                PAINTSTRUCT ps;
                HDC dc = ::BeginPaint(hWnd, &ps);
                PaintStatic(hWnd, dc, d);
                ::EndPaint(hWnd, &ps);
                return 0;
            }
            case AppleKind::ButtonPush:
            {
                PAINTSTRUCT ps;
                HDC dc = ::BeginPaint(hWnd, &ps);
                PaintPushButton(hWnd, dc, d);
                ::EndPaint(hWnd, &ps);
                return 0;
            }
            case AppleKind::ButtonCheck:
            case AppleKind::ButtonRadio:
            {
                PAINTSTRUCT ps;
                HDC dc = ::BeginPaint(hWnd, &ps);
                PaintCheckOrRadio(hWnd, dc, d, kind == AppleKind::ButtonRadio);
                ::EndPaint(hWnd, &ps);
                return 0;
            }
            case AppleKind::Tab:
            {
                PAINTSTRUCT ps;
                HDC dc = ::BeginPaint(hWnd, &ps);
                PaintTab(hWnd, dc, d);
                ::EndPaint(hWnd, &ps);
                return 0;
            }
            default:
                break;
            }
            break;

        case WM_CTLCOLOREDIT:
        case WM_CTLCOLORLISTBOX:
            if (kind == AppleKind::DialogSheet || kind == AppleKind::DialogPage || kind == AppleKind::DialogCompress)
            {
                HDC dc = reinterpret_cast<HDC>(wParam);
                ::SetTextColor(dc, kText);
                ::SetBkColor(dc, kWhite);
                return reinterpret_cast<LRESULT>(GetWhiteBrush());
            }
            break;
        case WM_CTLCOLORSTATIC:
        case WM_CTLCOLORBTN:
            if (kind == AppleKind::DialogSheet || kind == AppleKind::DialogPage || kind == AppleKind::DialogCompress)
            {
                HDC dc = reinterpret_cast<HDC>(wParam);
                COLORREF bg = kSurface;
                if (kind == AppleKind::DialogCompress && lParam)
                {
                    bg = GetDialogChildBackground(reinterpret_cast<HWND>(lParam));
                }
                ::SetTextColor(dc, kText2);
                ::SetBkColor(dc, bg);
                if (bg == kWhite) return reinterpret_cast<LRESULT>(GetWhiteBrush());
                if (bg == kDialogBg) return reinterpret_cast<LRESULT>(GetDialogBgBrush());
                return reinterpret_cast<LRESULT>(GetSurfaceBrush());
            }
            break;

        case WM_NOTIFY:
            if (kind == AppleKind::ListViewMain || kind == AppleKind::ListViewPage)
            {
                bool handled = false;
                LRESULT r = HandleListViewOwnNotify(hWnd, lParam, handled);
                if (handled) return r;
                r = HandleListOwnCustomDraw(hWnd, lParam, handled);
                if (handled) return r;
            }
            else if (kind == AppleKind::Panel || kind == AppleKind::DialogPage)
            {
                bool handled = false;
                LRESULT r = HandleListCustomDraw(lParam, handled);
                if (handled) return r;
            }
            break;

        case WM_MOVE:
            if (kind == AppleKind::Root)
            {
                SyncBorderOverlay(hWnd);
            }
            break;

        case WM_WINDOWPOSCHANGED:
            if (kind == AppleKind::Root)
            {
                SyncBorderOverlay(hWnd);
            }
            break;

        case WM_SIZE:
            if (kind == AppleKind::ButtonPush || kind == AppleKind::ButtonGroup)
            {
                UpdateButtonRegion(hWnd, d);
            }
            else if (kind == AppleKind::EditCtl)
            {
                UpdateRoundRegion(hWnd, d, 6);
            }
            else if (kind == AppleKind::ComboCtl)
            {
                UpdateRoundRegion(hWnd, d, 7);
            }
            else if (kind == AppleKind::ListViewPage)
            {
                UpdateRoundRegion(hWnd, d, 8);
            }
            else if (kind == AppleKind::PathCombo || kind == AppleKind::PathComboInner)
            {
                UpdateRoundRegion(hWnd, d, 64);
            }
            else if (kind == AppleKind::Tab)
            {
                UpdateTabRegion(hWnd, d);
                ::InvalidateRect(hWnd, nullptr, FALSE);
            }
            else if (kind == AppleKind::Root)
            {
                if (d->rs) RequestRootSync(hWnd);
                SyncBorderOverlay(hWnd);
            }
            break;

        case WM_DPICHANGED:
            if (kind == AppleKind::ButtonPush || kind == AppleKind::ButtonGroup)
            {
                UpdateButtonRegion(hWnd, d);
            }
            else if (kind == AppleKind::EditCtl)
            {
                UpdateRoundRegion(hWnd, d, 6);
            }
            else if (kind == AppleKind::ComboCtl)
            {
                UpdateRoundRegion(hWnd, d, 7);
            }
            else if (kind == AppleKind::ListViewPage)
            {
                UpdateRoundRegion(hWnd, d, 8);
            }
            else if (kind == AppleKind::PathCombo || kind == AppleKind::PathComboInner)
            {
                UpdateRoundRegion(hWnd, d, 64);
            }
            if (d->rs) RequestRootSync(hWnd);
            break;

        case WM_TIMER:
            if (kind == AppleKind::Root && wParam == kTimerId)
            {
                if (d->rs)
                {
                    // Startup-only retry: stop as soon as the native panel and
                    // custom chrome exist. Never runs as a steady-state poller.
                    d->rs->timerArmed = false;
                    if (d->rs->initRetryCount < kInitMaxRetries)
                        ++d->rs->initRetryCount;
                    EnsureRootChrome(hWnd);
                }
                return 0;
            }
            break;

        case WM_SHOWWINDOW:
            if (kind == AppleKind::Root)
            {
                SyncBorderOverlay(hWnd);
                break;
            }
            if ((kind == AppleKind::OrigToolbar || kind == AppleKind::OrigStatus) && wParam)
            {
                if (d->rs) RequestRootSync(d->rs->root);
                return 0;
            }
            break;

        case WM_WINDOWPOSCHANGING:
            if (kind == AppleKind::OrigToolbar || kind == AppleKind::OrigStatus)
            {
                WINDOWPOS* wp = reinterpret_cast<WINDOWPOS*>(lParam);
                if (wp) wp->flags &= ~SWP_SHOWWINDOW;
            }
            break;

        case WM_UAHDRAWMENU:
            if (kind == AppleKind::Root && ::GetMenu(hWnd))
            {
                PUAHMENU u = reinterpret_cast<PUAHMENU>(lParam);
                MENUBARINFO mbi = {};
                mbi.cbSize = sizeof(mbi);
                if (u && u->hdc && ::GetMenuBarInfo(hWnd, OBJID_MENU, 0, &mbi))
                {
                    RECT wr = {};
                    ::GetWindowRect(hWnd, &wr);
                    RECT mr = mbi.rcBar;
                    ::OffsetRect(&mr, -wr.left, -wr.top);
                    PaintMenuBar(u->hdc, hWnd, mr);
                }
                return TRUE;
            }
            break;

        case WM_UAHDRAWMENUITEM:
            if (kind == AppleKind::Root && ::GetMenu(hWnd))
            {
                PUAHDRAWMENUITEM item = reinterpret_cast<PUAHDRAWMENUITEM>(lParam);
                if (item) PaintMenuItem(hWnd, item);
                return TRUE;
            }
            break;

        case WM_UAHDESTROYWINDOW:
            // handled by DefWindowProc
            break;

        case kMsgSync:
            if (kind == AppleKind::Root)
            {
                if (d->rs) d->rs->syncPosted = false;
                EnsureRootChrome(hWnd);
                return 0;
            }
            break;

        case kMsgTreeRefresh:
            if (kind == AppleKind::Root)
            {
                if (d->rs)
                {
                    d->rs->forceTreeRefresh = true;
                    d->rs->syncPosted = false;
                }
                EnsureRootChrome(hWnd);
                return 0;
            }
            break;

        case WM_NCHITTEST:
            if (kind == AppleKind::Tab)
            {
                // SysTabControl32 reports HTTRANSPARENT for the area to the right
                // of its text-sized native items. Our equal-width painted
                // segments span the full strip, so claim that area explicitly;
                // otherwise real mouse clicks pass through to the dialog and
                // never reach the click remapping below.
                POINT pt = { GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
                ::ScreenToClient(hWnd, &pt);
                RECT cr = {};
                ::GetClientRect(hWnd, &cr);
                if (pt.x >= 0 && pt.x < cr.right && pt.y >= 0 && pt.y < DP(hWnd, 26))
                    return HTCLIENT;
            }
            break;

        case WM_GETDLGCODE:
            if (kind == AppleKind::Tab)
            {
                return DLGC_WANTARROWS | DLGC_WANTCHARS;
            }
            break;

        default:
            break;
        }

        // Handle hover tracking & button states for custom controls.
        switch (uMsg)
        {
        case WM_LBUTTONDOWN:
        case WM_LBUTTONUP:
        case WM_LBUTTONDBLCLK:
            if (kind == AppleKind::Tab)
            {
                // The tab strip is painted as equal-width full-width segments,
                // but the native tab items keep their text-sized rectangles.
                // Translate a click on the painted segment to the centre of the
                // matching native item and let the real tab control handle it
                // (so the property sheet receives the normal change sequence).
                RECT cr = {};
                ::GetClientRect(hWnd, &cr);
                int w = cr.right - cr.left;
                int count = static_cast<int>(::SendMessageW(hWnd, TCM_GETITEMCOUNT, 0, 0));
                if (count <= 0) count = 4;
                float scale = static_cast<float>(DpiOf(hWnd)) / 96.0f;
                int pad = static_cast<int>(2.0f * scale);
                int segW = std::max<int>(1, (w - 2 * pad) / count);
                int x = GET_X_LPARAM(lParam);
                int idx = (x < pad) ? 0 : (x - pad) / segW;
                if (idx >= 0 && idx < count)
                {
                    RECT ir = {};
                    if (::SendMessageW(hWnd, TCM_GETITEMRECT, static_cast<WPARAM>(idx), reinterpret_cast<LPARAM>(&ir)))
                    {
                        int cx = (ir.left + ir.right) / 2;
                        int cy = (ir.top + ir.bottom) / 2;
                        lParam = MAKELPARAM(cx, cy);
                    }
                }
            }
            break;
        case WM_MOUSEMOVE:
        {
            if (kind == AppleKind::ButtonPush || kind == AppleKind::ButtonCheck ||
                kind == AppleKind::ButtonRadio)
            {
                if (!d->tracking)
                {
                    TRACKMOUSEEVENT t = { sizeof(t), TME_LEAVE, hWnd, 0 };
                    ::TrackMouseEvent(&t);
                    d->tracking = true;
                }
                if (d->hover != 2)
                {
                    d->hover = 2;
                    ::InvalidateRect(hWnd, nullptr, FALSE);
                }
            }
            else if (kind == AppleKind::Tab)
            {
                if (!d->tracking)
                {
                    TRACKMOUSEEVENT t = { sizeof(t), TME_LEAVE, hWnd, 0 };
                    ::TrackMouseEvent(&t);
                    d->tracking = true;
                }
                RECT cr = {};
                ::GetClientRect(hWnd, &cr);
                int count = static_cast<int>(::SendMessageW(hWnd, TCM_GETITEMCOUNT, 0, 0));
                if (count <= 0) count = 4;
                int x = GET_X_LPARAM(lParam);
                int segW = std::max<int>(1, (cr.right - DP(hWnd, 4)) / count);
                int idx = (x - DP(hWnd, 2)) / segW;
                int newHover = (idx >= 0 && idx < count) ? idx + 1 : 0;
                if (newHover != d->hover)
                {
                    d->hover = newHover;
                    ::InvalidateRect(hWnd, nullptr, FALSE);
                }
            }
            break;
        }
        case WM_MOUSELEAVE:
            if (d->tracking || d->hover)
            {
                d->tracking = false;
                d->hover = 0;
                ::InvalidateRect(hWnd, nullptr, FALSE);
            }
            break;
        case WM_CAPTURECHANGED:
        case WM_KILLFOCUS:
        case WM_SETFOCUS:
            if (kind == AppleKind::ButtonPush || kind == AppleKind::Tab)
            {
                ::InvalidateRect(hWnd, nullptr, FALSE);
            }
            break;
        case WM_ENABLE:
            if (kind == AppleKind::ButtonPush || kind == AppleKind::ButtonGroup ||
                kind == AppleKind::ButtonCheck || kind == AppleKind::ButtonRadio)
            {
                ::InvalidateRect(hWnd, nullptr, FALSE);
            }
            break;
        case WM_SETTEXT:
        {
            LRESULT res = ::DefSubclassProc(hWnd, uMsg, wParam, lParam);
            if (kind == AppleKind::Tab)
            {
                ::InvalidateRect(hWnd, nullptr, FALSE);
            }
            else if (kind == AppleKind::Root)
            {
                // Folder/archive navigation updates the FM window title; use
                // that as the event that refreshes the left navigation tree.
                RequestRootSync(hWnd);
            }
            return res;
        }
        default:
            break;
        }

        LRESULT result = ::DefSubclassProc(hWnd, uMsg, wParam, lParam);

        // ---- Messages handled after the original window proc ----
        switch (uMsg)
        {
        case WM_SIZE:
            if (kind == AppleKind::ReBar)
            {
                LayoutPathBar(hWnd);
                ::InvalidateRect(hWnd, nullptr, FALSE);
            }
            else if (kind == AppleKind::ListViewMain)
            {
                SyncListBackdropImage(hWnd);
                ::InvalidateRect(hWnd, nullptr, FALSE);
            }
            break;
        case WM_WINDOWPOSCHANGED:
            if (kind == AppleKind::ListViewMain)
            {
                SyncListBackdropImage(hWnd);
            }
            break;
        case WM_LBUTTONDOWN:
        case WM_LBUTTONUP:
        case WM_LBUTTONDBLCLK:
        case WM_KEYUP:
        case BM_SETCHECK:
        case BM_SETSTATE:
        case BM_CLICK:
            if (kind == AppleKind::ButtonPush || kind == AppleKind::ButtonCheck ||
                kind == AppleKind::ButtonRadio || kind == AppleKind::Tab)
            {
                ::InvalidateRect(hWnd, nullptr, FALSE);
            }
            break;
        case WM_KEYDOWN:
            if (kind == AppleKind::ButtonPush || kind == AppleKind::ButtonCheck ||
                kind == AppleKind::ButtonRadio)
            {
                ::InvalidateRect(hWnd, nullptr, FALSE);
            }
            if (kind == AppleKind::ListViewMain && wParam == VK_F5)
            {
                HWND root = ::GetAncestor(hWnd, GA_ROOT);
                AppleData* rd = GetData(root);
                if (rd && rd->rs)
                {
                    rd->rs->forceTreeRefresh = true;
                    RequestRootSync(root);
                }
            }
            break;
        case WM_NCDESTROY:
        {
            if (kind == AppleKind::ListViewMain) ReleaseListBackdropImage(hWnd);
            if (kind == AppleKind::Root && d->rs)
            {
                ::KillTimer(hWnd, kTimerId);
                std::wstring* prev = reinterpret_cast<std::wstring*>(::GetPropW(hWnd, L"NanaZipAppleLastStatus"));
                if (prev)
                {
                    ::RemovePropW(hWnd, L"NanaZipAppleLastStatus");
                    delete prev;
                }
                delete d->rs;
                d->rs = nullptr;
            }
            ::RemovePropW(hWnd, kDataProp);
            delete d;
            break;
        }
        case WM_SETTINGCHANGE:
            if (kind == AppleKind::Root || kind == AppleKind::DialogSheet || kind == AppleKind::DialogCompress)
            {
                ApplyDwmApple(hWnd);
                if (kind == AppleKind::Root)
                {
                    if (d->rs) RequestRootSync(hWnd);
                }
                ::InvalidateRect(hWnd, nullptr, TRUE);
            }
            else if (kind == AppleKind::DialogPage)
            {
                ::InvalidateRect(hWnd, nullptr, TRUE);
            }
            break;
        case WM_NCPAINT:
        case WM_NCACTIVATE:
            if (kind == AppleKind::Root)
            {
                FixMenuBarLine(hWnd);
            }
            break;
        default:
            break;
        }
        (void)uIdSubclass;
        (void)dwRefData;
        return result;
    }

    // ---------------------------------------------------------------------
    // Entry points
    // ---------------------------------------------------------------------

    void AttachTopLevelDialog(HWND h, AppleKind kind)
    {
        AttachDialogCommon(h, kind);
        ::RedrawWindow(h, nullptr, nullptr,
            RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN);
    }

    void AttachPageDialog(HWND h)
    {
        AttachDialogCommon(h, AppleKind::DialogPage);
        ::RedrawWindow(h, nullptr, nullptr,
            RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN);
    }

    void OnWindowCreatedOrInit(HWND h)
    {
        if (!h) return;
        std::wstring cls = GetClassNameStr(h);
        AppleData* existing = GetData(h);
        if (existing)
        {
            // Dialogs may report WM_INITDIALOG before all child controls have
            // been created. Re-attach once the controls are present.
            if (cls == L"#32770" &&
                (existing->kind == AppleKind::DialogCompress ||
                 existing->kind == AppleKind::DialogSheet))
            {
                ::SetWindowSubclass(h, AppleSubclassProc, kSubclassId, 0);
                for (HWND c = ::GetWindow(h, GW_CHILD); c; c = ::GetWindow(c, GW_HWNDNEXT))
                {
                    if (::GetParent(c) == h) AttachDialogControl(c);
                }
                ::RedrawWindow(h, nullptr, nullptr,
                    RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN);
            }
            return;
        }

        if (cls == L"FM")
        {
            AppleData* d = EnsureData(h, AppleKind::Root);
            ::SetWindowSubclass(h, AppleSubclassProc, kSubclassId, 0);
            if (!d->rs)
            {
                d->rs = new RootState();
                d->rs->root = h;
                ApplyDwmApple(h);
                RequestRootSync(h);
            }
            return;
        }

        if (cls == L"#32770")
        {
            LONG_PTR style = ::GetWindowLongPtrW(h, GWL_STYLE);
            if (!(style & WS_CHILD))
            {
                HWND owner = ::GetWindow(h, GW_OWNER);
                if (IsOptionsSheetWindow(h))
                {
                    ::SetWindowSubclass(h, AppleSubclassProc, kSubclassId, 0);
                    AttachTopLevelDialog(h, AppleKind::DialogSheet);
                }
                else if (IsCompressDialogWindow(h))
                {
                    ::SetWindowSubclass(h, AppleSubclassProc, kSubclassId, 0);
                    AttachTopLevelDialog(h, AppleKind::DialogCompress);
                }
                else if (owner && HasOptionsTab(owner))
                {
                    ::SetWindowSubclass(h, AppleSubclassProc, kSubclassId, 0);
                    AttachPageDialog(h);
                }
            }
            else
            {
                HWND root = ::GetAncestor(h, GA_ROOT);
                if (root && root != h && HasOptionsTab(root))
                {
                    ::SetWindowSubclass(h, AppleSubclassProc, kSubclassId, 0);
                    AttachPageDialog(h);
                }
            }
            return;
        }

        // Child control in the classic file manager.
        HWND root = ::GetAncestor(h, GA_ROOT);
        if (root && root != h)
        {
            std::wstring rootCls = GetClassNameStr(root);
            if (rootCls == L"FM" && GetData(root))
            {
                AttachMainChild(h, root);
            }
        }
    }
}

EXTERN_C void MOAPI K7UserAppleThemeProcessWindow(
    _In_ HWND WindowHandle)
{
    OnWindowCreatedOrInit(WindowHandle);
}