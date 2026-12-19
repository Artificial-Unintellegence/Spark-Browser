<div align="center">

<img src="docs/banner.png" alt="Spark Browser Banner" width="100%">

<br><br>

<p>
  <a href="https://github.com/Artificial-Unintellegence/Spark-Browser/releases/latest">
    <img src="https://img.shields.io/badge/Release-v1.2.1-facc15?style=for-the-badge" alt="Release v1.2.1">
  </a>
  <a href="https://github.com/Artificial-Unintellegence/Spark-Browser/releases/download/v1.2.1/Spark-win32-Release.zip">
    <img src="https://img.shields.io/badge/Platform-Windows%207--11%20(x86)-0284c7?style=for-the-badge" alt="Direct Download Windows x86">
  </a>
</p>

<p>
  <a href="https://github.com/Artificial-Unintellegence/Spark-Browser/releases/download/v1.2.1/Spark-win32-Release.zip"><b>⬇️ Direct Download v1.2.1 (Windows x86)</b></a> &nbsp;&bull;&nbsp;
  <a href="#-ui-preview"><b>UI Preview</b></a> &nbsp;&bull;&nbsp;
  <a href="#-architecture--features"><b>Features</b></a> &nbsp;&bull;&nbsp;
  <a href="#-performance-benchmarks"><b>Benchmarks</b></a> &nbsp;&bull;&nbsp;
  <a href="#%EF%B8%8F-keyboard-shortcuts"><b>Shortcuts</b></a>
</p>

</div>

---


> **Built to rescue older, low-RAM laptops and netbooks from browser lag—while giving modern Windows 10 & 11 PCs a blazing-fast, zero-bloat daily browser.**

## ⚡ What's New in v1.2.1

* **Native Windows 7 Frameless Window Fix:** Eliminated the startup gray/white non-client border on Windows 7 Basic/Classic themes (`WM_NCCALCSIZE` + `WS_CAPTION` removal) with a crisp 1px perimeter hairline and 2px accent bar.
* **Custom Glowing Lightning App Icon:** Multi-size (`16×16` to `256×256`) `spark.ico` embedded via `win/spark.rc` for the executable, taskbar, and window title bar.
* **Built-In Settings Page (`spark://settings`):** Configure startup page, ad-blocker toggle, tab-suspension timeout, and theme preferences (`Dark`, `Light`, `Pale Moon`).
* **Zero-Overhead 58px SVG Toolbar:** Replaced all emojis with crisp inline SVGs, added an active-tab top indicator, hover-only close buttons on background tabs for extra title space on `1024×600` screens, and a 2px bottom loading progress bar.
* **Download Progress Pill:** Live compact download progress pill directly in the navigation strip with one-click access to your Downloads folder.

## 🖼️ UI Preview

<div align="center">
  <img src="docs/ui-mockup.png?v=4" alt="Spark Browser Start Page" width="100%">
  <br>
  <sub><b>Spark's 58px Chrome + <code>spark://newtab</code> Start Page</b> — instant zero-RAM start page on launch &amp; new tabs, with one-click Home button to spark://newtab.</sub>
  <br><br>
  <img src="docs/settings-mockup.png?v=4" alt="Spark Browser Settings Page" width="100%">
  <br>
  <sub><b>Built-In <code>spark://settings</code> Page</b> — configure themes (Dark, Light, Pale Moon), startup page, ad blocker, and auto-sleep timer.</sub>
</div>


## ✨ Architecture & Features

<table>
  <tr>
    <td width="50%" valign="top">
      <h3>🎨 Frameless 58px Midnight-Navy UI</h3>
      Custom borderless Win32 window chrome (<code>WS_POPUP | WS_THICKFRAME</code>) with integrated window controls, rounded tab pills, and a bundled local <code>spark://newtab</code> start page—eliminating title-bar bloat on small screens.
    </td>
    <td width="50%" valign="top">
      <h3>🛡️ Zero-Overhead C++ Ad Blocker</h3>
      Intercepts ad and tracker requests directly inside CEF's I/O thread (<code>RV_CANCEL</code> on <code>TID_IO</code>) using an <code>std::unordered_set</code> domain filter—cutting page load times and memory footprint with <b>zero JS extension overhead</b>.
    </td>
  </tr>
  <tr>
    <td width="50%" valign="top">
      <h3>💤 Automatic Tab Sleeping (120s)</h3>
      Background tabs inactive for <b>120 seconds</b> automatically close their renderer process (<code>CloseBrowser(true)</code>) while preserving tab metadata and a green sleeping indicator—reloading seamlessly on click.
    </td>
    <td width="50%" valign="top">
      <h3>📊 Live RAM Telemetry & Legacy Tuning</h3>
      Real-time parent + child process memory tracking via <code>GetProcessMemoryInfo</code>, compiled with <code>/LARGEADDRESSAWARE</code>, static <code>/MT</code> CRT linking, software compositing for legacy GPUs, and a 2-renderer process cap.
    </td>
  </tr>
</table>

---

## 📊 Performance Benchmarks

| Browser | RAM Usage (2–3 Tabs) | Legacy CPU Speed | Modern Web Rendering | Ad-Blocker Overhead |
| :--- | :---: | :---: | :---: | :---: |
| **⚡ Spark (C++ / CEF 109)** | **~350 – 500 MB** | **Fast** | **High** (Chromium 109 + UA Spoof) | **0 MB** (Native C++ `TID_IO`) |
| **Supermium (x86)** | ~750 MB – 1.2 GB+ | Sluggish on single-core | Highest (Chromium 122+) | +80–150 MB (JS Extension) |
| **Pale Moon (x86)** | ~250 – 400 MB | Fast | Low–Medium (Goanna) | +40–80 MB (Extension) |

---

## 🚀 Quick Start (Windows 7 – Windows 11)

1. Download **`Spark-win32-Release.zip`** from [**Releases**](https://github.com) (or the [**Actions**](https://github.com) tab).
2. Extract the **entire `.zip` folder** to any directory (keep `Spark.exe` alongside `libcef.dll`, `.pak`, `.dat`, `locales/`, and `assets/`).
3. Double-click **`Spark.exe`**—no installer or admin rights required.

---

## ⌨️ Keyboard Shortcuts

| Shortcut | Action |
| :--- | :--- |
| <kbd>Ctrl</kbd> + <kbd>T</kbd> | Open a new `spark://newtab` tab |
| <kbd>Ctrl</kbd> + <kbd>W</kbd> | Close the active tab |
| <kbd>Ctrl</kbd> + <kbd>L</kbd> | Focus the omnibox / URL bar |
| <kbd>Alt</kbd> + <kbd>←</kbd> / <kbd>→</kbd> | Navigate Back / Forward |
| <kbd>F5</kbd> | Reload the active tab |

---

## 🛠️ Building from Source (Windows 32-bit)

1. Download the **CEF 109 Windows 32-bit Standard Distribution** (`109.1.18+gf1c41e4+chromium-109.0.5414.120_windows32.tar.bz2`) and extract it into `./cef`.
2. Configure and build using **CMake** and **Visual Studio 2022 (`Win32`)**:
   ```powershell
   cmake -B build -G "Visual Studio 17 2022" -A Win32 -DCEF_ROOT="\$PWD/cef" -DUSE_SANDBOX=OFF
   cmake --build build --config Release --target Spark
   ```
3. The standalone portable bundle is output to `build/Release/`.

---

<div align="center">
  <sub>Built with C++17 &amp; Chromium Embedded Framework &bull; Designed for speed on modest hardware</sub>
</div>
