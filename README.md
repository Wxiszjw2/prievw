# Miyoru Preview

**One window for your photos, videos, PDF, Word, PowerPoint, and source code.**
Pin it on top, make it see-through, and keep your reference in view while you work.

![Miyoru Preview showing a PDF with the pin and transparency buttons](docs/screenshots/document-reader.png)

| | |
| :--- | :--- |
| **Version** | Application `1.0` · Package `1.0-1+miyoru1` |
| **Command** | `miyoru-preview` |
| **Platform** | Linux, Wayland session (amd64 `.deb`) |
| **License** | BSD-3-Clause |
| **Download** | [GitHub Releases — v1.0](https://github.com/Wxiszjw2/prievw/releases/latest) · [direct `.deb` download](https://github.com/Wxiszjw2/prievw/releases/download/v1.0/miyoru-preview_1.0-1+miyoru1_amd64.deb) |

---

## Contents

1. [What is Miyoru Preview?](#1-what-is-miyoru-preview)
2. [Why pin and transparency are useful](#2-why-pin-and-transparency-are-useful)
3. [Screenshots](#3-screenshots)
4. [Everyday examples](#4-everyday-examples)
5. [Touchscreen support](#5-touchscreen-support)
6. [Install](#6-install)
7. [Command-line usage](#7-command-line-usage)
8. [Keyboard shortcuts](#8-keyboard-shortcuts)
9. [Supported formats](#9-supported-formats)
10. [Full feature reference](#10-full-feature-reference)
11. [Smooth scrolling (technical)](#11-smooth-scrolling-technical)
12. [Package contents](#12-package-contents)
13. [Build from source](#13-build-from-source)
14. [Stability and limits](#14-stability-and-limits)
15. [License and credits](#15-license-and-credits)

---

## 1. What is Miyoru Preview?

Normally you need a different program for every kind of file: an image viewer, a PDF reader, an office suite, a text editor, a video player. Miyoru Preview replaces that with **one small window**. You open a file, and the app looks at what it is and shows it with the right viewer automatically.

| You open… | Examples |
| :--- | :--- |
| **Photos** | PNG, JPG, WebP, GIF, BMP, SVG, TIFF and more |
| **Videos** | MP4, MKV, WebM, MOV, AVI, MPEG-TS |
| **Documents** | PDF, Word (`.doc`, `.docx`), PowerPoint (`.ppt`, `.pptx`), Excel (`.xlsx`), ODT, ODP, ODS, RTF |
| **Code and text** | Python, C, C++, JavaScript, TypeScript, Java, Rust, Go, HTML, JSON, YAML, SQL, Markdown, logs and dozens more |

Three features make it more than a simple viewer:

1. **Pin (always on top).** The window stays above every other application, even when you switch to another one. Keep a photo, a PDF, or a piece of code beside your work as a reference.
2. **Transparency.** Make the window see-through, from 25% to 100%, so it never blocks what is behind it.
3. **File gallery.** Swipe up from the bottom edge (or press `Alt+G`) and a shelf of your added files appears. Photos, videos, PDF, DOC, PPT, Python, C/C++ and more are one click apart, all inside the same window.

It also works with **touchscreens**: swipe with two fingers to change photos, pinch to zoom, and swipe up from the bottom to open the gallery. See [Touchscreen support](#5-touchscreen-support).

---

## 2. Why pin and transparency are useful

Imagine you are typing a report, and you need to read a PDF or a piece of code at the same time. The usual answer is split screen, but that squeezes both windows and breaks your focus. The other answer is `Alt+Tab` back and forth, which wastes time.

With Miyoru Preview:

1. Open the reference file (for example `report.pdf` or `xio_usb.py`).
2. Click **Pin**. The window now stays above all other windows.
3. Click **Transparency** and choose about **50%–70%**. The text of the application behind it stays readable.
4. Make the window small and place it in an empty corner or the middle of the screen.

Your eyes make one short glance at the reference and return to your task. No split screen, no `Alt+Tab` ping-pong, no copying the reference into another note. This is helpful when you write reports, do homework, or code with the documentation open.

---

## 3. Screenshots

### Welcome screen

When you start the app without a file, you can drop files onto the window or click **Open…**.

![Welcome screen with a drop area](docs/screenshots/welcome.png)

### Documents (PDF, Word, PowerPoint)

The top bar has close, minimize, reload, page list, file name with page number, zoom, gallery, **pin**, and **transparency**.

![PDF viewer with zoom, pin, and transparency toolbar](docs/screenshots/document-reader.png)

### Thumbnail sidebar

Every page has a thumbnail on the left. The current page is highlighted in red.

![Full PDF page with thumbnail sidebar](docs/screenshots/sidebar-thumbnails.png)

### Source code

A Python file opened directly in Miyoru Preview, not in a separate text editor. You can see line numbers, syntax colours for `class`, `def`, `self`, `if`, `try`, `except`, strings, numbers and comments, and the original code unchanged. The same viewer handles C, C++, Java, JavaScript, TypeScript, Rust, Go, HTML, JSON, YAML, SQL and many other formats.

![Python source code with syntax highlighting and line numbers](docs/screenshots/code-viewer.png)

### Pin, transparency, and window size

Click the transparency button in the header to open this panel.

- **Always on Top**: keep the window above all other applications.
- **Window Transparency**: slider from 25% to 100%, presets 30%, 50%, 75%, 100%, or `Ctrl+[` and `Ctrl+]`.
- **Window Size**: `-` and `+` buttons, **Mini**, **Medium**, **Large** presets, or drag the window corner.

![Always on Top, Window Transparency, and Window Size panel](docs/screenshots/floating-panel.png)

### File gallery

Swipe up from the bottom edge, or press `Alt+G`. The shelf shows the files you added. **Clear** empties the list, **+ Add Files** adds more, and `×` closes the shelf.

![File Gallery drawer with file cards](docs/screenshots/file-gallery.png)

---

## 4. Everyday examples

### Browse photos

1. Open `photo1.jpg`. It appears immediately.
2. The other images in the same folder are added automatically in natural order: `photo1`, `photo2`, `photo10`, not `photo1`, `photo10`, `photo2`.
3. Press the **Right Arrow**, or swipe sideways with two fingers, to go to the next photo. Neighbouring photos are prepared in advance, so there is no waiting.
4. Press `Ctrl+R` to rotate. JPEG files only change their EXIF orientation, so the picture is not recompressed. PNG files are rewritten with the same bit depth, palette, and colour profile.

### Read a PDF while you write

1. Open `refcard.pdf`. The page thumbnails appear on the left.
2. Click **Contents** to see the outline and jump to a heading.
3. Press `Ctrl+F`, type `apt`, press Enter. Every match is highlighted. `Ctrl+G` goes to the next match, `Ctrl+Shift+G` to the previous.
4. Press `Ctrl+Alt+G` to open **Go to Page**, then type a page number.
5. Click **Pin**, set transparency, and keep writing in your editor.

### Open Word and PowerPoint files

1. Open `report.docx`. Miyoru Preview converts it to a PDF in the background and then shows it. The built-in converter is tried first, and LibreOffice is only used as a fallback.
2. The converted file is cached under `~/.cache/`, so opening the same file again is instant.
3. Old `.doc` and `.ppt` files use LibreOffice if it is installed, and a built-in parser if it is not.
4. After conversion you can zoom, search, select text, and click links, just like a PDF.

### Read code

```bash
miyoru-preview main.py math_utils.c config.yaml
```

- Syntax highlighting for keywords, types, strings, numbers, comments, and function names.
- Line numbers on the left, `Ctrl+F` to search, `Ctrl+C` to copy.
- `Ctrl+=` and `Ctrl+-` change the text size from 0.4× to 5×.
- A `.ts` file can be TypeScript or an MPEG-TS video. The app reads the first 512 bytes to decide.

### Watch a video

1. Open `clip.mp4`. `Space` plays or pauses, the left and right arrows jump 5 seconds, `M` mutes.
2. Pin the window and set transparency to about 40% to float the video above your work.
3. Video playback needs the `libmpv2` package. Without it, every other file type still works.

### Switch files with the gallery

1. Open or add several files: a photo, a PDF, a `.py` file, a video.
2. Swipe up from the bottom edge, or press `Alt+G`.
3. Click a card, and that file appears in the same window. Your window size, position, and pin state do not change.

---

## 5. Touchscreen support

Touch works when your **Linux session is Wayland** and your **device delivers touch events**. If your hardware or system settings do not support touch, the same actions are available with mouse, touchpad, and keyboard.

| Gesture | Result |
| :--- | :--- |
| Two-finger swipe left or right | Previous or next photo; next or previous PDF page |
| Two-finger pinch | Zoom photos, PDF, code, and video |
| Swipe up from the bottom edge | Open the file gallery |
| One-finger drag | Scroll pages or code |
| Tap header buttons | Pin, transparency, gallery, zoom |
| Drag the opacity slider | Change transparency directly |

---

## 6. Install

> **This package installs side by side with the viewer already on your system.**
> It has a different command (`miyoru-preview`), a different desktop entry (**Miyoru Preview**), and different files. It does **not** remove, replace, or disable the existing viewer. You can test it safely and remove only this package afterwards.

```bash
wget 'https://github.com/Wxiszjw2/prievw/releases/download/v1.0/miyoru-preview_1.0-1+miyoru1_amd64.deb'
sudo apt install ./miyoru-preview_1.0-1+miyoru1_amd64.deb
```

`apt` installs the required dependencies automatically (framework and toolkit, `libcairo2`, `libicu76`, `libpng16-16t64`, `libxml2`, `libzip5`, and others).

Optional packages:

```bash
sudo apt install libmpv2                                  # video playback
sudo apt install libreoffice-writer libreoffice-impress   # fallback for old DOC/PPT and complex layouts
```

Check the installation:

```bash
miyoru-preview --version
miyoru-preview --help
dpkg -s miyoru-preview | grep -E '^(Package|Version|Status)'
```

Remove only this application:

```bash
sudo apt remove miyoru-preview
```

If you prefer `dpkg`:

```bash
sudo dpkg -i miyoru-preview_1.0-1+miyoru1_amd64.deb
sudo apt --fix-broken install   # only if a dependency is missing
```

---

## 7. Command-line usage

```bash
miyoru-preview [OPTIONS] [FILES...]
```

| Option | Function |
| :--- | :--- |
| `-h`, `--help`, `-?` | Show help |
| `-v`, `--version` | Show the application version |
| `--floating` | Open directly in always-on-top mode |

```bash
miyoru-preview photo1.jpg photo2.jpg photo3.jpg
miyoru-preview --floating report.pdf
miyoru-preview main.py
miyoru-preview clip.mp4
```

Local paths and `file://` links are accepted. If the app is already running, new files are sent to the existing window instead of opening a second copy.

---

## 8. Keyboard shortcuts

### File and window

| Action | Shortcut |
| :--- | :--- |
| Open file | `Ctrl+O` |
| Copy image or selected text | `Ctrl+C` |
| Select all text | `Ctrl+A` |
| Pin / unpin | `Ctrl+Shift+T` |
| Less / more transparent | `Ctrl+[` / `Ctrl+]` |
| Open / close gallery | `Alt+G` |
| Full screen | `F` or `F11` (`Esc` closes the gallery or leaves full screen) |
| Shortcuts list | `Ctrl+?` |
| Close window | `Ctrl+W` |
| Quit | `Ctrl+Q` |

### By file type

| Type | Action | Shortcut or gesture |
| :--- | :--- | :--- |
| All | Zoom in / out | `Ctrl+=` / `Ctrl+-`, `Ctrl` + wheel, pinch |
| Photos and PDF | Fit / actual size | `Ctrl+0` / `Ctrl+9` |
| Photos | Previous / next | `←` `→`, `Page Up` `Page Down`, `Shift+Space` `Space`, two-finger swipe |
| Photos | First / last | `Home` / `End` |
| Photos | Rotate left / right | `Ctrl+L` / `Ctrl+R` |
| Photos | Move to trash | `Delete` |
| PDF | Previous / next page | `←` `→`; `Home` `End` for first and last |
| PDF | Scroll one screen | `Page Up` `Page Down`, `Space` |
| PDF | Find / next / previous | `Ctrl+F` / `Ctrl+G` / `Ctrl+Shift+G` |
| PDF | Go to page | `Ctrl+Alt+G` |
| Code | Scroll / search | `Page Up` `Page Down` `Space`, `Ctrl+F` |
| Video | Play / pause | `Space` |
| Video | Seek -5 s / +5 s | `←` / `→` |
| Video | Mute / reset zoom | `M` / `Ctrl+0` or double-tap |

---

## 9. Supported formats

| Category | Formats | Engine |
| :--- | :--- | :--- |
| **Photos** | PNG, JPEG, WebP, GIF, BMP, SVG, TIFF and more; lossless rotation for JPEG and PNG | `ImagePage` |
| **Documents** | PDF, DOC, DOCX, PPT, PPTX, XLSX, ODT, ODP, ODS, RTF | `PdfPage` + `DocConverter` |
| **Code and text** | C, H, CPP, CC, CXX, HPP, CS, PY, PYW, PYI, JS, JSX, TS, TSX, QML, JAVA, KT, RS, GO, PHP, RB, SWIFT, DART, LUA, SH, BASH, ZSH, SQL, CSS, SCSS, HTML, XML, JSON, YAML, TOML, INI, MD, CMakeLists.txt, Makefile, DIFF, PATCH, LOG, CSV, TXT | `CodePage` + `SyntaxHighlighter` |
| **Video** | MP4, MKV, WebM, MOV, AVI, MPEG-TS and other formats supported by libmpv | `VideoPage` |

Unknown binary files are not an error: the app shows a card with the icon, name, type, and size.

---

## 10. Full feature reference

### Photos

| Feature | Function |
| :--- | :--- |
| Automatic folder ordering | Opening one image indexes the other images in the folder in the background, in natural name order. Hidden files are skipped. |
| Multiple images | Opening several images together creates one sequence in the order you gave. |
| Live folder sync | The folder is watched. Added, removed, or overwritten files show up automatically after a short 100 ms pause, and thumbnails update too. |
| Decode and preload | Images are decoded off the main thread and swapped in a single frame. Neighbouring images are prepared ahead of time. |
| Lossless rotation | `Ctrl+L` / `Ctrl+R`. JPEG: only the EXIF orientation changes. PNG: rewritten with bit depth, palette, colour profile, and text chunks preserved. Written safely with `tmp` + `fsync` + `rename`. |
| Zoom and gestures | Wheel zoom at the pointer, two-finger pinch, two-finger swipe between images, panning. |
| Copy and trash | `Ctrl+C` copies the image. `Delete` moves it to the trash. |

### PDF and documents

| Feature | Function |
| :--- | :--- |
| Modern formats | `.docx`, `.pptx`, `.xlsx`, `.odt`, `.odp`, `.ods`, `.rtf` are converted by the built-in C++ converter (`libzip`, `libxml2`, `cairo-pdf`, `fontconfig`) with no external process. LibreOffice headless is the fallback. |
| Legacy formats | `.doc` and `.ppt` use LibreOffice headless in a temporary profile with a 20-second timeout, then fall back to the built-in OLE2/MS-CFB parser. |
| Document cache | Results are cached under `~/.cache/` as `<hash>.pdf`. The cache key is the canonical path, size, modification time, and converter version, so a changed file is converted again. |
| Tiled rendering | Pages render in the background in `512 × 512` pixel tiles with a `128 MiB` least-recently-used budget. Visible tiles first, then a half-screen band above and below. While zooming, old tiles are scaled until sharp ones arrive. |
| Encrypted PDFs | Password prompt inside the window. |
| Sidebar | **Thumbnails** and **Contents** (outline). Width 140–400 px, default 190 px. |
| Search and jump | `Ctrl+F`, `Ctrl+G`, `Ctrl+Shift+G`, and `Ctrl+Alt+G` for Go to Page. |
| Text and links | Select and copy text, click links in the document. |

### Code and text

| Feature | Function |
| :--- | :--- |
| Syntax highlighting | Comments, strings, numbers, keywords, types, constants, and function calls for programming, markup, configuration, diff, and log formats. |
| `.ts` detection | MPEG-TS or TypeScript is decided from the first 512 bytes (`0x47` sync bytes at offsets 0 and 188, or NUL bytes). |
| Text zoom | 0.4× to 5× with `Ctrl+=` / `Ctrl+-`, `Ctrl` + wheel, or pinch. |
| Line numbers and selection | Line numbers, drag selection, copy, select all. |
| Memory limits | A cache of 400 laid-out lines and a 4,000-character limit per line keep large files responsive. |

### Video

| Feature | Function |
| :--- | :--- |
| Optional libmpv | `libmpv.so.2` is loaded when needed. Without it, other file types still work. |
| Wayland rendering | Frames are drawn on a separate subsurface with its own OpenGL thread, with an automatic software fallback. |
| On-screen controls | Play/pause, seek -5 s / +5 s, volume and mute, playback speed, controls that hide in full screen. |
| Zoom | 1× to 6× zoom with panning; `Ctrl+0` or double-tap resets. |

### Pin, transparency, and window size

| Feature | Function |
| :--- | :--- |
| Pin | `Ctrl+Shift+T` or the pin button keeps the window above other applications. |
| Transparency | Slider 25%–100% or presets 30%, 50%, 75%, 100%. `Ctrl+[` and `Ctrl+]` step it. |
| Size | **Mini 360×280**, **Medium 640×480**, **Large 960×700**; drag the corner down to 240×180 px. |
| Compact header | Header buttons collapse when the window is narrower than 360 px. |
| Saved settings | Pin state, opacity, sidebar width, and history are stored in `preview.conf` in your user configuration folder. |

### Gallery, sidebar, and welcome screen

| Feature | Function |
| :--- | :--- |
| Gallery | `Alt+G` or swipe up from the bottom. Up to **60 mixed files**. Click a card to switch, **+ Add Files** to add, **Clear** to empty. The list is saved. |
| Drag handle | When you release the handle, the drawer opens if it was pulled past 72% and closes if it is below 22%. |
| Sidebar | Photo thumbnails, PDF pages, or outline, with Images, Documents, Code, and Videos filters. |
| Welcome screen | Drop area, the 5 most recent files (from up to 20 saved), and a file chooser with category filters. |
| Single instance | A second launch sends its files to the running window and exits cleanly. |

---

## 11. Smooth scrolling (technical)

<details>
<summary>How mouse, touchpad, and touchscreen scrolling work</summary>

All input devices end up in one path, `ui::ScrollEvent`. It carries `deltaX` / `deltaY` (logical pixels), `value120X` / `value120Y` (mouse wheel clicks in 1/120 units), `precise` (true for touchpad and continuous axes), `stop` (gesture ended), `modifiers`, and `time` from the compositor clock. Because there is one path, behaviour is the same in every viewer.

| Input | How it is handled |
| :--- | :--- |
| **Mouse wheel** | One click is 120 units (`value120Y`), converted to pixel steps (`wheelPixelsPer120`). A wheel does not trigger kinetic scrolling, so it stops exactly when the wheel stops. `Shift` + wheel scrolls horizontally. |
| **Touchpad** | Two fingers give `precise = true`, and the content follows the fingers one to one. Samples are resampled and lightly predicted to hide latency. When the fingers lift, the compositor sends `stop` and kinetic scrolling takes over. |
| **Kinetic flick** | Velocity is fitted over the last samples, limited to 40–6000 px/s, and damped gradually. A fast flick glides and settles; a slow drag stops immediately. |
| **Touchscreen** | One finger scrolls through a precise `ScrollEvent` (speed adjustable 0.25–2.0). Two fingers produce pinch gestures. A long press only arms when the finger does not move, so it never conflicts with scrolling. |

Per-viewer behaviour:

- **PDF and Office:** normal scroll is smooth with kinetic motion. `Ctrl` + scroll zooms at the pointer: `1.25^(-value120/120)` per wheel click, or `1.006^(-deltaY)` on a touchpad. A running zoom animation is stopped first so the anchor does not pull the view back.
- **Code and text:** same as PDF. `Ctrl` + scroll zooms from 0.4× to 5×, and pinch zooms too.
- **Photos:** a precise horizontal swipe accumulates to a threshold and then changes the image. When zoomed in, the image pans instead.
- **Video:** normal scroll goes to the parent, `Ctrl` + scroll zooms, pinch pans and zooms.
- **Gallery handle:** at the bottom edge, an upward precise scroll drags the drawer, and `stop` decides open or closed.

Stability: no busy polling. Kinetic scrolling uses an animation tied to the frame clock, velocity is bounded, `stop` always ends a gesture, and nothing grows while idle.

</details>

---

## 12. Package contents

| Item | Details |
| :--- | :--- |
| Application version | **Miyoru Preview 1.0** |
| Package version | `1.0-1+miyoru1` |
| Architecture | `amd64` |
| Binary | `/usr/bin/miyoru-preview`, md5 `c85ec392239eccd707bc241a17a0f2ea` |
| Desktop entry | **Miyoru Preview** in `/usr/share/applications/miyoru-preview.desktop` |
| Icon | `/usr/share/icons/hicolor/scalable/apps/miyoru-preview.svg` |
| Documentation | `README.md`, `CHANGELOG.md`, `copyright`, `changelog.Debian.gz` in `/usr/share/doc/miyoru-preview/` |

The binary is taken from the application already installed and tested on the system. The only change is the text printed by `--version`, so it reports `miyoru-preview`; the application logic is unchanged. The latest development source is included in `src/preview/` for building and testing.

Verify the package:

```bash
miyoru-preview --version
md5sum /usr/bin/miyoru-preview
dpkg-deb --info miyoru-preview_1.0-1+miyoru1_amd64.deb
dpkg-deb --contents miyoru-preview_1.0-1+miyoru1_amd64.deb
```

---

## 13. Build from source

Requirements:

- C++20 compiler, CMake 3.16 or newer, Ninja or Make
- Toolkit, Files, and Pdf modules with CMake configs and runtime libraries
- pkg-config headers: `libpng`, `libzip`, `libxml-2.0`, `cairo`, `cairo-pdf`, `cairo-ft`, `fontconfig`, `mpv >= 2.0`, `icu-uc`, `icu-i18n`
- `gettext` (`msgfmt`)

```bash
cmake -S src/preview -B build/preview -DCMAKE_BUILD_TYPE=Release
cmake --build build/preview -j"$(nproc)"
dbus-run-session -- ctest --test-dir build/preview --output-on-failure -j1
```

The full packaging guide is in [`docs/BUILD.md`](docs/BUILD.md).

```text
src/preview/
├── CMakeLists.txt
├── *.desktop
├── data/miyoru-preview.svg
├── icons/                 # embedded SVG icons
├── po/                    # gettext catalogs
├── src/
│   ├── application.*      # single-instance D-Bus routing and window lifecycle
│   ├── docconverter.*     # native + LibreOffice conversion to PDF, with cache
│   ├── imagesequence.*    # natural image ordering and folder watcher
│   ├── main.cpp           # command line, signals, TurnSaver
│   ├── pdfdocument.* / pdfworker.*  # async PDF and tile rendering
│   ├── previewsettings.*  # preferences and history
│   ├── rotation.*         # lossless EXIF JPEG and PNG rotation
│   ├── syntax.*           # multi-language tokenizer
│   ├── turnsaver.*        # orderly shutdown during rotation
│   └── views/             # photo, PDF, code, video, sidebar, gallery, panel
└── tests/                 # core, PDF, rotation, UI, feature tests
```

---

## 14. Stability and limits

- **Wayland only.** It needs `wl_compositor`, `xdg_wm_base`, `wp_viewporter`, and `wp_fractional_scale_manager_v1`. Pure X11 sessions are not supported. On GNOME, KDE Plasma, Sway, Hyprland, and other Wayland desktops, compositor-specific extras are optional.
- **No freezes or loops by design.** No `while(true)` without a pause, polling uses second-level intervals, timers are single-shot, callbacks are copied before lists change, and D-Bus waits are bounded.
- **Bounded memory.** Nothing grows while idle. PDF tiles use a 128 MiB least-recently-used cache, and the code layout cache is limited to 400 lines.
- **Safe writes.** Settings and rotated images are written atomically (`tmp` + `fsync` + `rename`). Symbolic links are not followed and permissions are kept.
- **Honest limits.** No software can promise zero bugs forever. The app uses standard mechanisms (D-Bus, the filesystem, system libraries) with no setuid and no backdoor.
- Touch support depends on your device, the Wayland session, and system touch settings.

---

## 15. License and credits

- **License:** BSD-3-Clause, see [`LICENSE`](LICENSE).
- Development and refinement: Wxiszjw2.
- Repository: <https://github.com/Wxiszjw2/prievw>

---

> **In short:** Miyoru Preview 1.0 is one application for photos, videos, PDF, Word, PowerPoint, and code. Pin it to keep it on top, adjust transparency so it never gets in the way, and swipe up from the bottom to switch files.
