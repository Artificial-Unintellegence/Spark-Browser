#include "adblocker.h"

#include <cctype>
#include <utility>

#include "include/cef_parser.h"

namespace spark {

AdBlocker::AdBlocker() {
  // High-frequency ad networks, analytics, and tracker domains.
  // Subdomains (e.g. pagead2.googlesyndication.com) are matched automatically
  // by walking domain label boundaries.
  static const char* const kBlockedDomains[] = {
      // Google Ads / DoubleClick / Analytics
      "doubleclick.net",
      "googlesyndication.com",
      "googleadservices.com",
      "googletagmanager.com",
      "googletagservices.com",
      "google-analytics.com",
      "analytics.google.com",
      "adservice.google.com",
      "adsensecustomsearchads.com",
      "2mdn.net",
      "ampproject.org",

      // Social & Pixel Trackers
      "connect.facebook.net",
      "pixel.facebook.com",
      "an.facebook.com",
      "ads-twitter.com",
      "ads.twitter.com",
      "analytics.twitter.com",
      "ads.linkedin.com",
      "px.ads.linkedin.com",
      "analytics.tiktok.com",
      "ads.tiktok.com",
      "ct.pinterest.com",
      "trk.pinterest.com",
      "tr.snapchat.com",
      "sc-static.net",
      "alb.reddit.com",

      // Major Ad Exchanges, SSPs, DSPs & Programmatic Networks
      "adnxs.com",
      "adsrvr.org",
      "criteo.com",
      "criteo.net",
      "outbrain.com",
      "taboola.com",
      "pubmatic.com",
      "rubiconproject.com",
      "openx.net",
      "casalemedia.com",
      "indexww.com",
      "bidswitch.net",
      "mathtag.com",
      "rlcdn.com",
      "sharethrough.com",
      "yieldmo.com",
      "33across.com",
      "triplelift.com",
      "teads.tv",
      "spotxchange.com",
      "revcontent.com",
      "mgid.com",
      "media.net",
      "advertising.com",
      "adform.net",
      "adroll.com",
      "serving-sys.com",
      "sizmek.com",
      "zemanta.com",
      "zedo.com",
      "smartadserver.com",
      "sovrn.com",
      "lijit.com",
      "gumgum.com",
      "kargo.com",
      "sonobi.com",
      "undertone.com",
      "rhythmone.com",
      "conversantmedia.com",
      "fastclick.net",
      "valueclick.com",
      "tribalfusion.com",
      "exponential.com",
      "contextweb.com",
      "adtechus.com",
      "adition.com",
      "tradedoubler.com",
      "awin1.com",
      "cj.com",
      "emjcd.com",
      "kqzyfj.com",
      "linksynergy.com",
      "impactradius.com",
      "ojrq.net",

      // Amazon / Microsoft / Yahoo / Apple Ad & Telemetry
      "amazon-adsystem.com",
      "assoc-amazon.com",
      "ads.yahoo.com",
      "gemini.yahoo.com",
      "bat.bing.com",
      "ads.msn.com",
      "adnxs-simple.com",
      "clarity.ms",

      // Popups, Push Ads & Aggressive Ad Networks
      "propellerads.com",
      "popads.net",
      "popcash.net",
      "adsterra.com",
      "exoclick.com",
      "trafficjunky.net",
      "juicyads.com",
      "admaven.com",
      "hilltopads.net",
      "clickadu.com",
      "adcash.com",

      // Mobile / Video Ad SDKs
      "adcolony.com",
      "applovin.com",
      "chartboost.com",
      "inmobi.com",
      "unityads.unity3d.com",
      "vungle.com",
      "mopub.com",
      "fyber.com",
      "ironsrc.com",
      "innovid.com",
      "imasdk.googleapis.com",

      // Analytics, Session Replay, Fingerprinting & Telemetry
      "scorecardresearch.com",
      "quantserve.com",
      "moatads.com",
      "doubleverify.com",
      "adsafeprotected.com",
      "demdex.net",
      "omtrdc.net",
      "2o7.net",
      "krxd.net",
      "bluekai.com",
      "bkrtx.com",
      "exelator.com",
      "eyeota.net",
      "lotame.com",
      "crwdcntrl.net",
      "tapad.com",
      "liveramp.com",
      "pippio.com",
      "agkn.com",
      "hotjar.com",
      "hotjar.io",
      "fullstory.com",
      "mouseflow.com",
      "crazyegg.com",
      "luckyorange.com",
      "mixpanel.com",
      "segment.io",
      "segment.com",
      "amplitude.com",
      "heapanalytics.com",
      "kissmetrics.com",
      "chartbeat.com",
      "chartbeat.net",
      "newrelic.com",
      "nr-data.net",
      "sentry.io",
      "bugsnag.com",
      "rollbar.com",
      "optimizely.com",
      "bounceexchange.com",
      "bouncex.net",
      "privacymanager.io",
      "consensu.org",
      "branch.io",
      "app.link",
      "adjust.com",
      "appsflyer.com",
      "kochava.com",
      "singular.net",
      "flurry.com",
      "parsely.com",
      "skimresources.com",
      "viglink.com",
      "narrativ.com",
      "permutive.com",
      "id5-sync.com",
      "pub.network",
      "adthrive.com",
      "mediavine.com",
      "ezoic.net",
      "ezoic.com",
      "freestar.com",
      "buysellads.com",
      "carbonads.com",
      "carbonads.net",
  };

  blocked_domains_.reserve(sizeof(kBlockedDomains) / sizeof(kBlockedDomains[0]) *
                           2);
  for (const char* domain : kBlockedDomains) {
    blocked_domains_.emplace(domain);
  }
}

void AdBlocker::SetOnBlockedCallback(BlockCallback cb) {
  on_blocked_ = std::move(cb);
}

void AdBlocker::SetEnabled(bool enabled) {
  enabled_.store(enabled, std::memory_order_relaxed);
}

bool AdBlocker::IsEnabled() const {
  return enabled_.load(std::memory_order_relaxed);
}

std::string AdBlocker::ExtractLowerHost(const std::string& url) {
  // Fast ASCII scheme check before invoking URL parser.
  if (url.size() < 7) {
    return std::string();
  }
  if (url.compare(0, 7, "file://") == 0 || url.compare(0, 8, "spark://") == 0 ||
      url.compare(0, 6, "about:") == 0 || url.compare(0, 5, "data:") == 0 ||
      url.compare(0, 5, "blob:") == 0) {
    return std::string();
  }

  CefURLParts parts;
  if (!CefParseURL(url, parts) || parts.host.length == 0) {
    return std::string();
  }

  std::string host = CefString(&parts.host).ToString();
  for (char& ch : host) {
    ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
  }
  while (!host.empty() && host.back() == '.') {
    host.pop_back();
  }
  return host;
}

bool AdBlocker::ShouldBlockUrl(const std::string& url) const {
  std::string host = ExtractLowerHost(url);
  if (host.empty()) {
    return false;
  }

  // Walk domain labels left-to-right: "a.b.doubleclick.net" ->
  // "a.b.doubleclick.net", "b.doubleclick.net", "doubleclick.net", "net".
  size_t pos = 0;
  while (pos < host.size()) {
    if (blocked_domains_.find(host.substr(pos)) != blocked_domains_.end()) {
      return true;
    }
    size_t dot = host.find('.', pos);
    if (dot == std::string::npos) {
      break;
    }
    pos = dot + 1;
  }
  return false;
}

void AdBlocker::RecordBlocked() {
  uint64_t total = blocked_count_.fetch_add(1, std::memory_order_relaxed) + 1;
  if (on_blocked_) {
    on_blocked_(total);
  }
}

uint64_t AdBlocker::GetBlockedCount() const {
  return blocked_count_.load(std::memory_order_relaxed);
}

AdBlockResourceRequestHandler::AdBlockResourceRequestHandler(AdBlocker* blocker)
    : blocker_(blocker) {}

CefResourceRequestHandler::ReturnValue
AdBlockResourceRequestHandler::OnBeforeResourceLoad(
    CefRefPtr<CefBrowser> browser,
    CefRefPtr<CefFrame> frame,
    CefRefPtr<CefRequest> request,
    CefRefPtr<CefCallback> callback) {
  (void)browser;
  (void)frame;
  (void)callback;

  if (blocker_ && blocker_->IsEnabled() && request) {
    std::string url = request->GetURL().ToString();
    if (blocker_->ShouldBlockUrl(url)) {
      blocker_->RecordBlocked();
      return RV_CANCEL;
    }
  }
  return RV_CONTINUE;
}

}  // namespace spark
