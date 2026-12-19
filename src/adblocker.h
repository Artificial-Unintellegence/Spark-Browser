#pragma once

#include <atomic>
#include <cstdint>
#include <functional>
#include <string>
#include <unordered_set>

#include "include/cef_resource_request_handler.h"

namespace spark {

/// Fast, thread-safe domain-based network ad & tracker blocker.
/// Designed for zero-regex O(labels) lookup on the Atom N270 IO thread.
class AdBlocker {
 public:
  using BlockCallback = std::function<void(uint64_t new_total)>;

  AdBlocker();

  void SetOnBlockedCallback(BlockCallback cb);

  /// Live enable/disable toggle for the native C++ ad & tracker blocker.
  void SetEnabled(bool enabled);
  bool IsEnabled() const;

  /// Returns true if |url| matches any blocked ad/tracker domain or subdomain.
  bool ShouldBlockUrl(const std::string& url) const;

  /// Records a blocked request atomically and invokes the UI notification hook.
  void RecordBlocked();

  uint64_t GetBlockedCount() const;

  /// Extracts lowercase ASCII host from a URL string (safe on any thread).
  static std::string ExtractLowerHost(const std::string& url);

 private:
  std::unordered_set<std::string> blocked_domains_;
  std::atomic<bool> enabled_{true};
  std::atomic<uint64_t> blocked_count_{0};
  BlockCallback on_blocked_;
};

/// CefResourceRequestHandler attached to content browsers to cancel ad/tracker
/// network requests before any bytes are fetched.
class AdBlockResourceRequestHandler : public CefResourceRequestHandler {
 public:
  explicit AdBlockResourceRequestHandler(AdBlocker* blocker);

  ReturnValue OnBeforeResourceLoad(CefRefPtr<CefBrowser> browser,
                                   CefRefPtr<CefFrame> frame,
                                   CefRefPtr<CefRequest> request,
                                   CefRefPtr<CefCallback> callback) override;

 private:
  AdBlocker* blocker_;

  IMPLEMENT_REFCOUNTING(AdBlockResourceRequestHandler);
  DISALLOW_COPY_AND_ASSIGN(AdBlockResourceRequestHandler);
};

}  // namespace spark
