/*
 * PROJECT:    NanaZip Platform User Library (K7User)
 * FILE:       K7UserWallpaper.cpp
 * PURPOSE:    Implementation for NanaZip file manager wallpaper support
 *
 * LICENSE:    The MIT License
 */

#include "K7UserPrivate.h"

#include <algorithm>
#include <string>
#include <vector>
#include <wchar.h>
#include <string.h>

#include <CommCtrl.h>

// The GDI+ headers pass NULL as an integer ARGB argument; newer MSVC
// standard headers define NULL as nullptr, which does not convert to
// ULONG_PTR. Restore the integer definition for this translation unit.
#undef NULL
#define NULL 0
#include <gdiplus.h>
#undef NULL
#define NULL nullptr

using std::min;
using std::max;

#pragma comment(lib, "gdiplus.lib")

namespace
{
    const wchar_t* const kRegistryPath = L"Software\\NanaZip\\FM";
    const wchar_t* const kRegistryValueName = L"Wallpaper";
    const wchar_t* const kRegistryVeilOpacityName = L"WallpaperVeilOpacity";
    const wchar_t* const kRegistryBorderStyleName = L"WindowBorderStyle";
    const wchar_t* const kRegistryBorderColorName = L"WindowBorderColor";

    const int kDefaultVeilOpacity = 89;
    const int kDefaultBorderStyle = 1;
    const COLORREF kDefaultBorderColor = RGB(120, 92, 255);

    const wchar_t* const kModernFileManagerClassName =
        L"NanaZip.Modern.FileManager";
    const wchar_t* const kClassicFileManagerClassName = L"FM";
    const wchar_t* const kPanelClassName = L"NanaZip::Panel";

    struct WALLPAPER_CONTEXT
    {
        bool Initialized = false;
        std::wstring Path;
        Gdiplus::Bitmap* SourceBitmap = nullptr;
        int SourceWidth = 0;
        int SourceHeight = 0;
        HDC MemoryDC = nullptr;
        HBITMAP MemoryBitmap = nullptr;
        HGDIOBJ OldBitmap = nullptr;
        int CachedWidth = 0;
        int CachedHeight = 0;
        int VeilOpacityPercent = kDefaultVeilOpacity;
        int DecorationStyle = kDefaultBorderStyle;
        COLORREF CustomBorderColor = kDefaultBorderColor;
    };

    WALLPAPER_CONTEXT g_Context;
    ULONG_PTR g_GdiplusToken = 0;

    static bool IsFileManagerClassName(
        _In_ const wchar_t* ClassName)
    {
        return 0 == std::wcscmp(ClassName, kModernFileManagerClassName) ||
            0 == std::wcscmp(ClassName, kClassicFileManagerClassName);
    }

    static bool IsWallpaperTargetClassName(
        _In_ const wchar_t* ClassName)
    {
        if (IsFileManagerClassName(ClassName))
        {
            return true;
        }

        if (0 == std::wcscmp(ClassName, kPanelClassName))
        {
            return true;
        }

        if (0 == _wcsicmp(ClassName, WC_LISTVIEWW))
        {
            return true;
        }

        return false;
    }

    static bool EnsureGdiplus()
    {
        if (g_GdiplusToken)
        {
            return true;
        }

        Gdiplus::GdiplusStartupInput Input;
        return Gdiplus::Ok == Gdiplus::GdiplusStartup(
            &g_GdiplusToken,
            &Input,
            nullptr);
    }

    static std::wstring ReadPathFromRegistry()
    {
        std::wstring Result;

        HKEY KeyHandle = nullptr;
        if (ERROR_SUCCESS != ::RegOpenKeyExW(
            HKEY_CURRENT_USER,
            kRegistryPath,
            0,
            KEY_READ,
            &KeyHandle))
        {
            return Result;
        }

        DWORD Type = 0;
        DWORD Size = 0;
        if (ERROR_SUCCESS == ::RegQueryValueExW(
            KeyHandle,
            kRegistryValueName,
            nullptr,
            &Type,
            nullptr,
            &Size) &&
            REG_SZ == Type &&
            Size > sizeof(wchar_t))
        {
            std::vector<wchar_t> Buffer(Size / sizeof(wchar_t) + 1, L'\0');
            if (ERROR_SUCCESS == ::RegQueryValueExW(
                KeyHandle,
                kRegistryValueName,
                nullptr,
                &Type,
                reinterpret_cast<LPBYTE>(Buffer.data()),
                &Size))
            {
                Result.assign(Buffer.data());
            }
        }

        ::RegCloseKey(KeyHandle);
        return Result;
    }

    static bool WritePathToRegistry(
        _In_ const std::wstring& Path)
    {
        HKEY KeyHandle = nullptr;
        if (ERROR_SUCCESS != ::RegCreateKeyExW(
            HKEY_CURRENT_USER,
            kRegistryPath,
            0,
            nullptr,
            0,
            KEY_SET_VALUE,
            nullptr,
            &KeyHandle,
            nullptr))
        {
            return false;
        }

        LSTATUS Status = ERROR_SUCCESS;
        if (Path.empty())
        {
            Status = ::RegDeleteValueW(KeyHandle, kRegistryValueName);
            if (ERROR_FILE_NOT_FOUND == Status)
            {
                Status = ERROR_SUCCESS;
            }
        }
        else
        {
            Status = ::RegSetValueExW(
                KeyHandle,
                kRegistryValueName,
                0,
                REG_SZ,
                reinterpret_cast<const BYTE*>(Path.c_str()),
                static_cast<DWORD>((Path.size() + 1) * sizeof(wchar_t)));
        }

        ::RegCloseKey(KeyHandle);
        return ERROR_SUCCESS == Status;
    }

    static DWORD ReadDwordFromRegistry(
        _In_ const wchar_t* ValueName,
        _In_ DWORD DefaultValue)
    {
        DWORD Result = DefaultValue;
        HKEY KeyHandle = nullptr;
        if (ERROR_SUCCESS != ::RegOpenKeyExW(
            HKEY_CURRENT_USER,
            kRegistryPath,
            0,
            KEY_READ,
            &KeyHandle))
        {
            return Result;
        }

        DWORD Type = 0;
        DWORD Size = sizeof(DWORD);
        DWORD Value = 0;
        if (ERROR_SUCCESS == ::RegQueryValueExW(
            KeyHandle,
            ValueName,
            nullptr,
            &Type,
            reinterpret_cast<LPBYTE>(&Value),
            &Size) &&
            REG_DWORD == Type &&
            sizeof(DWORD) == Size)
        {
            Result = Value;
        }

        ::RegCloseKey(KeyHandle);
        return Result;
    }

    static bool WriteDwordToRegistry(
        _In_ const wchar_t* ValueName,
        _In_ DWORD Value)
    {
        HKEY KeyHandle = nullptr;
        if (ERROR_SUCCESS != ::RegCreateKeyExW(
            HKEY_CURRENT_USER,
            kRegistryPath,
            0,
            nullptr,
            0,
            KEY_SET_VALUE,
            nullptr,
            &KeyHandle,
            nullptr))
        {
            return false;
        }

        LSTATUS Status = ::RegSetValueExW(
            KeyHandle,
            ValueName,
            0,
            REG_DWORD,
            reinterpret_cast<const BYTE*>(&Value),
            sizeof(Value));
        ::RegCloseKey(KeyHandle);
        return ERROR_SUCCESS == Status;
    }

    static int ClampPercent(int Value)
    {
        if (Value < 0) return 0;
        if (Value > 100) return 100;
        return Value;
    }

    static int ClampDecorationStyle(int Style)
    {
        if (Style < 0) return 0;
        if (Style > 7) return 7;
        return Style;
    }

    static void RedrawAllFileManagerWindows()
    {
        ::EnumWindows(
            [](
                _In_ HWND WindowHandle,
                _In_ LPARAM) -> BOOL
        {
            DWORD ProcessId = 0;
            ::GetWindowThreadProcessId(WindowHandle, &ProcessId);
            if (::GetCurrentProcessId() != ProcessId)
            {
                return TRUE;
            }

            wchar_t ClassName[128] = {};
            if (!::GetClassNameW(WindowHandle, ClassName, 128) ||
                !IsFileManagerClassName(ClassName))
            {
                return TRUE;
            }

            ::RedrawWindow(
                WindowHandle,
                nullptr,
                nullptr,
                RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN | RDW_UPDATENOW);

            return TRUE;
        },
        0);
    }

    static void ReleaseSourceBitmap()
    {
        if (g_Context.SourceBitmap)
        {
            delete g_Context.SourceBitmap;
            g_Context.SourceBitmap = nullptr;
        }

        g_Context.SourceWidth = 0;
        g_Context.SourceHeight = 0;
    }

    static void ReleaseScaledBitmap()
    {
        if (g_Context.MemoryDC)
        {
            if (g_Context.OldBitmap)
            {
                ::SelectObject(g_Context.MemoryDC, g_Context.OldBitmap);
                g_Context.OldBitmap = nullptr;
            }

            ::DeleteDC(g_Context.MemoryDC);
            g_Context.MemoryDC = nullptr;
        }

        if (g_Context.MemoryBitmap)
        {
            ::DeleteObject(g_Context.MemoryBitmap);
            g_Context.MemoryBitmap = nullptr;
        }

        g_Context.CachedWidth = 0;
        g_Context.CachedHeight = 0;
    }

    static bool LoadSourceBitmap(
        _In_ const std::wstring& Path)
    {
        ReleaseSourceBitmap();

        if (Path.empty())
        {
            return false;
        }

        DWORD Attributes = ::GetFileAttributesW(Path.c_str());
        if (INVALID_FILE_ATTRIBUTES == Attributes ||
            (Attributes & FILE_ATTRIBUTE_DIRECTORY))
        {
            return false;
        }

        if (!EnsureGdiplus())
        {
            return false;
        }

        Gdiplus::Bitmap* Bitmap = Gdiplus::Bitmap::FromFile(Path.c_str(), FALSE);
        if (!Bitmap)
        {
            return false;
        }

        if (Gdiplus::Ok != Bitmap->GetLastStatus() ||
            0 == Bitmap->GetWidth() ||
            0 == Bitmap->GetHeight())
        {
            delete Bitmap;
            return false;
        }

        Gdiplus::Bitmap* Clone = Bitmap->Clone(
            0,
            0,
            static_cast<INT>(Bitmap->GetWidth()),
            static_cast<INT>(Bitmap->GetHeight()),
            PixelFormat32bppPARGB);
        delete Bitmap;

        if (!Clone || Gdiplus::Ok != Clone->GetLastStatus())
        {
            if (Clone)
            {
                delete Clone;
            }

            return false;
        }

        g_Context.SourceBitmap = Clone;
        g_Context.SourceWidth = static_cast<int>(Clone->GetWidth());
        g_Context.SourceHeight = static_cast<int>(Clone->GetHeight());
        return true;
    }

    static bool EnsureScaledBitmap(
        _In_ int Width,
        _In_ int Height)
    {
        if (!g_Context.SourceBitmap || Width <= 0 || Height <= 0)
        {
            return false;
        }

        if (g_Context.MemoryDC &&
            g_Context.CachedWidth == Width &&
            g_Context.CachedHeight == Height)
        {
            return true;
        }

        ReleaseScaledBitmap();

        HDC ScreenDC = ::GetDC(nullptr);
        HDC MemoryDC = ::CreateCompatibleDC(ScreenDC);
        if (ScreenDC)
        {
            ::ReleaseDC(nullptr, ScreenDC);
        }

        if (!MemoryDC)
        {
            return false;
        }

        BITMAPINFO Info = {};
        Info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        Info.bmiHeader.biWidth = Width;
        Info.bmiHeader.biHeight = -Height;
        Info.bmiHeader.biPlanes = 1;
        Info.bmiHeader.biBitCount = 32;
        Info.bmiHeader.biCompression = BI_RGB;

        void* Bits = nullptr;
        HBITMAP DIB = ::CreateDIBSection(
            MemoryDC,
            &Info,
            DIB_RGB_COLORS,
            &Bits,
            nullptr,
            0);
        if (!DIB)
        {
            ::DeleteDC(MemoryDC);
            return false;
        }

        HGDIOBJ OldObject = ::SelectObject(MemoryDC, DIB);

        {
            Gdiplus::Graphics Graphics(MemoryDC);
            Graphics.SetCompositingMode(Gdiplus::CompositingModeSourceCopy);
            Graphics.SetInterpolationMode(
                Gdiplus::InterpolationModeHighQualityBicubic);
            Graphics.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHighQuality);
            Graphics.SetSmoothingMode(Gdiplus::SmoothingModeHighQuality);

            Gdiplus::SolidBrush BlackBrush(Gdiplus::Color(255, 0, 0, 0));
            Graphics.FillRectangle(&BlackBrush, 0, 0, Width, Height);

            double ScaleX =
                static_cast<double>(Width) / g_Context.SourceWidth;
            double ScaleY =
                static_cast<double>(Height) / g_Context.SourceHeight;
            double Scale = (std::max)(ScaleX, ScaleY);

            int DrawWidth = static_cast<int>(
                g_Context.SourceWidth * Scale + 0.5);
            int DrawHeight = static_cast<int>(
                g_Context.SourceHeight * Scale + 0.5);
            if (DrawWidth < Width)
            {
                DrawWidth = Width;
            }
            if (DrawHeight < Height)
            {
                DrawHeight = Height;
            }

            int OffsetX = (Width - DrawWidth) / 2;
            int OffsetY = (Height - DrawHeight) / 2;

            Graphics.DrawImage(
                g_Context.SourceBitmap,
                Gdiplus::Rect(OffsetX, OffsetY, DrawWidth, DrawHeight),
                0,
                0,
                g_Context.SourceWidth,
                g_Context.SourceHeight,
                Gdiplus::UnitPixel);
        }

        g_Context.MemoryDC = MemoryDC;
        g_Context.MemoryBitmap = DIB;
        g_Context.OldBitmap = OldObject;
        g_Context.CachedWidth = Width;
        g_Context.CachedHeight = Height;
        return true;
    }

    static void EnsureInitialized()
    {
        if (g_Context.Initialized)
        {
            return;
        }

        g_Context.Initialized = true;
        g_Context.Path = ReadPathFromRegistry();
        g_Context.VeilOpacityPercent = ClampPercent(static_cast<int>(
            ReadDwordFromRegistry(
                kRegistryVeilOpacityName,
                kDefaultVeilOpacity)));
        g_Context.DecorationStyle = ClampDecorationStyle(static_cast<int>(
            ReadDwordFromRegistry(
                kRegistryBorderStyleName,
                kDefaultBorderStyle)));
        g_Context.CustomBorderColor = static_cast<COLORREF>(
            ReadDwordFromRegistry(
                kRegistryBorderColorName,
                kDefaultBorderColor));
        if (!g_Context.Path.empty())
        {
            LoadSourceBitmap(g_Context.Path);
        }
    }

    static void ApplyListViewStyle(
        _In_ HWND ListViewHandle,
        _In_ bool Enable)
    {
        DWORD_PTR ExStyle = static_cast<DWORD_PTR>(::SendMessageW(
            ListViewHandle,
            LVM_GETEXTENDEDLISTVIEWSTYLE,
            0,
            0));

        // The Apple theme gives the list view an opaque cached backdrop
        // bitmap and performs its own double buffering. Both
        // LVS_EX_TRANSPARENTBKGND (parent WM_PRINTCLIENT path repeats
        // wallpaper strips per row) and the native LVS_EX_DOUBLEBUFFER
        // (drops the LVM_SETBKIMAGE backdrop while scrolling) break it.
        (void)Enable;
        ExStyle &= ~static_cast<DWORD_PTR>(LVS_EX_TRANSPARENTBKGND | LVS_EX_DOUBLEBUFFER);

        ::SendMessageW(
            ListViewHandle,
            LVM_SETEXTENDEDLISTVIEWSTYLE,
            0,
            static_cast<LPARAM>(ExStyle));
    }

    static void RefreshAllFileManagerWindows(
        _In_ bool Enable)
    {
        ::EnumWindows(
            [](
                _In_ HWND WindowHandle,
                _In_ LPARAM lParam) -> BOOL
        {
            bool EnableWallpaper = (0 != lParam);

            DWORD ProcessId = 0;
            ::GetWindowThreadProcessId(WindowHandle, &ProcessId);
            if (::GetCurrentProcessId() != ProcessId)
            {
                return TRUE;
            }

            wchar_t ClassName[128] = {};
            if (!::GetClassNameW(WindowHandle, ClassName, 128) ||
                !IsFileManagerClassName(ClassName))
            {
                return TRUE;
            }

            ::EnumChildWindows(
                WindowHandle,
                [](
                    _In_ HWND ChildHandle,
                    _In_ LPARAM InnerParam) -> BOOL
            {
                wchar_t ChildClassName[128] = {};
                if (::GetClassNameW(ChildHandle, ChildClassName, 128) &&
                    0 == _wcsicmp(ChildClassName, WC_LISTVIEWW))
                {
                    ApplyListViewStyle(ChildHandle, 0 != InnerParam);
                    ::InvalidateRect(ChildHandle, nullptr, TRUE);
                }

                return TRUE;
            },
            EnableWallpaper ? 1 : 0);

            ::RedrawWindow(
                WindowHandle,
                nullptr,
                nullptr,
                RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN | RDW_UPDATENOW);

            return TRUE;
        },
        Enable ? 1 : 0);
    }
}

EXTERN_C BOOL K7UserWallpaperPaintWindow(
    _In_ HWND WindowHandle,
    _In_ HDC DeviceContextHandle)
{
    if (!WindowHandle || !DeviceContextHandle)
    {
        return FALSE;
    }

    HWND RootHandle = ::GetAncestor(WindowHandle, GA_ROOT);
    if (!RootHandle)
    {
        return FALSE;
    }

    wchar_t RootClassName[128] = {};
    if (!::GetClassNameW(RootHandle, RootClassName, 128) ||
        !IsFileManagerClassName(RootClassName))
    {
        return FALSE;
    }

    wchar_t ClassName[128] = {};
    if (!::GetClassNameW(WindowHandle, ClassName, 128) ||
        !IsWallpaperTargetClassName(ClassName))
    {
        return FALSE;
    }

    EnsureInitialized();
    if (!g_Context.SourceBitmap)
    {
        return FALSE;
    }

    RECT MainRect = {};
    if (!::GetClientRect(RootHandle, &MainRect))
    {
        return FALSE;
    }

    int MainWidth = MainRect.right - MainRect.left;
    int MainHeight = MainRect.bottom - MainRect.top;
    if (MainWidth <= 0 || MainHeight <= 0)
    {
        return FALSE;
    }

    if (!EnsureScaledBitmap(MainWidth, MainHeight))
    {
        return FALSE;
    }

    RECT TargetRect = {};
    if (!::GetClientRect(WindowHandle, &TargetRect))
    {
        return FALSE;
    }

    int TargetWidth = TargetRect.right - TargetRect.left;
    int TargetHeight = TargetRect.bottom - TargetRect.top;
    if (TargetWidth <= 0 || TargetHeight <= 0)
    {
        return FALSE;
    }

    POINT RootOrigin = { 0, 0 };
    POINT TargetOrigin = { 0, 0 };
    ::ClientToScreen(RootHandle, &RootOrigin);
    ::ClientToScreen(WindowHandle, &TargetOrigin);

    int OffsetX = TargetOrigin.x - RootOrigin.x;
    int OffsetY = TargetOrigin.y - RootOrigin.y;

    ::BitBlt(
        DeviceContextHandle,
        0,
        0,
        TargetWidth,
        TargetHeight,
        g_Context.MemoryDC,
        OffsetX,
        OffsetY,
        SRCCOPY);

    return TRUE;
}

EXTERN_C void K7UserWallpaperProcessWindow(
    _In_ HWND WindowHandle)
{
    if (!WindowHandle)
    {
        return;
    }

    wchar_t ClassName[128] = {};
    if (!::GetClassNameW(WindowHandle, ClassName, 128) ||
        0 != _wcsicmp(ClassName, WC_LISTVIEWW))
    {
        return;
    }

    HWND RootHandle = ::GetAncestor(WindowHandle, GA_ROOT);
    if (!RootHandle)
    {
        return;
    }

    wchar_t RootClassName[128] = {};
    if (!::GetClassNameW(RootHandle, RootClassName, 128) ||
        !IsFileManagerClassName(RootClassName))
    {
        return;
    }

    EnsureInitialized();
    if (g_Context.SourceBitmap)
    {
        ApplyListViewStyle(WindowHandle, true);
    }
}

EXTERN_C MO_RESULT MOAPI K7UserWallpaperSet(
    _In_opt_ LPCWSTR Path)
{
    EnsureInitialized();

    if (!Path || !Path[0])
    {
        return ::K7UserWallpaperClear();
    }

    if (!LoadSourceBitmap(Path))
    {
        return MO_RESULT_ERROR_FAIL;
    }

    g_Context.Path = Path;
    WritePathToRegistry(g_Context.Path);

    ReleaseScaledBitmap();
    RefreshAllFileManagerWindows(true);

    return MO_RESULT_SUCCESS_OK;
}

EXTERN_C MO_RESULT MOAPI K7UserWallpaperClear()
{
    EnsureInitialized();

    WritePathToRegistry(L"");
    g_Context.Path.clear();

    ReleaseSourceBitmap();
    ReleaseScaledBitmap();

    RefreshAllFileManagerWindows(false);

    return MO_RESULT_SUCCESS_OK;
}

EXTERN_C BOOL MOAPI K7UserWallpaperIsEnabled()
{
    EnsureInitialized();
    return g_Context.SourceBitmap ? TRUE : FALSE;
}

EXTERN_C MO_RESULT MOAPI K7UserWallpaperGet(
    _Out_writes_(PathCapacity) LPWSTR Path,
    _In_ DWORD PathCapacity)
{
    if (!Path || 0 == PathCapacity)
    {
        return MO_RESULT_ERROR_FAIL;
    }

    Path[0] = L'\0';

    EnsureInitialized();
    if (g_Context.Path.empty())
    {
        return MO_RESULT_SUCCESS_OK;
    }

    if (g_Context.Path.size() + 1 > PathCapacity)
    {
        return MO_RESULT_ERROR_FAIL;
    }

    ::wcsncpy_s(Path, PathCapacity, g_Context.Path.c_str(), _TRUNCATE);
    return MO_RESULT_SUCCESS_OK;
}

EXTERN_C int MOAPI K7UserWallpaperGetVeilOpacity()
{
    EnsureInitialized();
    return ClampPercent(g_Context.VeilOpacityPercent);
}

EXTERN_C MO_RESULT MOAPI K7UserWallpaperSetVeilOpacity(
    _In_ int Percent)
{
    EnsureInitialized();
    int Value = ClampPercent(Percent);
    if (g_Context.VeilOpacityPercent != Value)
    {
        g_Context.VeilOpacityPercent = Value;
        WriteDwordToRegistry(kRegistryVeilOpacityName, static_cast<DWORD>(Value));
        RedrawAllFileManagerWindows();
    }
    return MO_RESULT_SUCCESS_OK;
}

EXTERN_C int MOAPI K7UserWindowDecorationGetStyle()
{
    EnsureInitialized();
    return ClampDecorationStyle(g_Context.DecorationStyle);
}

EXTERN_C MO_RESULT MOAPI K7UserWindowDecorationSetStyle(
    _In_ int Style)
{
    EnsureInitialized();
    int Value = ClampDecorationStyle(Style);
    if (g_Context.DecorationStyle != Value)
    {
        g_Context.DecorationStyle = Value;
        WriteDwordToRegistry(kRegistryBorderStyleName, static_cast<DWORD>(Value));
        RedrawAllFileManagerWindows();
    }
    return MO_RESULT_SUCCESS_OK;
}

EXTERN_C COLORREF MOAPI K7UserWindowDecorationGetCustomColor()
{
    EnsureInitialized();
    return g_Context.CustomBorderColor;
}

EXTERN_C MO_RESULT MOAPI K7UserWindowDecorationSetCustomColor(
    _In_ COLORREF Color)
{
    EnsureInitialized();
    bool changed = g_Context.CustomBorderColor != Color ||
        g_Context.DecorationStyle != 7;
    g_Context.CustomBorderColor = Color;
    g_Context.DecorationStyle = 7;
    WriteDwordToRegistry(kRegistryBorderColorName, static_cast<DWORD>(Color));
    WriteDwordToRegistry(kRegistryBorderStyleName, 7);
    if (changed)
    {
        RedrawAllFileManagerWindows();
    }
    return MO_RESULT_SUCCESS_OK;
}

EXTERN_C MO_RESULT MOAPI K7UserUninitializeWallpaper()
{
    ReleaseScaledBitmap();
    ReleaseSourceBitmap();

    if (g_GdiplusToken)
    {
        Gdiplus::GdiplusShutdown(g_GdiplusToken);
        g_GdiplusToken = 0;
    }

    g_Context.Initialized = false;
    g_Context.Path.clear();
    g_Context.VeilOpacityPercent = kDefaultVeilOpacity;
    g_Context.DecorationStyle = kDefaultBorderStyle;
    g_Context.CustomBorderColor = kDefaultBorderColor;
    return MO_RESULT_SUCCESS_OK;
}