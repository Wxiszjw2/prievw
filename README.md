# Miyoru Preview 1.0

**Versi aplikasi:** `1.0` · **Paket rilis:** `miyoru-preview 1.0-1+miyoru1` · **Perintah:** `miyoru-preview` · **Lisensi:** BSD-3-Clause

Unduh `.deb`: **[GitHub Releases — v1.0](https://github.com/Wxiszjw2/prievw/releases/latest)** · [unduh langsung](https://github.com/Wxiszjw2/prievw/releases/download/v1.0/miyoru-preview_1.0-1%2Bmiyoru1_amd64.deb) · [file di repo](dist/miyoru-preview_1.0-1%2Bmiyoru1_amd64.deb)

---

## 1. Miyoru Preview itu apa?

Miyoru Preview adalah **penampil serbaguna dalam satu jendela**. Anda tidak perlu membuka aplikasi berbeda untuk tiap jenis file. Buka saja filenya — aplikasi ini mengenali isinya dan langsung memilih tampilan yang tepat:

- **foto** — PNG, JPG, WebP, GIF, BMP, SVG, TIFF, dan lain-lain,
- **video** — MP4, MKV, WebM, MOV, AVI, MPEG-TS,
- **dokumen** — PDF, Word (`.doc` / `.docx`), PowerPoint (`.ppt` / `.pptx`), Excel (`.xlsx`), ODT, ODP, ODS, RTF,
- **kode dan teks** — Python, C/C++, JavaScript, TypeScript, Java, Rust, Go, HTML, JSON, YAML, SQL, Markdown, log, dan puluhan format lain.

Selain membuka file, ada tiga kemampuan yang paling sering dipakai:

1. **Pin — jendela selalu di atas.** Klik ikon pin di kanan atas. Jendela tetap terlihat meskipun Anda pindah ke aplikasi lain. Cocok untuk menyimpan foto, PDF, atau potongan kode sebagai referensi.
2. **Transparansi — atur tingkat kejernihan.** Klik ikon transparansi, lalu geser slider 25%–100%, atau pilih preset 30%, 50%, 75%, 100%. Jendela bisa dibuat setengah transparan supaya tidak menutupi pekerjaan di belakangnya.
3. **Laci galeri dari bawah.** Geser dari tepi bawah ke atas (atau tekan `Alt+G`). Akan muncul rak berisi kumpulan file yang pernah dibuka: foto, video, PDF, DOC, PPT, dan kode bisa ditukar langsung dengan satu klik.

Aplikasi ini juga mendukung **layar sentuh**: geser dua jari untuk pindah foto, pinch untuk zoom, dan geser dari bawah untuk membuka galeri.

---

## 2. Contoh penggunaan sehari-hari

### Contoh 1 — Membuka foto lalu lanjut ke foto berikutnya

1. Buka `foto1.jpg`. Foto langsung tampil penuh.
2. Otomatis, foto lain di folder yang sama diurutkan dengan cara alami: `foto1.jpg`, `foto2.jpg`, `foto10.jpg` — bukan `foto1`, `foto10`, `foto2`.
3. Tekan **panah kanan** atau **geser dua jari ke samping** untuk pindah foto. Foto berikutnya sudah disiapkan lebih awal, jadi tidak ada jeda.
4. Tekan `Ctrl+R` untuk memutar 90°. JPEG hanya diperbarui metadata orientasi EXIF-nya, PNG ditulis ulang dengan kualitas, warna, dan palette tetap sama.
5. Klik **pin**, lalu atur transparansi ke 50% supaya foto tetap terlihat di atas jendela lain.

### Contoh 2 — Membaca PDF sambil menulis

1. Buka `refcard.pdf`. Di kiri ada sidebar thumbnail halaman.
2. Klik **Contents** untuk melihat daftar isi bertingkat, lalu klik judul untuk loncat ke bagian itu.
3. Tekan `Ctrl+F`, ketik `apt`, tekan Enter — semua kemunculan kata ditandai. `Ctrl+G` untuk berikutnya, `Ctrl+Shift+G` untuk sebelumnya.
4. `Ctrl+Alt+G` membuka kotak **Go to Page**; ketik `2` untuk langsung ke halaman 2.
5. Geser dari bawah ke atas untuk membuka galeri, lalu klik kartu dokumen lain tanpa menutup jendela.

### Contoh 3 — Membuka Word atau PowerPoint tanpa ribet

1. Buka `laporan.docx`. Converter C++ internal (`libzip` + `libxml2` + Cairo) dicoba lebih dulu tanpa proses luar. Kalau konversinya gagal atau layout-nya kompleks, LibreOffice headless dipakai sebagai fallback.
2. Hasilnya disimpan di cache dokumen dengan nama `<hash>.pdf`. Buka file yang sama lagi → langsung tampil dari cache.
3. Untuk `.doc` dan `.ppt` lama, aplikasi menjalankan LibreOffice (`soffice` atau `libreoffice --headless --norestore --nolockcheck`) di dalam profil sementara terisolasi dengan batas waktu 20 detik. Kalau LibreOffice tidak tersedia, parser OLE2/MS-CFB internal yang dipakai.
4. Setelah menjadi PDF, semua fitur PDF bisa dipakai: zoom petak, pencarian, salin teks, sidebar, dan tautan yang bisa diklik.

### Contoh 4 — Membaca kode Python / C dengan nyaman

```bash
miyoru-preview main.py math_utils.c config.yaml
```

- Kode tampil dengan pewarnaan sintaks: keyword, tipe, string, angka, komentar, dan nama fungsi.
- Nomor baris ada di kiri. `Page Down` / `Space` untuk menggulir, `Ctrl+F` untuk mencari.
- `Ctrl+=` / `Ctrl+-` mengatur zoom teks 0,4×–5×. `Ctrl+C` menyalin teks yang diblokir.
- File `.ts` diperiksa 512 byte pertamanya: kalau ada byte sinkron MPEG (`0x47` di offset 0 dan 188) atau byte NUL, dibuka sebagai video MPEG-TS; kalau tidak, sebagai TypeScript.

### Contoh 5 — Menonton video

1. Buka `clip.mp4`. Pemutar memakai `libmpv.so.2` yang dimuat saat runtime. Jika pustaka itu tidak ada, aplikasi tetap bisa dipakai untuk file lain.
2. `Space` untuk play/pause, panah kiri/kanan untuk mundur/maju 5 detik, `M` untuk mute.
3. HUD video berisi play, seek, volume, kecepatan playback, dan zoom 1×–6×.
4. Klik pin + transparansi 40% → video mengambang di atas jendela kerja.

### Contoh 6 — Berpindah file lewat laci galeri

1. Buka beberapa file — foto, PDF, `.py`, video — semuanya masuk ke galeri.
2. Geser dari tepi bawah ke atas atau tekan `Alt+G`. Laci muncul dengan animasi 220 ms.
3. Klik salah satu kartu → file itu tampil di jendela yang sama, ukuran jendela tetap stabil.
4. **+ Add Files** menambah file, **Clear** mengosongkan daftar, `×` menutup laci. Isi galeri tersimpan di `preview.conf` di direktori konfigurasi pengguna.

---

## 3. Tampilan aplikasi

Screenshot berikut dipakai untuk dokumentasi, laporan bug, atau pengenalan aplikasi.

### 3.1 Penampil dokumen / PDF

Toolbar atas: tutup, minimize, reload, daftar halaman, judul file + nomor halaman, zoom, galeri, **pin**, dan **transparansi**.

![Penampil PDF dengan toolbar zoom, pin, dan transparansi](docs/screenshots/document-reader.png)

### 3.2 Layar awal

Dibuka tanpa file: area **Drop Images, Code, PDF, DOC, PPT, or Video Here** dan tombol **Open…**. File juga bisa langsung di-drop ke jendela.

![Layar awal dengan area drag-and-drop](docs/screenshots/welcome.png)

### 3.3 Halaman penuh dengan sidebar thumbnail

Panel kiri menampilkan thumbnail tiap halaman; halaman aktif ditandai merah. Pdf ditampilkan lebar penuh dengan toolbar di atas.

![PDF halaman penuh dengan sidebar thumbnail](docs/screenshots/sidebar-thumbnails.png)

### 3.4 Laci galeri yang muncul dari bawah

Geser dari bawah ke atas → **File Gallery** berisi kartu file campuran. Ada tombol **Clear**, **+ Add Files**, dan `×`.

![Laci File Gallery berisi kumpulan file campuran](docs/screenshots/file-gallery.png)

### 3.5 Bukti aplikasi ini menampilkan file pemrograman

Screenshot ini menunjukkan file **`xio_usb.py`** (Python) benar-benar dibuka di Miyoru Preview — bukan di editor teks lain. Terlihat jelas:

- nomor baris di sisi kiri (20–50),
- **pewarnaan sintaks** untuk `class`, `def`, `self`, `if`, `try`, `except`, string, angka, dan komentar,
- isi kode asli tetap terbaca utuh, termasuk `serial.Serial(...)`, `time.sleep(...)`, dan blok `try/except`.

Dengan mesin yang sama, file **C/C++** (`.c`, `.cpp`, `.h`, `.hpp`), Java, JavaScript/TypeScript, Rust, Go, HTML, JSON, YAML, SQL, dan puluhan format lain tampil dengan cara yang sama. Jadi ini bukan sekadar penampil foto/PDF — aplikasi ini memang bisa dipakai untuk membaca kode pemrograman.

![Bukti Miyoru Preview membuka file Python xio_usb.py dengan pewarnaan sintaks dan nomor baris](docs/screenshots/code-viewer.png)

### 3.6 Panel Always on Top, transparansi, dan ukuran jendela

Klik ikon transparansi di header untuk membuka panel ini:

- **Always on Top** — sakelar untuk mengunci jendela tetap di atas aplikasi lain.
- **Window Transparency** — slider 25%–100%, preset 30% / 50% / 75% / 100%, serta pintasan `Ctrl+[` / `Ctrl+]`.
- **Window Size** — tombol `−` / `+` bertahap, preset **Mini / Medium / Large**, atau drag sudut jendela.

![Panel Always on Top, Window Transparency, dan Window Size](docs/screenshots/floating-panel.png)

---

## 4. Fitur lengkap

### 4.1 Foto

| Fitur | Fungsi |
| :--- | :--- |
| Urutan folder otomatis | Saat satu foto dibuka, foto lain di folder yang sama diindeks di thread latar dengan pengurutan nama natural; file tersembunyi dilewat. |
| Beberapa foto sekaligus | Semua gambar yang dibuka bersama menjadi satu urutan kustom sesuai urutan argumen. |
| Sinkron disk | Folder dipantau; file baru, dihapus, atau ditimpa muncul otomatis setelah pengelompokan 100 ms — thumbnail ikut diperbarui. |
| Decode & preload | Header dibaca dan frame di-decode di luar thread tampilan; gambar ditukar dalam satu frame. Foto tetangga sudah disiapkan. |
| Rotasi tanpa rugi | `Ctrl+L` / `Ctrl+R`. JPEG: orientasi EXIF diperbarui, piksel tidak dikompresi ulang. PNG: ditulis ulang dengan bit-depth, palette, profil warna, dan text chunk utuh. Penulisan atomik (`tmp` + `fsync` + `rename`). |
| Zoom & gestur | Wheel dengan pointer sebagai pusat, pinch dua jari, geser dua jari horizontal untuk pindah foto, pan. |
| Navigasi | `←`/`→`, `Page Up`/`Page Down`, `Shift+Space`/`Space`, `Home`/`End`. |
| Salin / buang | `Ctrl+C` menyalin gambar; `Delete` memindahkan ke trash. |

### 4.2 PDF dan dokumen

| Fitur | Fungsi |
| :--- | :--- |
| Konversi format modern | `.docx`, `.pptx`, `.xlsx`, `.odt`, `.odp`, `.ods`, `.rtf`: converter C++ internal (`libzip`, `libxml2`, `cairo-pdf`, `fontconfig`) dipakai lebih dulu tanpa proses luar; LibreOffice headless menjadi fallback bila diperlukan. |
| Konversi format lama | `.doc` / `.ppt`: LibreOffice headless (`--headless --norestore --nolockcheck`) di profil temp, timeout 20 detik; fallback parser OLE2/MS-CFB internal. |
| Cache dokumen | Hasil disimpan di subfolder dokumen di `~/.cache/` sebagai `<hash>.pdf`. Kunci: path kanonik, ukuran, mtime, versi converter — file berubah → konversi ulang. |
| Render petak | Halaman dirender asynchronous dalam petak `512 × 512` device pixel dengan anggaran LRU `128 MiB`. Petak terlihat didahulukan, lalu sabuk prefetch setengah layar. Saat zoom, petak lama diskalakan sampai petak tajam tiba. |
| PDF terenkripsi | Dialog kata sandi muncul inline. |
| Sidebar dua mode | **Thumbnails** dan **Contents** (outline bertingkat). Lebar 140–400 px, default 190 px. |
| Navigasi | `←`/`→` halaman, `Home`/`End` pertama/terakhir, `Page Up`/`Down` atau `Space` scroll layar. |
| Cari & loncat | `Ctrl+F` cari, `Ctrl+G` berikutnya, `Ctrl+Shift+G` sebelumnya, `Ctrl+Alt+G` ke halaman tertentu. |
| Teks & tautan | Pilih dan salin teks (`Ctrl+C`, `Ctrl+A`), klik tautan di dokumen. |

### 4.3 Kode dan teks

| Fitur | Fungsi |
| :--- | :--- |
| Pewarnaan sintaks | Komentar, string, angka, keyword, tipe, konstanta, nama fungsi untuk bahasa pemrograman, markup, konfigurasi, diff, dan log. |
| Deteksi `.ts` | Dibedakan MPEG-TS vs TypeScript dari 512 byte pertama (byte `0x47` di offset 0/188 atau byte NUL). |
| Zoom teks | 0,4×–5× lewat `Ctrl+=` / `Ctrl+-`, `Ctrl` + wheel, atau pinch. |
| Nomor baris & seleksi | Nomor baris di kiri, seleksi dengan drag, `Ctrl+C` salin, `Ctrl+A` pilih semua. |
| Pencarian | `Ctrl+F`, `Ctrl+G`, `Ctrl+Shift+G`. |
| Hemat memori | Cache LRU 400 baris + batas shaping 4.000 karakter per baris, file besar tetap responsif. |

### 4.4 Video

| Fitur | Fungsi |
| :--- | :--- |
| libmpv dinamis | `libmpv.so.2` dimuat dengan `dlopen` saat runtime; tanpa pustaka itu aplikasi tetap jalan untuk file lain. |
| Render Wayland | Frame di subsurface khusus dengan thread OpenGL terpisah; fallback software otomatis. |
| HUD | Play/pause, seek −5 s / +5 s, volume + mute, kecepatan playback, sembunyi otomatis saat fullscreen. |
| Zoom video | `Ctrl+0` reset, zoom 1×–6×, pan, double-tap untuk reset. |
| Shortcut | `Space` play/pause, `←`/`→` seek 5 detik, `M` mute. |

### 4.5 Jendela pin, transparansi, dan ukuran

| Fitur | Fungsi |
| :--- | :--- |
| Floating / pin | `Ctrl+Shift+T` atau klik ikon pin → jendela `setAlwaysOnTop(true)` tetap tampil di atas aplikasi lain. |
| Transparansi | Klik ikon transparansi → panel geser 25%–100% atau preset 30/50/75/100%. `Ctrl+[` mengurangi, `Ctrl+]` menambah. |
| Ukuran | Preset **Mini 360×280**, **Medium 640×480**, **Large 960×700**; drag sudut sampai minimum **240×180** px. |
| Header adaptif | Saat lebar < 360 px, tombol header menyusut otomatis agar tidak bertumpuk. |
| Penyimpanan preferensi | Floating, opacity, lebar sidebar, dan histori tersimpan di `preview.conf` di direktori konfigurasi pengguna. |

### 4.6 Galeri, sidebar, dan layar awal

| Fitur | Fungsi |
| :--- | :--- |
| Laci galeri | `Alt+G` atau swipe dari bawah. Hingga **60 file campuran**; klik kartu untuk ganti file, **+ Add Files** menambah, **Clear** mengosongkan. |
| Drag handle | Saat dilepas, laci terbuka bila reveal > 0,72 (dari tertutup) atau menutup bila reveal < 0,22 (dari terbuka). |
| Sidebar | Thumbnail foto/halaman PDF/outline, filter **Images, Documents, Code, Videos**, lebar 140–400 px. |
| Layar awal | Zona drag-and-drop, 5 file terakhir (dari maksimal 20 entri), file chooser berfilter kategori. |
| Satu instansi | Perintah berikutnya diteruskan lewat D-Bus ke jendela yang sudah ada, lalu proses baru keluar. |
| File Summary | File biner yang tidak dikenal tetap tampil sebagai kartu: ikon, nama, MIME, ukuran — bukan error. |

### 4.7 Layar sentuh

> Perlu sesi **Wayland** dan perangkat yang benar-benar mengirim event sentuh.

| Gestur | Hasil |
| :--- | :--- |
| Geser dua jari horizontal | Foto sebelumnya / berikutnya; di PDF berpindah halaman. |
| Pinch dua jari | Zoom di foto, PDF, kode, dan video. |
| Geser dari tepi bawah ke atas | Membuka File Gallery. |
| Ketuk tombol header | Pin, transparansi, galeri, zoom — target tombol dibuat besar. |
| Drag slider transparansi | Mengubah tingkat kejernihan langsung. |
| Scroll satu jari | Menggulir halaman atau kode. |

### 4.8 Scrolling mulus — mouse, touchpad, dan touchscreen

Semua perangkat input akhirnya masuk ke satu jalur yang sama: **`ui::ScrollEvent`**. Event ini membawa `deltaX` / `deltaY` (pergeseran dalam pixel logis), `value120X` / `value120Y` (klik roda mouse dalam satuan 1/120 klik), `precise` (true untuk touchpad/axis continuous), `stop` (penanda gestur selesai), `modifiers`, dan `time` dari clock kompositor. Karena satu jalur, perilakunya konsisten di semua mode tampilan.

| Input | Cara kerja di aplikasi |
| :--- | :--- |
| **Roda mouse** | Satu klik = 120 unit (`value120Y`). Scroller mengubahnya menjadi langkah pixel (`wheelPixelsPer120`) dan menggulir per langkah — cocok untuk PDF dan kode. Roda mouse tidak memicu kinetic scrolling, jadi berhenti tepat saat roda berhenti. `Shift` + roda menukar sumbu menjadi gulir horizontal (`Scroller::handleScroll`). |
| **Touchpad** | Dua jari menghasilkan `precise = true`; delta mengikuti jari satu banding satu. Scroller melakukan **resampling/interpolasi** antar sampel waktu dan **prediksi ringan** untuk mengompensasi latency, sehingga hasilnya terasa halus bukan "loncat-loncat". Saat jari diangkat, kompositor mengirim `stop`, lalu **kinetic scrolling** mengambil alih. |
| **Kinetic / flick** | Kecepatan dihitung dengan least-squares dari beberapa sampel terakhir (bukan hanya interval terakhir), lalu dibatasi antara **40–6000 px/s** (`minimumFlickSpeed` / `maximumFlickSpeed`) dan diredam bertahap. Hasilnya: geser cepat → halaman terus meluncur sebentar lalu berhenti halus; geser pelan → langsung berhenti. |
| **Touchscreen** | Satu jari menggulir: `Window::handleTouchMotion` mengubah pergerakan jari menjadi `ScrollEvent` dengan `precise = true` dan faktor `g_touchScrollSpeed` (dapat diatur 0,25–2,0). Saat jari diangkat, event `stop` dikirim supaya kinetic scrolling lanjut. Dua jari untuk pinch → `GestureEvent` (`PinchBegin` / `PinchUpdate` / `PinchEnd`). Long-press hanya aktif bila jari tidak bergerak, jadi tidak konflik dengan scroll. |

Perilaku per mode:

- **PDF & Office:** scroll biasa → `ScrollView::scroll` (gulir halus + kinetic). `Ctrl` + scroll → zoom mengikuti posisi kursor: `1,25^(−value120/120)` per klik roda atau `1,006^(−deltaY)` untuk touchpad. Zoom yang sedang beranimasi dihentikan lebih dulu supaya anchor tidak "menarik" tampilan.
- **Kode & teks:** sama seperti PDF — scroll biasa menggulir, `Ctrl` + scroll zoom 0,4×–5×, pinch juga zoom.
- **Foto:** scroll horizontal presisi terkumpul sampai `kSwipeDistance` lalu memicu pindah foto (`onSwipe`). Kalau gambar sedang di-zoom, scroll ditangani `ZoomableImageView` untuk pan/zoom. `Ctrl` + wheel zoom.
- **Video:** scroll biasa diteruskan ke induk; `Ctrl` + scroll zoom video; pinch untuk pan/zoom.
- **Laci galeri:** di tepi bawah, `ScrollEvent` presisi dengan `deltaY` positif (jari digeser ke atas) menyeret laci; event `stop` memutuskan terbuka atau tertutup.

Keamanan/stabilitas: tidak ada polling sibuk — kinetic berjalan lewat animasi yang terikat clock frame; kecepatan dibatasi; `stop` selalu menutup gestur; timer dan callback tidak bertambah saat idle.

Contoh:

```text
Touchpad: geser dua jari ke atas  → halaman PDF meluncur, lalu berhenti halus
Mouse:    klik roda ke bawah      → PDF turun satu langkah, berhenti tepat
Layar:    geser satu jari ke atas → galeri bawah ikut terangkat, lepas → terbuka
Ctrl+wheel di atas kode           → zoom teks mengikuti posisi kursor
```

---

## 5. Format yang didukung

| Kategori | Format | Mesin |
| :--- | :--- | :--- |
| **Foto** | PNG, JPEG, WebP, GIF, BMP, SVG, TIFF, dll.; rotasi lossless JPEG/PNG | `ImagePage` |
| **Dokumen** | PDF, DOC, DOCX, PPT, PPTX, XLSX, ODT, ODP, ODS, RTF | `PdfPage` + `DocConverter` |
| **Kode & teks** | C, H, CPP, CC, CXX, HPP, CS, PY, PYW, PYI, JS, JSX, TS, TSX, QML, JAVA, KT, RS, GO, PHP, RB, SWIFT, DART, LUA, SH, BASH, ZSH, SQL, CSS, SCSS, HTML, XML, JSON, YAML, TOML, INI, MD, CMakeLists.txt, Makefile, DIFF, PATCH, LOG, CSV, TXT | `CodePage` + `SyntaxHighlighter` |
| **Video** | MP4, MKV, WebM, MOV, AVI, MPEG-TS, dan format/MIME lain yang didukung libmpv | `VideoPage` |

---

## 6. Pintasan keyboard

### File & jendela

| Aksi | Pintasan |
| :--- | :--- |
| Buka file | `Ctrl+O` |
| Salin gambar / teks terpilih | `Ctrl+C` |
| Pilih semua teks | `Ctrl+A` |
| Gulir halus | roda mouse, dua jari di touchpad, atau satu jari di layar sentuh (lihat §4.8) |
| Pin / lepas pin | `Ctrl+Shift+T` |
| Tambah transparansi | `Ctrl+]` |
| Kurangi transparansi | `Ctrl+[` |
| Buka / tutup galeri | `Alt+G` |
| Fullscreen | `F` atau `F11` (`Esc` menutup galeri / keluar fullscreen) |
| Dialog pintasan | `Ctrl+?` |
| Tutup jendela | `Ctrl+W` |
| Keluar aplikasi | `Ctrl+Q` |

### Navigasi per mode

| Mode | Aksi | Pintasan / gestur |
| :--- | :--- | :--- |
| Semua | Zoom in / out | `Ctrl+=` / `Ctrl+-`, `Ctrl` + wheel, pinch |
| Foto & PDF | Fit / ukuran asli | `Ctrl+0` / `Ctrl+9` |
| Foto | Prev / next | `←`/`→`, `Page Up`/`Page Down`, `Shift+Space`/`Space`, geser dua jari |
| Foto | Pertama / terakhir | `Home` / `End` |
| Foto | Putar kiri / kanan | `Ctrl+L` / `Ctrl+R` |
| Foto | Buang ke trash | `Delete` |
| PDF | Halaman prev / next | `←`/`→`, `Home`/`End` |
| PDF | Scroll layar | `Page Up`/`Page Down`, `Space` |
| PDF | Cari / next / prev | `Ctrl+F` / `Ctrl+G` / `Ctrl+Shift+G` |
| PDF | Ke halaman | `Ctrl+Alt+G` |
| Kode | Scroll / cari | `Page Up`/`Page Down`/`Space`, `Ctrl+F` |
| Video | Play / pause | `Space` |
| Video | Seek −5 s / +5 s | `←`/`→` |
| Video | Mute / reset zoom | `M` / `Ctrl+0` atau double-tap |

---

## 7. Instalasi `.deb`

```bash
wget 'https://github.com/Wxiszjw2/prievw/releases/download/v1.0/miyoru-preview_1.0-1%2Bmiyoru1_amd64.deb'
sudo apt install ./miyoru-preview_1.0-1+miyoru1_amd64.deb
```

`apt` akan mengambil dependensi (kerangka kerja & toolkit yang diperlukan, `libcairo2`, `libicu76`, `libpng16-16t64`, `libxml2`, `libzip5`, dll.) dan menggantikan paket penampil lama.

Kalau paket penampil lama sedang di-`hold` dan `apt` menolak dengan pesan *"Package ... is on hold"*:

```bash
dpkg -l | grep -i preview
sudo apt-mark unhold <nama-paket-lama>
sudo apt install ./miyoru-preview_1.0-1+miyoru1_amd64.deb
sudo apt-mark hold miyoru-preview   # opsional
```

Dengan `dpkg`:

```bash
sudo dpkg -i miyoru-preview_1.0-1+miyoru1_amd64.deb
sudo apt --fix-broken install   # hanya bila ada dependensi kurang
```

Dependensi opsional:

```bash
sudo apt install libmpv2                                  # pemutaran video
sudo apt install libreoffice-writer libreoffice-impress   # fallback DOC/PPT lama & layout kompleks
```

Cek setelah install:

```bash
miyoru-preview --version
miyoru-preview --help
dpkg -s miyoru-preview | grep -E '^(Package|Version|Status)'
```

---

## 8. Pemakaian dari terminal

```bash
miyoru-preview [OPSI] [FILE...]
```

| Opsi | Fungsi |
| :--- | :--- |
| `-h`, `--help`, `-?` | Bantuan |
| `-v`, `--version` | Versi aplikasi |
| `--floating` | Buka langsung dalam mode pin selalu-di-atas |

Contoh:

```bash
miyoru-preview --version
miyoru-preview foto1.jpg foto2.jpg foto3.jpg
miyoru-preview --floating laporan.pdf
miyoru-preview main.py
miyoru-preview film.mp4
```

Path lokal dan URI `file://` diterima. Kalau aplikasi sudah berjalan, file diteruskan lewat D-Bus ke jendela yang ada.

---

## 9. Isi paket dan versi

| Item | Keterangan |
| :--- | :--- |
| Versi aplikasi | **Miyoru Preview 1.0** |
| Versi paket | `1.0-1+miyoru1` |
| Arsitektur | `amd64` |
| Biner | `/usr/bin/miyoru-preview`, md5 `c85ec392239eccd707bc241a17a0f2ea` |
| Entri aplikasi | `Miyoru Preview` di `/usr/share/applications/miyoru-preview.desktop` |
| Ikon | `/usr/share/icons/hicolor/scalable/apps/miyoru-preview.svg` |
| Dokumen | `README.md`, `CHANGELOG.md`, `copyright`, `changelog.Debian.gz` di `/usr/share/doc/miyoru-preview/` |

Biner diambil dari aplikasi yang sudah terpasang dan teruji di sistem Anda. Satu-satunya penyesuaian adalah teks yang tampil pada `--version` agar menunjukkan `miyoru-preview`; logika aplikasi tidak diubah. Source hasil pengembangan terbaru tetap disertakan di `src/preview/` untuk keperluan build dan pengujian.

Verifikasi:

```bash
miyoru-preview --version
md5sum /usr/bin/miyoru-preview
dpkg-deb --info miyoru-preview_1.0-1+miyoru1_amd64.deb
dpkg-deb --contents miyoru-preview_1.0-1+miyoru1_amd64.deb
```

---

## 10. Build dari source

### Prasyarat

- Compiler C++20, CMake ≥ 3.16, Ninja/Make
- Toolkit, modul Files, dan modul Pdf yang diperlukan (header CMake + pustaka runtime)
- Header pkg-config: `libpng`, `libzip`, `libxml-2.0`, `cairo`, `cairo-pdf`, `cairo-ft`, `fontconfig`, `mpv >= 2.0`, `icu-uc`, `icu-i18n`
- `gettext` (`msgfmt`)

```bash
cmake -S src/preview -B build/preview -DCMAKE_BUILD_TYPE=Release
cmake --build build/preview -j"$(nproc)"
dbus-run-session -- ctest --test-dir build/preview --output-on-failure -j1
```

Panduan lengkap pembungkusan `.deb`: [`docs/BUILD.md`](docs/BUILD.md).

### Struktur source

```text
src/preview/
├── CMakeLists.txt
├── *.desktop
├── data/miyoru-preview.svg
├── icons/                 # ikon SVG internal
├── po/                    # katalog terjemahan
├── src/
│   ├── application.*      # routing D-Bus satu instansi & siklus jendela
│   ├── docconverter.*     # konversi dokumen (native + LibreOffice) ke PDF + cache
│   ├── imagesequence.*    # urutan foto natural + pemantau folder
│   ├── main.cpp           # CLI, sinyal, TurnSaver
│   ├── pdfdocument.* / pdfworker.*  # PDF async + render petak
│   ├── previewsettings.*  # preferensi & histori
│   ├── rotation.*         # rotasi JPEG EXIF & PNG lossless
│   ├── syntax.*           # tokenizer multi-bahasa
│   ├── turnsaver.*        # shutdown tertib saat rotasi berjalan
│   └── views/             # foto, PDF, kode, video, sidebar, galeri, panel transparansi, dll.
└── tests/                 # tes core, PDF, rotasi, UI, fitur
```

---

## 11. Stabilitas dan batas

- **Wayland saja.** Protokol yang dipakai: `wl_compositor`, `xdg_wm_base`, `wp_viewporter`, `wp_fractional_scale_manager_v1`. Sesi X11 murni tidak didukung. Di GNOME, KDE Plasma, Sway, Hyprland, dan lingkungan Wayland lain, protokol khusus kompositor bersifat opsional.
- **Anti-freeze / anti-loop.** Tidak ada `while(true)` tanpa jeda; polling minimal interval detik; timer `singleShot`; callback disalin ke stack sebelum array diubah; tidak menunggu D-Bus tanpa batas.
- **Memori terkendali.** Tidak ada thread/timer/list yang tumbuh saat idle. Cache PDF dibatasi LRU 128 MiB, cache baris kode 400 baris.
- **Tulis aman.** Konfigurasi dan rotasi ditulis atomik (`tmp` + `fsync` + `rename`), symlink tidak diikuti, izin dipertahankan.
- **Jujur.** Tidak ada klaim bebas bug absolut. Mekanisme yang dipakai adalah mekanisme standar (D-Bus, filesystem, pustaka sistem), tanpa setuid atau backdoor.
- Dukungan sentuh bergantung pada perangkat + sesi Wayland + pengaturan sentuh sistem.

---

## 12. Lisensi dan kredit

- **Lisensi:** BSD-3-Clause — lihat [`LICENSE`](LICENSE).
- Pengembangan dan penyempurnaan aplikasi: Wxiszjw2 dan kontributor.
- Kode awal: Reion Wong.
- Repository: <https://github.com/Wxiszjw2/prievw>

---

### Ringkasan singkat

> **Miyoru Preview 1.0 — satu aplikasi untuk foto, video, PDF, Word, PPT, dan kode. Klik pin supaya tetap tampil di atas, atur transparansi supaya tidak mengganggu, geser dari bawah untuk berpindah file.**
