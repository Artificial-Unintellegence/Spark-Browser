#pragma once

#include <chrono>
#include <cstdint>
#include <deque>
#include <string>
#include <vector>

#include "include/cef_browser.h"
#include "include/cef_client.h"

namespace spark {

constexpr int kToolbarHeightPx = 58;
constexpr int kDefaultAutoSuspendSeconds = 120;
constexpr const char kDefaultHomeUrl[] = "https://google.com";
constexpr const char kNewTabUrl[] = "spark://newtab";
constexpr const char kSettingsUrl[] = "spark://settings";

struct DownloadStatus {
  bool visible = false;
  uint32_t id = 0;
  std::string filename;
  int percent = 0;
  bool in_progress = false;
  bool complete = false;
  bool canceled = false;
};

struct TabInfo {
  int id = 0;
  CefRefPtr<CefBrowser> browser;
  int browser_id = -1;
  std::string url;
  std::string title;
  bool is_loading = false;
  bool can_go_back = false;
  bool can_go_forward = false;
  bool is_sleeping = false;
  bool pending_close = false;
  std::chrono::steady_clock::time_point last_active;
};

/// Manages browser tabs, window bounds, and configurable background tab
/// auto-suspender to conserve RAM on 2 GB systems. All methods run on TID_UI.
class TabManager {
 public:
  TabManager() = default;

  void Initialize(CefWindowHandle main_window, CefRefPtr<CefClient> client);

  void SetHomeUrl(const std::string& home_url);
  const std::string& GetHomeUrl() const { return home_url_; }

  void SetAutoSuspendSeconds(int seconds);
  int GetAutoSuspendSeconds() const { return auto_suspend_seconds_; }

  /// Creates a new tab navigating to |url| (defaults to configured home_url_).
  int CreateTab(const std::string& url, bool activate = true);

  /// Opens |url| or focuses an existing tab already showing that spark:// URL.
  void OpenOrFocusUrl(const std::string& url);

  /// Switches active tab; automatically wakes sleeping tabs.
  void SelectTab(int tab_id);

  /// Closes the specified tab (or active tab if tab_id <= 0).
  void CloseTab(int tab_id);

  /// Navigates the active tab to a URL or Google search query.
  void NavigateActive(const std::string& input);

  void GoBack();
  void GoForward();
  void Reload();
  void GoHome();

  /// Called when a CefBrowser instance finishes creation.
  void AttachBrowser(CefRefPtr<CefBrowser> browser);

  /// Called in OnBeforeClose; cleans up user-closed tabs.
  void OnBrowserClosed(int browser_id);

  /// State updates from CefDisplayHandler / CefLoadHandler.
  void OnAddressChange(int browser_id, const std::string& url);
  void OnTitleChange(int browser_id, const std::string& title);
  void OnLoadingStateChange(int browser_id,
                            bool is_loading,
                            bool can_go_back,
                            bool can_go_forward);

  /// Suspends background tabs inactive for >= auto_suspend_seconds_.
  /// Returns true if at least one tab transitioned to sleeping.
  bool SuspendInactiveTabs();

  /// Updates child window dimensions for the active tab.
  void ResizeActiveTab(int client_width, int client_height);

  /// Gives Win32/OS focus to the active tab if live.
  void FocusActiveTab();

  /// Closes all live content browsers during application shutdown.
  void CloseAllBrowsers(bool force_close);

  int GetActiveTabId() const { return active_tab_id_; }
  int GetLiveBrowserCount() const;
  int GetSleepingCount() const;
  int GetTabCount() const { return static_cast<int>(tabs_.size()); }
  CefRefPtr<CefBrowser> GetActiveBrowser() const;
  std::vector<CefRefPtr<CefBrowser>> GetLiveBrowsers() const;
  bool IsActiveNewTab() const;
  std::string GetActiveTitle() const;

  /// Serializes tabs, active navigation flags, adblock count, RAM, theme,
  /// home URL, and download progress.
  std::string BuildStateJson(uint64_t blocked_count,
                             bool adblock_enabled,
                             uint64_t ram_mb,
                             bool is_maximized,
                             const std::string& theme,
                             const DownloadStatus& download) const;

  /// Serializes lightweight telemetry + theme for spark://newtab.
  std::string BuildNewTabTelemetryJson(uint64_t ram_mb,
                                       const std::string& theme) const;

  /// Pure helper: normalizes omnibox input into a navigable URL or Google search.
  static std::string NormalizeInputToUrl(const std::string& raw_input,
                                         const std::string& fallback_home);

  /// Pure helper: normalizes spark://newtab/ -> spark://newtab etc.
  static std::string FormatDisplayUrl(const std::string& url);

  /// Pure helper: escapes a UTF-8 string for safe JSON embedding.
  static std::string EscapeJson(const std::string& input);

 private:
  TabInfo* FindTabById(int tab_id);
  const TabInfo* FindTabById(int tab_id) const;
  TabInfo* FindTabByBrowserId(int browser_id);
  void SpawnBrowserForTab(TabInfo& tab);
  void ApplyVisibilityAndBounds();

  CefWindowHandle main_window_ = kNullWindowHandle;
  CefRefPtr<CefClient> client_;
  std::vector<TabInfo> tabs_;
  std::deque<int> pending_tab_ids_;
  int next_tab_id_ = 1;
  int active_tab_id_ = -1;
  int client_width_ = 1024;
  int client_height_ = 600;
  bool shutting_down_ = false;
  std::string home_url_ = kDefaultHomeUrl;
  int auto_suspend_seconds_ = kDefaultAutoSuspendSeconds;
};

}  // namespace spark
