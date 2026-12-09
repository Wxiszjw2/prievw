# Miyoru Preview 1.0

**Application version:** `1.0` · **Package release:** `1.0-1+miyoru1` · **Command:** `miyoru-preview` · **License:** BSD-3-Clause

Download the `.deb`: **[GitHub Releases — v1.0](https://github.com/Wxiszjw2/prievw/releases/latest)** · [direct download](https://github.com/Wxiszjw2/prievw/releases/download/v1.0/miyoru-preview_1.0-1+miyoru1_amd64.deb)

---

## 1. What is Miyoru Preview?

Miyoru Preview is a **single-window viewer for almost every file type**. You do not need to open a different application for each format. Just open the file — the application detects its content and switches to the right viewer automatically:

- **Photos** — PNG, JPG, WebP, GIF, BMP, SVG, TIFF, and more,
- **Videos** — MP4, MKV, WebM, MOV, AVI, MPEG-TS,
- **Documents** — PDF, Word (`.doc` / `.docx`), PowerPoint (`.ppt` / `.pptx`), Excel (`.xlsx`), ODT, ODP, ODS, RTF,
- **Code and text** — Python, C/C++, JavaScript, TypeScript, Java, Rust, Go, HTML, JSON, YAML, SQL, Markdown, logs, and dozens more.

Three capabilities are used most often:

1. **Pin — always on top.** Click the pin button in the top-right corner. The window stays visible even when you switch to another application. Ideal for keeping a photo, PDF, or code snippet beside your work as a reference.
2. **Transparency — adjustable opacity.** Click the transparency button, then drag the slider from 25% to 100%, or pick a 30%, 50%, 75%, or 100% preset. A semi-transparent window does not hide the work behind it.
3. **Bottom gallery drawer.** Swipe up from the bottom edge (or press `Alt+G`). A shelf appears with your recent/pinned mixed files — photos, videos, PDFs, DOC, PPT, and code — so you can switch files with one click.

The application also supports **touchscreens**: two-finger horizontal swipe moves between photos, pinch zooms, and a swipe from the bottom opens the gallery.

### Why pin + transparency matter when you work

Imagine you have many tabs open in a browser, editor, and terminal, and you need to read a PDF or a piece of code **while still typing**. The usual solution is **split screen** — but that makes both windows narrow and breaks your focus.

With Miyoru Preview you do not need that:

1. Open the reference file (for example `report.pdf` or `xio_usb.py`).
2. Click **Pin** — the window now stays above every other window, no matter where you switch.
3. Click **Transparency** and set it to **50%–70%**, or choose the **50%** preset. Text in the application behind it remains readable.
4. Place the small window in the middle or in an empty corner. It does not cover your typing area, and the reference never disappears when you change windows.

Result: no more `Alt+Tab` ping-pong, no split screen, no copying references into another note. Your eyes make one short glance and return to the task. While writing reports, doing homework, or coding with documentation open, this **speeds up your work** because the context is always in view.

---

## 2. Everyday examples

### Example 1 — Open a photo, then move to the next one

1. Open `photo1.jpg`. It appears full-screen immediately.
2. Other images in the same folder are indexed automatically with natural ordering: `photo1.jpg`, `photo2.jpg`, `photo10.jpg` — not `photo1`, `photo10`, `photo2`.
3. Press **Right Arrow** or **swipe two fingers sideways** to move to the next photo. Neighboring images are preloaded, so there is no delay.
4. Press `Ctrl+R` to rotate 90°. JPEG only updates its EXIF orientation (pixels are not recompressed); PNG is rewritten with the same bit depth, palette, and color profile.
5. Click **Pin**, set opacity to 50%, and keep the photo visible above your other windows.

### Example 2 — Read a PDF while writing

1. Open `refcard.pdf`. The thumbnail sidebar is on the left.
2. Click **Contents** for the hierarchical outline, then click a heading to jump to that section.
3. Press `Ctrl+F`, type `apt`, press Enter — every match is highlighted. `Ctrl+G` moves to the next match, `Ctrl+Shift+G` to the previous one.
4. `Ctrl+Alt+G` opens **Go to Page**; type `2` to jump straight to page 2.
5. Swipe up from the bottom to open the gallery and click a different document without closing the window.

### Example 3 — Open Word or PowerPoint without hassle

1. Open `report.docx`. The built-in C++ converter (`libzip` + `libxml2` + Cairo) is tried first without spawning external processes. If conversion fails or the layout is complex, LibreOffice headless is used as a fallback.
2. The result is cached in the document cache under `~/.cache/` as `<hash>.pdf`. Opening the same file again loads instantly from the cache.
3. For legacy `.doc` and `.ppt` files, the application runs LibreOffice (`soffice` or `libreoffice --headless --norestore --nolockcheck`) inside an isolated temporary profile with a 20-second timeout. If LibreOffice is not installed, the built-in OLE2/MS-CFB parser is used instead.
4. Once converted to PDF, all PDF features work: tiled zoom, search, text selection, sidebar, and clickable links.

### Example 4 — Read Python / C code comfortably

```bash
miyoru-preview main.py math_utils.c config.yaml
```

- Code is shown with syntax highlighting: keywords, types, strings, numbers, comments, and function names.
- Line numbers are on the left. Use `Page Down` / `Space` to scroll and `Ctrl+F` to search.
- `Ctrl+=` / `Ctrl+-` adjusts text zoom from 0.4× to 5×. `Ctrl+C` copies the selected text.
- A `.ts` file is inspected in its first 512 bytes: if MPEG-TS sync bytes (`0x47` at offsets 0 and 188) or NUL bytes are found, it opens as MPEG-TS video; otherwise as TypeScript.

### Example 5 — Watch a video

1. Open `clip.mp4`. The player dynamically loads `libmpv.so.2` at runtime. Without that library, other file types still work normally.
2. `Space` plays/pauses, Left/Right seeks 5 seconds, `M` mutes.
3. The video HUD includes play, seek, volume, playback speed, and 1×–6× zoom.
4. Click **Pin** and set transparency to 40% to float the video above your working window.

### Example 6 — Switch files through the gallery

1. Open several files — photos, PDF, `.py`, video — they all enter the gallery.
2. Swipe up from the bottom edge or press `Alt+G`. The drawer opens with a 220 ms animation.
3. Click a card → that file appears in the same window; the floating window size stays stable.
4. **+ Add Files** adds more files, **Clear** empties the list, and `×` closes the drawer. The gallery list is saved in `preview.conf` in the user configuration directory.

---

## 3. Screenshots

These screenshots are provided for documentation, bug reports, and introducing the application.

### 3.1 PDF / document viewer

Top toolbar: close, minimize, reload, page list, filename + page number, zoom, gallery, **pin**, and **transparency**.

![PDF viewer with zoom, pin, and transparency toolbar](docs/screenshots/document-reader.png)

### 3.2 Welcome screen

Launched without a file: a **Drop Images, Code, PDF, DOC, PPT, or Video Here** area and an **Open…** button. Files can also be dropped directly onto the window.

![Welcome screen with drag-and-drop area](docs/screenshots/welcome.png)

### 3.3 Full page with thumbnail sidebar

The left panel shows thumbnails of every page; the active page is highlighted in red. The PDF is shown full width with the toolbar above.

![Full PDF page with thumbnail sidebar](docs/screenshots/sidebar-thumbnails.png)

### 3.4 Bottom gallery drawer

Swipe up from the bottom → **File Gallery** with mixed file cards. It includes **Clear**, **+ Add Files**, and `×`.

![File Gallery drawer with mixed files](docs/screenshots/file-gallery.png)

### 3.5 Proof that programming files are displayed

This screenshot shows `xio_usb.py` (Python) opened directly in Miyoru Preview — not in another text editor. Clearly visible:

- line numbers on the left (20–50),
- **syntax highlighting** for `class`, `def`, `self`, `if`, `try`, `except`, strings, numbers, and comments,
- the original source code intact, including `serial.Serial(...)`, `time.sleep(...)`, and the `try/except` block.

The same engine displays **C/C++** (`.c`, `.cpp`, `.h`, `.hpp`), Java, JavaScript/TypeScript, Rust, Go, HTML, JSON, YAML, SQL, and dozens of other formats. This is not only a photo/PDF viewer — it really reads programming files.

![Miyoru Preview opening xio_usb.py with syntax highlighting and line numbers](docs/screenshots/code-viewer.png)

### 3.6 Always on Top, transparency, and window size panel

Click the transparency button in the header to open this panel:

- **Always on Top** — switch to keep the window above all other applications.
- **Window Transparency** — slider from 25% to 100%, presets 30% / 50% / 75% / 100%, plus `Ctrl+[` / `Ctrl+]`.
- **Window Size** — `−` / `+` step buttons, **Mini / Medium / Large** presets, or drag the window corners.

![Always on Top, Window Transparency, and Window Size panel](docs/screenshots/floating-panel.png)

---

## 4. Full feature reference

### 4.1 Photos

| Feature | Function |
| :--- | :--- |
| Automatic folder ordering | Opening one image indexes sibling images on a background worker using natural name ordering; hidden files are skipped. |
| Multiple images | Opening several images together creates one custom sequence in the given order. |
| Live disk sync | The folder is watched; added, removed, or overwritten files appear automatically after a 100 ms coalescing window — thumbnails update too. |
| Decode and preload | Headers are read and frames decoded off the UI thread; images swap in a single frame. Neighboring images are prepared ahead of time. |
| Lossless rotation | `Ctrl+L` / `Ctrl+R`. JPEG: EXIF orientation is updated, pixels are not recompressed. PNG: rewritten while preserving bit depth, palette, color profile, and text chunks. Atomic write (`tmp` + `fsync` + `rename`). |
| Zoom and gestures | Pointer-anchored wheel zoom, two-finger pinch, two-finger horizontal swipe to step between images, and panning. |
| Navigation | `←`/`→`, `Page Up`/`Page Down`, `Shift+Space`/`Space`, `Home`/`End`. |
| Copy / trash | `Ctrl+C` copies the displayed image; `Delete` moves it to trash. |

### 4.2 PDF and documents

| Feature | Function |
| :--- | :--- |
| Modern format conversion | `.docx`, `.pptx`, `.xlsx`, `.odt`, `.odp`, `.ods`, `.rtf` are converted by the built-in C++ converter (`libzip`, `libxml2`, `cairo-pdf`, `fontconfig`) with no external process; LibreOffice headless is a fallback when needed. |
| Legacy format conversion | `.doc` / `.ppt`: LibreOffice headless in a temporary profile with a 20-second timeout; fallback to the built-in OLE2/MS-CFB parser. |
| Document cache | Results are stored in the document cache under `~/.cache/` as `<hash>.pdf`. Cache key: canonical path, size, mtime, and converter version — changed files are re-converted. |
| Tiled rendering | Pages render asynchronously in `512 × 512` device-pixel tiles with a `128 MiB` LRU budget. Visible tiles render first, then a half-screen prefetch band. During zoom/pinch, old tiles scale smoothly until sharp tiles arrive. |
| Encrypted PDFs | Inline password prompt. |
| Two-mode sidebar | **Thumbnails** and **Contents** (hierarchical outline). Width 140–400 px, default 190 px. |
| Navigation | `←`/`→` pages, `Home`/`End` first/last, `Page Up`/`Page Down` or `Space` screen scroll. |
| Search and jump | `Ctrl+F` find, `Ctrl+G` next, `Ctrl+Shift+G` previous, `Ctrl+Alt+G` go to page. |
| Text and links | Select and copy text (`Ctrl+C`, `Ctrl+A`), click document links. |

### 4.3 Code and text

| Feature | Function |
| :--- | :--- |
| Syntax highlighting | Comments, strings, numbers, keywords, types, constants, and function calls for programming, markup, configuration, diff, and log formats. |
| `.ts` detection | MPEG-TS vs TypeScript decided from the first 512 bytes (`0x47` sync bytes at offsets 0/188 or NUL bytes). |
| Text zoom | 0.4×–5× via `Ctrl+=` / `Ctrl+-`, `Ctrl` + wheel, or pinch. |
| Line numbers and selection | Line numbers on the left, drag selection, `Ctrl+C` copy, `Ctrl+A` select all. |
| Search | `Ctrl+F`, `Ctrl+G`, `Ctrl+Shift+G`. |
| Memory bounds | LRU cache of 400 lines + 4,000-character shaping clamp per line, so large files stay responsive. |

### 4.4 Video

| Feature | Function |
| :--- | :--- |
| Dynamic libmpv | `libmpv.so.2` is loaded with `dlopen` at runtime; without it, other file types still work. |
| Wayland rendering | Frames render on a dedicated subsurface with a separate OpenGL thread; automatic software fallback. |
| HUD | Play/pause, seek −5 s / +5 s, volume + mute, playback speed, auto-hiding fullscreen chrome. |
| Zoom | `Ctrl+0` reset, 1×–6× zoom, panning, double-tap to reset. |
| Shortcuts | `Space` play/pause, `←`/`→` seek 5 s, `M` mute. |

### 4.5 Pin, transparency, and window size

| Feature | Function |
| :--- | :--- |
| Floating / pin | `Ctrl+Shift+T` or the pin button → `setAlwaysOnTop(true)` keeps the window above other applications. |
| Transparency | Transparency button → slider 25%–100% or presets 30/50/75/100%. `Ctrl+[` decreases, `Ctrl+]` increases. |
| Size | **Mini 360×280**, **Medium 640×480**, **Large 960×700** presets; drag corners down to a **240×180** px minimum. |
| Adaptive header | Header buttons collapse when the window is narrower than 360 px. |
| Saved preferences | Floating state, opacity, sidebar width, and history are stored in `preview.conf` in the user configuration directory. |

**Practical example: many tabs, still able to type.**

1. Open `document.pdf` in Miyoru Preview and click **Pin**. The window stays above your browser or editor.
2. Click the transparency button → set **60%**, or press `Ctrl+[` twice. Text in the editor behind it stays readable.
3. Click **Medium** or drag a corner so the window is small enough.
4. Place it in the middle or an empty side area. Because it is small and transparent, it does not cover your typing area — clicks outside the window go straight to your working app, and you just glance at the reference.
5. Need another file? Swipe up from the bottom → gallery → click another card. Position, size, and pin state stay unchanged.

This is more practical than split screen: the display is not cut in half, the working window stays wide, and the reference is always in view.

### 4.6 Gallery, sidebar, and welcome screen

| Feature | Function |
| :--- | :--- |
| Gallery drawer | `Alt+G` or swipe from the bottom. Up to **60 mixed files**; click a card to switch, **+ Add Files** to add, **Clear** to empty. |
| Drag handle | On release, the drawer opens when reveal > 0.72 (from closed) or closes when reveal < 0.22 (from open). |
| Sidebar | Photo thumbnails / PDF pages / outline, with **Images, Documents, Code, Videos** filters, width 140–400 px. |
| Welcome screen | Drag-and-drop zone, 5 recent files (from up to 20 saved entries), category-filtered file chooser. |
| Single instance | Later invocations are forwarded over D-Bus to the running instance, and the new process exits cleanly. |
| File Summary | Unknown binary files still show a card with icon, name, MIME type, and size — not an error. |

### 4.7 Touchscreen

> Requires a **Wayland** session and a device that actually delivers touch events.

| Gesture | Result |
| :--- | :--- |
| Two-finger horizontal swipe | Previous / next photo; next / previous PDF page. |
| Two-finger pinch | Zoom in photos, PDF, code, and video. |
| Swipe from bottom edge | Opens the File Gallery. |
| Tap header buttons | Pin, transparency, gallery, zoom — touch targets are large. |
| Drag the opacity slider | Adjust transparency directly. |
| One-finger scroll | Scroll pages or code. |

### 4.8 Smooth scrolling — mouse, touchpad, and touchscreen

All input devices end up in the same path: **`ui::ScrollEvent`**. It carries `deltaX` / `deltaY` (logical pixel offsets), `value120X` / `value120Y` (mouse wheel clicks in 1/120-click units), `precise` (true for touchpad/continuous axis), `stop` (gesture ended), `modifiers`, and `time` from the compositor clock. Because there is one path, behavior is consistent in every viewer.

| Input | How the application handles it |
| :--- | :--- |
| **Mouse wheel** | One click = 120 units (`value120Y`). The scroller converts it to pixel steps (`wheelPixelsPer120`). A wheel does not trigger kinetic scrolling, so it stops exactly when the wheel stops. `Shift` + wheel swaps the axis to horizontal scrolling (`Scroller::handleScroll`). |
| **Touchpad** | Two fingers produce `precise = true`; deltas follow the fingers one to one. The scroller resamples/interpolates samples and applies light prediction to compensate for latency, so motion feels smooth instead of jumpy. When the fingers lift, the compositor sends `stop`, and **kinetic scrolling** takes over. |
| **Kinetic / flick** | Velocity is computed with a least-squares fit over the last samples (not just the last interval), then clamped between **40–6000 px/s** (`minimumFlickSpeed` / `maximumFlickSpeed`) and damped gradually. A fast flick glides briefly and settles; a slow drag stops immediately. |
| **Touchscreen** | One-finger scrolling: `Window::handleTouchMotion` converts finger movement into a precise `ScrollEvent` using `g_touchScrollSpeed` (adjustable 0.25–2.0). Lifting the finger sends `stop`, so kinetic scrolling continues. Two fingers produce `GestureEvent` (`PinchBegin` / `PinchUpdate` / `PinchEnd`). Long-press only arms when the finger does not move, so it never conflicts with scrolling. |

Per-view behavior:

- **PDF & Office:** normal scroll → `ScrollView::scroll` (smooth + kinetic). `Ctrl` + scroll → zoom anchored at the pointer: `1.25^(−value120/120)` per wheel click or `1.006^(−deltaY)` for a touchpad. A running zoom animation is stopped first so the anchor does not pull the view back.
- **Code & text:** same as PDF — normal scroll scrolls, `Ctrl` + scroll zooms from 0.4× to 5×, pinch also zooms.
- **Photos:** precise horizontal swipe accumulates until `kSwipeDistance` then triggers `onSwipe`. When the image is zoomed, `ZoomableImageView` handles pan/zoom. `Ctrl` + wheel zooms.
- **Video:** normal scroll is passed to the parent; `Ctrl` + scroll zooms; pinch pans/zooms.
- **Gallery handle:** at the bottom edge, a precise `ScrollEvent` with positive `deltaY` (finger moving up) drags the drawer; `stop` decides open or closed.

Stability: no busy polling — kinetic scrolling uses an animation tied to the frame clock; velocity is bounded; `stop` always ends a gesture; no timers or callbacks grow while idle.

Example:

```text
Touchpad: two-finger swipe up    → PDF glides, then settles smoothly
Mouse:    wheel click down       → PDF steps down and stops exactly
Touch:    one-finger swipe up    → bottom gallery rises; release → open
Ctrl+wheel over code             → text zoom anchored at the cursor
```

---

## 5. Supported formats

| Category | Formats | Engine |
| :--- | :--- | :--- |
| **Photos** | PNG, JPEG, WebP, GIF, BMP, SVG, TIFF, etc.; lossless JPEG/PNG rotation | `ImagePage` |
| **Documents** | PDF, DOC, DOCX, PPT, PPTX, XLSX, ODT, ODP, ODS, RTF | `PdfPage` + `DocConverter` |
| **Code & text** | C, H, CPP, CC, CXX, HPP, CS, PY, PYW, PYI, JS, JSX, TS, TSX, QML, JAVA, KT, RS, GO, PHP, RB, SWIFT, DART, LUA, SH, BASH, ZSH, SQL, CSS, SCSS, HTML, XML, JSON, YAML, TOML, INI, MD, CMakeLists.txt, Makefile, DIFF, PATCH, LOG, CSV, TXT | `CodePage` + `SyntaxHighlighter` |
| **Video** | MP4, MKV, WebM, MOV, AVI, MPEG-TS, and other libmpv-supported formats/MIME types | `VideoPage` |

---

## 6. Keyboard shortcuts

### File and window

| Action | Shortcut |
| :--- | :--- |
| Open file | `Ctrl+O` |
| Copy image / selected text | `Ctrl+C` |
| Select all text | `Ctrl+A` |
| Smooth scroll | mouse wheel, two fingers on touchpad, or one finger on touchscreen (see §4.8) |
| Pin / unpin | `Ctrl+Shift+T` |
| Increase transparency | `Ctrl+]` |
| Decrease transparency | `Ctrl+[` |
| Open / close gallery | `Alt+G` |
| Fullscreen | `F` or `F11` (`Esc` closes the gallery / exits fullscreen) |
| Shortcuts dialog | `Ctrl+?` |
| Close window | `Ctrl+W` |
| Quit application | `Ctrl+Q` |

### Per-mode navigation

| Mode | Action | Shortcut / gesture |
| :--- | :--- | :--- |
| All | Zoom in / out | `Ctrl+=` / `Ctrl+-`, `Ctrl` + wheel, pinch |
| Photos & PDF | Fit / actual size | `Ctrl+0` / `Ctrl+9` |
| Photos | Prev / next | `←`/`→`, `Page Up`/`Page Down`, `Shift+Space`/`Space`, two-finger swipe |
| Photos | First / last | `Home` / `End` |
| Photos | Rotate left / right | `Ctrl+L` / `Ctrl+R` |
| Photos | Move to trash | `Delete` |
| PDF | Page prev / next | `←`/`→`, `Home`/`End` |
| PDF | Screen scroll | `Page Up`/`Page Down`, `Space` |
| PDF | Find / next / prev | `Ctrl+F` / `Ctrl+G` / `Ctrl+Shift+G` |
| PDF | Go to page | `Ctrl+Alt+G` |
| Code | Scroll / search | `Page Up`/`Page Down`/`Space`, `Ctrl+F` |
| Video | Play / pause | `Space` |
| Video | Seek −5 s / +5 s | `←`/`→` |
| Video | Mute / reset zoom | `M` / `Ctrl+0` or double-tap |

---

## 7. Installing the `.deb`

> **This package installs side by side with the viewer already on the system.**
> It has a different command (`miyoru-preview`), a different desktop entry (**Miyoru Preview**), and different files. It does **not** remove, replace, or disable the existing viewer. You can test it safely and uninstall only this package afterwards.

```bash
wget 'https://github.com/Wxiszjw2/prievw/releases/download/v1.0/miyoru-preview_1.0-1+miyoru1_amd64.deb'
sudo apt install ./miyoru-preview_1.0-1+miyoru1_amd64.deb
```

`apt` pulls the required dependencies (framework and toolkit, `libcairo2`, `libicu76`, `libpng16-16t64`, `libxml2`, `libzip5`, etc.). Nothing from the pre-installed viewer is touched.

**After testing, remove only this application:**

```bash
sudo apt remove miyoru-preview
```

The viewer that was already installed stays exactly as it was.

With `dpkg`:

```bash
sudo dpkg -i miyoru-preview_1.0-1+miyoru1_amd64.deb
sudo apt --fix-broken install   # only if a dependency is missing
```

Optional dependencies:

```bash
sudo apt install libmpv2                                  # video playback
sudo apt install libreoffice-writer libreoffice-impress   # fallback for legacy DOC/PPT and complex layouts
```

Verify after installation:

```bash
miyoru-preview --version
miyoru-preview --help
dpkg -s miyoru-preview | grep -E '^(Package|Version|Status)'
```

---

## 8. Command-line usage

```bash
miyoru-preview [OPTIONS] [FILES...]
```

| Option | Function |
| :--- | :--- |
| `-h`, `--help`, `-?` | Show help |
| `-v`, `--version` | Show application version |
| `--floating` | Open directly in always-on-top floating mode |

Examples:

```bash
miyoru-preview --version
miyoru-preview photo1.jpg photo2.jpg photo3.jpg
miyoru-preview --floating report.pdf
miyoru-preview main.py
miyoru-preview clip.mp4
```

Local paths and `file://` URIs are accepted. If the application is already running, files are forwarded over D-Bus to the existing window.

---

## 9. Package contents and version

| Item | Details |
| :--- | :--- |
| Application version | **Miyoru Preview 1.0** |
| Package version | `1.0-1+miyoru1` |
| Architecture | `amd64` |
| Binary | `/usr/bin/miyoru-preview`, md5 `c85ec392239eccd707bc241a17a0f2ea` |
| Desktop entry | **Miyoru Preview** in `/usr/share/applications/miyoru-preview.desktop` |
| Icon | `/usr/share/icons/hicolor/scalable/apps/miyoru-preview.svg` |
| Documentation | `README.md`, `CHANGELOG.md`, `copyright`, `changelog.Debian.gz` in `/usr/share/doc/miyoru-preview/` |

The binary is taken from the application already installed and tested on the system. The only adjustment is the text shown by `--version`, so it reports `miyoru-preview`; application logic is unchanged. The latest development source is included in `src/preview/` for building and testing.

Verify:

```bash
miyoru-preview --version
md5sum /usr/bin/miyoru-preview
dpkg-deb --info miyoru-preview_1.0-1+miyoru1_amd64.deb
dpkg-deb --contents miyoru-preview_1.0-1+miyoru1_amd64.deb
```

---

## 10. Building from source

### Requirements

- C++20 compiler, CMake ≥ 3.16, Ninja/Make
- Toolkit, Files, and Pdf modules with CMake configs and runtime libraries
- pkg-config headers: `libpng`, `libzip`, `libxml-2.0`, `cairo`, `cairo-pdf`, `cairo-ft`, `fontconfig`, `mpv >= 2.0`, `icu-uc`, `icu-i18n`
- `gettext` (`msgfmt`)

```bash
cmake -S src/preview -B build/preview -DCMAKE_BUILD_TYPE=Release
cmake --build build/preview -j"$(nproc)"
dbus-run-session -- ctest --test-dir build/preview --output-on-failure -j1
```

Full packaging guide: [`docs/BUILD.md`](docs/BUILD.md).

### Source layout

```text
src/preview/
├── CMakeLists.txt
├── *.desktop
├── data/miyoru-preview.svg
├── icons/                 # embedded SVG icons
├── po/                    # gettext catalogs
├── src/
│   ├── application.*      # single-instance D-Bus routing & window lifecycle
│   ├── docconverter.*     # native + LibreOffice conversion to PDF + cache
│   ├── imagesequence.*    # natural image ordering & folder watcher
│   ├── main.cpp           # CLI, signals, TurnSaver
│   ├── pdfdocument.* / pdfworker.*  # async PDF + tile rendering
│   ├── previewsettings.*  # preferences & history
│   ├── rotation.*         # lossless EXIF JPEG & PNG rotation
│   ├── syntax.*           # multi-language tokenizer
│   ├── turnsaver.*        # orderly shutdown during rotation
│   └── views/             # photo, PDF, code, video, sidebar, gallery, panel, etc.
└── tests/                 # core, PDF, rotation, UI, feature tests
```

---

## 11. Stability and limits

- **Wayland only.** Protocols: `wl_compositor`, `xdg_wm_base`, `wp_viewporter`, `wp_fractional_scale_manager_v1`. Pure X11 sessions are not supported. On GNOME, KDE Plasma, Sway, Hyprland, and other Wayland environments, compositor-specific protocols are optional.
- **Anti-freeze / anti-loop.** No `while(true)` without a pause; polling has second-level intervals; `singleShot` timers; callbacks are copied to the stack before arrays are changed; no unbounded D-Bus waits.
- **Bounded memory.** No threads, timers, or lists that grow while idle. PDF tiles use a 128 MiB LRU cache; code layout cache is limited to 400 lines.
- **Safe writes.** Configuration and rotation are written atomically (`tmp` + `fsync` + `rename`); symlinks are not followed; permissions are preserved.
- **Honest limits.** No absolute "zero bugs forever" claim. Standard mechanisms are used (D-Bus, filesystem, system libraries), with no setuid or backdoor.
- Touch support depends on the device + Wayland session + system touch settings.

---

## 12. License and credits

- **License:** BSD-3-Clause — see [`LICENSE`](LICENSE).
- Development and refinement: Wxiszjw2.
- Repository: <https://github.com/Wxiszjw2/prievw>

---

### Short version

> **Miyoru Preview 1.0 — one application for photos, videos, PDF, Word, PPT, and code. Pin it to keep it on top, adjust transparency so it never gets in the way, and swipe up from the bottom to switch files.**
