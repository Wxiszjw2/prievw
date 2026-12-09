# Building and Packaging Miyoru Preview 1.0

Two supported paths:

1. **Package the `.deb` from the stable installed binary** — this is what ships in `dist/`.
2. **Build from source** when testing your own changes.

---

## 1. Requirements

```bash
sudo apt install build-essential cmake ninja-build pkg-config gettext
sudo apt install libpng-dev libzip-dev libxml2-dev libcairo2-dev libfontconfig1-dev libicu-dev
```

The required Toolkit, Files, and Pdf modules must be available (CMake configs and runtime libraries).

---

## 2. Package the `.deb` from the stable binary

```bash
cd /home/xio/prievw
rm -rf debbuild
mkdir -p debbuild/DEBIAN \
         debbuild/usr/bin \
         debbuild/usr/share/applications \
         debbuild/usr/share/icons/hicolor/scalable/apps \
         debbuild/usr/share/doc/miyoru-preview

cp /usr/bin/miyoru-preview debbuild/usr/bin/miyoru-preview
cp src/preview/*.desktop debbuild/usr/share/applications/miyoru-preview.desktop
cp src/preview/data/miyoru-preview.svg debbuild/usr/share/icons/hicolor/scalable/apps/miyoru-preview.svg

cp README.md debbuild/usr/share/doc/miyoru-preview/README.md
cp CHANGELOG.md debbuild/usr/share/doc/miyoru-preview/CHANGELOG.md
cp src/preview/LICENSE debbuild/usr/share/doc/miyoru-preview/copyright
cp packaging/debian/changelog debbuild/usr/share/doc/miyoru-preview/changelog.Debian
gzip -9 debbuild/usr/share/doc/miyoru-preview/changelog.Debian

cp packaging/debian/control debbuild/DEBIAN/control

dpkg-deb --root-owner-group --build debbuild dist/miyoru-preview_1.0-1+miyoru1_amd64.deb
```

Verify:

```bash
miyoru-preview --version
md5sum /usr/bin/miyoru-preview debbuild/usr/bin/miyoru-preview
dpkg-deb --info dist/miyoru-preview_1.0-1+miyoru1_amd64.deb
dpkg-deb --contents dist/miyoru-preview_1.0-1+miyoru1_amd64.deb
dpkg-shlibdeps -O debbuild/usr/bin/miyoru-preview
```

---

## 3. Build from source

The complete source is in `src/preview/`. Binaries from this path are not installed in the stable release; use it for testing only.

```bash
cmake -S src/preview -B build/preview -DCMAKE_BUILD_TYPE=Release
cmake --build build/preview -j"$(nproc)"
dbus-run-session -- ctest --test-dir build/preview --output-on-failure -j1
```

---

## 4. Installation

```bash
sudo apt install ./dist/miyoru-preview_1.0-1+miyoru1_amd64.deb
```

The package installs side by side with the viewer already present. It does not replace or remove anything. To remove only this application after testing:

```bash
sudo apt remove miyoru-preview
```

---

## 5. Stability rules

- No `while(true)` without a pause; polling has second-level intervals.
- `singleShot` timers; callbacks are copied to the stack before arrays are changed.
- No unbounded D-Bus waits.
- Configuration and rotation are written atomically (`tmp` + `fsync` + `rename`).
- PDF tile cache is limited to 128 MiB LRU; code layout cache to 400 lines.
- No absolute "zero bugs forever" claim; no setuid or backdoor.
