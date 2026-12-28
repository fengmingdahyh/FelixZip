// FM.cpp

#include "StdAfx.h"

#include "../../../Common/MyWindows.h"

#include <Shlwapi.h>
#include <shellapi.h>
#include <shobjidl.h>

#include "../../../../C/Alloc.h"
#ifdef _WIN32
#include "../../../../C/DllSecur.h"
#endif

#include "../../../Common/MyCom.h"
#include "../../../Common/StringConvert.h"
#include "../../../Common/StringToInt.h"

#include "../../../Windows/ErrorMsg.h"
#include "../../../Windows/MemoryLock.h"
#include "../../../Windows/NtCheck.h"
#include "../../../Windows/System.h"

#ifndef UNDER_CE
#include "../../../Windows/SecurityUtils.h"
#endif

#include "../GUI/ExtractRes.h"

#include "resource.h"

#include "App.h"
#include "FormatUtils.h"
#include "LangUtils.h"
#include "MyLoadMenu.h"
#include "Panel.h"
#include "RegistryUtils.h"
#include "StringUtils.h"
#include "ViewSettings.h"

// **************** NanaZip Modification Start ****************
#include "../Common/ZipRegistry.h"
#include "../Common/CompressCall.h"
#include "../Common/ArchiveName.h"
// **************** NanaZip Modification End ****************

using namespace NWindows;
using namespace NFile;
using namespace NFind;

// #define MAX_LOADSTRING 100

extern
bool g_RAM_Size_Defined;
bool g_RAM_Size_Defined;

static bool g_LargePagesMode = false;
// static bool g_OpenArchive = false;

static bool g_Maximized = false;

extern
UInt64 g_RAM_Size;
UInt64 g_RAM_Size;

#ifdef _WIN32
extern
HINSTANCE g_hInstance;
HINSTANCE g_hInstance;
#endif

HWND g_HWND;

static UString g_MainPath;
static UString g_ArcFormat;

// **************** NanaZip Modification Start ****************
// Specified by the filetype handler for the extract-on-open feature.
static bool g_IsFileTypeHandler;
// **************** NanaZip Modification End ****************

// HRESULT LoadGlobalCodecs();
void FreeGlobalCodecs();

#ifndef UNDER_CE

extern
DWORD g_ComCtl32Version;
DWORD g_ComCtl32Version;

static DWORD GetDllVersion(LPCTSTR dllName)
{
  DWORD dwVersion = 0;
  HINSTANCE hinstDll = LoadLibrary(dllName);
  if (hinstDll)
  {
    DLLGETVERSIONPROC pDllGetVersion = (DLLGETVERSIONPROC)(void *)GetProcAddress(hinstDll, "DllGetVersion");
    if (pDllGetVersion)
    {
      DLLVERSIONINFO dvi;
      ZeroMemory(&dvi, sizeof(dvi));
      dvi.cbSize = sizeof(dvi);
      HRESULT hr = (*pDllGetVersion)(&dvi);
      if (SUCCEEDED(hr))
        dwVersion = MAKELONG(dvi.dwMinorVersion, dvi.dwMajorVersion);
    }
    FreeLibrary(hinstDll);
  }
  return dwVersion;
}

#endif

bool g_IsSmallScreen = false;

extern
bool g_LVN_ITEMACTIVATE_Support;
bool g_LVN_ITEMACTIVATE_Support = true;
// LVN_ITEMACTIVATE replaces both NM_DBLCLK & NM_RETURN
// Windows 2000
// NT/98 + IE 3 (g_ComCtl32Version >= 4.70)


static const int kNumDefaultPanels = 1;
static const int kSplitterWidth = 4;
static const int kSplitterRateMax = 1 << 16;
static const int kPanelSizeMin = 120;


class CSplitterPos
{
  int _ratio; // 10000 is max
  int _pos;
  int _fullWidth;
  void SetRatioFromPos(HWND hWnd)
    { _ratio = (_pos + kSplitterWidth / 2) * kSplitterRateMax /
        MyMax(GetWidth(hWnd), 1); }
public:
  int GetPos() const
    { return _pos; }
  int GetWidth(HWND hWnd) const
  {
    RECT rect;
    ::GetClientRect(hWnd, &rect);
    return rect.right;
  }
  void SetRatio(HWND hWnd, int aRatio)
  {
    _ratio = aRatio;
    SetPosFromRatio(hWnd);
  }
  void SetPosPure(HWND hWnd, int pos)
  {
    int posMax = GetWidth(hWnd) - kSplitterWidth;
    if (posMax < kPanelSizeMin * 2)
      pos = posMax / 2;
    else
    {
      if (pos > posMax - kPanelSizeMin)
        pos = posMax - kPanelSizeMin;
      else if (pos < kPanelSizeMin)
        pos = kPanelSizeMin;
    }
    _pos = pos;
  }
  void SetPos(HWND hWnd, int pos)
  {
    _fullWidth = GetWidth(hWnd);
    SetPosPure(hWnd, pos);
    SetRatioFromPos(hWnd);
  }
  void SetPosFromRatio(HWND hWnd)
  {
    int fullWidth = GetWidth(hWnd);
    if (_fullWidth != fullWidth && fullWidth != 0)
    {
      _fullWidth = fullWidth;
      SetPosPure(hWnd, GetWidth(hWnd) * _ratio / kSplitterRateMax - kSplitterWidth / 2);
    }
  }
};

static bool g_CanChangeSplitter = false;
static UInt32 g_SplitterPos = 0;
static CSplitterPos g_Splitter;
static bool g_PanelsInfoDefined = false;
static bool g_WindowWasCreated = false;

static int g_StartCaptureMousePos;
static int g_StartCaptureSplitterPos;

CApp g_App;

LRESULT CALLBACK WndProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam);

static const wchar_t * const kWindowClass = L"FM";

#ifdef UNDER_CE
#define WS_OVERLAPPEDWINDOW ( \
  WS_OVERLAPPED   | \
  WS_CAPTION      | \
  WS_SYSMENU      | \
  WS_THICKFRAME   | \
  WS_MINIMIZEBOX  | \
  WS_MAXIMIZEBOX)
#endif

//  FUNCTION: InitInstance(HANDLE, int)
static BOOL InitInstance(int nCmdShow)
{
  CWindow wnd;

  // LoadString(hInstance, IDS_CLASS, windowClass, MAX_LOADSTRING);

  UString title ("NanaZip"); // LangString(IDS_APP_TITLE, 0x03000000);

  /*
  //If it is already running, then focus on the window
  hWnd = FindWindow(windowClass, title);
  if (hWnd)
  {
    SetForegroundWindow ((HWND) (((DWORD)hWnd) | 0x01));
    return 0;
  }
  */

  WNDCLASSW wc;

  // wc.style = CS_HREDRAW | CS_VREDRAW;
  wc.style = 0;
  wc.lpfnWndProc = (WNDPROC) WndProc;
  wc.cbClsExtra = 0;
  wc.cbWndExtra = 0;
  wc.hInstance = g_hInstance;
  wc.hIcon = LoadIcon(g_hInstance, MAKEINTRESOURCE(IDI_ICON));

  // wc.hCursor = LoadCursor (NULL, IDC_ARROW);
  wc.hCursor = ::LoadCursor(0, IDC_SIZEWE);
  // wc.hbrBackground = (HBRUSH) GetStockObject(WHITE_BRUSH);
  wc.hbrBackground = (HBRUSH) (COLOR_BTNFACE + 1);

  wc.lpszMenuName =
    #ifdef UNDER_CE
    0
    #else
    MAKEINTRESOURCEW(IDM_MENU)
    #endif
    ;

  wc.lpszClassName = kWindowClass;

  MyRegisterClass(&wc);

  // RECT rect;
  // GetClientRect(hWnd, &rect);

  DWORD style = WS_OVERLAPPEDWINDOW;
  // DWORD style = 0;

  CWindowInfo info;
  info.maximized = false;
  int x, y, xSize, ySize;
  x = y = xSize = ySize = CW_USEDEFAULT;
  bool windowPosIsRead;
  info.Read(windowPosIsRead, g_PanelsInfoDefined);

  if (windowPosIsRead)
  {
    x = info.rect.left;
    y = info.rect.top;

    xSize = RECT_SIZE_X(info.rect);
    ySize = RECT_SIZE_Y(info.rect);
  }


  if (g_PanelsInfoDefined)
  {
    g_SplitterPos = info.splitterPos;
    if (info.numPanels < 1 || info.numPanels > 2)
      info.numPanels = kNumDefaultPanels;
    if (info.currentPanel >= 2)
      info.currentPanel = 0;
  }
  else
  {
    info.numPanels = kNumDefaultPanels;
    info.currentPanel = 0;
  }

  g_App.NumPanels = info.numPanels;
  g_App.LastFocusedPanel = info.currentPanel;

  if (!wnd.Create(kWindowClass, title, style,
    x, y, xSize, ySize, NULL, NULL, g_hInstance, NULL))
    return FALSE;

  if (nCmdShow == SW_SHOWNORMAL ||
      nCmdShow == SW_SHOW
      #ifndef UNDER_CE
      || nCmdShow == SW_SHOWDEFAULT
      #endif
      )
  {
    if (info.maximized)
      nCmdShow = SW_SHOWMAXIMIZED;
    else
      nCmdShow = SW_SHOWNORMAL;
  }

  if (nCmdShow == SW_SHOWMAXIMIZED)
    g_Maximized = true;

  #ifndef UNDER_CE
  WINDOWPLACEMENT placement;
  placement.length = sizeof(placement);
  if (wnd.GetPlacement(&placement))
  {
    if (windowPosIsRead)
      placement.rcNormalPosition = info.rect;
    placement.showCmd = nCmdShow;
    wnd.SetPlacement(&placement);
  }
  else
  #endif
    wnd.Show(nCmdShow);

  return TRUE;
}

/*
static void GetCommands(const UString &aCommandLine, UString &aCommands)
{
  UString aProgramName;
  aCommands.Empty();
  bool aQuoteMode = false;
  for (int i = 0; i < aCommandLine.Length(); i++)
  {
    wchar_t aChar = aCommandLine[i];
    if (aChar == L'\"')
      aQuoteMode = !aQuoteMode;
    else if (aChar == L' ' && !aQuoteMode)
    {
      if (!aQuoteMode)
      {
        i++;
        break;
      }
    }
    else
      aProgramName += aChar;
  }
  aCommands = aCommandLine.Ptr(i);
}
*/

#if defined(_WIN32) && !defined(_WIN64) && !defined(UNDER_CE)

bool g_Is_Wow64;

typedef BOOL (WINAPI *Func_IsWow64Process)(HANDLE, PBOOL);

static void Set_Wow64()
{
  g_Is_Wow64 = false;
  Func_IsWow64Process fnIsWow64Process = (Func_IsWow64Process)(void *)GetProcAddress(
      GetModuleHandleA("kernel32.dll"), "IsWow64Process");
  if (fnIsWow64Process)
  {
    BOOL isWow;
    if (fnIsWow64Process(GetCurrentProcess(), &isWow))
      g_Is_Wow64 = (isWow != FALSE);
  }
}

#endif


bool IsLargePageSupported();
bool IsLargePageSupported()
{
  #ifdef _WIN64
  return true;
  #else
  OSVERSIONINFO vi;
  vi.dwOSVersionInfoSize = sizeof(vi);
  if (!::GetVersionEx(&vi))
    return false;
  if (vi.dwPlatformId != VER_PLATFORM_WIN32_NT)
    return false;
  if (vi.dwMajorVersion < 5) return false;
  if (vi.dwMajorVersion > 5) return true;
  if (vi.dwMinorVersion < 1) return false;
  if (vi.dwMinorVersion > 1) return true;
  // return g_Is_Wow64;
  return false;
  #endif
}

#ifndef UNDER_CE

static void SetMemoryLock()
{
  if (!IsLargePageSupported())
    return;
  // if (ReadLockMemoryAdd())
  NSecurity::AddLockMemoryPrivilege();

  if (ReadLockMemoryEnable())
  if (NSecurity::Get_LargePages_RiskLevel() == 0)
  {
    // note: child processes can inherit that Privilege
    g_LargePagesMode = NSecurity::EnablePrivilege_LockMemory();
  }
}

extern
bool g_SymLink_Supported;
bool g_SymLink_Supported = false;

static void Set_SymLink_Supported()
{
  g_SymLink_Supported = false;
  OSVERSIONINFO vi;
  vi.dwOSVersionInfoSize = sizeof(vi);
  if (!::GetVersionEx(&vi))
    return;
  if (vi.dwPlatformId != VER_PLATFORM_WIN32_NT || vi.dwMajorVersion < 6)
    return;
  g_SymLink_Supported = true;
  // if (g_SymLink_Supported)
  {
    NSecurity::EnablePrivilege_SymLink();
  }
}

#endif

/*
static const int kNumSwitches = 1;

namespace NKey {
enum Enum
{
  kOpenArachive = 0
};

}

static const CSwitchForm kSwitchForms[kNumSwitches] =
  {
    { L"SOA", NSwitchType::kSimple, false },
  };
*/

// int APIENTRY WinMain2(HINSTANCE hInstance, HINSTANCE /* hPrevInstance */, LPSTR /* lpCmdLine */, int /* nCmdShow */);

static void ErrorMessage(const wchar_t *s)
{
  MessageBoxW(0, s, L"NanaZip", MB_ICONERROR);
}

static void ErrorMessage(const char *s)
{
  ErrorMessage(GetUnicodeString(s));
}


#if defined(_UNICODE) && !defined(_WIN64) && !defined(UNDER_CE)
#define NT_CHECK_FAIL_ACTION ErrorMessage("Unsupported Windows version"); return 1;
#endif

// **************** NanaZip Modification Start ****************
static bool CallExtractOnOpen() {
  UStringVector arcPaths;
  CContextMenuInfo ci;
  FString fullPathF;
  FString parentFolder;

  ci.Load();

  if (
    !g_IsFileTypeHandler ||
    !ci.ExtractOnOpen.Val ||
    ::GetAsyncKeyState(VK_SHIFT) < 0)
  {
    return false;
  }
  if (
    g_MainPath.IsEmpty() ||
    !NFile::NName::GetFullPath(us2fs(g_MainPath), fullPathF))
  {
    return false;
  }
  if (!NFile::NDir::GetOnlyDirPrefix(fullPathF, parentFolder))
  {
    return false;
  }

  arcPaths.Add(fs2us(fullPathF));
  ::ExtractArchives(
    arcPaths,
    fs2us(parentFolder),
    false,
    false,
    ci.WriteZone,
    true);
  return true;
}
// **************** NanaZip Modification Start ****************
// FelixZip Explorer context menu commands:
// --extract-here / --extract-to-folder / --extract-smart /
// --extract-choose / --test-archive <archive-path>
UString GetSubFolderNameForExtract(const UString &arcPath);

static void FelixShowError(const UString &message)
{
  ::MessageBoxW(nullptr, message, L"FelixZip", MB_OK | MB_ICONERROR);
}

static bool FelixPickExtractFolder(const UString &initialDir, UString &outDir)
{
  CMyComPtr<IFileOpenDialog> dialog;
  if (FAILED(::CoCreateInstance(CLSID_FileOpenDialog, nullptr,
      CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&dialog))))
    return false;

  FILEOPENDIALOGOPTIONS options = 0;
  if (FAILED(dialog->GetOptions(&options)))
    return false;
  options |= FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM | FOS_PATHMUSTEXIST |
      FOS_DONTADDTORECENT | FOS_NOCHANGEDIR;
  if (FAILED(dialog->SetOptions(options)))
    return false;

  dialog->SetTitle(L"选择解压目标文件夹");
  dialog->SetOkButtonLabel(L"解压到此文件夹");
  if (!initialDir.IsEmpty())
  {
    CMyComPtr<IShellItem> folder;
    if (SUCCEEDED(::SHCreateItemFromParsingName(
        initialDir, nullptr, IID_PPV_ARGS(&folder))))
      dialog->SetFolder(folder);
  }

  if (FAILED(dialog->Show(nullptr)))
    return false;

  CMyComPtr<IShellItem> result;
  if (FAILED(dialog->GetResult(&result)))
    return false;
  LPWSTR path = nullptr;
  if (FAILED(result->GetDisplayName(SIGDN_FILESYSPATH, &path)) || !path)
    return false;
  outDir = path;
  ::CoTaskMemFree(path);
  return !outDir.IsEmpty();
}

static bool FelixShowAddToArchiveDialog(const UStringVector &paths)
{
  if (paths.IsEmpty())
    return false;
  const UString firstPath = paths[0];
  UString destDir;
  const bool isUnc = firstPath.Len() >= 2 &&
    (firstPath[0] == L'\\' || firstPath[0] == L'/') &&
    (firstPath[1] == L'\\' || firstPath[1] == L'/');
  if (isUnc)
  {
    int sepCount = 0;
    int lastSep = -1;
    for (unsigned k = 2; k < firstPath.Len(); ++k)
    {
      if (firstPath[k] == L'\\' || firstPath[k] == L'/')
      {
        ++sepCount;
        lastSep = static_cast<int>(k);
      }
    }
    if (sepCount <= 1)
    {
      destDir = firstPath;
      if (!destDir.IsEmpty() &&
          destDir.Back() != L'\\' && destDir.Back() != L'/')
        destDir.Add_PathSepar();
    }
    else
    {
      destDir = firstPath.Left(static_cast<unsigned>(lastSep + 1));
    }
  }
  else
  {
    const int slashPos = firstPath.ReverseFind_PathSepar();
    if (slashPos >= 0)
      destDir = firstPath.Left(static_cast<unsigned>(slashPos + 1));
  }
  if (destDir.IsEmpty())
  {
    FelixShowError(L"无法确定压缩包保存位置。");
    return false;
  }

  UString arcName = CreateArchiveName(paths);
  if (arcName.IsEmpty())
    arcName = L"archive";

  const HRESULT res = CompressFiles(
      destDir, arcName, L"", true, paths, false, true, false);
  return SUCCEEDED(res);
}

// Explorer invokes a legacy Player verb once per selected item. Aggregate
// near-simultaneous invocations through a shared memory queue so selecting
// multiple files still opens one compression dialog with all of them.
static const wchar_t* const kFelixAddQueueMap =
    L"Local\\FelixZip.AddToArchive.Queue.v1";
static const wchar_t* const kFelixAddQueueMutex =
    L"Local\\FelixZip.AddToArchive.QueueMutex.v1";
static const wchar_t* const kFelixAddFlushMutex =
    L"Local\\FelixZip.AddToArchive.FlushMutex.v1";
static const DWORD kFelixAddQueueCapacity = 4 * 1024 * 1024;

static void FelixAppendAddQueue(void* view, const UStringVector &paths)
{
  HANDLE hMutex = ::CreateMutexW(nullptr, FALSE, kFelixAddQueueMutex);
  if (hMutex)
    ::WaitForSingleObject(hMutex, 3000);
  DWORD* header = static_cast<DWORD*>(view);
  DWORD used = header[0];
  if (used < 8)
    used = 8;
  const DWORD capacity = kFelixAddQueueCapacity / sizeof(wchar_t);
  const DWORD usedChars = used / sizeof(wchar_t);
  for (unsigned i = 0; i < paths.Size(); ++i)
  {
    const UString& path = paths[i];
    const DWORD need = path.Len() + 1;
    if (usedChars + need > capacity)
      break;
    wchar_t* dest = reinterpret_cast<wchar_t*>(
        static_cast<BYTE*>(view) + used);
    ::memcpy(dest, path.Ptr(), need * sizeof(wchar_t));
    used += need * sizeof(wchar_t);
  }
  header[0] = used;
  if (hMutex)
  {
    ::ReleaseMutex(hMutex);
    ::CloseHandle(hMutex);
  }
}

static void FelixDrainAddQueue(void* view, UStringVector &paths)
{
  paths.Clear();
  HANDLE hMutex = ::CreateMutexW(nullptr, FALSE, kFelixAddQueueMutex);
  if (hMutex)
    ::WaitForSingleObject(hMutex, 3000);
  DWORD* header = static_cast<DWORD*>(view);
  DWORD used = header[0];
  if (used >= 8 && used <= kFelixAddQueueCapacity)
  {
    const wchar_t* cur = reinterpret_cast<const wchar_t*>(
        static_cast<const BYTE*>(view) + 8);
    const wchar_t* end = reinterpret_cast<const wchar_t*>(
        static_cast<const BYTE*>(view) + used);
    while (cur < end && *cur)
    {
      UString path(cur);
      if (!path.IsEmpty())
        paths.Add(path);
      cur += path.Len() + 1;
    }
  }
  header[0] = 8;
  if (hMutex)
  {
    ::ReleaseMutex(hMutex);
    ::CloseHandle(hMutex);
  }
}

static int FelixRunAddToArchiveCommand(int argc, LPWSTR *argv)
{
  UStringVector ownPaths;
  for (int i = 2; i < argc; ++i)
  {
    if (!argv[i] || argv[i][0] == 0)
      continue;
    FString fullPath;
    UString path;
    if (NFile::NName::GetFullPath(us2fs(UString(argv[i])), fullPath))
      path = fs2us(fullPath);
    else
      path = UString(argv[i]);
    while (path.Len() > 3 &&
        (path.Back() == L'\\' || path.Back() == L'/'))
      path.DeleteBack();
    if (path.IsEmpty())
      continue;
    const DWORD attrs = ::GetFileAttributesW(path);
    if (attrs == INVALID_FILE_ATTRIBUTES)
      continue;
    ownPaths.Add(path);
  }
  if (ownPaths.IsEmpty())
  {
    FelixShowError(L"没有指定要压缩的文件或文件夹。");
    return 2;
  }

  HANDLE hMap = ::CreateFileMappingW(
      INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0,
      kFelixAddQueueCapacity, kFelixAddQueueMap);
  void* view = nullptr;
  if (hMap)
    view = ::MapViewOfFile(
        hMap, FILE_MAP_ALL_ACCESS, 0, 0, kFelixAddQueueCapacity);
  if (!hMap || !view)
  {
    if (view)
      ::UnmapViewOfFile(view);
    if (hMap)
      ::CloseHandle(hMap);
    return FelixShowAddToArchiveDialog(ownPaths) ? 0 : 1;
  }

  FelixAppendAddQueue(view, ownPaths);

  HANDLE hFlush = ::CreateMutexW(nullptr, TRUE, kFelixAddFlushMutex);
  if (!hFlush)
  {
    ::UnmapViewOfFile(view);
    ::CloseHandle(hMap);
    return FelixShowAddToArchiveDialog(ownPaths) ? 0 : 1;
  }
  if (::GetLastError() == ERROR_ALREADY_EXISTS)
  {
    ::CloseHandle(hFlush);
    ::UnmapViewOfFile(view);
    ::CloseHandle(hMap);
    return 0;
  }

  // Wait a moment for the remaining invocations from the same Explorer action.
  // Each selected item can arrive in its own process with staggered startup.
  ::Sleep(600);
  DWORD lastSize = *static_cast<volatile DWORD*>(view);
  int stableRounds = 0;
  for (int i = 0; i < 15; ++i)
  {
    ::Sleep(100);
    const DWORD size = *static_cast<volatile DWORD*>(view);
    if (size == lastSize)
    {
      if (++stableRounds >= 3)
        break;
    }
    else
    {
      stableRounds = 0;
      lastSize = size;
    }
  }

  UStringVector allPaths;
  FelixDrainAddQueue(view, allPaths);
  ::ReleaseMutex(hFlush);
  ::CloseHandle(hFlush);
  ::UnmapViewOfFile(view);
  ::CloseHandle(hMap);
  if (allPaths.IsEmpty())
    allPaths = ownPaths;
  return FelixShowAddToArchiveDialog(allPaths) ? 0 : 1;
}

static int FelixRunExplorerCommand(const UString &mode, int argc, LPWSTR *argv)
{
  UStringVector arcPaths;
  for (int i = 2; i < argc; ++i)
  {
    if (!argv[i] || argv[i][0] == 0)
      continue;
    FString fullPath;
    if (NFile::NName::GetFullPath(us2fs(UString(argv[i])), fullPath))
      arcPaths.Add(fs2us(fullPath));
    else
      arcPaths.Add(UString(argv[i]));
  }
  if (arcPaths.IsEmpty())
  {
    FelixShowError(L"没有指定压缩包路径。");
    return 2;
  }

  const DWORD attrs = ::GetFileAttributesW(arcPaths[0]);
  if (attrs == INVALID_FILE_ATTRIBUTES || (attrs & FILE_ATTRIBUTE_DIRECTORY))
  {
    UString message = L"找不到压缩包：";
    message += arcPaths[0];
    FelixShowError(message);
    return 2;
  }

  if (mode.IsEqualTo_NoCase(L"--test-archive"))
  {
    ::TestArchives(arcPaths);
    return 0;
  }

  const UString fullPath = arcPaths[0];
  const int slashPos = fullPath.ReverseFind_PathSepar();
  if (slashPos < 0)
  {
    FelixShowError(L"无法确定压缩包所在文件夹。");
    return 2;
  }
  const UString baseDir = fullPath.Left(static_cast<unsigned>(slashPos + 1));
  const UString fileName = fullPath.Ptr(static_cast<unsigned>(slashPos + 1));

  UString outFolder = baseDir;
  bool smartExtract = false;

  if (mode.IsEqualTo_NoCase(L"--extract-here"))
  {
    // 直接解压到压缩包所在文件夹（不自动新建同名目录）
  }
  else if (mode.IsEqualTo_NoCase(L"--extract-to-folder"))
  {
    UString subFolder = GetSubFolderNameForExtract(fileName);
    if (subFolder.IsEmpty())
      subFolder = L"Archive";
    outFolder += subFolder;
    outFolder.Add_PathSepar();
  }
  else if (mode.IsEqualTo_NoCase(L"--extract-smart"))
  {
    // 单个根目录/单个根文件直接解压到当前文件夹；多个根条目自动建同名文件夹
    smartExtract = true;
  }
  else if (mode.IsEqualTo_NoCase(L"--extract-choose"))
  {
    UString picked;
    if (!FelixPickExtractFolder(baseDir, picked))
      return 0; // 用户取消选择
    outFolder = picked;
    if (!outFolder.IsEmpty() && outFolder.Back() != L'\\' && outFolder.Back() != L'/')
      outFolder.Add_PathSepar();
  }
  else
  {
    return 2;
  }

  CContextMenuInfo ci;
  ci.Load();
  ::ExtractArchives(arcPaths, outFolder, false, false, ci.WriteZone,
      smartExtract, false);
  return 0;
}
// **************** NanaZip Modification End ****************

static int WINAPI WinMain2(int nCmdShow)
{
  g_RAM_Size_Defined = NSystem::GetRamSize(g_RAM_Size);

  #ifdef _WIN32

  /*
  #ifndef _WIN64
  #ifndef UNDER_CE
  {
    HMODULE hMod = GetModuleHandle("Kernel32.dll");
    if (hMod)
    {
      typedef BOOL (WINAPI *PSETDEP)(DWORD);
      #define MY_PROCESS_DEP_ENABLE 1
      PSETDEP procSet = (PSETDEP)GetProcAddress(hMod,"SetProcessDEPPolicy");
      if (procSet)
        procSet(MY_PROCESS_DEP_ENABLE);

      typedef BOOL (WINAPI *HSI)(HANDLE, HEAP_INFORMATION_CLASS ,PVOID, SIZE_T);
      HSI hsi = (HSI)GetProcAddress(hMod, "HeapSetInformation");
      #define MY_HeapEnableTerminationOnCorruption ((HEAP_INFORMATION_CLASS)1)
      if (hsi)
        hsi(NULL, MY_HeapEnableTerminationOnCorruption, NULL, 0);
    }
  }
  #endif
  #endif
  */

  NT_CHECK
  SetLargePageSize();

  #endif

  LoadLangOneTime();

  InitCommonControls();

  #ifndef UNDER_CE
  g_ComCtl32Version = ::GetDllVersion(TEXT("comctl32.dll"));
  g_LVN_ITEMACTIVATE_Support = (g_ComCtl32Version >= MAKELONG(71, 4));
  #endif

  #if defined(_WIN32) && !defined(_WIN64) && !defined(UNDER_CE)
  Set_Wow64();
  #endif


  g_IsSmallScreen = !NWindows::NControl::IsDialogSizeOK(200, 200);

  // OleInitialize is required for drag and drop.
  #ifndef UNDER_CE
  OleInitialize(NULL);
  #endif
  // Maybe needs CoInitializeEx also ?
  // NCOM::CComInitializer comInitializer;

  // **************** NanaZip Modification Start ****************
  // 资源管理器右键菜单命令入口：不创建主窗口，直接调用解压/测试流程后退出。
  #ifndef UNDER_CE
  {
    int argc = 0;
    LPWSTR *argv = ::CommandLineToArgvW(::GetCommandLineW(), &argc);
    if (argv)
    {
      if (argc >= 2)
      {
        const UString shellMode(argv[1]);
        if (shellMode.IsEqualTo_NoCase(L"--add-to-archive"))
        {
          const int exitCode = FelixRunAddToArchiveCommand(argc, argv);
          ::LocalFree(argv);
          return exitCode;
        }
        if (shellMode.IsEqualTo_NoCase(L"--extract-here") ||
            shellMode.IsEqualTo_NoCase(L"--extract-to-folder") ||
            shellMode.IsEqualTo_NoCase(L"--extract-smart") ||
            shellMode.IsEqualTo_NoCase(L"--extract-choose") ||
            shellMode.IsEqualTo_NoCase(L"--test-archive"))
        {
          const int exitCode = FelixRunExplorerCommand(shellMode, argc, argv);
          ::LocalFree(argv);
          return exitCode;
        }
      }
      ::LocalFree(argv);
    }
  }
  #endif
  // **************** NanaZip Modification End ****************

  UString commandsString;
  // MessageBoxW(0, GetCommandLineW(), L"", 0);

  #ifdef UNDER_CE
  commandsString = GetCommandLineW();
  #else
  UString programString;
  SplitStringToTwoStrings(GetCommandLineW(), programString, commandsString);
  #endif

  commandsString.Trim();
  UString paramString, tailString;
  SplitStringToTwoStrings(commandsString, paramString, tailString);
  paramString.Trim();
  tailString.Trim();
  if (tailString.IsPrefixedBy(L"-t"))
    g_ArcFormat = tailString.Ptr(2);
  // **************** NanaZip Modification Start ****************
  else if (tailString.IsEqualTo_NoCase(L"-open"))
    g_IsFileTypeHandler = true;
  // **************** NanaZip Modification End ****************

  /*
  UStringVector switches;
  for (;;)
  {
    if (tailString.IsEmpty())
      break;
    UString s1, s2;
    SplitStringToTwoStrings(tailString, s1, s2);
    if (s2.IsEmpty())
    {
      tailString.Trim();
      switches.Add(tailString);
      break;
    }
    s1.Trim();
    switches.Add(s1);
    tailString = s2;
  }

  FOR_VECTOR(i, switches)
  {
    const UString &sw = switches[i];
    if (sw.IsPrefixedBy(L"-t"))
      g_ArcFormat = sw.Ptr(2);
    //
    else if (sw.IsPrefixedBy(L"-stp"))
    {
      const wchar_t *end;
      UInt32 val = ConvertStringToUInt32(sw.Ptr(4), &end);
      if (*end != 0)
        throw 111;
      g_TypeParseLevel = val;
    }
    else
    //
      throw 112;
  }
  */

  if (!paramString.IsEmpty())
  {
    g_MainPath = paramString;
    // return WinMain2(hInstance, hPrevInstance, lpCmdLine, nCmdShow);

    // MessageBoxW(0, paramString, L"", 0);
  }
  /*
  UStringVector commandStrings;
  NCommandLineParser::SplitCommandLine(GetCommandLineW(), commandStrings);
  NCommandLineParser::CParser parser(kNumSwitches);
  try
  {
    parser.ParseStrings(kSwitchForms, commandStrings);
    const UStringVector &nonSwitchStrings = parser.NonSwitchStrings;
    if (nonSwitchStrings.Size() > 1)
    {
      g_MainPath = nonSwitchStrings[1];
      // g_OpenArchive = parser[NKey::kOpenArachive].ThereIs;
      CFileInfoW fileInfo;
      if (FindFile(g_MainPath, fileInfo))
      {
        if (!fileInfo.IsDir())
          g_OpenArchive = true;
      }
    }
  }
  catch(...) { }
  */

  // **************** NanaZip Modification Start ****************
  if (CallExtractOnOpen())
    return 0;
  // **************** NanaZip Modification End ****************

  #if defined(_WIN32) && !defined(UNDER_CE)
  SetMemoryLock();
  Set_SymLink_Supported();
  #endif

  g_App.ReloadLang();

  MSG msg;
  if (!InitInstance (nCmdShow))
    return FALSE;

  // we will load Global_Codecs at first use instead.
  /*
  OutputDebugStringW(L"Before LoadGlobalCodecs");
  LoadGlobalCodecs();
  OutputDebugStringW(L"After LoadGlobalCodecs");
  */

  #ifndef _UNICODE
  if (g_IsNT)
  {
    HACCEL hAccels = LoadAcceleratorsW(g_hInstance, MAKEINTRESOURCEW(IDR_ACCELERATOR1));
    while (GetMessageW(&msg, NULL, 0, 0))
    {
      if (TranslateAcceleratorW(g_HWND, hAccels, &msg) == 0)
      {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
      }
    }
  }
  else
  #endif
  {
    HACCEL hAccels = LoadAccelerators(g_hInstance, MAKEINTRESOURCE(IDR_ACCELERATOR1));
    while (GetMessage(&msg, NULL, 0, 0))
    {
      if (TranslateAccelerator(g_HWND, hAccels, &msg) == 0)
      {
        // if (g_Hwnd != NULL || !IsDialogMessage(g_Hwnd, &msg))
        // if (!IsDialogMessage(g_Hwnd, &msg))
        TranslateMessage(&msg);
        DispatchMessage(&msg);
      }
    }
  }

  // Destructor of g_CodecsReleaser can release DLLs.
  // But we suppose that it's better to release DLLs here (before destructor).
  FreeGlobalCodecs();

  g_HWND = 0;
  #ifndef UNDER_CE
  OleUninitialize();
  #endif
  return (int)msg.wParam;
}

// **************** NanaZip Modification Start ****************
#include <K7Base.h>
#include <K7User.h>

void NanaZipInitialize()
{
    if (MO_RESULT_SUCCESS_OK != ::K7BaseInitialize())
    {
        ::ErrorMessage(L"K7BaseInitialize Failed");
        ::ExitProcess(1);
    }

    if (MO_RESULT_SUCCESS_OK != ::K7UserInitializeDarkModeSupport())
    {
        ::ErrorMessage(L"K7UserInitializeDarkModeSupport Failed");
    }

    if (MO_RESULT_SUCCESS_OK != ::K7BaseDisableDynamicCodeGeneration())
    {
        ::ErrorMessage(L"K7BaseDisableDynamicCodeGeneration Failed");
    }
}
// **************** NanaZip Modification End ****************

int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE /* hPrevInstance */,
    #ifdef UNDER_CE
    LPWSTR
    #else
    LPSTR
    #endif
    /* lpCmdLine */, int nCmdShow)
{
  g_hInstance = hInstance;

  // **************** NanaZip Modification Start ****************
  ::NanaZipInitialize();
  // **************** NanaZip Modification End ****************

  try
  {
    try
    {
      #ifdef _WIN32
      My_SetDefaultDllDirectories();
      #endif
      return WinMain2(nCmdShow);
    }
    catch (...)
    {
      g_ExitEventLauncher.Exit(true);
      throw;
    }
  }
  catch(const CNewException &)
  {
    ErrorMessage(LangString(IDS_MEM_ERROR));
    return 1;
  }
  catch(const UString &s)
  {
    ErrorMessage(s);
    return 1;
  }
  catch(const AString &s)
  {
    ErrorMessage(s.Ptr());
    return 1;
  }
  catch(const wchar_t *s)
  {
    ErrorMessage(s);
    return 1;
  }
  catch(const char *s)
  {
    ErrorMessage(s);
    return 1;
  }
  catch(int v)
  {
    AString e ("Error: ");
    e.Add_UInt32(v);
    ErrorMessage(e);
    return 1;
  }
  catch(...)
  {
    ErrorMessage("Unknown error");
    return 1;
  }
}

static void SaveWindowInfo(HWND aWnd)
{
  CWindowInfo info;

  #ifdef UNDER_CE

  if (!::GetWindowRect(aWnd, &info.rect))
    return;
  info.maximized = g_Maximized;

  #else

  WINDOWPLACEMENT placement;
  placement.length = sizeof(placement);
  if (!::GetWindowPlacement(aWnd, &placement))
    return;
  info.rect = placement.rcNormalPosition;
  info.maximized = BOOLToBool(::IsZoomed(aWnd));

  #endif

  info.numPanels = g_App.NumPanels;
  info.currentPanel = g_App.LastFocusedPanel;
  info.splitterPos = g_Splitter.GetPos();

  info.Save();
}

static void ExecuteCommand(UINT commandID)
{
  CPanel::CDisableTimerProcessing disableTimerProcessing1(g_App.Panels[0]);
  CPanel::CDisableTimerProcessing disableTimerProcessing2(g_App.Panels[1]);

  switch (commandID)
  {
    case kMenuCmdID_Toolbar_Add: g_App.AddToArchive(); break;
    case kMenuCmdID_Toolbar_Extract: g_App.ExtractArchives(); break;
    case kMenuCmdID_Toolbar_Test: g_App.TestArchives(); break;
  }
}

LRESULT CALLBACK WndProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam)
{
  switch (message)
  {
    case WM_COMMAND:
    {
      unsigned wmId    = LOWORD(wParam);
      unsigned wmEvent = HIWORD(wParam);
      if ((HWND) lParam != NULL && wmEvent != 0)
        break;
      if (wmId >= kMenuCmdID_Toolbar_Start && wmId < kMenuCmdID_Toolbar_End)
      {
        ExecuteCommand(wmId);
        return 0;
      }
      if (OnMenuCommand(hWnd, wmId))
        return 0;
      break;
    }
    case WM_INITMENUPOPUP:
      OnMenuActivating(hWnd, HMENU(wParam), LOWORD(lParam));
      break;

    /*
    It doesn't help
    case WM_EXITMENULOOP:
      {
        OnMenuUnActivating(hWnd);
        break;
      }
    case WM_UNINITMENUPOPUP:
      OnMenuUnActivating(hWnd, HMENU(wParam), lParam);
      break;
    */

    case WM_CREATE:
    {
      g_HWND = hWnd;
      /*
      INITCOMMONCONTROLSEX icex;
      icex.dwSize = sizeof(INITCOMMONCONTROLSEX);
      icex.dwICC  = ICC_BAR_CLASSES;
      InitCommonControlsEx(&icex);

      // Toolbar buttons used to create the first 4 buttons.
      TBBUTTON tbb [ ] =
      {
        // {0, 0, TBSTATE_ENABLED, BTNS_SEP, 0L, 0},
        // {VIEW_PARENTFOLDER, kParentFolderID, TBSTATE_ENABLED, BTNS_BUTTON, 0L, 0},
          // {0, 0, TBSTATE_ENABLED, BTNS_SEP, 0L, 0},
        {VIEW_NEWFOLDER, ID_FILE_CREATEFOLDER, TBSTATE_ENABLED, BTNS_BUTTON, 0L, 0},
      };

      int baseID = 100;
      NWindows::NControl::CToolBar aToolBar;
      aToolBar.Attach(::CreateToolbarEx (hWnd,
        WS_CHILD | WS_BORDER | WS_VISIBLE | TBSTYLE_TOOLTIPS, //  | TBSTYLE_FLAT
        baseID + 2, 11,
        (HINSTANCE)HINST_COMMCTRL, IDB_VIEW_SMALL_COLOR,
        (LPCTBBUTTON)&tbb, ARRAY_SIZE(tbb),
        0, 0, 100, 30, sizeof (TBBUTTON)));
      */
      // HCURSOR cursor = ::LoadCursor(0, IDC_SIZEWE);
      // ::SetCursor(cursor);

      if (g_PanelsInfoDefined)
        g_Splitter.SetPos(hWnd, g_SplitterPos);
      else
      {
        g_Splitter.SetRatio(hWnd, kSplitterRateMax / 2);
        g_SplitterPos = g_Splitter.GetPos();
      }

      RECT rect;
      ::GetClientRect(hWnd, &rect);
      int xSize = rect.right;
      int xSizes[2];
      xSizes[0] = g_Splitter.GetPos();
      xSizes[1] = xSize - kSplitterWidth - xSizes[0];
      if (xSizes[1] < 0)
        xSizes[1] = 0;

      g_App.CreateDragTarget();

      COpenResult openRes;
      bool needOpenArc = false;

      UString fullPath = g_MainPath;
      if (!fullPath.IsEmpty() /* && g_OpenArchive */)
      {
        if (!NFile::NName::IsAbsolutePath(fullPath))
        {
          FString fullPathF;
          if (NFile::NName::GetFullPath(us2fs(fullPath), fullPathF))
            fullPath = fs2us(fullPathF);
        }
        if (NFile::NFind::DoesFileExist_FollowLink(us2fs(fullPath)))
          needOpenArc = true;
      }

      HRESULT res = g_App.Create(hWnd, fullPath, g_ArcFormat, xSizes,
          needOpenArc,
          openRes);

      if (res == E_ABORT)
        return -1;

      if ((needOpenArc && !openRes.ArchiveIsOpened) || res != S_OK)
      {
        UString m ("Error");
        if (res == S_FALSE || res == S_OK)
        {
          m = MyFormatNew(openRes.Encrypted ?
                IDS_CANT_OPEN_ENCRYPTED_ARCHIVE :
                IDS_CANT_OPEN_ARCHIVE,
              fullPath);
        }
        else if (res != S_OK)
          m = HResultToMessage(res);
        if (!openRes.ErrorMessage.IsEmpty())
        {
          m.Add_LF();
          m += openRes.ErrorMessage;
        }
        ErrorMessage(m);
        return -1;
      }

      g_WindowWasCreated = true;

      // g_SplitterPos = 0;

      // ::DragAcceptFiles(hWnd, TRUE);
      RegisterDragDrop(hWnd, g_App._dropTarget);

      break;
    }

    case WM_DESTROY:
    {
      // ::DragAcceptFiles(hWnd, FALSE);
      RevokeDragDrop(hWnd);
      g_App._dropTarget.Release();

      if (g_WindowWasCreated)
        g_App.Save();

      g_App.Release();

      if (g_WindowWasCreated)
        SaveWindowInfo(hWnd);

      g_ExitEventLauncher.Exit(true);
      PostQuitMessage(0);
      break;
    }

    // case WM_MOVE: break;

    case WM_LBUTTONDOWN:
      g_StartCaptureMousePos = LOWORD(lParam);
      g_StartCaptureSplitterPos = g_Splitter.GetPos();
      ::SetCapture(hWnd);
      break;

    case WM_LBUTTONUP:
    {
      ::ReleaseCapture();
      break;
    }

    case WM_MOUSEMOVE:
    {
      if ((wParam & MK_LBUTTON) != 0 && ::GetCapture() == hWnd)
      {
        g_Splitter.SetPos(hWnd, g_StartCaptureSplitterPos +
            (short)LOWORD(lParam) - g_StartCaptureMousePos);
        g_App.MoveSubWindows();
      }
      break;
    }

    case WM_SIZE:
    {
      if (g_CanChangeSplitter)
        g_Splitter.SetPosFromRatio(hWnd);
      else
      {
        g_Splitter.SetPos(hWnd, g_SplitterPos );
        g_CanChangeSplitter = true;
      }

      // fix status bar on resize
      g_App.Refresh_StatusBar();

      g_Maximized = (wParam == SIZE_MAXIMIZED) || (wParam == SIZE_MAXSHOW);

      g_App.MoveSubWindows();
      /*
      int xSize = LOWORD(lParam);
      int ySize = HIWORD(lParam);
      // int xSplitter = 2;
      int xWidth = g_SplitPos;
      // int xSplitPos = xWidth;
      g_Panel[0]._listView.MoveWindow(0, 0, xWidth, ySize);
      g_Panel[1]._listView.MoveWindow(xSize - xWidth, 0, xWidth, ySize);
      */
      return 0;
      // break;
    }

    case WM_SETFOCUS:
      // g_App.SetFocus(g_App.LastFocusedPanel);
      g_App.SetFocusToLastItem();
      break;

    /*
    case WM_ACTIVATE:
    {
      int fActive = LOWORD(wParam);
      switch (fActive)
      {
        case WA_INACTIVE:
        {
          // g_FocusIndex = g_App.LastFocusedPanel;
          // g_App.LastFocusedPanel = g_App.GetFocusedPanelIndex();
          // return 0;
        }
      }
      break;
    }
    */

    /*
    case kLangWasChangedMessage:
      MyLoadMenu();
      return 0;
    */

    /*
    case WM_SETTINGCHANGE:
      break;
    */

    case WM_NOTIFY:
    {
      g_App.OnNotify((int)wParam, (LPNMHDR)lParam);
      break;
    }

    /*
    case WM_DROPFILES:
    {
      g_App.GetFocusedPanel().CompressDropFiles((HDROP)wParam);
      return 0 ;
    }
    */

    case WM_DPICHANGED:
    {
        g_App.ReloadToolbars();

        auto lprcNewScale = reinterpret_cast<RECT*>(lParam);

        ::SetWindowPos(
            hWnd,
            nullptr,
            lprcNewScale->left,
            lprcNewScale->top,
            lprcNewScale->right - lprcNewScale->left,
            lprcNewScale->bottom - lprcNewScale->top,
            SWP_NOZORDER | SWP_NOACTIVATE);

        ::UpdateWindow(hWnd);
    }
  }
  #ifndef _UNICODE
  if (g_IsNT)
    return DefWindowProcW(hWnd, message, wParam, lParam);
  else
  #endif
    return DefWindowProc(hWnd, message, wParam, lParam);

}

static int Window_GetRealHeight(NWindows::CWindow &w)
{
  RECT rect;
  w.GetWindowRect(&rect);
  int res = RECT_SIZE_Y(rect);
  #ifndef UNDER_CE
  WINDOWPLACEMENT placement;
  if (w.GetPlacement(&placement))
    res += placement.rcNormalPosition.top;
  #endif
  return res;
}

void CApp::MoveSubWindows()
{
  HWND hWnd = _window;
  RECT rect;
  if (hWnd == 0)
    return;
  ::GetClientRect(hWnd, &rect);
  int xSize = rect.right;
  if (xSize == 0)
    return;
  int headerSize = 0;

  #ifdef UNDER_CE
  _commandBar.AutoSize();
  {
    _commandBar.Show(true); // maybe we need it for
    headerSize += _commandBar.Height();
  }
  #endif

  if (_toolBar)
  {
    _toolBar.AutoSize();
    #ifdef UNDER_CE
    int h2 = Window_GetRealHeight(_toolBar);
    _toolBar.Move(0, headerSize, xSize, h2);
    #endif
    headerSize += Window_GetRealHeight(_toolBar);
  }

  int ySize = MyMax((int)(rect.bottom - headerSize), 0);

  if (NumPanels > 1)
  {
    Panels[0].Move(0, headerSize, g_Splitter.GetPos(), ySize);
    int xWidth1 = g_Splitter.GetPos() + kSplitterWidth;
    Panels[1].Move(xWidth1, headerSize, xSize - xWidth1, ySize);
  }
  else
  {
    /*
    int otherPanel = 1 - LastFocusedPanel;
    if (PanelsCreated[otherPanel])
      Panels[otherPanel].Move(0, headerSize, 0, ySize);
    */
    Panels[LastFocusedPanel].Move(0, headerSize, xSize, ySize);
  }
}
