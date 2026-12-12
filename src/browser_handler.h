#pragma once

#include <atomic>
#include <chrono>
#include <string>

#include "adblocker.h"
#include "include/cef_client.h"
#include "include/cef_display_handler.h"
#include "include/cef_download_handler.h"
#include "include/cef_keyboard_handler.h"
#include "include/cef_life_span_handler.h"
#include "include/cef_load_handler.h"
#include "include/cef_request_handler.h"
#include "settings_manager.h"
#include "tab_manager.h"

namespace spark {

/// Central CEF client managing the top 58px HTML toolbar browser, all content
/// tab browsers, downloads, and live settings inside the main OS window.
class BrowserHandler : public CefClient,
                       public CefLifeSpanHandler,
                       public CefLoadHandler,
                       public CefDisplayHandler,
                       public CefKeyboardHandler,
                       public CefRequestHandler,
                       public CefDownloadHandler {
 public:
  explicit BrowserHandler(std::string active_boot_perf_mode = "lite");
  ~BrowserHandler() override;

  static BrowserHandler* GetInstance();

  /// Creates the main OS window, top 58px toolbar browser, and initial tab.
  void InitializeUI();

  /// Called by OS window callbacks on TID_UI.
  void OnWindowResized(int width, int height);
  bool OnWindowCloseRequested();
  void OnPeriodicTick();
  void OnWindowFocus();

  /// Pushes updated state JSON to the toolbar and open internal pages.
  void PushToolbarState();
  void PushNewTabTelemetry(CefRefPtr<CefBrowser> browser);
  void PushSettingsState(CefRefPtr<CefBrowser> browser);
  void PushAllInternalPages();

  // CefClient methods:
  CefRefPtr<CefLifeSpanHandler> GetLifeSpanHandler() override { return this; }
  CefRefPtr<CefLoadHandler> GetLoadHandler() override { return this; }
  CefRefPtr<CefDisplayHandler> GetDisplayHandler() override { return this; }
  CefRefPtr<CefKeyboardHandler> GetKeyboardHandler() override { return this; }
  CefRefPtr<CefRequestHandler> GetRequestHandler() override { return this; }
  CefRefPtr<CefDownloadHandler> GetDownloadHandler() override { return this; }

  bool OnProcessMessageReceived(CefRefPtr<CefBrowser> browser,
                                CefRefPtr<CefFrame> frame,
                                CefProcessId source_process,
                                CefRefPtr<CefProcessMessage> message) override;

  // CefLifeSpanHandler methods:
  bool OnBeforePopup(CefRefPtr<CefBrowser> browser,
                     CefRefPtr<CefFrame> frame,
                     const CefString& target_url,
                     const CefString& target_frame_name,
                     CefLifeSpanHandler::WindowOpenDisposition target_disposition,
                     bool user_gesture,
                     const CefPopupFeatures& popupFeatures,
                     CefWindowInfo& windowInfo,
                     CefRefPtr<CefClient>& client,
                     CefBrowserSettings& settings,
                     CefRefPtr<CefDictionaryValue>& extra_info,
                     bool* no_javascript_access) override;
  void OnAfterCreated(CefRefPtr<CefBrowser> browser) override;
  bool DoClose(CefRefPtr<CefBrowser> browser) override;
  void OnBeforeClose(CefRefPtr<CefBrowser> browser) override;

  // CefLoadHandler methods:
  void OnLoadingStateChange(CefRefPtr<CefBrowser> browser,
                            bool isLoading,
                            bool canGoBack,
                            bool canGoForward) override;
  void OnLoadEnd(CefRefPtr<CefBrowser> browser,
                 CefRefPtr<CefFrame> frame,
                 int httpStatusCode) override;
  void OnLoadError(CefRefPtr<CefBrowser> browser,
                   CefRefPtr<CefFrame> frame,
                   ErrorCode errorCode,
                   const CefString& errorText,
                   const CefString& failedUrl) override;

  // CefDisplayHandler methods:
  void OnAddressChange(CefRefPtr<CefBrowser> browser,
                       CefRefPtr<CefFrame> frame,
                       const CefString& url) override;
  void OnTitleChange(CefRefPtr<CefBrowser> browser,
                     const CefString& title) override;

  // CefKeyboardHandler methods:
  bool OnPreKeyEvent(CefRefPtr<CefBrowser> browser,
                     const CefKeyEvent& event,
                     CefEventHandle os_event,
                     bool* is_keyboard_shortcut) override;

  // CefRequestHandler methods:
  bool OnBeforeBrowse(CefRefPtr<CefBrowser> browser,
                      CefRefPtr<CefFrame> frame,
                      CefRefPtr<CefRequest> request,
                      bool user_gesture,
                      bool is_redirect) override;
  CefRefPtr<CefResourceRequestHandler> GetResourceRequestHandler(
      CefRefPtr<CefBrowser> browser,
      CefRefPtr<CefFrame> frame,
      CefRefPtr<CefRequest> request,
      bool is_navigation,
      bool is_download,
      const CefString& request_initiator,
      bool& disable_default_handling) override;

  // CefDownloadHandler methods:
  bool CanDownload(CefRefPtr<CefBrowser> browser,
                   const CefString& url,
                   const CefString& request_method) override;
  void OnBeforeDownload(
      CefRefPtr<CefBrowser> browser,
      CefRefPtr<CefDownloadItem> download_item,
      const CefString& suggested_name,
      CefRefPtr<CefBeforeDownloadCallback> callback) override;
  void OnDownloadUpdated(
      CefRefPtr<CefBrowser> browser,
      CefRefPtr<CefDownloadItem> download_item,
      CefRefPtr<CefDownloadItemCallback> callback) override;

 private:
  bool IsToolbarBrowser(CefRefPtr<CefBrowser> browser) const;
  bool IsSettingsBrowser(CefRefPtr<CefBrowser> browser) const;
  void ApplySettingsToRuntime();
  void FocusToolbarOmnibox();
  void ResizeToolbar(int width);
  void SyncWindowTitle();

  CefWindowHandle main_window_ = kNullWindowHandle;
  CefRefPtr<CefBrowser> toolbar_browser_;
  std::atomic<int> toolbar_browser_id_{-1};
  bool pending_toolbar_creation_ = false;
  bool toolbar_ready_ = false;
  bool toolbar_menu_open_ = false;
  bool is_shutting_down_ = false;
  int client_width_ = 1024;
  int client_height_ = 600;
  uint64_t cached_ram_mb_ = 0;

  std::string active_boot_perf_mode_;
  SettingsManager settings_manager_;
  TabManager tab_manager_;
  AdBlocker adblocker_;
  CefRefPtr<AdBlockResourceRequestHandler> adblock_request_handler_;

  DownloadStatus download_status_;
  int last_pushed_dl_percent_ = -2;
  std::chrono::steady_clock::time_point last_dl_push_time_;

  IMPLEMENT_REFCOUNTING(BrowserHandler);
  DISALLOW_COPY_AND_ASSIGN(BrowserHandler);
};

}  // namespace spark
