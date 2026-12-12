#include "settings_manager.h"

#include <cctype>
#include <sstream>

#include "platform_utils.h"

namespace spark {

namespace {

void SkipWhitespace(const std::string& s, size_t& pos) {
  while (pos < s.size() &&
         std::isspace(static_cast<unsigned char>(s[pos]))) {
    ++pos;
  }
}

bool ParseJsonString(const std::string& s, size_t& pos, std::string& out) {
  SkipWhitespace(s, pos);
  if (pos >= s.size() || s[pos] != '"') {
    return false;
  }
  ++pos;
  out.clear();
  while (pos < s.size()) {
    char ch = s[pos++];
    if (ch == '"') {
      return true;
    }
    if (ch == '\\') {
      if (pos >= s.size()) {
        return false;
      }
      char esc = s[pos++];
      switch (esc) {
        case '"':
          out.push_back('"');
          break;
        case '\\':
          out.push_back('\\');
          break;
        case '/':
          out.push_back('/');
          break;
        case 'b':
          out.push_back('\b');
          break;
        case 'f':
          out.push_back('\f');
          break;
        case 'n':
          out.push_back('\n');
          break;
        case 'r':
          out.push_back('\r');
          break;
        case 't':
          out.push_back('\t');
          break;
        default:
          out.push_back(esc);
          break;
      }
    } else {
      out.push_back(ch);
    }
  }
  return false;
}

std::string EscapeJsonString(const std::string& input) {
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
      default:
        out.push_back(static_cast<char>(ch));
        break;
    }
  }
  return out;
}

}  // namespace

SettingsManager::SettingsManager()
    : file_path_(PlatformUtils::GetSettingsJsonPath()) {}

void SettingsManager::Normalize() {
  if (settings_.theme != "dark" && settings_.theme != "light" &&
      settings_.theme != "palemoon") {
    settings_.theme = "dark";
  }
  if (settings_.performance_mode != "lite" &&
      settings_.performance_mode != "full") {
    settings_.performance_mode = "lite";
  }
  if (settings_.startup_page != "google" &&
      settings_.startup_page != "newtab") {
    settings_.startup_page = "google";
  }
  if (settings_.auto_sleep_seconds != 0 && settings_.auto_sleep_seconds != 60 &&
      settings_.auto_sleep_seconds != 120 &&
      settings_.auto_sleep_seconds != 300) {
    settings_.auto_sleep_seconds = 120;
  }
}

bool SettingsManager::Load() {
  std::string json;
  if (!PlatformUtils::ReadTextFile(file_path_, json)) {
    Normalize();
    Save();
    return false;
  }

  size_t pos = 0;
  SkipWhitespace(json, pos);
  if (pos >= json.size() || json[pos] != '{') {
    Normalize();
    return false;
  }
  ++pos;

  while (pos < json.size()) {
    SkipWhitespace(json, pos);
    if (pos >= json.size() || json[pos] == '}') {
      break;
    }
    if (json[pos] == ',') {
      ++pos;
      continue;
    }

    std::string key;
    if (!ParseJsonString(json, pos, key)) {
      break;
    }
    SkipWhitespace(json, pos);
    if (pos >= json.size() || json[pos] != ':') {
      break;
    }
    ++pos;
    SkipWhitespace(json, pos);
    if (pos >= json.size()) {
      break;
    }

    if (json[pos] == '"') {
      std::string val;
      if (!ParseJsonString(json, pos, val)) {
        break;
      }
      SetString(key, val);
    } else if (json.compare(pos, 4, "true") == 0) {
      pos += 4;
      SetBool(key, true);
    } else if (json.compare(pos, 5, "false") == 0) {
      pos += 5;
      SetBool(key, false);
    } else if (json[pos] == '-' ||
               std::isdigit(static_cast<unsigned char>(json[pos]))) {
      bool neg = false;
      if (json[pos] == '-') {
        neg = true;
        ++pos;
      }
      int num = 0;
      while (pos < json.size() &&
             std::isdigit(static_cast<unsigned char>(json[pos]))) {
        num = num * 10 + (json[pos] - '0');
        ++pos;
      }
      SetInt(key, neg ? -num : num);
    } else {
      // Skip unrecognized token cleanly.
      while (pos < json.size() && json[pos] != ',' && json[pos] != '}') {
        ++pos;
      }
    }
  }

  Normalize();
  return true;
}

bool SettingsManager::Save() const {
  std::ostringstream ss;
  ss << "{\n";
  ss << "  \"theme\": \"" << EscapeJsonString(settings_.theme) << "\",\n";
  ss << "  \"performanceMode\": \""
     << EscapeJsonString(settings_.performance_mode) << "\",\n";
  ss << "  \"startupPage\": \"" << EscapeJsonString(settings_.startup_page)
     << "\",\n";
  ss << "  \"adblockEnabled\": "
     << (settings_.adblock_enabled ? "true" : "false") << ",\n";
  ss << "  \"autoSleepSeconds\": " << settings_.auto_sleep_seconds << ",\n";
  ss << "  \"downloadAskWhere\": "
     << (settings_.download_ask_where ? "true" : "false") << "\n";
  ss << "}\n";
  return PlatformUtils::WriteTextFile(file_path_, ss.str());
}

bool SettingsManager::SetString(const std::string& key,
                                const std::string& value) {
  if (key == "theme") {
    if (value == "dark" || value == "light" || value == "palemoon") {
      settings_.theme = value;
      return true;
    }
  } else if (key == "performanceMode") {
    if (value == "lite" || value == "full") {
      settings_.performance_mode = value;
      return true;
    }
  } else if (key == "startupPage") {
    if (value == "google" || value == "newtab") {
      settings_.startup_page = value;
      return true;
    }
  }
  return false;
}

bool SettingsManager::SetBool(const std::string& key, bool value) {
  if (key == "adblockEnabled") {
    settings_.adblock_enabled = value;
    return true;
  }
  if (key == "downloadAskWhere") {
    settings_.download_ask_where = value;
    return true;
  }
  return false;
}

bool SettingsManager::SetInt(const std::string& key, int value) {
  if (key == "autoSleepSeconds") {
    if (value == 0 || value == 60 || value == 120 || value == 300) {
      settings_.auto_sleep_seconds = value;
      return true;
    }
  }
  return false;
}

std::string SettingsManager::ToggleDarkLightTheme() {
  settings_.theme = (settings_.theme == "dark") ? "light" : "dark";
  Save();
  return settings_.theme;
}

std::string SettingsManager::GetHomeUrl() const {
  return (settings_.startup_page == "newtab") ? "spark://newtab"
                                              : "https://google.com";
}

std::string SettingsManager::ToJson(const std::string& active_boot_perf_mode,
                                    uint64_t blocked_count,
                                    const std::string& downloads_dir) const {
  const bool needs_restart =
      (!active_boot_perf_mode.empty() &&
       active_boot_perf_mode != settings_.performance_mode);
  std::ostringstream ss;
  ss << "{";
  ss << "\"theme\":\"" << EscapeJsonString(settings_.theme) << "\",";
  ss << "\"performanceMode\":\""
     << EscapeJsonString(settings_.performance_mode) << "\",";
  ss << "\"activePerformanceMode\":\""
     << EscapeJsonString(active_boot_perf_mode) << "\",";
  ss << "\"needsRestart\":" << (needs_restart ? "true" : "false") << ",";
  ss << "\"startupPage\":\"" << EscapeJsonString(settings_.startup_page)
     << "\",";
  ss << "\"adblockEnabled\":"
     << (settings_.adblock_enabled ? "true" : "false") << ",";
  ss << "\"autoSleepSeconds\":" << settings_.auto_sleep_seconds << ",";
  ss << "\"downloadAskWhere\":"
     << (settings_.download_ask_where ? "true" : "false") << ",";
  ss << "\"blockedCount\":" << blocked_count << ",";
  ss << "\"downloadsDir\":\"" << EscapeJsonString(downloads_dir) << "\"";
  ss << "}";
  return ss.str();
}

}  // namespace spark
