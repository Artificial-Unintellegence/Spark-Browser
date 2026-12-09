#include "browser_app.h"
#include "platform_utils.h"

#include "include/cef_app.h"

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

namespace {

// Modern desktop Chrome User-Agent string so modern web apps load cleanly
// without "unsupported browser" banners.
const char kModernChromeUserAgent[] =
    "Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36 "
    "(KHTML, like Gecko) Chrome/124.0.0.0 Safari/537.36";

void ConfigureCefSettings(CefSettings& settings) {
  settings.no_sandbox = true;
  settings.multi_threaded_message_loop = false;
  settings.persist_session_cookies = true;
  settings.log_severity = LOGSEVERITY_WARNING;
  CefString(&settings.cache_path) = spark::PlatformUtils::GetCacheDir();
  CefString(&settings.user_agent) = kModernChromeUserAgent;
}

}  // namespace

#ifdef _WIN32

int APIENTRY wWinMain(HINSTANCE hInstance,
                      HINSTANCE hPrevInstance,
                      LPTSTR lpCmdLine,
                      int nCmdShow) {
  UNREFERENCED_PARAMETER(hPrevInstance);
  UNREFERENCED_PARAMETER(lpCmdLine);

  int exit_code = 0;

#if defined(ARCH_CPU_32_BITS)
  // Run the main thread on 32-bit Windows using a fiber with a 4 MiB stack
  // while keeping secondary threads at the smaller /STACK:0x8000 default.
  exit_code = CefRunWinMainWithPreferredStackSize(wWinMain, hInstance,
                                                  lpCmdLine, nCmdShow);
  if (exit_code >= 0) {
    return exit_code;
  }
#endif

  CefEnableHighDPISupport();

  CefMainArgs main_args(hInstance);
  CefRefPtr<spark::BrowserApp> app(new spark::BrowserApp());

  exit_code = CefExecuteProcess(main_args, app.get(), nullptr);
  if (exit_code >= 0) {
    return exit_code;
  }

  CefSettings settings;
  ConfigureCefSettings(settings);

  if (!CefInitialize(main_args, settings, app.get(), nullptr)) {
    return 1;
  }

  CefRunMessageLoop();
  CefShutdown();
  return 0;
}

#else

int main(int argc, char* argv[]) {
  CefMainArgs main_args(argc, argv);
  CefRefPtr<spark::BrowserApp> app(new spark::BrowserApp());

  int exit_code = CefExecuteProcess(main_args, app.get(), nullptr);
  if (exit_code >= 0) {
    return exit_code;
  }

  CefSettings settings;
  ConfigureCefSettings(settings);

  if (!CefInitialize(main_args, settings, app.get(), nullptr)) {
    return 1;
  }

  CefRunMessageLoop();
  CefShutdown();
  return 0;
}

#endif  // _WIN32
