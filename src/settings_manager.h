#pragma once

#include <cstdint>
#include <string>

namespace spark {

struct SparkSettings {
  /// "dark" (Obsidian & Ember), "light", or "palemoon" (Pale Moon Classic).
  std::string theme = "dark";

  /// "lite" (Atom N270 / GMA 950 flags) or "full" (hardware GPU acceleration).
  std::string performance_mode = "lite";

  /// "google" (https://google.com) or "newtab" (spark://newtab).
  std::string startup_page = "newtab";

  /// Native C++ domain ad & tracker blocker toggle.
  bool adblock_enabled = true;

  /// Auto tab sleep timeout in seconds: 0 (Off), 60, 120 (default), or 300.
  int auto_sleep_seconds = 120;

  /// False = auto-save to Downloads folder; true = Ask where to save.
  bool download_ask_where = false;
};

/// Loads, validates, and persists Spark Browser preferences to settings.json
/// alongside Spark.exe (no exceptions, MSVC /W4 /WX clean).
class SettingsManager {
 public:
  SettingsManager();

  /// Loads settings.json from disk; creates default settings.json if missing.
  bool Load();

  /// Persists current settings to settings.json next to Spark.exe.
  bool Save() const;

  const SparkSettings& Get() const { return settings_; }

  /// Updates a single setting by key; returns true if recognized and changed.
  bool SetString(const std::string& key, const std::string& value);
  bool SetBool(const std::string& key, bool value);
  bool SetInt(const std::string& key, int value);

  /// Toggles between "dark" and "light" (switches "palemoon" -> "light").
  std::string ToggleDarkLightTheme();

  /// Returns the effective home/newtab URL based on startup_page.
  std::string GetHomeUrl() const;

  /// Serializes current settings + runtime flags to JSON for spark://settings.
  std::string ToJson(const std::string& active_boot_perf_mode,
                     uint64_t blocked_count,
                     const std::string& downloads_dir) const;

 private:
  void Normalize();

  std::string file_path_;
  SparkSettings settings_;
};

}  // namespace spark
