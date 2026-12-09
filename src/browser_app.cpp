#include "browser_app.h"

#include <cctype>
#include <string>

#include "browser_handler.h"
#include "include/cef_parser.h"
#include "include/cef_stream.h"
#include "include/wrapper/cef_helpers.h"
#include "include/wrapper/cef_stream_resource_handler.h"
#include "platform_utils.h"

namespace spark {

namespace {

bool IsToolbarUiUrl(const std::string& url) {
  if (url.compare(0, 7, "file://") != 0) {
    return false;
  }
  const std::string suffix = "/assets/ui.html";
  if (url.size() < suffix.size()) {
    return false;
  }
  size_t offset = url.size() - suffix.size();
  for (size_t i = 0; i < suffix.size(); ++i) {
    if (std::tolower(static_cast<unsigned char>(url[offset + i])) !=
        static_cast<unsigned char>(suffix[i])) {
      return false;
    }
  }
  return true;
}

}  // namespace

bool ToolbarV8Handler::Execute(const CefString& name,
                               CefRefPtr<CefV8Value> object,
                               const CefV8ValueList& arguments,
                               CefRefPtr<CefV8Value>& retval,
                               CefString& exception) {
  CEF_REQUIRE_RENDERER_THREAD();
  (void)object;
  (void)exception;

  CefRefPtr<CefV8Context> context = CefV8Context::GetCurrentContext();
  if (!context || !context->IsValid()) {
    return false;
  }
  CefRefPtr<CefFrame> frame = context->GetFrame();
  if (!frame || !frame->IsValid()) {
    return false;
  }

  const std::string cmd = name.ToString();
  CefRefPtr<CefProcessMessage> msg =
      CefProcessMessage::Create("toolbar.command");
  CefRefPtr<CefListValue> args = msg->GetArgumentList();
  args->SetString(0, cmd);

  if (cmd == "newTab") {
    if (!arguments.empty() && arguments[0]->IsString()) {
      args->SetString(1, arguments[0]->GetStringValue());
    }
  } else if (cmd == "closeTab" || cmd == "selectTab") {
    if (arguments.empty() || !arguments[0]->IsInt()) {
      return false;
    }
    args->SetInt(1, arguments[0]->GetIntValue());
  } else if (cmd == "navigate") {
    if (arguments.empty() || !arguments[0]->IsString()) {
      return false;
    }
    args->SetString(1, arguments[0]->GetStringValue());
  } else if (cmd != "goBack" && cmd != "goForward" && cmd != "reload" &&
             cmd != "goHome" && cmd != "requestState" &&
             cmd != "minimizeWindow" && cmd != "maximizeWindow" &&
             cmd != "closeWindow" && cmd != "startDrag") {
    return false;
  }

  frame->SendProcessMessage(PID_BROWSER, msg);
  retval = CefV8Value::CreateBool(true);
  return true;
}

CefRefPtr<CefResourceHandler> SparkSchemeHandlerFactory::Create(
    CefRefPtr<CefBrowser> browser,
    CefRefPtr<CefFrame> frame,
    const CefString& scheme_name,
    CefRefPtr<CefRequest> request) {
  CEF_REQUIRE_IO_THREAD();
  (void)browser;
  (void)frame;
  (void)scheme_name;

  if (!request) {
    return nullptr;
  }

  CefURLParts parts;
  if (!CefParseURL(request->GetURL(), parts) || parts.host.length == 0) {
    return nullptr;
  }

  std::string host = CefString(&parts.host).ToString();
  for (char& ch : host) {
    ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
  }

  if (host == "newtab") {
    CefRefPtr<CefStreamReader> stream =
        CefStreamReader::CreateForFile(PlatformUtils::GetNewTabFilePath());
    if (stream) {
      return new CefStreamResourceHandler("text/html", stream);
    }
  }
  return nullptr;
}

void BrowserApp::OnBeforeCommandLineProcessing(
    const CefString& process_type,
    CefRefPtr<CefCommandLine> command_line) {
  (void)process_type;
  if (!command_line) {
    return;
  }

  // Strict Atom N270 (single-core), Intel GMA 950, and 2 GB RAM optimizations.
  command_line->AppendSwitch("disable-gpu");
  command_line->AppendSwitch("disable-gpu-compositing");
  command_line->AppendSwitchWithValue("renderer-process-limit", "2");
  command_line->AppendSwitch("disable-site-isolation-trials");
  command_line->AppendSwitch("disable-background-networking");
  command_line->AppendSwitch("disable-extensions");
  command_line->AppendSwitch("disable-smooth-scrolling");
}

void BrowserApp::OnRegisterCustomSchemes(
    CefRawPtr<CefSchemeRegistrar> registrar) {
  if (registrar) {
    registrar->AddCustomScheme(
        "spark", CEF_SCHEME_OPTION_STANDARD | CEF_SCHEME_OPTION_LOCAL |
                     CEF_SCHEME_OPTION_SECURE);
  }
}

void BrowserApp::OnContextInitialized() {
  CEF_REQUIRE_UI_THREAD();

  CefRegisterSchemeHandlerFactory("spark", "newtab",
                                  new SparkSchemeHandlerFactory());

  CefRefPtr<BrowserHandler> handler(new BrowserHandler());
  handler->InitializeUI();
}

void BrowserApp::OnContextCreated(CefRefPtr<CefBrowser> browser,
                                  CefRefPtr<CefFrame> frame,
                                  CefRefPtr<CefV8Context> context) {
  CEF_REQUIRE_RENDERER_THREAD();
  (void)browser;

  if (!frame || !frame->IsMain() || !context) {
    return;
  }

  // Only expose privileged browser bridge inside the local toolbar UI.
  if (!IsToolbarUiUrl(frame->GetURL().ToString())) {
    return;
  }

  CefRefPtr<CefV8Value> global = context->GetGlobal();
  if (!global) {
    return;
  }

  CefRefPtr<ToolbarV8Handler> v8_handler(new ToolbarV8Handler());
  CefRefPtr<CefV8Value> bridge = CefV8Value::CreateObject(nullptr, nullptr);

  static const char* const kMethods[] = {
      "newTab",         "closeTab",     "selectTab",   "navigate",
      "goBack",         "goForward",    "reload",      "goHome",
      "requestState",   "minimizeWindow", "maximizeWindow", "closeWindow",
      "startDrag",
  };
  for (const char* method : kMethods) {
    CefRefPtr<CefV8Value> fn = CefV8Value::CreateFunction(method, v8_handler);
    bridge->SetValue(method, fn, V8_PROPERTY_ATTRIBUTE_NONE);
  }

  global->SetValue("spark", bridge, V8_PROPERTY_ATTRIBUTE_NONE);
}

}  // namespace spark
