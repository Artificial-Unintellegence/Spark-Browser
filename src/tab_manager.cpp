#include "tab_manager.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <sstream>

#include "platform_utils.h"

namespace spark {

namespace {

bool StartsWithCaseInsensitive(const std::string& str, const char* prefix) {
  size_t i = 0;
  while (prefix[i] != '\0') {
    if (i >= str.size()) {
      return false;
    }
    if (std::tolower(static_cast<unsigned char>(str[i])) !=
        std::tolower(static_cast<unsigned char>(prefix[i]))) {
      return false;
    }
    ++i;
  }
  return true;
}

std::string UrlEncodeQuery(const std::string& text) {
  static const char kHex[] = "0123456789ABCDEF";
  std::string out;
  out.reserve(text.size() * 2);
  for (unsigned char ch : text) {
    if ((ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z') ||
        (ch >= '0' && ch <= '9') || ch == '-' || ch == '_' || ch == '.' ||
        ch == '~') {
      out.push_back(static_cast<char>(ch));
    } else if (ch == ' ') {
      out.push_back('+');
    } else {
      out.push_back('%');
      out.push_back(kHex[(ch >> 4) & 0xF]);
      out.push_back(kHex[ch & 0xF]);
    }
  }
  return out;
}

std::string DefaultTitleForUrl(const std::string& url) {
  std::string norm = TabManager::FormatDisplayUrl(url);
  if (norm == kNewTabUrl) {
    return "New Tab";
  }
  if (norm == kSettingsUrl) {
    return "Settings";
  }
  return norm;
}

}  // namespace

void TabManager::Initialize(CefWindowHandle main_window,
                            CefRefPtr<CefClient> client) {
  main_window_ = main_window;
  client_ = client;
  PlatformUtils::GetClientSize(main_window_, client_width_, client_height_);
}

void TabManager::SetHomeUrl(const std::string& home_url) {
  if (!home_url.empty()) {
    home_url_ = FormatDisplayUrl(home_url);
  }
}

void TabManager::SetAutoSuspendSeconds(int seconds) {
  if (seconds == 0 || seconds == 60 || seconds == 120 || seconds == 300) {
    auto_suspend_seconds_ = seconds;
  }
}

std::string TabManager::FormatDisplayUrl(const std::string& url) {
  if (url == "spark://newtab/") {
    return kNewTabUrl;
  }
  if (url == "spark://settings/") {
    return kSettingsUrl;
  }
  return url;
}

std::string TabManager::NormalizeInputToUrl(const std::string& raw_input,
                                            const std::string& fallback_home) {
  size_t start = 0;
  while (start < raw_input.size() &&
         std::isspace(static_cast<unsigned char>(raw_input[start]))) {
    ++start;
  }
  size_t end = raw_input.size();
  while (end > start &&
         std::isspace(static_cast<unsigned char>(raw_input[end - 1]))) {
    --end;
  }
  if (start >= end) {
    return fallback_home.empty() ? std::string(kDefaultHomeUrl) : fallback_home;
  }

  std::string input = raw_input.substr(start, end - start);

  if (StartsWithCaseInsensitive(input, "http://") ||
      StartsWithCaseInsensitive(input, "https://") ||
      StartsWithCaseInsensitive(input, "spark://") ||
      StartsWithCaseInsensitive(input, "file://") ||
      StartsWithCaseInsensitive(input, "about:") ||
      StartsWithCaseInsensitive(input, "data:")) {
    return input;
  }

  bool has_space = false;
  bool has_dot = false;
  for (char ch : input) {
    if (std::isspace(static_cast<unsigned char>(ch))) {
      has_space = true;
      break;
    }
    if (ch == '.') {
      has_dot = true;
    }
  }

  bool is_localhost =
      StartsWithCaseInsensitive(input, "localhost") &&
      (input.size() == 9 || input[9] == ':' || input[9] == '/');

  if (!has_space && is_localhost) {
    return "http://" + input;
  }
  if (!has_space && has_dot) {
    return "https://" + input;
  }

  return "https://www.google.com/search?q=" + UrlEncodeQuery(input);
}

std::string TabManager::EscapeJson(const std::string& input) {
  std::string out;
  out.reserve(input.size() + 8);
  for (unsigned char ch : input) {
    switch (ch) {
      case '"':
        out += "\\\"";
        break;
      case '\\':
        out += "\\\\";
        break;
      case '\b':
        out += "\\b";
        break;
      case '\f':
        out += "\\f";
        break;
      case '\n':
        out += "\\n";
        break;
      case '\r':
        out += "\\r";
        break;
      case '\t':
        out += "\\t";
        break;
      case '<':
        out += "\\u003c";
        break;
      default:
        if (ch < 0x20) {
          char buf[8];
          std::snprintf(buf, sizeof(buf), "\\u%04x", ch);
          out += buf;
        } else {
          out.push_back(static_cast<char>(ch));
        }
        break;
    }
  }
  return out;
}

TabInfo* TabManager::FindTabById(int tab_id) {
  for (auto& tab : tabs_) {
    if (tab.id == tab_id) {
      return &tab;
    }
  }
  return nullptr;
}

const TabInfo* TabManager::FindTabById(int tab_id) const {
  for (const auto& tab : tabs_) {
    if (tab.id == tab_id) {
      return &tab;
    }
  }
  return nullptr;
}

TabInfo* TabManager::FindTabByBrowserId(int browser_id) {
  for (auto& tab : tabs_) {
    if (tab.browser_id == browser_id) {
      return &tab;
    }
  }
  return nullptr;
}

void TabManager::SpawnBrowserForTab(TabInfo& tab) {
  if (!main_window_ || !client_) {
    return;
  }

  int content_h = std::max(1, client_height_ - kToolbarHeightPx);
  CefWindowInfo window_info;
  window_info.SetAsChild(main_window_,
                         CefRect(0, kToolbarHeightPx, std::max(1, client_width_),
                                 content_h));

  CefBrowserSettings settings;
  tab.is_loading = true;
  pending_tab_ids_.push_back(tab.id);
  CefBrowserHost::CreateBrowser(window_info, client_, tab.url, settings,
                                nullptr, nullptr);
}

int TabManager::CreateTab(const std::string& url, bool activate) {
  if (shutting_down_) {
    return -1;
  }

  const auto now = std::chrono::steady_clock::now();
  if (activate) {
    if (TabInfo* current = FindTabById(active_tab_id_)) {
      current->last_active = now;
    }
  }

  TabInfo tab;
  tab.id = next_tab_id_++;
  tab.url = url.empty() ? home_url_ : FormatDisplayUrl(url);
  tab.title = DefaultTitleForUrl(tab.url);
  tab.last_active = now;
  tabs_.push_back(tab);

  if (activate || active_tab_id_ < 0) {
    active_tab_id_ = tab.id;
  }

  SpawnBrowserForTab(tabs_.back());
  ApplyVisibilityAndBounds();
  return tab.id;
}

void TabManager::OpenOrFocusUrl(const std::string& url) {
  std::string normalized = FormatDisplayUrl(url);
  for (const auto& tab : tabs_) {
    if (FormatDisplayUrl(tab.url) == normalized) {
      SelectTab(tab.id);
      return;
    }
  }
  CreateTab(normalized, true);
}

void TabManager::SelectTab(int tab_id) {
  if (shutting_down_ || tab_id == active_tab_id_) {
    return;
  }

  const auto now = std::chrono::steady_clock::now();
  if (TabInfo* old_tab = FindTabById(active_tab_id_)) {
    old_tab->last_active = now;
  }

  TabInfo* target = FindTabById(tab_id);
  if (!target) {
    return;
  }

  active_tab_id_ = target->id;
  target->last_active = now;

  if (target->is_sleeping && !target->browser) {
    // Wake sleeping tab by re-creating its CefBrowser at its saved URL.
    target->is_sleeping = false;
    SpawnBrowserForTab(*target);
  }

  ApplyVisibilityAndBounds();
  FocusActiveTab();
}

void TabManager::CloseTab(int tab_id) {
  if (shutting_down_) {
    return;
  }

  int target_id = (tab_id > 0) ? tab_id : active_tab_id_;
  auto it = std::find_if(tabs_.begin(), tabs_.end(),
                         [target_id](const TabInfo& t) {
                           return t.id == target_id;
                         });
  if (it == tabs_.end()) {
    return;
  }

  const size_t idx = static_cast<size_t>(it - tabs_.begin());
  CefRefPtr<CefBrowser> live_browser = it->browser;

  if (live_browser) {
    it->pending_close = true;
    live_browser->GetHost()->CloseBrowser(true);
    return;
  }

  // Sleeping or not-yet-attached tab can be removed immediately.
  bool was_active = (it->id == active_tab_id_);
  tabs_.erase(it);

  if (tabs_.empty()) {
    active_tab_id_ = -1;
    CreateTab(home_url_, true);
    return;
  }

  if (was_active) {
    size_t next_idx = (idx < tabs_.size()) ? idx : (tabs_.size() - 1);
    int next_id = tabs_[next_idx].id;
    active_tab_id_ = -1;
    SelectTab(next_id);
  }
}

void TabManager::NavigateActive(const std::string& input) {
  TabInfo* active = FindTabById(active_tab_id_);
  if (!active) {
    return;
  }
  std::string target_url = NormalizeInputToUrl(input, home_url_);
  active->url = FormatDisplayUrl(target_url);
  active->last_active = std::chrono::steady_clock::now();

  if (active->is_sleeping && !active->browser) {
    active->is_sleeping = false;
    SpawnBrowserForTab(*active);
    return;
  }
  if (active->browser) {
    active->browser->GetMainFrame()->LoadURL(target_url);
    FocusActiveTab();
  }
}

void TabManager::GoBack() {
  TabInfo* active = FindTabById(active_tab_id_);
  if (active && active->browser && active->browser->CanGoBack()) {
    active->browser->GoBack();
  }
}

void TabManager::GoForward() {
  TabInfo* active = FindTabById(active_tab_id_);
  if (active && active->browser && active->browser->CanGoForward()) {
    active->browser->GoForward();
  }
}

void TabManager::Reload() {
  TabInfo* active = FindTabById(active_tab_id_);
  if (active && active->browser) {
    active->browser->Reload();
  }
}

void TabManager::GoHome() {
  NavigateActive(home_url_);
}

void TabManager::AttachBrowser(CefRefPtr<CefBrowser> browser) {
  if (!browser) {
    return;
  }

  if (pending_tab_ids_.empty()) {
    if (shutting_down_) {
      browser->GetHost()->CloseBrowser(true);
    }
    return;
  }

  int tab_id = pending_tab_ids_.front();
  pending_tab_ids_.pop_front();

  TabInfo* tab = FindTabById(tab_id);
  if (!tab || tab->pending_close || shutting_down_) {
    browser->GetHost()->CloseBrowser(true);
    return;
  }

  tab->browser = browser;
  tab->browser_id = browser->GetIdentifier();
  ApplyVisibilityAndBounds();

  if (tab->id == active_tab_id_) {
    FocusActiveTab();
  }
}

void TabManager::OnBrowserClosed(int browser_id) {
  for (size_t i = 0; i < tabs_.size(); ++i) {
    if (tabs_[i].browser_id == browser_id) {
      bool was_active = (tabs_[i].id == active_tab_id_);
      tabs_.erase(tabs_.begin() + static_cast<std::ptrdiff_t>(i));

      if (shutting_down_) {
        return;
      }

      if (tabs_.empty()) {
        active_tab_id_ = -1;
        CreateTab(home_url_, true);
        return;
      }

      if (was_active) {
        size_t next_idx = (i < tabs_.size()) ? i : (tabs_.size() - 1);
        int next_id = tabs_[next_idx].id;
        active_tab_id_ = -1;
        SelectTab(next_id);
      }
      return;
    }
  }
}

void TabManager::OnAddressChange(int browser_id, const std::string& url) {
  if (TabInfo* tab = FindTabByBrowserId(browser_id)) {
    tab->url = FormatDisplayUrl(url);
  }
}

void TabManager::OnTitleChange(int browser_id, const std::string& title) {
  if (TabInfo* tab = FindTabByBrowserId(browser_id)) {
    tab->title = title.empty() ? tab->url : title;
  }
}

void TabManager::OnLoadingStateChange(int browser_id,
                                      bool is_loading,
                                      bool can_go_back,
                                      bool can_go_forward) {
  if (TabInfo* tab = FindTabByBrowserId(browser_id)) {
    tab->is_loading = is_loading;
    tab->can_go_back = can_go_back;
    tab->can_go_forward = can_go_forward;
  }
}

bool TabManager::SuspendInactiveTabs() {
  if (shutting_down_ || auto_suspend_seconds_ <= 0) {
    return false;
  }

  const auto now = std::chrono::steady_clock::now();
  bool suspended_any = false;

  for (auto& tab : tabs_) {
    if (tab.id == active_tab_id_) {
      tab.last_active = now;
      continue;
    }
    if (tab.is_sleeping || tab.pending_close || !tab.browser) {
      continue;
    }

    auto idle_secs =
        std::chrono::duration_cast<std::chrono::seconds>(now - tab.last_active)
            .count();
    if (idle_secs >= auto_suspend_seconds_) {
      CefRefPtr<CefBrowser> to_close = tab.browser;
      // Clear browser pointers before CloseBrowser(true) so OnBeforeClose knows
      // this tab is sleeping and preserves its metadata in the toolbar.
      tab.is_sleeping = true;
      tab.is_loading = false;
      tab.can_go_back = false;
      tab.can_go_forward = false;
      tab.browser = nullptr;
      tab.browser_id = -1;
      to_close->GetHost()->CloseBrowser(true);
      suspended_any = true;
    }
  }

  return suspended_any;
}

void TabManager::ResizeActiveTab(int client_width, int client_height) {
  client_width_ = std::max(1, client_width);
  client_height_ = std::max(kToolbarHeightPx + 1, client_height);
  ApplyVisibilityAndBounds();
}

void TabManager::FocusActiveTab() {
  TabInfo* active = FindTabById(active_tab_id_);
  if (active && active->browser) {
    active->browser->GetHost()->SetFocus(true);
  }
}

void TabManager::CloseAllBrowsers(bool force_close) {
  shutting_down_ = true;
  for (auto& tab : tabs_) {
    if (tab.browser) {
      tab.browser->GetHost()->CloseBrowser(force_close);
    }
  }
}

int TabManager::GetLiveBrowserCount() const {
  int count = 0;
  for (const auto& tab : tabs_) {
    if (tab.browser) {
      ++count;
    }
  }
  return count;
}

int TabManager::GetSleepingCount() const {
  int count = 0;
  for (const auto& tab : tabs_) {
    if (tab.is_sleeping) {
      ++count;
    }
  }
  return count;
}

CefRefPtr<CefBrowser> TabManager::GetActiveBrowser() const {
  if (const TabInfo* active = FindTabById(active_tab_id_)) {
    return active->browser;
  }
  return nullptr;
}

std::vector<CefRefPtr<CefBrowser>> TabManager::GetLiveBrowsers() const {
  std::vector<CefRefPtr<CefBrowser>> list;
  for (const auto& tab : tabs_) {
    if (tab.browser) {
      list.push_back(tab.browser);
    }
  }
  return list;
}

bool TabManager::IsActiveNewTab() const {
  if (const TabInfo* active = FindTabById(active_tab_id_)) {
    return FormatDisplayUrl(active->url) == kNewTabUrl;
  }
  return false;
}

std::string TabManager::GetActiveTitle() const {
  if (const TabInfo* active = FindTabById(active_tab_id_)) {
    return active->title.empty() ? std::string("Spark") : active->title;
  }
  return "Spark";
}

void TabManager::ApplyVisibilityAndBounds() {
  int content_h = std::max(1, client_height_ - kToolbarHeightPx);
  for (const auto& tab : tabs_) {
    if (!tab.browser) {
      continue;
    }
    CefWindowHandle hwnd = tab.browser->GetHost()->GetWindowHandle();
    if (!hwnd) {
      continue;
    }
    if (tab.id == active_tab_id_) {
      PlatformUtils::ResizeChildWindow(hwnd, 0, kToolbarHeightPx, client_width_,
                                       content_h);
      PlatformUtils::ShowChildWindow(hwnd, true);
    } else {
      PlatformUtils::ShowChildWindow(hwnd, false);
    }
  }
}

std::string TabManager::BuildStateJson(uint64_t blocked_count,
                                       bool adblock_enabled,
                                       uint64_t ram_mb,
                                       bool is_maximized,
                                       const std::string& theme,
                                       const DownloadStatus& download) const {
  const auto now = std::chrono::steady_clock::now();
  const TabInfo* active = FindTabById(active_tab_id_);
  std::ostringstream ss;
  ss << "{";
  ss << "\"activeTabId\":" << active_tab_id_ << ",";
  ss << "\"activeUrl\":\""
     << EscapeJson(active ? FormatDisplayUrl(active->url) : "") << "\",";
  ss << "\"homeUrl\":\"" << EscapeJson(home_url_) << "\",";
  ss << "\"theme\":\"" << EscapeJson(theme) << "\",";
  ss << "\"canGoBack\":" << (active && active->can_go_back ? "true" : "false")
     << ",";
  ss << "\"canGoForward\":"
     << (active && active->can_go_forward ? "true" : "false") << ",";
  ss << "\"isLoading\":" << (active && active->is_loading ? "true" : "false")
     << ",";
  ss << "\"isMaximized\":" << (is_maximized ? "true" : "false") << ",";
  ss << "\"blockedCount\":" << blocked_count << ",";
  ss << "\"adblockEnabled\":" << (adblock_enabled ? "true" : "false") << ",";
  ss << "\"ramMB\":" << ram_mb << ",";
  ss << "\"sleepingCount\":" << GetSleepingCount() << ",";
  ss << "\"activeTabs\":" << tabs_.size() << ",";
  ss << "\"download\":{";
  ss << "\"visible\":" << (download.visible ? "true" : "false") << ",";
  ss << "\"filename\":\"" << EscapeJson(download.filename) << "\",";
  ss << "\"percent\":" << download.percent << ",";
  ss << "\"inProgress\":" << (download.in_progress ? "true" : "false") << ",";
  ss << "\"complete\":" << (download.complete ? "true" : "false") << ",";
  ss << "\"canceled\":" << (download.canceled ? "true" : "false");
  ss << "},";
  ss << "\"tabs\":[";
  for (size_t i = 0; i < tabs_.size(); ++i) {
    const auto& t = tabs_[i];
    if (i > 0) {
      ss << ",";
    }
    std::string label = t.title.empty() ? FormatDisplayUrl(t.url) : t.title;
    if (label.empty()) {
      label = "New Tab";
    }
    long long idle_mins = 0;
    if (t.is_sleeping) {
      auto secs =
          std::chrono::duration_cast<std::chrono::seconds>(now - t.last_active)
              .count();
      idle_mins = std::max<long long>(1, secs / 60);
    }
    ss << "{";
    ss << "\"id\":" << t.id << ",";
    ss << "\"title\":\"" << EscapeJson(label) << "\",";
    ss << "\"url\":\"" << EscapeJson(FormatDisplayUrl(t.url)) << "\",";
    ss << "\"isActive\":" << (t.id == active_tab_id_ ? "true" : "false") << ",";
    ss << "\"isSleeping\":" << (t.is_sleeping ? "true" : "false") << ",";
    ss << "\"idleMinutes\":" << idle_mins << ",";
    ss << "\"isLoading\":" << (t.is_loading ? "true" : "false");
    ss << "}";
  }
  ss << "]}";
  return ss.str();
}

std::string TabManager::BuildNewTabTelemetryJson(
    uint64_t ram_mb,
    const std::string& theme) const {
  std::ostringstream ss;
  ss << "{";
  ss << "\"sleepingCount\":" << GetSleepingCount() << ",";
  ss << "\"ramMB\":" << ram_mb << ",";
  ss << "\"activeTabs\":" << tabs_.size() << ",";
  ss << "\"theme\":\"" << EscapeJson(theme) << "\"";
  ss << "}";
  return ss.str();
}

}  // namespace spark
