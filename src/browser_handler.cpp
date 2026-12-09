#include "browser_handler.h"

#include <algorithm>
#include <sstream>

#include "include/base/cef_callback.h"
#include "include/cef_app.h"
#include "include/cef_parser.h"
#include "include/wrapper/cef_closure_task.h"
#include "include/wrapper/cef_helpers.h"
#include "platform_utils.h"

namespace spark {

namespace {

BrowserHandler* g_handler = nullptr;

// Cross-platform Chromium Windows virtual key codes populated in CefKeyEvent.
constexpr int kVKeyLeft = 0x25;
constexpr int kVKeyRight = 0x27;
constexpr int kVKeyL = 0x4C;
constexpr int kVKeyT = 0x54;
constexpr int kVKeyW = 0x57;
constexpr int kVKeyF5 = 0x74;

std::string EscapeHtml(const std::string& text) {
  std::string out;
  out.reserve(text.size());
  for (char ch : text) {
    switch (ch) {
      case '&':
        out += "&amp;";
        break;
      case '<':
        out += "&lt;";
        break;
      case '>':
        out += "&gt;";
        break;
      case '"':
        out += "&quot;";
        break;
      default:
        out.push_back(ch);
        break;
    }
  }
  return out;
}

std::string MakeErrorPageDataUri(const std::string& failed_url,
                                 const std::string& error_text,
                                 int error_code) {
  std::ostringstream html;
  html << "<!doctype html><html><body style='background:#0b0f17;color:#e2e8f0;"
          "font-family:Segoe UI,sans-serif;padding:36px;'>"
          "<h2 style='margin:0 0 10px;color:#f87171;'>Page failed to load</h2>"
          "<p style='color:#94a3b8;'>URL: "
       << EscapeHtml(failed_url)
       << "</p><p style='color:#94a3b8;'>Error: " << EscapeHtml(error_text)
       << " (" << error_code << ")</p></body></html>";
  std::string raw = html.str();
  return "data:text/html;base64," +
         CefURIEncode(CefBase64Encode(raw.data(), raw.size()), false)
             .ToString();
}

}  // namespace

BrowserHandler::BrowserHandler() {
  DCHECK(!g_handler);
  g_handler = this;
  adblock_request_handler_ = new AdBlockResourceRequestHandler(&adblocker_);

  adblocker_.SetOnBlockedCallback([](uint64_t /*new_total*/) {
    if (CefCurrentlyOn(TID_UI)) {
      if (auto* h = BrowserHandler::GetInstance()) {
        h->PushToolbarState();
      }
      return;
    }
    CefPostTask(TID_UI, base::BindOnce([]() {
                  if (auto* h = BrowserHandler::GetInstance()) {
                    h->PushToolbarState();
                  }
                }));
  });
}

BrowserHandler::~BrowserHandler() {
  g_handler = nullptr;
}

// static
BrowserHandler* BrowserHandler::GetInstance() {
  return g_handler;
}

void BrowserHandler::InitializeUI() {
  CEF_REQUIRE_UI_THREAD();

  MainWindowCallbacks callbacks;
  callbacks.on_resize = [this](int w, int h) { OnWindowResized(w, h); };
  callbacks.on_close = [this]() { return OnWindowCloseRequested(); };
  callbacks.on_timer = [this]() { OnPeriodicTick(); };
  callbacks.on_focus = [this]() { OnWindowFocus(); };

  main_window_ = PlatformUtils::CreateMainWindow("Spark", 1024, 600,
                                                 std::move(callbacks));
  PlatformUtils::GetClientSize(main_window_, client_width_, client_height_);
  tab_manager_.Initialize(main_window_, this);

  // Create Top Toolbar Browser (fixed 58px height).
  pending_toolbar_creation_ = true;
  CefWindowInfo toolbar_info;
  toolbar_info.SetAsChild(
      main_window_,
      CefRect(0, 0, std::max(1, client_width_), kToolbarHeightPx));

  CefBrowserSettings toolbar_settings;
  CefBrowserHost::CreateBrowser(toolbar_info, this,
                                PlatformUtils::GetAssetsUiUrl(),
                                toolbar_settings, nullptr, nullptr);

  // Create initial active tab pointing to spark://newtab.
  tab_manager_.CreateTab(kHomeUrl, true);

  cached_ram_mb_ = PlatformUtils::GetProcessRamMB();
  PlatformUtils::ShowMainWindow(main_window_);
  PlatformUtils::StartTimer(main_window_, 5000);
}

void BrowserHandler::OnWindowResized(int width, int height) {
  client_width_ = std::max(1, width);
  client_height_ = std::max(kToolbarHeightPx + 1, height);
  ResizeToolbar(client_width_);
  tab_manager_.ResizeActiveTab(client_width_, client_height_);
  PushToolbarState();
}

bool BrowserHandler::OnWindowCloseRequested() {
  if (is_shutting_down_) {
    return (toolbar_browser_ == nullptr &&
            tab_manager_.GetLiveBrowserCount() == 0);
  }

  is_shutting_down_ = true;
  PlatformUtils::StopTimer(main_window_);

  const int total_live =
      (toolbar_browser_ ? 1 : 0) + tab_manager_.GetLiveBrowserCount();
  if (total_live == 0) {
    return true;
  }

  tab_manager_.CloseAllBrowsers(true);
  if (toolbar_browser_) {
    toolbar_browser_->GetHost()->CloseBrowser(true);
  }
  return false;
}

void BrowserHandler::OnPeriodicTick() {
  CEF_REQUIRE_UI_THREAD();
  if (is_shutting_down_) {
    return;
  }
  tab_manager_.SuspendInactiveTabs();
  cached_ram_mb_ = PlatformUtils::GetProcessRamMB();
  PushToolbarState();
}

void BrowserHandler::OnWindowFocus() {
  tab_manager_.FocusActiveTab();
}

bool BrowserHandler::IsToolbarBrowser(CefRefPtr<CefBrowser> browser) const {
  return browser && toolbar_browser_id_ >= 0 &&
         browser->GetIdentifier() == toolbar_browser_id_;
}

void BrowserHandler::ResizeToolbar(int width) {
  if (toolbar_browser_) {
    CefWindowHandle hwnd = toolbar_browser_->GetHost()->GetWindowHandle();
    if (hwnd) {
      PlatformUtils::ResizeChildWindow(hwnd, 0, 0, std::max(1, width),
                                       kToolbarHeightPx);
    }
  }
}

void BrowserHandler::SyncWindowTitle() {
  if (main_window_) {
    std::string title = tab_manager_.GetActiveTitle();
    if (title != "Spark") {
      title += " - Spark";
    }
    PlatformUtils::SetMainWindowTitle(main_window_, title);
  }
}

void BrowserHandler::FocusToolbarOmnibox() {
  if (toolbar_browser_) {
    toolbar_browser_->GetHost()->SetFocus(true);
    if (toolbar_ready_) {
      toolbar_browser_->GetMainFrame()->ExecuteJavaScript(
          "if (window.focusOmnibox) { window.focusOmnibox(); }",
          toolbar_browser_->GetMainFrame()->GetURL(), 0);
    }
  }
}

void BrowserHandler::PushNewTabTelemetry(CefRefPtr<CefBrowser> browser) {
  if (!browser || is_shutting_down_) {
    return;
  }
  CefRefPtr<CefFrame> frame = browser->GetMainFrame();
  if (!frame) {
    return;
  }
  std::string url = frame->GetURL().ToString();
  if (url.compare(0, 14, "spark://newtab") != 0) {
    return;
  }
  std::string json = tab_manager_.BuildNewTabTelemetryJson(cached_ram_mb_);
  std::string js =
      "if (window.updateSparkNewTab) { window.updateSparkNewTab(" + json +
      "); }";
  frame->ExecuteJavaScript(js, url, 0);
}

void BrowserHandler::PushToolbarState() {
  CEF_REQUIRE_UI_THREAD();
  if (!toolbar_browser_ || !toolbar_ready_ || is_shutting_down_) {
    return;
  }
  const bool maximized = PlatformUtils::IsWindowMaximized(main_window_);
  std::string json = tab_manager_.BuildStateJson(
      adblocker_.GetBlockedCount(), cached_ram_mb_, maximized);
  std::string js = "if (window.updateBrowserUI) { window.updateBrowserUI(" +
                   json + "); }";
  toolbar_browser_->GetMainFrame()->ExecuteJavaScript(
      js, toolbar_browser_->GetMainFrame()->GetURL(), 0);

  if (tab_manager_.IsActiveNewTab()) {
    PushNewTabTelemetry(tab_manager_.GetActiveBrowser());
  }
}

bool BrowserHandler::OnProcessMessageReceived(
    CefRefPtr<CefBrowser> browser,
    CefRefPtr<CefFrame> frame,
    CefProcessId source_process,
    CefRefPtr<CefProcessMessage> message) {
  CEF_REQUIRE_UI_THREAD();
  (void)frame;
  (void)source_process;

  if (!IsToolbarBrowser(browser) || !message || !message->IsValid()) {
    return false;
  }

  if (message->GetName() != "toolbar.command") {
    return false;
  }

  CefRefPtr<CefListValue> args = message->GetArgumentList();
  if (!args || args->GetSize() < 1) {
    return false;
  }

  std::string cmd = args->GetString(0).ToString();
  if (cmd == "newTab") {
    std::string url = (args->GetSize() >= 2) ? args->GetString(1).ToString()
                                             : std::string(kHomeUrl);
    tab_manager_.CreateTab(url, true);
  } else if (cmd == "closeTab" && args->GetSize() >= 2) {
    tab_manager_.CloseTab(args->GetInt(1));
  } else if (cmd == "selectTab" && args->GetSize() >= 2) {
    tab_manager_.SelectTab(args->GetInt(1));
  } else if (cmd == "navigate" && args->GetSize() >= 2) {
    tab_manager_.NavigateActive(args->GetString(1).ToString());
  } else if (cmd == "goBack") {
    tab_manager_.GoBack();
  } else if (cmd == "goForward") {
    tab_manager_.GoForward();
  } else if (cmd == "reload") {
    tab_manager_.Reload();
  } else if (cmd == "goHome") {
    tab_manager_.GoHome();
  } else if (cmd == "requestState") {
    toolbar_ready_ = true;
    cached_ram_mb_ = PlatformUtils::GetProcessRamMB();
  } else if (cmd == "minimizeWindow") {
    PlatformUtils::MinimizeWindow(main_window_);
    return true;
  } else if (cmd == "maximizeWindow") {
    PlatformUtils::ToggleMaximizeWindow(main_window_);
  } else if (cmd == "closeWindow") {
    if (!OnWindowCloseRequested()) {
      return true;
    }
    PlatformUtils::DestroyMainWindow(main_window_);
    return true;
  } else if (cmd == "startDrag") {
    PlatformUtils::StartWindowDrag(main_window_);
    return true;
  } else {
    return false;
  }

  SyncWindowTitle();
  PushToolbarState();
  return true;
}

bool BrowserHandler::OnBeforePopup(
    CefRefPtr<CefBrowser> browser,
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
    bool* no_javascript_access) {
  CEF_REQUIRE_UI_THREAD();
  (void)browser;
  (void)frame;
  (void)target_frame_name;
  (void)target_disposition;
  (void)user_gesture;
  (void)popupFeatures;
  (void)windowInfo;
  (void)client;
  (void)settings;
  (void)extra_info;
  (void)no_javascript_access;

  std::string url = target_url.ToString();
  if (!url.empty()) {
    CefPostTask(TID_UI, base::BindOnce(
                            [](std::string popup_url) {
                              if (auto* h = BrowserHandler::GetInstance()) {
                                h->tab_manager_.CreateTab(popup_url, true);
                                h->PushToolbarState();
                              }
                            },
                            url));
  }
  return true;
}

void BrowserHandler::OnAfterCreated(CefRefPtr<CefBrowser> browser) {
  CEF_REQUIRE_UI_THREAD();
  if (!browser) {
    return;
  }

  if (pending_toolbar_creation_) {
    pending_toolbar_creation_ = false;
    toolbar_browser_ = browser;
    toolbar_browser_id_ = browser->GetIdentifier();
    ResizeToolbar(client_width_);
    return;
  }

  tab_manager_.AttachBrowser(browser);
  PushToolbarState();
}

bool BrowserHandler::DoClose(CefRefPtr<CefBrowser> browser) {
  CEF_REQUIRE_UI_THREAD();

  // Destroy only the child browser window rather than letting CEF forward
  // WM_CLOSE to the main parent window when a tab closes or auto-suspends.
  if (browser) {
    CefWindowHandle hwnd = browser->GetHost()->GetWindowHandle();
    if (hwnd) {
      PlatformUtils::DestroyBrowserWindow(hwnd);
    }
  }
  return true;
}

void BrowserHandler::OnBeforeClose(CefRefPtr<CefBrowser> browser) {
  CEF_REQUIRE_UI_THREAD();
  if (!browser) {
    return;
  }

  const int id = browser->GetIdentifier();
  if (id == toolbar_browser_id_) {
    toolbar_browser_ = nullptr;
    toolbar_browser_id_ = -1;
    toolbar_ready_ = false;
  } else {
    tab_manager_.OnBrowserClosed(id);
    if (!is_shutting_down_) {
      SyncWindowTitle();
      PushToolbarState();
    }
  }

  if (is_shutting_down_ && !toolbar_browser_ &&
      tab_manager_.GetLiveBrowserCount() == 0) {
    PlatformUtils::DestroyMainWindow(main_window_);
    main_window_ = nullptr;
    CefQuitMessageLoop();
  }
}

void BrowserHandler::OnLoadingStateChange(CefRefPtr<CefBrowser> browser,
                                          bool isLoading,
                                          bool canGoBack,
                                          bool canGoForward) {
  CEF_REQUIRE_UI_THREAD();
  if (!browser || IsToolbarBrowser(browser)) {
    return;
  }
  tab_manager_.OnLoadingStateChange(browser->GetIdentifier(), isLoading,
                                    canGoBack, canGoForward);
  PushToolbarState();
}

void BrowserHandler::OnLoadEnd(CefRefPtr<CefBrowser> browser,
                               CefRefPtr<CefFrame> frame,
                               int httpStatusCode) {
  CEF_REQUIRE_UI_THREAD();
  (void)httpStatusCode;
  if (!browser || !frame || !frame->IsMain()) {
    return;
  }
  if (IsToolbarBrowser(browser)) {
    toolbar_ready_ = true;
    cached_ram_mb_ = PlatformUtils::GetProcessRamMB();
    PushToolbarState();
    return;
  }

  std::string url = frame->GetURL().ToString();
  if (url.compare(0, 14, "spark://newtab") == 0) {
    cached_ram_mb_ = PlatformUtils::GetProcessRamMB();
    PushNewTabTelemetry(browser);
  }
}

void BrowserHandler::OnLoadError(CefRefPtr<CefBrowser> browser,
                                 CefRefPtr<CefFrame> frame,
                                 ErrorCode errorCode,
                                 const CefString& errorText,
                                 const CefString& failedUrl) {
  CEF_REQUIRE_UI_THREAD();
  if (!browser || !frame || !frame->IsMain() || IsToolbarBrowser(browser)) {
    return;
  }
  if (errorCode == ERR_ABORTED) {
    return;
  }
  frame->LoadURL(MakeErrorPageDataUri(failedUrl.ToString(),
                                      errorText.ToString(), errorCode));
}

void BrowserHandler::OnAddressChange(CefRefPtr<CefBrowser> browser,
                                     CefRefPtr<CefFrame> frame,
                                     const CefString& url) {
  CEF_REQUIRE_UI_THREAD();
  if (!browser || !frame || !frame->IsMain() || IsToolbarBrowser(browser)) {
    return;
  }
  tab_manager_.OnAddressChange(browser->GetIdentifier(), url.ToString());
  PushToolbarState();
}

void BrowserHandler::OnTitleChange(CefRefPtr<CefBrowser> browser,
                                   const CefString& title) {
  CEF_REQUIRE_UI_THREAD();
  if (!browser || IsToolbarBrowser(browser)) {
    return;
  }
  tab_manager_.OnTitleChange(browser->GetIdentifier(), title.ToString());
  SyncWindowTitle();
  PushToolbarState();
}

bool BrowserHandler::OnPreKeyEvent(CefRefPtr<CefBrowser> browser,
                                   const CefKeyEvent& event,
                                   CefEventHandle os_event,
                                   bool* is_keyboard_shortcut) {
  CEF_REQUIRE_UI_THREAD();
  (void)browser;
  (void)os_event;
  (void)is_keyboard_shortcut;

  if (event.type != KEYEVENT_RAWKEYDOWN) {
    return false;
  }

  const bool ctrl = (event.modifiers & EVENTFLAG_CONTROL_DOWN) != 0;
  const bool alt = (event.modifiers & EVENTFLAG_ALT_DOWN) != 0;

  if (ctrl && !alt) {
    if (event.windows_key_code == kVKeyT) {
      tab_manager_.CreateTab(kHomeUrl, true);
      SyncWindowTitle();
      PushToolbarState();
      return true;
    }
    if (event.windows_key_code == kVKeyW) {
      tab_manager_.CloseTab(tab_manager_.GetActiveTabId());
      SyncWindowTitle();
      PushToolbarState();
      return true;
    }
    if (event.windows_key_code == kVKeyL) {
      FocusToolbarOmnibox();
      return true;
    }
  }

  if (alt && !ctrl) {
    if (event.windows_key_code == kVKeyLeft) {
      tab_manager_.GoBack();
      return true;
    }
    if (event.windows_key_code == kVKeyRight) {
      tab_manager_.GoForward();
      return true;
    }
  }

  if (!ctrl && !alt && event.windows_key_code == kVKeyF5) {
    tab_manager_.Reload();
    return true;
  }

  return false;
}

bool BrowserHandler::OnBeforeBrowse(CefRefPtr<CefBrowser> browser,
                                    CefRefPtr<CefFrame> frame,
                                    CefRefPtr<CefRequest> request,
                                    bool user_gesture,
                                    bool is_redirect) {
  CEF_REQUIRE_UI_THREAD();
  (void)user_gesture;
  (void)is_redirect;

  if (IsToolbarBrowser(browser) && frame && frame->IsMain() && request) {
    // Keep the toolbar browser locked to local assets/ui.html.
    std::string target = request->GetURL().ToString();
    if (target.compare(0, 7, "file://") != 0) {
      return true;
    }
  }
  return false;
}

CefRefPtr<CefResourceRequestHandler> BrowserHandler::GetResourceRequestHandler(
    CefRefPtr<CefBrowser> browser,
    CefRefPtr<CefFrame> frame,
    CefRefPtr<CefRequest> request,
    bool is_navigation,
    bool is_download,
    const CefString& request_initiator,
    bool& disable_default_handling) {
  CEF_REQUIRE_IO_THREAD();
  (void)frame;
  (void)request;
  (void)is_navigation;
  (void)is_download;
  (void)request_initiator;
  (void)disable_default_handling;

  if (IsToolbarBrowser(browser)) {
    return nullptr;
  }
  return adblock_request_handler_;
}

}  // namespace spark
