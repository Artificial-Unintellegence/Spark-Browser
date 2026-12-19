#pragma once

#include <cstdint>
#include <functional>
#include <string>

#include "include/cef_browser.h"

namespace spark {

/// Callbacks invoked by the OS main window event loop on the UI thread.
struct MainWindowCallbacks {
  std::function<void(int width, int height)> on_resize;
  /// Return true to allow immediate window destruction, false to defer while
  /// CEF child browsers shut down.
  std::function<bool()> on_close;
  std::function<void()> on_timer;
  std::function<void()> on_focus;
};

/// Cross-platform OS abstraction for frameless windowing, paths, downloads,
/// and RAM queries. Implemented for Windows 7+ (Win32) with Linux stubs.
class PlatformUtils {
 public:
  /// Creates the top-level frameless browser window sized for 1024x600 netbooks.
  static CefWindowHandle CreateMainWindow(const std::string& title,
                                          int width,
                                          int height,
                                          MainWindowCallbacks callbacks);

  static void ShowMainWindow(CefWindowHandle window);
  static void DestroyMainWindow(CefWindowHandle window);
  static void DestroyBrowserWindow(CefWindowHandle browser_window);
  static void SetMainWindowTitle(CefWindowHandle window,
                                 const std::string& title);

  static void MinimizeWindow(CefWindowHandle window);
  static void ToggleMaximizeWindow(CefWindowHandle window);
  static bool IsWindowMaximized(CefWindowHandle window);
  static void StartWindowDrag(CefWindowHandle window);

  static void GetClientSize(CefWindowHandle window, int& width, int& height);
  static void ResizeChildWindow(CefWindowHandle child,
                                int x,
                                int y,
                                int width,
                                int height);
  static void ShowChildWindow(CefWindowHandle child, bool visible);
  static void FocusWindow(CefWindowHandle window);

  /// Expands or restores the toolbar child HWND region for the dropdown menu.
  static void SetToolbarDropdownRegion(CefWindowHandle toolbar_hwnd,
                                       int toolbar_width,
                                       int toolbar_base_height,
                                       bool menu_open,
                                       int menu_x,
                                       int menu_y,
                                       int menu_w,
                                       int menu_h);

  /// Starts/stops a repeating timer (in milliseconds) on the main window.
  static void StartTimer(CefWindowHandle window, uint32_t interval_ms);
  static void StopTimer(CefWindowHandle window);

  /// Returns the directory containing the running executable (UTF-8, no trailing slash).
  static std::string GetExecutableDir();

  /// Returns a file:/// URL to bundled assets/ui.html.
  static std::string GetAssetsUiUrl();

  /// Returns the local filesystem path to bundled assets/newtab.html.
  static std::string GetNewTabFilePath();

  /// Returns the local filesystem path to bundled assets/settings.html.
  static std::string GetSettingsFilePath();

  /// Returns the path to settings.json next to the executable.
  static std::string GetSettingsJsonPath();

  /// Returns the user's Downloads directory (with Documents/exe fallback).
  static std::string GetDownloadsDir();

  /// Builds a collision-free file path inside |dir| for |suggested_name|.
  static std::string MakeUniqueDownloadPath(const std::string& dir,
                                            const std::string& suggested_name);

  /// Opens the given directory in the OS file explorer.
  static void OpenFolderInExplorer(const std::string& dir_path);

  /// Spawns a fresh instance of Spark for applying restart-only settings.
  static bool RelaunchSelf();

  /// UTF-8 safe file I/O helpers (no exceptions).
  static bool ReadTextFile(const std::string& path, std::string& out_content);
  static bool WriteTextFile(const std::string& path, const std::string& content);

  /// Returns a writable cache directory path for CEF persistence.
  static std::string GetCacheDir();

  /// Returns total working-set RAM usage in megabytes via GetProcessMemoryInfo
  /// (sums the browser process and its spawned CEF child processes on Windows).
  static uint64_t GetProcessRamMB();
};

}  // namespace spark
