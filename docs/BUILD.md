# Cara Membangun dan Membungkus Miyoru Preview

Dokumen ini menjelaskan dua jalur:

1. **Membungkus `.deb` rilis** dari biner yang sudah stabil di Miyoru OS (inilah yang dipakai di `dist/`).
2. **Menyusun ulang dari source** bila Anda ingin menguji perubahan terbaru.

---

## 1. Prasyarat

```bash
sudo apt install build-essential cmake ninja-build pkg-config gettext
sudo apt install libpng-dev libzip-dev libxml2-dev libcairo2-dev libfontconfig1-dev libicu-dev
```

Toolkit, modul Files, dan modul Pdf bawaan Miyoru OS harus sudah terpasang (header CMake dan pustaka runtime tersedia).

---

## 2. Membungkus `.deb` dari biner stabil

Ini jalur yang dipakai untuk release `1.0-1+miyoru1`. Biner diambil dari aplikasi yang sedang berjalan di sistem, sehingga hasilnya dijamin identik dengan yang sudah teruji.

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
cp src/preview/LICENSE debbuild/usr/share/doc/miyoru-preview/copyright
cp packaging/debian/changelog debbuild/usr/share/doc/miyoru-preview/changelog.Debian
gzip -9 debbuild/usr/share/doc/miyoru-preview/changelog.Debian

cp packaging/debian/control debbuild/DEBIAN/control

dpkg-deb --root-owner-group --build debbuild dist/miyoru-preview_1.0-1+miyoru1_amd64.deb
```

Verifikasi:

```bash
md5sum /usr/bin/miyoru-preview debbuild/usr/bin/miyoru-preview
dpkg-deb --info dist/miyoru-preview_1.0-1+miyoru1_amd64.deb
dpkg-deb --contents dist/miyoru-preview_1.0-1+miyoru1_amd64.deb
dpkg --dry-run -i dist/miyoru-preview_1.0-1+miyoru1_amd64.deb
```

Kalkulasi `Depends` memakai `dpkg-shlibdeps`:

```bash
dpkg-shlibdeps -O debbuild/usr/bin/miyoru-preview
```

---

## 3. Menyusun dari source (jalur pengembangan)

Source lengkap ada di `src/preview/`. Ini adalah salinan hasil pengembangan Miyoru OS terbaru. **Biner hasil jalur ini belum terpasang di sistem rilis**, jadi gunakan hanya untuk pengujian.

```bash
cmake -S src/preview -B build/preview -DCMAKE_BUILD_TYPE=Release
cmake --build build/preview -j"$(nproc)"
dbus-run-session -- ctest --test-dir build/preview --output-on-failure -j1
```

Bila kompositor Wayland dan session bus tersedia, tes UI juga bisa dijalankan lewat `ctest` seperti di atas.

---

## 4. Instalasi di Miyoru OS

```bash
sudo apt install ./dist/miyoru-preview_1.0-1+miyoru1_amd64.deb
```

Di Miyoru OS paket penampil lama biasanya di-`hold`. Cari namanya dengan `dpkg -l | grep -i preview`, lalu:

```bash
sudo apt-mark unhold <nama-paket-lama>
sudo apt install ./dist/miyoru-preview_1.0-1+miyoru1_amd64.deb
sudo apt-mark hold miyoru-preview   # opsional, kembalikan status hold
```

---

## 5. Aturan stabilitas yang dipakai

- Tidak ada `while(true)` tanpa jeda; polling minimal interval detik.
- Timer `singleShot`, callback disalin ke stack sebelum struktur diubah.
- Tidak menunggu D-Bus tanpa batas waktu.
- Penulisan konfigurasi/rotasi atomik (`tmp` + `fsync` + `rename`).
- Cache PDF dibatasi LRU 128 MiB; cache baris kode 400 baris.
- Tidak mengklaim "nol bug selamanya"; paket memakai mekanisme standar tanpa setuid/backdoor.
