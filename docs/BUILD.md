# Membangun dan Membungkus Miyoru Preview 1.0

Dua jalur yang didukung:

1. **Membungkus `.deb` rilis** dari biner yang sudah stabil dan terpasang — inilah yang dipakai di `dist/`.
2. **Menyusun dari source** bila ingin menguji perubahan terbaru.

---

## 1. Prasyarat

```bash
sudo apt install build-essential cmake ninja-build pkg-config gettext
sudo apt install libpng-dev libzip-dev libxml2-dev libcairo2-dev libfontconfig1-dev libicu-dev
```

Toolkit, modul Files, dan modul Pdf yang diperlukan harus sudah tersedia (header CMake dan pustaka runtime).

---

## 2. Membungkus `.deb` dari biner stabil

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

Verifikasi:

```bash
miyoru-preview --version
md5sum /usr/bin/miyoru-preview debbuild/usr/bin/miyoru-preview
dpkg-deb --info dist/miyoru-preview_1.0-1+miyoru1_amd64.deb
dpkg-deb --contents dist/miyoru-preview_1.0-1+miyoru1_amd64.deb
dpkg-shlibdeps -O debbuild/usr/bin/miyoru-preview
```

---

## 3. Menyusun dari source

Source lengkap ada di `src/preview/`. Biner hasil jalur ini belum terpasang di sistem rilis, jadi gunakan hanya untuk pengujian.

```bash
cmake -S src/preview -B build/preview -DCMAKE_BUILD_TYPE=Release
cmake --build build/preview -j"$(nproc)"
dbus-run-session -- ctest --test-dir build/preview --output-on-failure -j1
```

---

## 4. Instalasi

```bash
sudo apt install ./dist/miyoru-preview_1.0-1+miyoru1_amd64.deb
```

Bila paket penampil lama sedang di-`hold`, cari namanya dengan `dpkg -l | grep -i preview`, lalu:

```bash
sudo apt-mark unhold <nama-paket-lama>
sudo apt install ./dist/miyoru-preview_1.0-1+miyoru1_amd64.deb
sudo apt-mark hold miyoru-preview   # opsional
```

---

## 5. Aturan stabilitas

- Tidak ada `while(true)` tanpa jeda; polling minimal interval detik.
- Timer `singleShot`; callback disalin ke stack sebelum struktur diubah.
- Tidak menunggu D-Bus tanpa batas waktu.
- Konfigurasi dan rotasi ditulis atomik (`tmp` + `fsync` + `rename`).
- Cache PDF dibatasi LRU 128 MiB; cache baris kode 400 baris.
- Tidak mengklaim bebas bug absolut; tanpa setuid/backdoor.
