/*
 * PROJECT:    NanaZip Platform User Library (K7User)
 * FILE:       K7User.h
 * PURPOSE:    Definition for NanaZip Platform User Public Interfaces
 *
 * LICENSE:    The MIT License
 *
 * MAINTAINER: MouriNaruto (Kenji.Mouri@outlook.com)
 */

#ifndef K7_USER
#define K7_USER

#include <Mile.Mobility.Portable.Types.h>

#include <Windows.h>
#include <ShlObj_core.h>

#ifndef K7_USER_DARK_MODE
#define K7_USER_DARK_MODE

/**
 * @brief Initializes the dark mode support.
 * @return If the function succeeds, it returns MO_RESULT_SUCCESS_OK. Otherwise,
 *         it returns an MO_RESULT error code.
 */
EXTERN_C MO_RESULT MOAPI K7UserInitializeDarkModeSupport();

#endif // !K7_USER_DARK_MODE

#ifndef K7_USER_APPLE_THEME
#define K7_USER_APPLE_THEME

/**
 * @brief Applies the Apple style theme to a window if it is one of the
 *        supported NanaZip UI windows. Safe to call for any window.
 */
EXTERN_C void MOAPI K7UserAppleThemeProcessWindow(
    _In_ HWND WindowHandle);

#endif // !K7_USER_APPLE_THEME

#ifndef K7_USER_MODERN
#define K7_USER_MODERN

/**
 * @brief Displays a modal dialog box that contains a system icon, a set of
 *        buttons, and a brief application-specific message, such as status or
 *        error information. The message box returns an integer value that
 *        indicates which button the user clicked.
 * @param hWnd A handle to the owner window of the message box to be created. If
 *             this parameter is nullptr, the message box has no owner window.
 * @param lpText The message to be displayed. If the string consists of more
 *               than one line, you can separate the lines using a carriage
 *               return and/or linefeed character between each line.
 * @param lpCaption The dialog box title. If this parameter is nullptr, the
 *                  default title is Error.
 * @param uType The contents and behavior of the dialog box.
 * @return If the function fails, the return value is zero. To get extended
 *         error information, call GetLastError. If the function succeeds, the
 *         return value is one of the button ID values.
 * @remark For more information, see MessageBoxW.
 */
EXTERN_C int WINAPI K7UserModernMessageBoxW(
    _In_opt_ HWND hWnd,
    _In_opt_ LPCWSTR lpText,
    _In_opt_ LPCWSTR lpCaption,
    _In_ UINT uType);

/**
 * @brief Displays a dialog box that enables the user to select a Shell folder.
 * @param lpbi A pointer to a BROWSEINFO structure that contains information
 *             used to display the dialog box.
 * @return Returns a PIDL that specifies the location of the selected folder
 *         relative to the root of the namespace. If the user chooses the Cancel
 *         button in the dialog box, the return value is nullptr. It is possible
 *         that the PIDL returned is that of a folder shortcut rather than a
 *         folder.
 * @remark For more information, see SHBrowseForFolderW.
 */
EXTERN_C PIDLIST_ABSOLUTE WINAPI K7UserModernSHBrowseForFolderW(
    _In_ LPBROWSEINFOW lpbi);

/**
 * @brief Launches the Windows Settings Default Apps settings page for the
 *        current application.
 * @return If the function succeeds, it returns MO_RESULT_SUCCESS_OK. Otherwise,
 *         it returns an MO_RESULT error code.
 */
EXTERN_C MO_RESULT MOAPI K7UserModernLaunchDefaultAppsSettings();

/**
 * @brief Tries to bring the specified window to the foreground and activates
 *        the window. Keyboard input is directed to the window, and various
 *        visual cues are changed for the user.
 * @param WindowHandle A handle to the window that should be activated and
 *                     brought to the foreground.
 * @return If the function succeeds, it returns MO_RESULT_SUCCESS_OK. Otherwise,
 *         it returns an MO_RESULT error code.
 */
EXTERN_C MO_RESULT MOAPI K7UserModernSetForegroundWindow(
    _In_ HWND WindowHandle);

/**
 * @brief Tries to bring the main window of the specified process to the
 *        foreground and activates the window. Keyboard input is directed to the
 *        window, and various visual cues are changed for the user.
 * @param ProcessHandle A handle to the process whose main window should be
 *                      activated and brought to the foreground.
 * @return If the function succeeds, it returns MO_RESULT_SUCCESS_OK. Otherwise,
 *         it returns an MO_RESULT error code.
 */
EXTERN_C MO_RESULT MOAPI K7UserModernSetForegroundProcessMainWindow(
    _In_ HANDLE ProcessHandle);

#endif // !K7_USER_MODERN

#ifndef K7_USER_WALLPAPER
#define K7_USER_WALLPAPER

/**
 * @brief Sets the wallpaper image used by the file manager windows.
 * @param Path The absolute path of a PNG/JPG/BMP/GIF/TIFF image. If it is
 *             nullptr or an empty string, the wallpaper is cleared.
 * @return If the function succeeds, it returns MO_RESULT_SUCCESS_OK. Otherwise,
 *         it returns an MO_RESULT error code.
 */
EXTERN_C MO_RESULT MOAPI K7UserWallpaperSet(
    _In_opt_ LPCWSTR Path);

/**
 * @brief Clears the wallpaper of the file manager windows.
 * @return If the function succeeds, it returns MO_RESULT_SUCCESS_OK. Otherwise,
 *         it returns an MO_RESULT error code.
 */
EXTERN_C MO_RESULT MOAPI K7UserWallpaperClear();

/**
 * @brief Checks whether the wallpaper is enabled.
 * @return TRUE if the wallpaper is enabled, otherwise FALSE.
 */
EXTERN_C BOOL MOAPI K7UserWallpaperIsEnabled();

/**
 * @brief Retrieves the wallpaper image path.
 * @param Path The buffer to receive the path string.
 * @param PathCapacity The capacity of the buffer in characters.
 * @return If the function succeeds, it returns MO_RESULT_SUCCESS_OK. Otherwise,
 *         it returns an MO_RESULT error code.
 */
EXTERN_C MO_RESULT MOAPI K7UserWallpaperGet(
    _Out_writes_(PathCapacity) LPWSTR Path,
    _In_ DWORD PathCapacity);

/**
 * @brief Retrieves the frosted reading-card opacity percentage (0-100).
 */
EXTERN_C int MOAPI K7UserWallpaperGetVeilOpacity();

/**
 * @brief Sets the frosted reading-card opacity percentage (0-100).
 */
EXTERN_C MO_RESULT MOAPI K7UserWallpaperSetVeilOpacity(
    _In_ int Percent);

/**
 * @brief Retrieves the main-window border decoration style.
 *        0 = none, 1..6 = built-in presets, 7 = custom color.
 */
EXTERN_C int MOAPI K7UserWindowDecorationGetStyle();

/**
 * @brief Sets the main-window border decoration style.
 */
EXTERN_C MO_RESULT MOAPI K7UserWindowDecorationSetStyle(
    _In_ int Style);

/**
 * @brief Retrieves the custom border decoration color.
 */
EXTERN_C COLORREF MOAPI K7UserWindowDecorationGetCustomColor();

/**
 * @brief Sets the custom border decoration color and activates the
 *        custom decoration style.
 */
EXTERN_C MO_RESULT MOAPI K7UserWindowDecorationSetCustomColor(
    _In_ COLORREF Color);

#endif // !K7_USER_WALLPAPER

#endif // !K7_USER
