// SettingsPage.cpp

#include "StdAfx.h"

// #include "../../../Common/IntToString.h"
#include "../../../Common/StringConvert.h"

#ifndef UNDER_CE
#include "../../../Windows/MemoryLock.h"
// #include "../../../Windows/System.h"
#endif

// #include "../Common/ZipRegistry.h"

#include "LangUtils.h"
#include "RegistryUtils.h"
#include "SettingsPage.h"
#include "SettingsPageRes.h"

#include <K7User.h>
#include <commctrl.h>
#include <commdlg.h>

#pragma comment(lib, "comdlg32.lib")

using namespace NWindows;

static const UINT_PTR kOpacityTimerId = 0x5A17;

static void SetDlgItemTextIfPresent(HWND DialogHandle, int ControlID, const wchar_t* Text)
{
  HWND ItemHandle = ::GetDlgItem(DialogHandle, ControlID);
  if (ItemHandle)
    ::SetWindowTextW(ItemHandle, Text);
}

static void UpdateOpacityLabel(HWND DialogHandle, int Percent)
{
  if (Percent < 0) Percent = 0;
  if (Percent > 100) Percent = 100;
  wchar_t Text[16] = {};
  ::wsprintfW(Text, L"%d%%", Percent);
  HWND ItemHandle = ::GetDlgItem(DialogHandle, IDT_SETTINGS_WALLPAPER_OPACITY_VAL);
  if (ItemHandle)
    ::SetWindowTextW(ItemHandle, Text);
}

static void InitializeDecorationItems(HWND DialogHandle)
{
  SetDlgItemTextIfPresent(
      DialogHandle, IDT_SETTINGS_WALLPAPER_OPACITY,
      L"\u906E\u7F69\u4E0D\u900F\u660E\u5EA6");

  int Opacity = ::K7UserWallpaperGetVeilOpacity();
  if (Opacity < 0) Opacity = 0;
  if (Opacity > 100) Opacity = 100;
  HWND Slider = ::GetDlgItem(DialogHandle, IDC_SETTINGS_WALLPAPER_OPACITY);
  if (Slider)
  {
    ::SendMessageW(Slider, TBM_SETRANGE, TRUE, MAKELONG(0, 100));
    ::SendMessageW(Slider, TBM_SETTICFREQ, 10, 0);
    ::SendMessageW(Slider, TBM_SETLINESIZE, 1, 0);
    ::SendMessageW(Slider, TBM_SETPAGESIZE, 10, 0);
    ::SendMessageW(Slider, TBM_SETPOS, TRUE, Opacity);
  }
  UpdateOpacityLabel(DialogHandle, Opacity);

  SetDlgItemTextIfPresent(
      DialogHandle, IDG_SETTINGS_BORDER,
      L"\u7A97\u53E3\u8FB9\u6846\u88C5\u9970");
  SetDlgItemTextIfPresent(
      DialogHandle, IDT_SETTINGS_BORDER_STYLE,
      L"\u8FB9\u6846\u98CE\u683C");
  SetDlgItemTextIfPresent(
      DialogHandle, IDB_SETTINGS_BORDER_COLOR,
      L"\u81EA\u5B9A\u4E49\u989C\u8272...");
  SetDlgItemTextIfPresent(
      DialogHandle, IDT_SETTINGS_BORDER_HINT,
      L"\u9009\u62E9\u5185\u7F6E\u98CE\u683C\u6216\u81EA\u5B9A\u4E49\u989C\u8272\uFF0C\u88C5\u9970\u6CBF\u4E3B\u7A97\u53E3\u5185\u4FA7\u8FB9\u7F18\u7ED8\u5236");

  static const wchar_t* const kStyleNames[] =
  {
    L"\u65E0\u88C5\u9970",
    L"\u82F9\u679C\u84DD\u6E10\u53D8",
    L"\u6D41\u5149\u7D2B",
    L"\u6A31\u82B1\u7C89",
    L"\u8584\u8377\u7EFF",
    L"\u6696\u6A59\u91D1",
    L"\u66DC\u77F3\u91D1",
    L"\u81EA\u5B9A\u4E49\u989C\u8272"
  };
  HWND Combo = ::GetDlgItem(DialogHandle, IDC_SETTINGS_BORDER_STYLE);
  if (Combo)
  {
    ::SendMessageW(Combo, CB_RESETCONTENT, 0, 0);
    for (unsigned i = 0; i < ARRAY_SIZE(kStyleNames); i++)
      ::SendMessageW(Combo, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(kStyleNames[i]));
    int Style = ::K7UserWindowDecorationGetStyle();
    if (Style < 0) Style = 0;
    if (Style > 7) Style = 7;
    ::SendMessageW(Combo, CB_SETCURSEL, static_cast<WPARAM>(Style), 0);
  }
}

static void UpdateWallpaperItem(HWND DialogHandle)
{
  wchar_t Path[4096] = {};
  HWND ItemHandle = ::GetDlgItem(DialogHandle, IDT_SETTINGS_WALLPAPER_PATH);
  if (!ItemHandle)
    return;
  if (MO_RESULT_SUCCESS_OK == ::K7UserWallpaperGet(
      Path, static_cast<DWORD>(ARRAY_SIZE(Path))) && Path[0])
    ::SetWindowTextW(ItemHandle, Path);
  else
    ::SetWindowTextW(ItemHandle, L"\u672A\u8BBE\u7F6E\u58C1\u7EB8");
}

static void InitializeWallpaperItems(HWND DialogHandle)
{
  SetDlgItemTextIfPresent(
      DialogHandle, IDG_SETTINGS_WALLPAPER,
      L"\u684C\u9762\u58C1\u7EB8");
  SetDlgItemTextIfPresent(
      DialogHandle, IDB_SETTINGS_WALLPAPER_SET,
      L"\u9009\u62E9\u58C1\u7EB8\u56FE\u7247...");
  SetDlgItemTextIfPresent(
      DialogHandle, IDB_SETTINGS_WALLPAPER_CLEAR,
      L"\u6E05\u9664\u58C1\u7EB8");
  UpdateWallpaperItem(DialogHandle);
}

static const UInt32 kLangIDs[] =
{
  IDX_SETTINGS_SHOW_DOTS,
  IDX_SETTINGS_SHOW_REAL_FILE_ICONS,
  IDX_SETTINGS_SHOW_SYSTEM_MENU,
  IDX_SETTINGS_FULL_ROW,
  IDX_SETTINGS_SHOW_GRID,
  IDX_SETTINGS_SINGLE_CLICK,
  IDX_SETTINGS_ALTERNATIVE_SELECTION,
  IDX_SETTINGS_LARGE_PAGES
  // , IDT_COMPRESS_MEMORY
};

extern bool IsLargePageSupported();

/*
static void AddMemSize(UString &res, UInt64 size, bool needRound = false)
{
  char c;
  unsigned moveBits = 0;
  if (needRound)
  {
    UInt64 rn = 0;
    if (size >= (1 << 31))
      rn = (1 << 28) - 1;
    UInt32 kRound = (1 << 20) - 1;
    if (rn < kRound)
      rn = kRound;
    size += rn;
    size &= ~rn;
  }
  if (size >= ((UInt64)1 << 31) && (size & 0x3FFFFFFF) == 0)
    { moveBits = 30; c = 'G'; }
  else
    { moveBits = 20; c = 'M'; }
  res.Add_UInt64(size >> moveBits);
  res.Add_Space();
  if (moveBits != 0)
    res += c;
  res += 'B';
}


int CSettingsPage::AddMemComboItem(UInt64 size, UInt64 percents, bool isDefault)
{
  UString sUser;
  UString sRegistry;
  if (size == 0)
  {
    UString s;
    s.Add_UInt64(percents);
    s += '%';
    if (isDefault)
      sUser = "* ";
    else
      sRegistry = s;
    sUser += s;
  }
  else
  {
    AddMemSize(sUser, size);
    sRegistry = sUser;
    for (;;)
    {
      int pos = sRegistry.Find(L' ');
      if (pos < 0)
        break;
      sRegistry.Delete(pos);
    }
    if (!sRegistry.IsEmpty())
      if (sRegistry.Back() == 'B')
        sRegistry.DeleteBack();
  }
  const int index = (int)_memCombo.AddString(sUser);
  _memCombo.SetItemData(index, _memLimitStrings.Size());
  _memLimitStrings.Add(sRegistry);
  return index;
}
*/

bool CSettingsPage::OnInit()
{
  _wasChanged = false;
  _largePages_wasChanged = false;
  /*
  _wasChanged_MemLimit = false;
  _memLimitStrings.Clear();
  _memCombo.Attach(GetItem(IDC_SETTINGS_MEM));
  */

  LangSetDlgItems(*this, kLangIDs, ARRAY_SIZE(kLangIDs));

  CFmSettings st;
  st.Load();

  CheckButton(IDX_SETTINGS_SHOW_DOTS, st.ShowDots);
  CheckButton(IDX_SETTINGS_SHOW_REAL_FILE_ICONS, st.ShowRealFileIcons);
  CheckButton(IDX_SETTINGS_FULL_ROW, st.FullRow);
  CheckButton(IDX_SETTINGS_SHOW_GRID, st.ShowGrid);
  CheckButton(IDX_SETTINGS_SINGLE_CLICK, st.SingleClick);
  CheckButton(IDX_SETTINGS_ALTERNATIVE_SELECTION, st.AlternativeSelection);
  // CheckButton(IDX_SETTINGS_UNDERLINE, st.Underline);

  CheckButton(IDX_SETTINGS_SHOW_SYSTEM_MENU, st.ShowSystemMenu);
  
  if (IsLargePageSupported())
    CheckButton(IDX_SETTINGS_LARGE_PAGES, ReadLockMemoryEnable());
  else
    EnableItem(IDX_SETTINGS_LARGE_PAGES, false);

  InitializeWallpaperItems(*this);
  InitializeDecorationItems(*this);


  /*
  NCompression::CMemUse mu;
  bool needSetCur = NCompression::MemLimit_Load(mu);
  UInt64 curMemLimit;
  {
    AddMemComboItem(0, 90, true);
    _memCombo.SetCurSel(0);
  }
  if (mu.IsPercent)
  {
    const int index = AddMemComboItem(0, mu.Val);
    _memCombo.SetCurSel(index);
    needSetCur = false;
  }
  {
    _ramSize = (UInt64)(sizeof(size_t)) << 29;
    _ramSize_Defined = NSystem::GetRamSize(_ramSize);
    UString s;
    if (_ramSize_Defined)
    {
      s += "/ ";
      AddMemSize(s, _ramSize, true);
    }
    SetItemText(IDT_SETTINGS_MEM_RAM, s);

    curMemLimit = mu.GetBytes(_ramSize);

    // size = 100 << 20; // for debug only;
    for (unsigned i = (27) * 2;; i++)
    {
      UInt64 size = (UInt64)(2 + (i & 1)) << (i / 2);
      if (i > (20 + sizeof(size_t) * 3 * 1 - 1) * 2)
        size = (UInt64)(Int64)-1;
      if (needSetCur && (size >= curMemLimit))
      {
        const int index = AddMemComboItem(curMemLimit);
        _memCombo.SetCurSel(index);
        needSetCur = false;
        if (size == curMemLimit)
          continue;
      }
      if (size == (UInt64)(Int64)-1)
        break;
      AddMemComboItem(size);
    }
  }
  */
  
  // EnableSubItems();

  return CPropertyPage::OnInit();
}

/*
void CSettingsPage::EnableSubItems()
{
  EnableItem(IDX_SETTINGS_UNDERLINE, IsButtonCheckedBool(IDX_SETTINGS_SINGLE_CLICK));
}
*/

/*
static void AddSize_MB(UString &s, UInt64 size)
{
  s.Add_UInt64((size + (1 << 20) - 1) >> 20);
  s += " MB";
}
*/

LONG CSettingsPage::OnApply()
{
  // Flush a pending opacity debounce so the value shown on the slider is not
  // lost when the user closes the dialog right after dragging it.
  HWND OpacitySlider = ::GetDlgItem(*this, IDC_SETTINGS_WALLPAPER_OPACITY);
  if (OpacitySlider)
  {
    ::KillTimer(*this, kOpacityTimerId);
    int Position = static_cast<int>(::SendMessageW(OpacitySlider, TBM_GETPOS, 0, 0));
    ::K7UserWallpaperSetVeilOpacity(Position);
  }

  if (_wasChanged)
  {
    CFmSettings st;
    st.ShowDots = IsButtonCheckedBool(IDX_SETTINGS_SHOW_DOTS);
    st.ShowRealFileIcons = IsButtonCheckedBool(IDX_SETTINGS_SHOW_REAL_FILE_ICONS);
    st.FullRow = IsButtonCheckedBool(IDX_SETTINGS_FULL_ROW);
    st.ShowGrid = IsButtonCheckedBool(IDX_SETTINGS_SHOW_GRID);
    st.SingleClick = IsButtonCheckedBool(IDX_SETTINGS_SINGLE_CLICK);
    st.AlternativeSelection = IsButtonCheckedBool(IDX_SETTINGS_ALTERNATIVE_SELECTION);
    // st.Underline = IsButtonCheckedBool(IDX_SETTINGS_UNDERLINE);
    
    st.ShowSystemMenu = IsButtonCheckedBool(IDX_SETTINGS_SHOW_SYSTEM_MENU);

    st.Save();
    _wasChanged = false;
  }

  #ifndef UNDER_CE
  if (_largePages_wasChanged)
  {
    if (IsLargePageSupported())
    {
      bool enable = IsButtonCheckedBool(IDX_SETTINGS_LARGE_PAGES);
      NSecurity::EnablePrivilege_LockMemory(enable);
      SaveLockMemoryEnable(enable);
    }
    _largePages_wasChanged = false;
  }
  #endif

  /*
  if (_wasChanged_MemLimit)
  {
    const unsigned index = (int)_memCombo.GetItemData_of_CurSel();
    const UString str = _memLimitStrings[index];

    bool needSave = true;
    
    NCompression::CMemUse mu;

    if (_ramSize_Defined)
      mu.Parse(str);
    if (mu.IsDefined)
    {
      const UInt64 usage64 = mu.GetBytes(_ramSize);
      if (_ramSize <= usage64)
      {
        UString s2 = LangString(IDT_COMPRESS_MEMORY);
        if (s2.IsEmpty())
          GetItemText(IDT_COMPRESS_MEMORY, s2);
        UString s;
        
        s += "The selected value is not safe for system performance.";
        s.Add_LF();
        s += "The memory consumption for compression operation will exceed RAM size.";
        s.Add_LF();
        s.Add_LF();
        AddSize_MB(s, usage64);
        
        if (!s2.IsEmpty())
        {
          s += " : ";
          s += s2;
        }
        
        s.Add_LF();
        AddSize_MB(s, _ramSize);
        s += " : RAM";
        
        s.Add_LF();
        s.Add_LF();
        s += "Are you sure you want set that unsafe value for memory usage?";
        
        int res = MessageBoxW(*this, s, L"7-Zip", MB_YESNOCANCEL | MB_ICONQUESTION);
        if (res != IDYES)
          needSave = false;
      }
    }

    if (needSave)
    {
      NCompression::MemLimit_Save(str);
      _wasChanged_MemLimit = false;
    }
    else
      return PSNRET_INVALID_NOCHANGEPAGE;
  }
  */
    
  return PSNRET_NOERROR;
}

/*
bool CSettingsPage::OnCommand(int code, int itemID, LPARAM param)
{
  if (code == CBN_SELCHANGE)
  {
    switch (itemID)
    {
      case IDC_SETTINGS_MEM:
      {
        _wasChanged_MemLimit = true;
        Changed();
        break;
      }
    }
  }
  return CPropertyPage::OnCommand(code, itemID, param);
}
*/

bool CSettingsPage::OnMessage(UINT message, WPARAM wParam, LPARAM lParam)
{
  if (message == WM_HSCROLL)
  {
    HWND Slider = reinterpret_cast<HWND>(lParam);
    if (Slider && Slider == ::GetDlgItem(*this, IDC_SETTINGS_WALLPAPER_OPACITY))
    {
      int Position = static_cast<int>(::SendMessageW(Slider, TBM_GETPOS, 0, 0));
      UpdateOpacityLabel(*this, Position);
      unsigned Code = LOWORD(wParam);
      if (Code == TB_ENDTRACK)
      {
        ::KillTimer(*this, kOpacityTimerId);
        ::K7UserWallpaperSetVeilOpacity(Position);
      }
      else
      {
        ::KillTimer(*this, kOpacityTimerId);
        ::SetTimer(*this, kOpacityTimerId, 120, nullptr);
      }
      return true;
    }
  }
  return CPropertyPage::OnMessage(message, wParam, lParam);
}

bool CSettingsPage::OnTimer(WPARAM timerID, LPARAM callback)
{
  if (timerID == kOpacityTimerId)
  {
    ::KillTimer(*this, kOpacityTimerId);
    HWND Slider = ::GetDlgItem(*this, IDC_SETTINGS_WALLPAPER_OPACITY);
    if (Slider)
    {
      int Position = static_cast<int>(::SendMessageW(Slider, TBM_GETPOS, 0, 0));
      UpdateOpacityLabel(*this, Position);
      ::K7UserWallpaperSetVeilOpacity(Position);
    }
    return true;
  }
  return CPropertyPage::OnTimer(timerID, callback);
}

bool CSettingsPage::OnDestroy()
{
  ::KillTimer(*this, kOpacityTimerId);
  return CPropertyPage::OnDestroy();
}

bool CSettingsPage::OnCommand(int code, int itemID, LPARAM param)
{
  if (itemID == IDC_SETTINGS_BORDER_STYLE && code == CBN_SELCHANGE)
  {
    HWND Combo = ::GetDlgItem(*this, IDC_SETTINGS_BORDER_STYLE);
    if (Combo)
    {
      int Selection = static_cast<int>(::SendMessageW(Combo, CB_GETCURSEL, 0, 0));
      if (Selection >= 0 && Selection <= 7)
      {
        if (Selection == 7)
          ::K7UserWindowDecorationSetCustomColor(
              ::K7UserWindowDecorationGetCustomColor());
        else
          ::K7UserWindowDecorationSetStyle(Selection);
      }
    }
    return true;
  }
  return CPropertyPage::OnCommand(code, itemID, param);
}

bool CSettingsPage::OnButtonClicked(int buttonID, HWND buttonHWND)
{
  switch (buttonID)
  {
    case IDX_SETTINGS_SINGLE_CLICK:
    /*
      EnableSubItems();
      break;
    */
    case IDX_SETTINGS_SHOW_DOTS:
    case IDX_SETTINGS_SHOW_SYSTEM_MENU:
    case IDX_SETTINGS_SHOW_REAL_FILE_ICONS:
    case IDX_SETTINGS_FULL_ROW:
    case IDX_SETTINGS_SHOW_GRID:
    case IDX_SETTINGS_ALTERNATIVE_SELECTION:
      _wasChanged = true;
      break;

    case IDX_SETTINGS_LARGE_PAGES:
      _largePages_wasChanged = true;
      break;

    case IDB_SETTINGS_WALLPAPER_SET:
    {
      wchar_t FilePath[MAX_PATH] = {};
      OPENFILENAMEW Dialog = {};
      Dialog.lStructSize = sizeof(Dialog);
      Dialog.hwndOwner = *this;
      Dialog.lpstrFilter =
          L"Image Files (*.png;*.jpg;*.jpeg;*.bmp;*.gif;*.tif;*.tiff)\0"
          L"*.png;*.jpg;*.jpeg;*.bmp;*.gif;*.tif;*.tiff\0"
          L"All Files (*.*)\0*.*\0";
      Dialog.lpstrFile = FilePath;
      Dialog.nMaxFile = static_cast<DWORD>(ARRAY_SIZE(FilePath));
      Dialog.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST |
          OFN_HIDEREADONLY | OFN_NOCHANGEDIR;
      if (::GetOpenFileNameW(&Dialog))
      {
        if (MO_RESULT_SUCCESS_OK != ::K7UserWallpaperSet(FilePath))
          ::MessageBoxW(
              *this,
              L"\u65E0\u6CD5\u52A0\u8F7D\u8BE5\u56FE\u7247\uFF0C"
              L"\u8BF7\u9009\u62E9 PNG / JPG / BMP / GIF / TIFF \u683C\u5F0F\u3002",
              L"\u58C1\u7EB8",
              MB_OK | MB_ICONWARNING);
        UpdateWallpaperItem(*this);
      }
      return true;
    }

    case IDB_SETTINGS_WALLPAPER_CLEAR:
    {
      ::K7UserWallpaperClear();
      UpdateWallpaperItem(*this);
      return true;
    }

    case IDB_SETTINGS_BORDER_COLOR:
    {
      static COLORREF CustomColors[16] =
      {
        RGB(10, 132, 255), RGB(94, 92, 230), RGB(191, 90, 242),
        RGB(255, 100, 130), RGB(48, 209, 88), RGB(255, 159, 10),
        RGB(255, 214, 10), RGB(100, 210, 255), RGB(255, 255, 255),
        RGB(40, 42, 48), RGB(0, 0, 0), RGB(0, 0, 0),
        RGB(0, 0, 0), RGB(0, 0, 0), RGB(0, 0, 0), RGB(0, 0, 0)
      };
      CHOOSECOLORW Dialog = {};
      Dialog.lStructSize = sizeof(Dialog);
      Dialog.hwndOwner = *this;
      Dialog.rgbResult = ::K7UserWindowDecorationGetCustomColor();
      Dialog.lpCustColors = CustomColors;
      Dialog.Flags = CC_FULLOPEN | CC_RGBINIT;
      if (::ChooseColorW(&Dialog))
      {
        ::K7UserWindowDecorationSetCustomColor(Dialog.rgbResult);
        HWND Combo = ::GetDlgItem(*this, IDC_SETTINGS_BORDER_STYLE);
        if (Combo)
          ::SendMessageW(Combo, CB_SETCURSEL, 7, 0);
      }
      return true;
    }

    default:
      return CPropertyPage::OnButtonClicked(buttonID, buttonHWND);
  }

  Changed();
  return true;
}
