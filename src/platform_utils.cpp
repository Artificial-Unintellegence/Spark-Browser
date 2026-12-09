#include "platform_utils.h"

#include <algorithm>
#include <cctype>
#include <unordered_set>
#include <vector>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <psapi.h>
#include <tlhelp32.h>
#else
#include <fstream>
#include <limits.h>
#include <unistd.h>
#endif

namespace spark {

namespace {

#ifdef _WIN32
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
        // Remove the standard Windows 7 title bar and frame for custom chrome.
        return 0;
      }
      break;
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
#endif  // _WIN32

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

}  // namespace

CefWindowHandle PlatformUtils::CreateMainWindow(const std::string& title,
                                                int width,
                                                int height,
                                                MainWindowCallbacks callbacks) {
#ifdef _WIN32
  HINSTANCE hinstance = GetModuleHandleW(nullptr);

  WNDCLASSEXW wc = {};
  wc.cbSize = sizeof(WNDCLASSEXW);
  wc.style = CS_HREDRAW | CS_VREDRAW;
  wc.lpfnWndProc = MainWndProc;
  wc.hInstance = hinstance;
  wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
  wc.hbrBackground = CreateSolidBrush(RGB(11, 15, 23));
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
