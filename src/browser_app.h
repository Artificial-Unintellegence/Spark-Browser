#pragma once

#include <string>

#include "include/cef_app.h"
#include "include/cef_browser_process_handler.h"
#include "include/cef_render_process_handler.h"
#include "include/cef_scheme.h"
#include "include/cef_v8.h"

namespace spark {

/// V8 handler exposing window.spark.* methods inside assets/ui.html and
/// forwarding commands to the browser process via CefProcessMessage.
class ToolbarV8Handler : public CefV8Handler {
 public:
  ToolbarV8Handler() = default;

  bool Execute(const CefString& name,
               CefRefPtr<CefV8Value> object,
               const CefV8ValueList& arguments,
               CefRefPtr<CefV8Value>& retval,
               CefString& exception) override;

 private:
  IMPLEMENT_REFCOUNTING(ToolbarV8Handler);
  DISALLOW_COPY_AND_ASSIGN(ToolbarV8Handler);
};

/// V8 handler exposing window.sparkSettings.* methods strictly inside
/// spark://settings.
class SettingsV8Handler : public CefV8Handler {
 public:
  SettingsV8Handler() = default;

  bool Execute(const CefString& name,
               CefRefPtr<CefV8Value> object,
               const CefV8ValueList& arguments,
               CefRefPtr<CefV8Value>& retval,
               CefString& exception) override;

 private:
  IMPLEMENT_REFCOUNTING(SettingsV8Handler);
  DISALLOW_COPY_AND_ASSIGN(SettingsV8Handler);
};

/// Serves bundled assets/newtab.html and assets/settings.html for spark:// URLs.
class SparkSchemeHandlerFactory : public CefSchemeHandlerFactory {
 public:
  SparkSchemeHandlerFactory() = default;

  CefRefPtr<CefResourceHandler> Create(CefRefPtr<CefBrowser> browser,
                                       CefRefPtr<CefFrame> frame,
                                       const CefString& scheme_name,
                                       CefRefPtr<CefRequest> request) override;

 private:
  IMPLEMENT_REFCOUNTING(SparkSchemeHandlerFactory);
  DISALLOW_COPY_AND_ASSIGN(SparkSchemeHandlerFactory);
};

/// Application-level CEF entry point implementing Lite/Full performance mode
/// switches, spark:// scheme registration, and renderer V8 bindings.
class BrowserApp : public CefApp,
                   public CefBrowserProcessHandler,
                   public CefRenderProcessHandler {
 public:
  BrowserApp() = default;

  CefRefPtr<CefBrowserProcessHandler> GetBrowserProcessHandler() override {
    return this;
  }
  CefRefPtr<CefRenderProcessHandler> GetRenderProcessHandler() override {
    return this;
  }

  // CefApp methods:
  void OnBeforeCommandLineProcessing(
      const CefString& process_type,
      CefRefPtr<CefCommandLine> command_line) override;
  void OnRegisterCustomSchemes(
      CefRawPtr<CefSchemeRegistrar> registrar) override;

  // CefBrowserProcessHandler methods:
  void OnContextInitialized() override;

  // CefRenderProcessHandler methods:
  void OnContextCreated(CefRefPtr<CefBrowser> browser,
                        CefRefPtr<CefFrame> frame,
                        CefRefPtr<CefV8Context> context) override;

 private:
  std::string boot_performance_mode_ = "lite";

  IMPLEMENT_REFCOUNTING(BrowserApp);
  DISALLOW_COPY_AND_ASSIGN(BrowserApp);
};

}  // namespace spark
