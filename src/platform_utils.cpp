#include "platform_utils.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <unordered_set>
#include <vector>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <knownfolders.h>
#include <objbase.h>
#include <psapi.h>
#include <shellapi.h>
#include <shlobj.h>
#include <tlhelp32.h>
#else
#include <cstdlib>
#include <fstream>
#include <limits.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

namespace spark {

namespace {

#ifdef _WIN32
constexpr int kSparkIconResourceId = 101;
const wchar_t kWindowClassName[] = L"SparkMainWindow";
const UINT_PTR kPeriodicTimerId = 1001;
const int kResizeBorderPx = 5;

struct WindowState {
  MainWindowCallbacks callbacks;
};

std::wstring Utf8ToWide(const std::string& utf8) {
  if (utf8.empty()) {
    return std::wstring();
  }
  int len = MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(),
                                static_cast<int>(utf8.size()), nullptr, 0);
  if (len <= 0) {
    return std::wstring();
  }
  std::wstring wide(static_cast<size_t>(len), L'\0');
  MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(), static_cast<int>(utf8.size()),
                      &wide[0], len);
  return wide;
}

std::string WideToUtf8(const std::wstring& wide) {
  if (wide.empty()) {
    return std::string();
  }
  int len = WideCharToMultiByte(CP_UTF8, 0, wide.c_str(),
                                static_cast<int>(wide.size()), nullptr, 0,
                                nullptr, nullptr);
  if (len <= 0) {
    return std::string();
  }
  std::string utf8(static_cast<size_t>(len), '\0');
  WideCharToMultiByte(CP_UTF8, 0, wide.c_str(), static_cast<int>(wide.size()),
                      &utf8[0], len, nullptr, nullptr);
  return utf8;
}

bool FileExistsWide(const std::wstring& path) {
  DWORD attrs = GetFileAttributesW(path.c_str());
  return attrs != INVALID_FILE_ATTRIBUTES;
}

LRESULT HandleNcHitTest(HWND hwnd, LPARAM lparam) {
  if (IsZoomed(hwnd)) {
    return HTCLIENT;
  }

  POINT pt;
  pt.x = static_cast<LONG>(static_cast<short>(LOWORD(lparam)));
  pt.y = static_cast<LONG>(static_cast<short>(HIWORD(lparam)));

  RECT rc = {};
  GetWindowRect(hwnd, &rc);

  const bool left = (pt.x >= rc.left && pt.x < rc.left + kResizeBorderPx);
  const bool right = (pt.x < rc.right && pt.x >= rc.right - kResizeBorderPx);
  const bool top = (pt.y >= rc.top && pt.y < rc.top + kResizeBorderPx);
  const bool bottom = (pt.y < rc.bottom && pt.y >= rc.bottom - kResizeBorderPx);

  if (top && left) return HTTOPLEFT;
  if (top && right) return HTTOPRIGHT;
  if (bottom && left) return HTBOTTOMLEFT;
  if (bottom && right) return HTBOTTOMRIGHT;
  if (left) return HTLEFT;
  if (right) return HTRIGHT;
  if (top) return HTTOP;
  if (bottom) return HTBOTTOM;
  return HTCLIENT;
}

LRESULT CALLBACK MainWndProc(HWND hwnd,
                             UINT msg,
                             WPARAM wparam,
                             LPARAM lparam) {
  auto* state =
      reinterpret_cast<WindowState*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));

  switch (msg) {
    case WM_NCCREATE: {
      auto* cs = reinterpret_cast<CREATESTRUCTW*>(lparam);
      auto* created_state = reinterpret_cast<WindowState*>(cs->lpCreateParams);
      SetWindowLongPtrW(hwnd, GWLP_USERDATA,
                        reinterpret_cast<LONG_PTR>(created_state));
      return TRUE;
    }
    case WM_NCCALCSIZE: {
      if (wparam == TRUE) {
        // Return 0 without calling DefWindowProc so Windows 7 never allocates
        // or paints a non-client white/gray border frame.
        return 0;
      }
      break;
    }
    case WM_NCACTIVATE: {
      // Prevent Windows 7 Classic / Aero Basic from drawing a non-client
      // border when activation state changes.
      return TRUE;
    }
    case WM_NCPAINT: {
      return 0;
    }
    case WM_GETMINMAXINFO: {
      auto* mmi = reinterpret_cast<MINMAXINFO*>(lparam);
      HMONITOR mon = MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST);
      MONITORINFO mi = {};
      mi.cbSize = sizeof(mi);
      if (GetMonitorInfoW(mon, &mi)) {
        const RECT& work = mi.rcWork;
        const RECT& mon_rc = mi.rcMonitor;
        mmi->ptMaxPosition.x = work.left - mon_rc.left;
        mmi->ptMaxPosition.y = work.top - mon_rc.top;
        mmi->ptMaxSize.x = work.right - work.left;
        mmi->ptMaxSize.y = work.bottom - work.top;
      }
      mmi->ptMinTrackSize.x = 480;
      mmi->ptMinTrackSize.y = 320;
      return 0;
    }
    case WM_NCHITTEST: {
      return HandleNcHitTest(hwnd, lparam);
    }
    case WM_SIZE: {
      if (state && state->callbacks.on_resize && wparam != SIZE_MINIMIZED) {
        int width = LOWORD(lparam);
        int height = HIWORD(lparam);
        state->callbacks.on_resize(width, height);
      }
      return 0;
    }
    case WM_SETFOCUS: {
      if (state && state->callbacks.on_focus) {
        state->callbacks.on_focus();
      }
      return 0;
    }
    case WM_TIMER: {
      if (wparam == kPeriodicTimerId && state && state->callbacks.on_timer) {
        state->callbacks.on_timer();
      }
      return 0;
    }
    case WM_CLOSE: {
      if (state && state->callbacks.on_close) {
        if (!state->callbacks.on_close()) {
          // Defer destruction until CEF child browsers finish closing.
          return 0;
        }
      }
      DestroyWindow(hwnd);
      return 0;
    }
    case WM_DESTROY: {
      KillTimer(hwnd, kPeriodicTimerId);
      delete state;
      SetWindowLongPtrW(hwnd, GWLP_USERDATA, 0);
      return 0;
    }
    default:
      break;
  }

  return DefWindowProcW(hwnd, msg, wparam, lparam);
}

std::string EncodeFileUriPath(const std::string& path) {
  std::string out = "file:///";
  for (size_t i = 0; i < path.size(); ++i) {
    unsigned char ch = static_cast<unsigned char>(path[i]);
    if (ch == '\\') {
      out.push_back('/');
    } else if (ch == ' ') {
      out += "%20";
    } else if (ch == '#') {
      out += "%23";
    } else if (ch == '?') {
      out += "%3F";
    } else {
      out.push_back(static_cast<char>(ch));
    }
  }
  return out;
}
#endif  // _WIN32

std::string SanitizeFilename(const std::string& raw) {
  std::string name = raw;
  size_t slash = name.find_last_of("/\\");
  if (slash != std::string::npos) {
    name = name.substr(slash + 1);
  }
  for (char& ch : name) {
    unsigned char u = static_cast<unsigned char>(ch);
    if (u < 0x20 || ch == '<' || ch == '>' || ch == ':' || ch == '"' ||
        ch == '/' || ch == '\\' || ch == '|' || ch == '?' || ch == '*') {
      ch = '_';
    }
  }
  while (!name.empty() && (name.back() == ' ' || name.back() == '.')) {
    name.pop_back();
  }
  if (name.empty()) {
    return "download";
  }
  return name;
}

}  // namespace

CefWindowHandle PlatformUtils::CreateMainWindow(const std::string& title,
                                                int width,
                                                int height,
                                                MainWindowCallbacks callbacks) {
#ifdef _WIN32
  HINSTANCE hinstance = GetModuleHandleW(nullptr);

  HICON icon_big = static_cast<HICON>(LoadImageW(
      hinstance, MAKEINTRESOURCEW(kSparkIconResourceId), IMAGE_ICON,
      GetSystemMetrics(SM_CXICON), GetSystemMetrics(SM_CYICON),
      LR_DEFAULTCOLOR));
  HICON icon_small = static_cast<HICON>(LoadImageW(
      hinstance, MAKEINTRESOURCEW(kSparkIconResourceId), IMAGE_ICON,
      GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON),
      LR_DEFAULTCOLOR));

  WNDCLASSEXW wc = {};
  wc.cbSize = sizeof(WNDCLASSEXW);
  wc.style = CS_HREDRAW | CS_VREDRAW;
  wc.lpfnWndProc = MainWndProc;
  wc.hInstance = hinstance;
  wc.hIcon = icon_big;
  wc.hIconSm = icon_small;
  wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
  wc.hbrBackground = CreateSolidBrush(RGB(12, 13, 16));
  wc.lpszClassName = kWindowClassName;
  RegisterClassExW(&wc);

  // Clamp window size to the current desktop work area (ideal for 1024x600).
  RECT work_area = {0, 0, width, height};
  SystemParametersInfoW(SPI_GETWORKAREA, 0, &work_area, 0);
  int avail_w = work_area.right - work_area.left;
  int avail_h = work_area.bottom - work_area.top;
  int win_w = (avail_w > 0 && width > avail_w) ? avail_w : width;
  int win_h = (avail_h > 0 && height > avail_h) ? avail_h : height;
  int pos_x = work_area.left + ((avail_w > win_w) ? (avail_w - win_w) / 2 : 0);
  int pos_y = work_area.top + ((avail_h > win_h) ? (avail_h - win_h) / 2 : 0);

  auto* state = new WindowState{std::move(callbacks)};
  std::wstring wide_title = Utf8ToWide(title);

  HWND hwnd = CreateWindowExW(
      0, kWindowClassName, wide_title.c_str(),
      WS_POPUP | WS_THICKFRAME | WS_MINIMIZEBOX | WS_MAXIMIZEBOX |
          WS_CLIPCHILDREN | WS_CLIPSIBLINGS,
      pos_x, pos_y, win_w, win_h, nullptr, nullptr, hinstance, state);

  if (hwnd) {
    // Explicitly strip caption/dialog/border bits and flush frame metrics so
    // Windows 7 never draws a startup white/gray non-client border.
    LONG_PTR style = GetWindowLongPtrW(hwnd, GWL_STYLE);
    style &= ~(WS_CAPTION | WS_DLGFRAME | WS_BORDER);
    SetWindowLongPtrW(hwnd, GWL_STYLE, style);

    LONG_PTR ex_style = GetWindowLongPtrW(hwnd, GWL_EXSTYLE);
    ex_style &= ~(WS_EX_DLGMODALFRAME | WS_EX_WINDOWEDGE | WS_EX_CLIENTEDGE |
                  WS_EX_STATICEDGE);
    SetWindowLongPtrW(hwnd, GWL_EXSTYLE, ex_style);

    SetWindowPos(hwnd, nullptr, 0, 0, 0, 0,
                 SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE |
                     SWP_FRAMECHANGED);

    if (icon_big) {
      SendMessageW(hwnd, WM_SETICON, ICON_BIG,
                   reinterpret_cast<LPARAM>(icon_big));
    }
    if (icon_small) {
      SendMessageW(hwnd, WM_SETICON, ICON_SMALL,
                   reinterpret_cast<LPARAM>(icon_small));
    }
  }

  return hwnd;
#else
  (void)title;
  (void)width;
  (void)height;
  (void)callbacks;
  return 0;
#endif
}

void PlatformUtils::ShowMainWindow(CefWindowHandle window) {
#ifdef _WIN32
  if (window) {
    ShowWindow(window, SW_SHOWNORMAL);
    UpdateWindow(window);
  }
#else
  (void)window;
#endif
}

void PlatformUtils::DestroyMainWindow(CefWindowHandle window) {
#ifdef _WIN32
  if (window && IsWindow(window)) {
    DestroyWindow(window);
  }
#else
  (void)window;
#endif
}

void PlatformUtils::DestroyBrowserWindow(CefWindowHandle browser_window) {
#ifdef _WIN32
  if (browser_window && IsWindow(browser_window)) {
    DestroyWindow(browser_window);
  }
#else
  (void)browser_window;
#endif
}

void PlatformUtils::SetMainWindowTitle(CefWindowHandle window,
                                         const std::string& title) {
#ifdef _WIN32
  if (window && IsWindow(window)) {
    std::wstring wide_title = Utf8ToWide(title);
    SetWindowTextW(window, wide_title.c_str());
  }
#else
  (void)window;
  (void)title;
#endif
}

void PlatformUtils::MinimizeWindow(CefWindowHandle window) {
#ifdef _WIN32
  if (window && IsWindow(window)) {
    ShowWindow(window, SW_MINIMIZE);
  }
#else
  (void)window;
#endif
}

void PlatformUtils::ToggleMaximizeWindow(CefWindowHandle window) {
#ifdef _WIN32
  if (window && IsWindow(window)) {
    ShowWindow(window, IsZoomed(window) ? SW_RESTORE : SW_MAXIMIZE);
  }
#else
  (void)window;
#endif
}

bool PlatformUtils::IsWindowMaximized(CefWindowHandle window) {
#ifdef _WIN32
  return window && IsWindow(window) && IsZoomed(window) != FALSE;
#else
  (void)window;
  return false;
#endif
}

void PlatformUtils::StartWindowDrag(CefWindowHandle window) {
#ifdef _WIN32
  if (window && IsWindow(window)) {
    ReleaseCapture();
    SendMessageW(window, WM_NCLBUTTONDOWN, HTCAPTION, 0);
  }
#else
  (void)window;
#endif
}

void PlatformUtils::GetClientSize(CefWindowHandle window,
                                  int& width,
                                  int& height) {
#ifdef _WIN32
  RECT rect = {0, 0, 1024, 600};
  if (window && GetClientRect(window, &rect)) {
    width = std::max(0L, rect.right - rect.left);
    height = std::max(0L, rect.bottom - rect.top);
    return;
  }
  width = 1024;
  height = 600;
#else
  (void)window;
  width = 1024;
  height = 600;
#endif
}

void PlatformUtils::ResizeChildWindow(CefWindowHandle child,
                                      int x,
                                      int y,
                                      int width,
                                      int height) {
#ifdef _WIN32
  if (child && IsWindow(child)) {
    SetWindowPos(child, nullptr, x, y, std::max(1, width), std::max(1, height),
                 SWP_NOZORDER | SWP_NOACTIVATE);
  }
#else
  (void)child;
  (void)x;
  (void)y;
  (void)width;
  (void)height;
#endif
}

void PlatformUtils::ShowChildWindow(CefWindowHandle child, bool visible) {
#ifdef _WIN32
  if (child && IsWindow(child)) {
    ShowWindow(child, visible ? SW_SHOW : SW_HIDE);
  }
#else
  (void)child;
  (void)visible;
#endif
}

void PlatformUtils::FocusWindow(CefWindowHandle window) {
#ifdef _WIN32
  if (window && IsWindow(window)) {
    SetFocus(window);
  }
#else
  (void)window;
#endif
}

void PlatformUtils::SetToolbarDropdownRegion(CefWindowHandle toolbar_hwnd,
                                             int toolbar_width,
                                             int toolbar_base_height,
                                             bool menu_open,
                                             int menu_x,
                                             int menu_y,
                                             int menu_w,
                                             int menu_h) {
#ifdef _WIN32
  if (!toolbar_hwnd || !IsWindow(toolbar_hwnd)) {
    return;
  }

  const int w = std::max(1, toolbar_width);
  const int base_h = std::max(1, toolbar_base_height);

  if (menu_open && menu_w > 0 && menu_h > 0) {
    const int total_h = std::max(base_h, menu_y + menu_h + 4);
    SetWindowPos(toolbar_hwnd, HWND_TOP, 0, 0, w, total_h, SWP_NOACTIVATE);

    HRGN rgn_bar = CreateRectRgn(0, 0, w, base_h);
    HRGN rgn_menu = CreateRoundRectRgn(menu_x, menu_y, menu_x + menu_w + 1,
                                       menu_y + menu_h + 1, 10, 10);
    if (rgn_bar && rgn_menu) {
      CombineRgn(rgn_bar, rgn_bar, rgn_menu, RGN_OR);
      DeleteObject(rgn_menu);
      if (SetWindowRgn(toolbar_hwnd, rgn_bar, TRUE) == 0) {
        DeleteObject(rgn_bar);
      }
    } else {
      if (rgn_bar) DeleteObject(rgn_bar);
      if (rgn_menu) DeleteObject(rgn_menu);
    }
  } else {
    SetWindowRgn(toolbar_hwnd, nullptr, TRUE);
    SetWindowPos(toolbar_hwnd, nullptr, 0, 0, w, base_h,
                 SWP_NOZORDER | SWP_NOACTIVATE);
  }
#else
  (void)toolbar_hwnd;
  (void)toolbar_width;
  (void)toolbar_base_height;
  (void)menu_open;
  (void)menu_x;
  (void)menu_y;
  (void)menu_w;
  (void)menu_h;
#endif
}

void PlatformUtils::StartTimer(CefWindowHandle window, uint32_t interval_ms) {
#ifdef _WIN32
  if (window && IsWindow(window)) {
    SetTimer(window, kPeriodicTimerId, interval_ms, nullptr);
  }
#else
  (void)window;
  (void)interval_ms;
#endif
}

void PlatformUtils::StopTimer(CefWindowHandle window) {
#ifdef _WIN32
  if (window && IsWindow(window)) {
    KillTimer(window, kPeriodicTimerId);
  }
#else
  (void)window;
#endif
}

std::string PlatformUtils::GetExecutableDir() {
#ifdef _WIN32
  std::wstring buf(MAX_PATH, L'\0');
  DWORD len = GetModuleFileNameW(nullptr, &buf[0], MAX_PATH);
  while (len == buf.size() && buf.size() < 32768) {
    buf.resize(buf.size() * 2);
    len = GetModuleFileNameW(nullptr, &buf[0], static_cast<DWORD>(buf.size()));
  }
  buf.resize(len);
  size_t slash = buf.find_last_of(L"\\/");
  if (slash != std::wstring::npos) {
    buf.resize(slash);
  }
  return WideToUtf8(buf);
#else
  char buf[PATH_MAX] = {};
  ssize_t len = readlink("/proc/self/exe", buf, sizeof(buf) - 1);
  if (len <= 0) {
    return ".";
  }
  std::string path(buf, static_cast<size_t>(len));
  size_t slash = path.find_last_of('/');
  return (slash != std::string::npos) ? path.substr(0, slash) : ".";
#endif
}

std::string PlatformUtils::GetAssetsUiUrl() {
  std::string exe_dir = GetExecutableDir();
#ifdef _WIN32
  return EncodeFileUriPath(exe_dir + "\\assets\\ui.html");
#else
  return "file://" + exe_dir + "/assets/ui.html";
#endif
}

std::string PlatformUtils::GetNewTabFilePath() {
  std::string exe_dir = GetExecutableDir();
#ifdef _WIN32
  return exe_dir + "\\assets\\newtab.html";
#else
  return exe_dir + "/assets/newtab.html";
#endif
}

std::string PlatformUtils::GetSettingsFilePath() {
  std::string exe_dir = GetExecutableDir();
#ifdef _WIN32
  return exe_dir + "\\assets\\settings.html";
#else
  return exe_dir + "/assets/settings.html";
#endif
}

std::string PlatformUtils::GetSettingsJsonPath() {
  std::string exe_dir = GetExecutableDir();
#ifdef _WIN32
  return exe_dir + "\\settings.json";
#else
  return exe_dir + "/settings.json";
#endif
}

std::string PlatformUtils::GetDownloadsDir() {
#ifdef _WIN32
  PWSTR known_path = nullptr;
  if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Downloads, 0, nullptr,
                                     &known_path)) &&
      known_path) {
    std::wstring dir(known_path);
    CoTaskMemFree(known_path);
    if (!dir.empty()) {
      CreateDirectoryW(dir.c_str(), nullptr);
      return WideToUtf8(dir);
    }
  }
  if (known_path) {
    CoTaskMemFree(known_path);
  }

  wchar_t docs_path[MAX_PATH] = {};
  if (SUCCEEDED(SHGetFolderPathW(nullptr, CSIDL_MYDOCUMENTS, nullptr,
                                 SHGFP_TYPE_CURRENT, docs_path)) &&
      docs_path[0] != L'\0') {
    std::wstring dir = std::wstring(docs_path) + L"\\Downloads";
    CreateDirectoryW(dir.c_str(), nullptr);
    return WideToUtf8(dir);
  }

  std::wstring fallback = Utf8ToWide(GetExecutableDir()) + L"\\Downloads";
  CreateDirectoryW(fallback.c_str(), nullptr);
  return WideToUtf8(fallback);
#else
  const char* home = getenv("HOME");
  std::string dir = home ? std::string(home) + "/Downloads"
                         : GetExecutableDir() + "/Downloads";
  mkdir(dir.c_str(), 0755);
  return dir;
#endif
}

std::string PlatformUtils::MakeUniqueDownloadPath(
    const std::string& dir,
    const std::string& suggested_name) {
  std::string clean_name = SanitizeFilename(suggested_name);
#ifdef _WIN32
  std::wstring wdir = Utf8ToWide(dir);
  if (!wdir.empty() && wdir.back() != L'\\' && wdir.back() != L'/') {
    wdir.push_back(L'\\');
  }
  std::wstring wname = Utf8ToWide(clean_name);
  std::wstring candidate = wdir + wname;
  if (!FileExistsWide(candidate)) {
    return WideToUtf8(candidate);
  }

  size_t dot = wname.find_last_of(L'.');
  std::wstring stem = (dot != std::wstring::npos && dot > 0)
                          ? wname.substr(0, dot)
                          : wname;
  std::wstring ext =
      (dot != std::wstring::npos && dot > 0) ? wname.substr(dot) : L"";

  for (int i = 1; i <= 999; ++i) {
    candidate = wdir + stem + L" (" + std::to_wstring(i) + L")" + ext;
    if (!FileExistsWide(candidate)) {
      return WideToUtf8(candidate);
    }
  }
  return WideToUtf8(wdir + wname);
#else
  std::string sep = (!dir.empty() && dir.back() != '/') ? "/" : "";
  std::string candidate = dir + sep + clean_name;
  struct stat st = {};
  if (stat(candidate.c_str(), &st) != 0) {
    return candidate;
  }
  size_t dot = clean_name.find_last_of('.');
  std::string stem = (dot != std::string::npos && dot > 0)
                         ? clean_name.substr(0, dot)
                         : clean_name;
  std::string ext =
      (dot != std::string::npos && dot > 0) ? clean_name.substr(dot) : "";
  for (int i = 1; i <= 999; ++i) {
    candidate = dir + sep + stem + " (" + std::to_string(i) + ")" + ext;
    if (stat(candidate.c_str(), &st) != 0) {
      return candidate;
    }
  }
  return dir + sep + clean_name;
#endif
}

void PlatformUtils::OpenFolderInExplorer(const std::string& dir_path) {
#ifdef _WIN32
  std::wstring wdir = Utf8ToWide(dir_path);
  if (!wdir.empty()) {
    ShellExecuteW(nullptr, L"open", wdir.c_str(), nullptr, nullptr,
                  SW_SHOWNORMAL);
  }
#else
  (void)dir_path;
#endif
}

bool PlatformUtils::RelaunchSelf() {
#ifdef _WIN32
  std::wstring exe_path(MAX_PATH, L'\0');
  DWORD len = GetModuleFileNameW(nullptr, &exe_path[0], MAX_PATH);
  while (len == exe_path.size() && exe_path.size() < 32768) {
    exe_path.resize(exe_path.size() * 2);
    len = GetModuleFileNameW(nullptr, &exe_path[0],
                             static_cast<DWORD>(exe_path.size()));
  }
  exe_path.resize(len);
  if (exe_path.empty()) {
    return false;
  }

  std::wstring cmd = L"\"" + exe_path + L"\"";
  STARTUPINFOW si = {};
  si.cb = sizeof(si);
  PROCESS_INFORMATION pi = {};
  if (CreateProcessW(exe_path.c_str(), &cmd[0], nullptr, nullptr, FALSE, 0,
                     nullptr, nullptr, &si, &pi)) {
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return true;
  }
  return false;
#else
  return false;
#endif
}

bool PlatformUtils::ReadTextFile(const std::string& path,
                                 std::string& out_content) {
  out_content.clear();
#ifdef _WIN32
  std::wstring wpath = Utf8ToWide(path);
  HANDLE file = CreateFileW(wpath.c_str(), GENERIC_READ, FILE_SHARE_READ,
                            nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL,
                            nullptr);
  if (file == INVALID_HANDLE_VALUE) {
    return false;
  }
  LARGE_INTEGER size = {};
  if (!GetFileSizeEx(file, &size) || size.QuadPart < 0 ||
      size.QuadPart > 4 * 1024 * 1024) {
    CloseHandle(file);
    return false;
  }
  out_content.resize(static_cast<size_t>(size.QuadPart));
  DWORD total_read = 0;
  while (total_read < static_cast<DWORD>(size.QuadPart)) {
    DWORD chunk = 0;
    if (!ReadFile(file, &out_content[total_read],
                  static_cast<DWORD>(size.QuadPart) - total_read, &chunk,
                  nullptr) ||
        chunk == 0) {
      CloseHandle(file);
      out_content.clear();
      return false;
    }
    total_read += chunk;
  }
  CloseHandle(file);
  return true;
#else
  std::ifstream in(path, std::ios::in | std::ios::binary);
  if (!in.is_open()) {
    return false;
  }
  in.seekg(0, std::ios::end);
  std::streamoff sz = in.tellg();
  if (sz < 0 || sz > 4 * 1024 * 1024) {
    return false;
  }
  out_content.resize(static_cast<size_t>(sz));
  in.seekg(0, std::ios::beg);
  if (sz > 0) {
    in.read(&out_content[0], sz);
  }
  return !in.fail();
#endif
}

bool PlatformUtils::WriteTextFile(const std::string& path,
                                  const std::string& content) {
#ifdef _WIN32
  std::wstring wpath = Utf8ToWide(path);
  HANDLE file = CreateFileW(wpath.c_str(), GENERIC_WRITE, 0, nullptr,
                            CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
  if (file == INVALID_HANDLE_VALUE) {
    return false;
  }
  DWORD total_written = 0;
  const DWORD len = static_cast<DWORD>(content.size());
  while (total_written < len) {
    DWORD chunk = 0;
    if (!WriteFile(file, content.data() + total_written, len - total_written,
                   &chunk, nullptr)) {
      CloseHandle(file);
      return false;
    }
    total_written += chunk;
  }
  CloseHandle(file);
  return true;
#else
  std::ofstream out(path, std::ios::out | std::ios::binary | std::ios::trunc);
  if (!out.is_open()) {
    return false;
  }
  out.write(content.data(), static_cast<std::streamsize>(content.size()));
  out.flush();
  return !out.fail();
#endif
}

std::string PlatformUtils::GetCacheDir() {
#ifdef _WIN32
  wchar_t local_app_data[MAX_PATH] = {};
  DWORD len = GetEnvironmentVariableW(L"LOCALAPPDATA", local_app_data, MAX_PATH);
  std::wstring base;
  if (len > 0 && len < MAX_PATH) {
    base = std::wstring(local_app_data, len) + L"\\Spark";
  } else {
    base = Utf8ToWide(GetExecutableDir()) + L"\\userdata";
  }
  CreateDirectoryW(base.c_str(), nullptr);
  std::wstring cache = base + L"\\Cache";
  CreateDirectoryW(cache.c_str(), nullptr);
  return WideToUtf8(cache);
#else
  const char* home = getenv("HOME");
  std::string base = home ? std::string(home) + "/.cache/spark"
                          : GetExecutableDir() + "/userdata";
  return base;
#endif
}

uint64_t PlatformUtils::GetProcessRamMB() {
#ifdef _WIN32
  uint64_t total_bytes = 0;
  const DWORD self_pid = GetCurrentProcessId();

  PROCESS_MEMORY_COUNTERS pmc = {};
  pmc.cb = sizeof(pmc);
  if (GetProcessMemoryInfo(GetCurrentProcess(), &pmc, sizeof(pmc))) {
    total_bytes += pmc.WorkingSetSize;
  }

  // Sum CEF child processes (renderers, utility/network) spawned by this
  // browser process so the RAM pill reflects the full footprint on 2 GB RAM.
  HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
  if (snap != INVALID_HANDLE_VALUE) {
    std::vector<std::pair<DWORD, DWORD>> procs;
    PROCESSENTRY32W pe = {};
    pe.dwSize = sizeof(pe);
    if (Process32FirstW(snap, &pe)) {
      do {
        procs.emplace_back(pe.th32ProcessID, pe.th32ParentProcessID);
      } while (Process32NextW(snap, &pe));
    }
    CloseHandle(snap);

    std::unordered_set<DWORD> tree_pids;
    tree_pids.insert(self_pid);
    bool added = true;
    while (added) {
      added = false;
      for (const auto& entry : procs) {
        if (tree_pids.count(entry.second) && !tree_pids.count(entry.first)) {
          tree_pids.insert(entry.first);
          added = true;
        }
      }
    }

    for (DWORD pid : tree_pids) {
      if (pid == self_pid) {
        continue;
      }
      HANDLE proc =
          OpenProcess(PROCESS_QUERY_INFORMATION | PROCESS_VM_READ, FALSE, pid);
      if (!proc) {
        proc = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
      }
      if (proc) {
        PROCESS_MEMORY_COUNTERS child_pmc = {};
        child_pmc.cb = sizeof(child_pmc);
        if (GetProcessMemoryInfo(proc, &child_pmc, sizeof(child_pmc))) {
          total_bytes += child_pmc.WorkingSetSize;
        }
        CloseHandle(proc);
      }
    }
  }

  return total_bytes / (1024ULL * 1024ULL);
#else
  std::ifstream statm("/proc/self/statm");
  uint64_t pages = 0;
  uint64_t resident = 0;
  if (statm >> pages >> resident) {
    long page_size = sysconf(_SC_PAGESIZE);
    if (page_size > 0) {
      return (resident * static_cast<uint64_t>(page_size)) / (1024ULL * 1024ULL);
    }
  }
  return 0;
#endif
}

}  // namespace spark
