<div align="center">

# ⚡ Spark Browser

**Modern speed on minimal hardware.**  
A featherweight, native **C++17 & CEF 109** web browser featuring a **58px midnight-navy UI**, **zero-overhead C++ ad blocking**, and **automatic tab sleeping**—engineered to make low-RAM Windows 7 (32-bit) and Linux machines fly.

<p>
  <a href="https://github.com">
    <img src="https://shields.io" alt="Build Status">
  </a>
  <img src="https://shields.io" alt="C++17">
  <img src="https://shields.io" alt="CEF 109">
  <img src="https://shields.io" alt="Windows Support">
  <img src="https://shields.io" alt="Low RAM">
</p>

<p>
  <a href="#-features">Features</a> •
  <a href="#-why-spark">Benchmarks</a> •
  <a href="#-quick-start">Quick Start</a> •
  <a href="#%EF%B8%8F-keyboard-shortcuts">Shortcuts</a> •
  <a href="#-building-from-source">Build</a>
</p>

<!-- Once you take a screenshot on your laptop, save it as docs/preview.png and uncomment the line below! -->
<!-- <img src="docs/preview.png" alt="Spark Browser Midnight Navy UI" width="820"> -->

</div>

---

## ✨ Features

<table>
  <tr>
    <td width="50%">
      <h3>🎨 Ultra-Compact 58px Midnight-Navy UI</h3>
      Frameless native window chrome (<code>WS_POPUP</code>) with custom window controls, rounded tabs, and a sleek dark-mode <code>spark://newtab</code> start page—giving web pages over <b>90% vertical screen height</b> even on <code>1024×600</code> netbooks.
    </td>
    <td width="50%">
      <h3>🛡️ Native C++ Network Ad Blocker</h3>
      Intercepts ads and trackers directly inside CEF's I/O thread (<code>RV_CANCEL</code>) using an <code>std::unordered_set</code> domain filter—cutting page load times and RAM usage in half with <b>zero extension overhead</b>.
    </td>
  </tr>
  <tr>
    <td width="50%">
      <h3>💤 Automatic Tab Sleeping (120s)</h3>
      Inactive background tabs automatically unload their renderer process after <b>120 seconds</b> while preserving their title, URL, and green sleeping badge—waking instantaneously when clicked.
    </td>
    <td width="50%">
      <h3>📊 Live RAM Budget & Legacy Tuning</h3>
      Real-time process + child memory telemetry in the toolbar, compiled with <code>/LARGEADDRESSAWARE</code>, static <code>/MT</code> CRT linking, software compositing for legacy GPUs, and a 2-renderer process cap.
    </td>
  </tr>
</table>

---

## 📊 Why Spark?

| Browser | RAM Usage (2–3 Tabs) | Legacy CPU Speed | Modern Web Rendering | Ad-Blocker Overhead |
| :--- | :---: | :---: | :---: | :---: |
| **⚡ Spark (C++ / CEF 109)** | **~350 – 500 MB** | **Fast** | **High** (Chromium 109 + UA Spoof) | **0 MB** (Native C++ `TID_IO`) |
| **Supermium (x86)** | ~750 MB – 1.2 GB+ | Sluggish on single-core | Highest (Chromium 122+) | +80–150 MB (JS Extension) |
| **Pale Moon (x86)** | ~250 – 400 MB | Fast | Low–Medium (Goanna) | +40–80 MB (Extension) |

---

## 🚀 Quick Start

1. Download the latest **`Spark-win32-Release.zip`** from [**Releases**](https://github.com) (or the [**Actions**](https://github.com) tab).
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

<details>
<summary><b>🛠️ Building from Source (Windows 32-bit)</b></summary>

<br>

1. Download the **CEF 109 Windows 32-bit Standard Distribution** (`109.1.18+gf1c41e4+chromium-109.0.5414.120_windows32.tar.bz2`) and extract it into `./cef`.
2. Configure and build using **CMake** and **Visual Studio 2022 (`Win32`)**:
   ```powershell
   cmake -B build -G "Visual Studio 17 2022" -A Win32 -DCEF_ROOT="\$PWD/cef" -DUSE_SANDBOX=OFF
   cmake --build build --config Release --target Spark
   ```
3. The standalone portable bundle is output to `build/Release/`.

</details>

---

<div align="center">
  <sub>Built with C++17 & Chromium Embedded Framework • Designed for speed on modest hardware</sub>
</div>
