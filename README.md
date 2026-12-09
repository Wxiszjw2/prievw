# Miyoru Preview — Penampil Segala File untuk Miyoru OS

> **Nama aplikasi:** Miyoru Preview · **Nama paket:** `miyoru-preview` · **Perintah:** `miyoru-preview` (alias teknis lama untuk kompatibilitas)
> **Sistem operasi:** **Miyoru OS** · **Versi rilis:** `1.0-1+miyoru1` · **Arsitektur:** `amd64` · **Lisensi:** BSD-3-Clause

> **Catatan penamaan (penting):** Miyoru OS adalah sistem operasi **mandiri** yang dikembangkan terus dari basis awal yang sudah ada. Di dokumentasi ini, **produknya selalu disebut Miyoru OS / Miyoru Preview**. Beberapa identifier teknis lama (path, nama layanan D-Bus, dan nama paket dependensi) sengaja dipertahankan **hanya untuk kompatibilitas** dengan sistem yang sudah terpasang — itu **bukan** identitas produk.

> **Catatan fitur (penting):** aplikasi **bawaan upstream tidak sebanyak ini**. Versi bawaan hanya penampil gambar sederhana. **Seluruh kemampuan yang dijelaskan di bawah — PDF & Office, penampil kode, video, tombol pin/floating, transparansi, laci galeri, sinkron folder, rotasi lossless, gesture sentuh, dan single-instance — adalah hasil pengembangan/personalisasi Miyoru OS**, bukan fitur standar upstream. Jangan mengira ini sekadar bawaan upstream.

---

## 1. Penjelasan paling sederhana

Bayangkan Anda punya **satu aplikasi saja** untuk membuka hampir semua hal:

- foto (PNG, JPG, WebP, GIF, SVG, TIFF, BMP),
- video (MP4, MKV, WebM, MOV, AVI, MPEG-TS),
- dokumen (PDF, Word `.docx`/`.doc`, PowerPoint `.pptx`/`.ppt`, Excel `.xlsx`, ODT, ODP, ODS, RTF),
- dan kode program (Python, C, C++, Java, JavaScript, TypeScript, Rust, Go, QML, HTML, JSON, YAML, SQL, Markdown, dan puluhan lainnya).

Itulah **Miyoru Preview**. Anda tidak perlu membuka satu aplikasi untuk PDF, aplikasi lain untuk foto, dan editor lain untuk kode. Cukup **buka file-nya**, aplikasi ini yang akan memilih sendiri cara menampilkannya.

Tiga hal yang paling berguna dan sering dipakai:

1. **Tombol Pin (selalu di atas).** Klik ikon **pin** di pojok kanan atas. Jendela preview akan tetap terlihat walaupun Anda berpindah ke aplikasi lain. Cocok untuk menaruh foto, PDF, atau potongan kode sebagai referensi sambil menulis di aplikasi lain.
2. **Transparansi (opacity).** Klik ikon **transparansi** di samping pin, lalu geser slider. Jendela bisa dibuat semi-transparan (25%–100%) supaya tidak menutupi pekerjaan di belakangnya. Ada tombol cepat 30%, 50%, 75%, 100%, serta ukuran jendela Mini / Medium / Large.
3. **Laci Galeri dari bawah.** Geser dari tepi bawah ke atas (atau tekan `Alt+G`). Akan muncul rak berisi kumpulan file yang pernah dibuka/ditambahkan — foto, video, DOCX, PPT, PDF, dan kode bisa **ditukar langsung dengan satu klik**, tanpa menutup jendela.

Aplikasi ini juga **ramah layar sentuh**: geser dua jari untuk berpindah foto, pinch untuk zoom, geser dari bawah untuk membuka galeri, dan tombol-tombol besar di header bisa diketuk langsung. (Tentu saja, perangkat dan sesi Linux Anda harus mendukung Wayland + sentuhan.)

---

## 2. Contoh penggunaan nyata

### Contoh 1 — Membuka satu foto, lalu lanjut ke foto lain

1. Klik kanan sebuah foto di File Manager → **Open With → Miyoru Preview**.
2. Foto langsung tampil penuh. Otomatis, semua foto lain di **folder yang sama** diurutkan berdasarkan nama (`foto1.jpg`, `foto2.jpg`, `foto10.jpg` diurutkan secara natural, bukan `foto1`, `foto10`, `foto2`).
3. Tekan **panah kanan** atau **geser dua jari ke samping** → foto berikutnya muncul. Foto tetangga sudah disiapkan lebih awal (preload), jadi tidak ada jeda.
4. Tekan `Ctrl+R` → foto diputar 90° **tanpa merusak kualitas** (JPEG cukup diperbarui metadata EXIF-nya; PNG ditulis ulang dengan bit-depth/palette/profil warna yang tetap sama).
5. Klik **pin**, lalu geser slider opacity ke 50% — foto现在 mengambang di atas editor teks Anda.

### Contoh 2 — Membaca PDF sambil menulis laporan

1. Buka `refcard.pdf`. Tampil halaman dengan sidebar thumbnail di kiri.
2. Klik ikon **Contents** di sidebar untuk melihat daftar isi bertingkat, lalu klik salah satu judul untuk loncat ke bagian itu.
3. Tekan `Ctrl+F`, ketik `apt`, tekan Enter → semua kemunculan kata ditandai; `Ctrl+G` untuk ke kecocokan berikutnya, `Ctrl+Shift+G` untuk yang sebelumnya.
4. `Ctrl+Alt+G` → kotak "Go to Page", ketik `2` langsung ke halaman 2.
5. Klik tombol **pin**, atur opacity 75%, lalu pindah ke aplikasi catatan. PDF tetap terbaca di atas.
6. Geser dari bawah ke atas → galeri muncul; klik kartu `smartphone...pdf` untuk mengganti dokumen tanpa menutup jendela.

### Contoh 3 — Membuka Word / PowerPoint tanpa ribet

1. Buka `laporan.docx`. Aplikasi **lebih dulu** mencoba converter C++ bawaan (memakai `libzip` + `libxml2` + Cairo) — tidak membuka jendela LibreOffice, tidak ada proses luar yang berat.
2. Hasil konversi disimpan di subfolder dokumen di bawah `~/.cache/` dengan nama file `<hash>.pdf`. Kalau file yang sama dibuka lagi, langsung tampil dari cache.
3. Untuk `.doc` / `.ppt` (format biner lama), aplikasi mencoba LibreOffice headless di profil sementara dengan batas waktu 20 detik. Kalau LibreOffice tidak ada, ada parser MS-CFB/OLE2 bawaan sebagai cadangan.
4. Setelah jadi PDF, semua fitur PDF dipakai: zoom petak (tile), pencarian, pemilihan teks, sidebar thumbnail, dan tautan yang bisa diklik.

### Contoh 4 — Melihat kode Python / C dengan nyaman

```bash
miyoru-preview main.py math_utils.c config.yaml
```

- Kode tampil dengan **pewarnaan sintaks** (keyword, tipe, string, angka, komentar, nama fungsi).
- Ada nomor baris di kiri. Geser dengan `Page Down` / `Space`; tekan `Ctrl+F` untuk cari di dalam file.
- `Ctrl+=` / `Ctrl+-` mengatur zoom teks 0,4×–5×; `Ctrl+C` menyalin teks yang diblokir (drag mouse atau sentuh).
- File `.ts` diperiksa 512 byte pertamanya: kalau ada byte sinkron MPEG (`0x47` di offset 0 dan 188) atau byte NUL, dibuka sebagai **video MPEG-TS**; kalau tidak, dibuka sebagai **TypeScript**. Jadi tidak salah tebak.

### Contoh 5 — Menonton video sambil bekerja

1. Buka `clip.mp4`. Pemutar memakai `libmpv.so.2` yang dimuat saat runtime (`dlopen`) — kalau `libmpv2` tidak terpasang, aplikasi tetap bisa dibuka untuk file lain.
2. Tekan `Space` untuk play/pause; panah kiri/kanan untuk mundur/maju 5 detik; `M` untuk mute.
3. Di HUD video ada tombol play, mundur/maju, volume, kecepatan playback, dan zoom 1×–6× plus pan.
4. Klik pin + opacity 40% → video mengambang transparan di atas jendela kerja.

### Contoh 6 — Berpindah file lewat laci galeri

1. Buka beberapa file (foto, PDF, `.py`, video) — semuanya masuk ke galeri.
2. Geser **dari tepi bawah ke atas** (sentuh) atau tekan `Alt+G` (keyboard). Laci muncul dengan animasi 220 ms.
3. Klik salah satu kartu → file itu langsung tampil di jendela yang sama, ukuran jendela floating tetap stabil.
4. Tombol **+ Add Files** menambah file lain; **Clear** mengosongkan daftar; tombol `×` menutup laci.
5. Isi galeri disimpan di file `preview.conf` di direktori konfigurasi pengguna, jadi tetap ada setelah aplikasi ditutup.

---

## 3. Tampilan aplikasi

Berikut screenshot dari aplikasi yang sedang dipakai di Miyoru OS. Silakan dipakai untuk dokumentasi, issue, atau pengenalan di GitHub.

### 3.1 Penampil dokumen / PDF

Toolbar atas berisi: tutup (`×`), minimize, reload, daftar halaman, judul file + nomor halaman, **zoom out / zoom in / fit**, tombol galeri, **pin**, dan **transparansi**.

![Miyoru Preview menampilkan PDF dengan toolbar zoom, pin, dan transparansi](docs/screenshots/document-reader.png)

### 3.2 Layar awal (welcome / drop zone)

Ketika dibuka tanpa file: ada area **Drop Images, Code, PDF, DOC, PPT, or Video Here** dan tombol **Open…**. File juga bisa langsung di-drop ke jendela.

![Layar awal Miyoru Preview dengan area drag-and-drop](docs/screenshots/welcome.png)

### 3.3 Laci galeri yang muncul dari bawah

Geser dari bawah ke atas → **File Gallery** berisi kartu-kartu file campuran (PDF, foto, video, kode). Di sini terlihat tombol **Clear**, **+ Add Files**, dan `×`.

![Laci File Gallery berisi kumpulan file campuran](docs/screenshots/file-gallery.png)

### 3.4 Sidebar thumbnail halaman

Di sisi kiri ada panel thumbnail halaman. Halaman aktif diberi tanda merah. Di bawah ada tab **Screenshot** dan **Gallery (1)**.

![Sidebar thumbnail PDF dengan halaman aktif ke-2](docs/screenshots/sidebar-thumbnails.png)

---

## 4. Fitur lengkap dan fungsinya

### 4.1 Penampil foto

| Fitur | Fungsi dan cara pakai |
| :--- | :--- |
| Urutan folder otomatis | Saat satu foto dibuka, foto lain di folder yang sama diindeks di **thread latar belakang** memakai pengurutan nama natural, file tersembunyi dilewat. |
| Beberapa foto sekaligus | Kalau Anda membuka banyak file gambar, semuanya jadi satu **urutan kustom** sesuai urutan argumen/klik. |
| Sinkron dengan disk | Folder dipantau (`inotify`). File baru, dihapus, atau ditimpa muncul otomatis setelah pengelompokan 100 ms — thumbnail ikut diperbarui. |
| Decode & preload | Header dibaca dan frame di-decode di luar thread UI; gambar baru ditukar dalam satu frame. Foto sebelum/sesudahnya sudah disiapkan. |
| Rotasi tanpa rugi | `Ctrl+L` / `Ctrl+R`. JPEG: tulis ulang **orientasi EXIF** saja (piksel tidak dikompresi ulang). PNG: encode ulang dengan bit-depth, palette, profil warna, dan text chunk dipertahankan. Penulisan **atomik** (`tmp` + rename), izin dan symlink tetap. |
| Zoom & gestur | Wheel dengan pointer sebagai pusat, pinch dua jari, geser dua jari horizontal untuk pindah foto, pan. |
| Pindah foto | `←`/`→`, `Page Up`/`Page Down`, `Shift+Space`/`Space`, `Home`/`End`. |
| Buang ke trash | `Delete`. |
| Salin gambar | `Ctrl+C` menyalin gambar yang sedang tampil. |

### 4.2 Penampil PDF & dokumen Office

| Fitur | Fungsi dan cara pakai |
| :--- | :--- |
| Konversi modern offline | `.docx`, `.pptx`, `.xlsx`, `.odt`, `.odp`, `.ods`, `.rtf` dikonversi oleh converter C++ bawaan (`libzip`, `libxml2`, `cairo-pdf`, `fontconfig`) **tanpa proses luar**; LibreOffice hanya cadangan. |
| Konversi format lama | `.doc` / `.ppt`: LibreOffice headless di profil temp, timeout 20 detik; kalau tidak ada, parser OLE2/MS-CFB bawaan. |
| Cache berisi hash | Hasil disimpan di subfolder dokumen di bawah `~/.cache/` sebagai `<hash>.pdf`. Kunci cache = path kanonik + ukuran + mtime + versi converter, jadi file berubah → konversi ulang otomatis. |
| Render petak (tiled) | Halaman dirender asynchronous dalam petak `512 × 512` device pixel, dengan anggaran LRU `128 MiB`. Petak terlihat didahulukan, lalu sabuk prefetch setengah layar atas/bawah. Saat zoom/pinch, petak lama diskalakan dulu sampai petak tajam tiba. |
| PDF terenkripsi | Dialog kata sandi muncul inline. |
| Sidebar dua mode | **Thumbnails** (gambar kecil halaman) dan **Contents** (outline bertingkat). Lebar bisa diubah 140–400 px (default 190 px). |
| Navigasi | `←`/`→` halaman, `Home`/`End` halaman pertama/terakhir, `Page Up`/`Down` atau `Space` scroll layar. |
| Cari & loncat | `Ctrl+F` cari, `Ctrl+G` berikutnya, `Ctrl+Shift+G` sebelumnya, `Ctrl+Alt+G` ke halaman tertentu. |
| Teks & tautan | Pilih dan salin teks (`Ctrl+C`, `Ctrl+A`), klik tautan di dalam dokumen. |

### 4.3 Penampil kode & teks

| Fitur | Fungsi dan cara pakai |
| :--- | :--- |
| Syntax highlighter | Token: komentar, string, angka, keyword, tipe, konstanta, pemanggilan fungsi — untuk bahasa pemrograman, markup, konfigurasi, diff, dan log. |
| Deteksi `.ts` | Dibedakan MPEG-TS vs TypeScript dengan memeriksa 512 byte pertama (byte sinkron `0x47` di offset 0/188 atau byte NUL). |
| Zoom teks | 0,4×–5,0× lewat `Ctrl+=` / `Ctrl+-` atau `Ctrl` + wheel / pinch. |
| Nomor baris & seleksi | Nomor baris di kiri, blob teks bisa dipilih dengan drag, `Ctrl+C` salin, `Ctrl+A` pilih semua. |
| Cari | `Ctrl+F`, `Ctrl+G`, `Ctrl+Shift+G`. |
| Hemat memori | Layout teks dibatasi cache LRU 400 baris + batas shaping 4.000 karakter per baris, sehingga file besar tetap responsif. |

### 4.4 Pemutar video

| Fitur | Fungsi dan cara pakai |
| :--- | :--- |
| libmpv dinamis | `libmpv.so.2` dimuat dengan `dlopen` saat runtime. Tanpa `libmpv2`, aplikasi tetap jalan untuk file lain. |
| Wayland subsurface | Frame dirender di subsurface khusus dengan thread OpenGL terpisah; fallback software otomatis bila perlu. |
| HUD playback | Play/pause, seek −5 s / +5 s, volume + mute, kecepatan playback, sembunyi otomatis saat fullscreen. |
| Zoom video | `Ctrl+0` reset, zoom 1×–6×, pan, double-tap untuk reset. |
| Shortcut | `Space` play/pause, `←`/`→` seek 5 detik, `M` mute. |

### 4.5 Jendela mengambang, pin, dan transparansi

| Fitur | Fungsi dan cara pakai |
| :--- | :--- |
| Mode floating | `Ctrl+Shift+T` atau klik ikon **pin**. Jendela `setAlwaysOnTop(true)` — tetap tampil di atas aplikasi lain. Cocok untuk referensi. |
| Transparansi | Klik ikon **opacity** → panel `FloatingPanel`. Geser slider 25%–100%, atau klik preset **30% / 50% / 75% / 100%**. `Ctrl+[` mengurangi, `Ctrl+]` menambah. |
| Ukuran jendela | Tombol kecil/besar bertahap; preset **Mini 360×280**, **Medium 640×480**, **Large 960×700**; drag sudut sampai minimum interaktif **240×180**. |
| Header menyesuaian | Saat lebar jendela < 360 px, tombol header menyusut otomatis agar tidak bertumpuk. |
| Status tersimpan | Floating, opacity, lebar sidebar, dan histori disimpan di file `preview.conf` di direktori konfigurasi pengguna. |

### 4.6 Galeri, sidebar, dan layar awal

| Fitur | Fungsi dan cara pakai |
| :--- | :--- |
| Laci galeri | `Alt+G` atau swipe dari bawah. Menampung hingga **60 file campuran** (foto, dokumen, kode, video). Klik kartu untuk pindah file; **+ Add Files** menambah; **Clear** mengosongkan. |
| Drag handle | geser laci dengan jari/mouse; saat dilepas, laci memutuskan terbuka bila reveal > 0,72 saat tertutup, atau menutup bila reveal < 0,22 saat terbuka. |
| Sidebar | Thumbnail foto / halaman PDF / outline, visible per kategori (**Images, Documents, Code, Videos**), lebar 140–400 px. |
| Welcome screen | Tanpa argumen: zona drag-and-drop, 5 file terakhir (dari maksimal 20 entri), dan file chooser berfilter kategori. |
| Single instance | Kalau aplikasi sudah jalan, perintah berikutnya diteruskan lewat layanan D-Bus bawaan sistem ke jendela yang sudah ada, lalu proses baru keluar. |
| File Summary | File biner yang tidak dikenal tetap tampil sebagai kartu: ikon, nama, MIME, ukuran — bukan error. |

### 4.7 Layar sentuh dan gesture

> Pastikan **sesi Wayland** dan perangkat Anda benar-benar mendukung input sentuh. Di Miyoru OS, gesture tepi (Quick Edge Bar) diatur lewat Settings → Touchscreen.

| Gestur | Hasil |
| :--- | :--- |
| Geser dua jari horizontal | Foto sebelumnya / berikutnya; di PDF berpindah halaman. |
| Pinch dua jari | Zoom (foto, PDF, kode, video). |
| Geser dari tepi bawah ke atas | Membuka **File Gallery** (laci bawah). |
| Ketuk tombol header | Pin, opacity, galeri, zoom — ukuran target dibuat besar. |
| Drag slider opacity | Mengubah transparansi langsung. |
| Scroll satu jari | Menggulir halaman/kode. |

---

## 5. Format yang didukung

| Kategori | Format | Mesin tampil |
| :--- | :--- | :--- |
| **Foto** | PNG, JPEG, WebP, GIF, BMP, SVG, TIFF, dll. (Decode oleh toolkit bawaan Miyoru OS) · rotasi lossless JPEG/PNG | `ImagePage` |
| **Dokumen** | PDF · DOC, DOCX · PPT, PPTX · XLSX · ODT, ODP, ODS · RTF | `PdfPage` + `DocConverter` |
| **Kode & teks** | C, H, CPP, CC, CXX, HPP, CS, PY, PYW, PYI, JS, JSX, TS, TSX, QML, JAVA, KT, RS, GO, PHP, RB, SWIFT, DART, LUA, SH, BASH, ZSH, SQL, CSS, SCSS, HTML, XML, JSON, YAML, TOML, INI, MD, CMakeLists.txt, Makefile, DIFF, PATCH, LOG, CSV, TXT | `CodePage` + `SyntaxHighlighter` |
| **Video** | MP4, MKV, WebM, MOV, AVI, MPEG-TS, dan format/MIME lain yang didukung libmpv | `VideoPage` (`libmpv.so.2`) |

---

## 6. Pintasan keyboard lengkap

### File & jendela

| Aksi | Pintasan |
| :--- | :--- |
| Buka file | `Ctrl+O` |
| Salin (gambar / teks terpilih) | `Ctrl+C` |
| Pilih semua teks | `Ctrl+A` |
| Toggle floating / pin | `Ctrl+Shift+T` |
| Tambah opacity | `Ctrl+]` |
| Kurangi opacity | `Ctrl+[` |
| Toggle galeri | `Alt+G` |
| Fullscreen | `F` atau `F11` (`Esc` menutup galeri / keluar fullscreen) |
| Dialog pintasan | `Ctrl+?` |
| Tutup jendela | `Ctrl+W` |
| Keluar aplikasi | `Ctrl+Q` |

### Navigasi per mode

| Mode | Aksi | Pintasan / gestur |
| :--- | :--- | :--- |
| Semua | Zoom in / out | `Ctrl+=` / `Ctrl+-`, `Ctrl` + wheel, pinch |
| Foto & PDF | Fit / ukuran asli | `Ctrl+0` / `Ctrl+9` |
| Foto | Foto prev / next | `←` / `→`, `Page Up` / `Page Down`, `Shift+Space` / `Space`, geser dua jari |
| Foto | Pertama / terakhir | `Home` / `End` |
| Foto | Putar kiri / kanan | `Ctrl+L` / `Ctrl+R` |
| Foto | Buang ke trash | `Delete` |
| PDF | Halaman prev / next | `←` / `→`, `Home` / `End` |
| PDF | Scroll layar | `Page Up` / `Page Down`, `Space` |
| PDF | Cari / next / prev | `Ctrl+F` / `Ctrl+G` / `Ctrl+Shift+G` |
| PDF | Ke halaman | `Ctrl+Alt+G` |
| Kode | Scroll / cari | `Page Up` / `Page Down` / `Space`, `Ctrl+F` |
| Video | Play / pause | `Space` |
| Video | Seek −5 s / +5 s | `←` / `→` |
| Video | Mute / reset zoom | `M` / `Ctrl+0` atau double-tap |

---

## 7. Cara install `.deb`

File siap pakai ada di [`dist/miyoru-preview_1.0-1+miyoru1_amd64.deb`](dist/miyoru-preview_1.0-1+miyoru1_amd64.deb).

### Di Miyoru OS / Debian 13+ / Ubuntu 24.04+

```bash
sudo apt install ./dist/miyoru-preview_1.0-1+miyoru1_amd64.deb
```

`apt` akan otomatis menarik dependensi (kerangka kerja & toolkit bawaan Miyoru OS, `libcairo2`, `libicu76`, `libpng16-16t64`, `libxml2`, `libzip5`, dll.) dan menggantikan paket penampil lama.

### Kalau paket penampil lama sedang di-hold

Di Miyoru OS, paket penampil lama **memang sengaja di-`hold`** supaya tidak berubah. Kalau `apt` menolak dengan pesan *"Package ... is on hold"*, cari nama paketnya lalu lepas hold-nya:

```bash
dpkg -l | grep -i preview          # lihat nama paket penampil lama
sudo apt-mark unhold <nama-paket-lama>
sudo apt install ./dist/miyoru-preview_1.0-1+miyoru1_amd64.deb
```

Setelah instalasi selesai, Anda boleh meng-hold paket baru bila mau:

```bash
sudo apt-mark hold miyoru-preview
```

### Cara dpkg (tanpa apt)

```bash
sudo dpkg -i dist/miyoru-preview_1.0-1+miyoru1_amd64.deb
sudo apt --fix-broken install     # hanya kalau ada dependensi kurang
```

### Verifikasi setelah install

```bash
miyoru-preview --version
miyoru-preview --help
dpkg -s miyoru-preview | grep -E '^(Package|Version|Status)'
```

### Uninstall

```bash
sudo apt remove miyoru-preview
```

Dependensi opsional yang disarankan (tidak wajib):

```bash
sudo apt install libmpv2                       # agar video bisa diputar
sudo apt install libreoffice-writer libreoffice-impress   # fallback DOC/PPT lama & layout kompleks
```

---

## 8. Pemakaian dari terminal

```bash
miyoru-preview [OPSI] [FILE...]
```

| Opsi | Fungsi |
| :--- | :--- |
| `-h`, `--help`, `-?` | Tampilkan bantuan |
| `-v`, `--version` | Tampilkan versi |
| `--floating` | Langsung buka dalam mode selalu-di-atas |

Contoh:

```bash
miyoru-preview foto1.jpg foto2.jpg foto3.jpg   # satu jendela, urutan kustom
miyoru-preview --floating laporan.pdf          # PDF pin di atas
miyoru-preview main.py                         # kode Python
miyoru-preview film.mp4                        # video
```

Path lokal maupun URI `file://` diterima. Kalau instansi sudah berjalan, file diteruskan lewat D-Bus ke jendela yang ada.

Konfigurasi: file `preview.conf` di direktori `~/.config/` · Cache dokumen: subfolder dokumen di `~/.cache/`.

---

## 9. Isi paket `.deb` dan jaminan kesesuaian

Paket ini **sengaja dibungkus dari biner yang sedang terpasang dan stabil di Miyoru OS Anda**, bukan dari source yang baru diubah. Satu-satunya perubahan adalah string tampilan pada `--version` agar tidak memakai identifier teknis lama; logika aplikasi tidak diubah. Alasannya: Anda meminta hasil yang "cocok dengan yang ada di sistem karena sudah stabil". Biner yang dipakai di sini **sudah merupakan hasil oprek Miyoru OS** (bukan biner bawaan upstream yang hanya penampil gambar sederhana).

| Item | Keterangan |
| :--- | :--- |
| Biner utama | `/usr/bin/miyoru-preview` — md5 `c85ec392239eccd707bc241a17a0f2ea` (biner sistem; hanya string tampilan `--version` yang diganti menjadi `miyoru-preview`) |
| Alias | `/usr/bin/miyoru-preview` → symlink ke biner utama |
| Desktop entry | entri aplikasi **Miyoru Preview** di `/usr/share/applications/` |
| Ikon | `/usr/share/icons/hicolor/scalable/apps/miyoru-preview.svg` |
| Antarmuka | Bahasa Inggris; katalog terjemahan sistem tetap dipakai bila tersedia |
| Dokumen | `/usr/share/doc/miyoru-preview/README.md`, `copyright`, `changelog.Debian.gz` |
| Relasi paket | `Provides` / `Replaces` / `Conflicts` terhadap paket penampil lama (agar upgrade bersih) |

**Catatan jujur:** source di `src/preview/` adalah salinan hasil edit terbaru (12:11). Biner hasil compile source itu ber-md5 `4cdce2cb081f3ce101e4628295b8bb0c` dan **belum** dipasang di sistem. Karena belum teruji di sistem Anda, paket rilis ini memakai biner stabil `a131…`. Source terbaru tetap disertakan di repo untuk dibangun dan diuji kemudian.

Cek sendiri:

```bash
md5sum /usr/bin/miyoru-preview
dpkg-deb --info dist/miyoru-preview_1.0-1+miyoru1_amd64.deb
dpkg-deb --contents dist/miyoru-preview_1.0-1+miyoru1_amd64.deb
```

---

## 10. Membangun dari source

### Prasyarat

- Compiler C++20, CMake ≥ 3.16, Ninja/Make
- Toolkit, modul Files, dan modul Pdf bawaan Miyoru OS
- Header dev via pkg-config: `libpng`, `libzip`, `libxml-2.0`, `cairo`, `cairo-pdf`, `cairo-ft`, `fontconfig`, `mpv >= 2.0`, `icu-uc`, `icu-i18n`
- `gettext` (`msgfmt`) untuk katalog terjemahan

### Build & tes

```bash
cmake -S src/preview -B build/preview -DCMAKE_BUILD_TYPE=Release
cmake --build build/preview -j"$(nproc)"
dbus-run-session -- ctest --test-dir build/preview --output-on-failure -j1
```

### Membuat ulang `.deb` (dari biner sistem yang stabil)

```bash
mkdir -p debbuild/DEBIAN debbuild/usr/bin debbuild/usr/share/applications
cp /usr/bin/miyoru-preview debbuild/usr/bin/
# biner sudah bernama miyoru-preview, tidak perlu symlink
cp src/preview/*.desktop debbuild/usr/share/applications/miyoru-preview.desktop
cp packaging/debian/control debbuild/DEBIAN/control
dpkg-deb --build debbuild dist/miyoru-preview_1.0-1+miyoru1_amd64.deb
```

Detail lengkap ada di [`docs/BUILD.md`](docs/BUILD.md).

### Struktur source

```text
src/preview/
├── CMakeLists.txt
├── *.desktop                  # entri aplikasi Miyoru Preview
├── data/miyoru-preview.svg
├── docs/screenshots/
├── icons/                 # ikon SVG inline
├── po/                    # terjemahan gettext
├── src/
│   ├── application.*      # single-instance D-Bus & siklus jendela
│   ├── docconverter.*     # konversi Office → PDF + cache
│   ├── imagesequence.*    # urutan foto natural + watcher folder
│   ├── main.cpp           # CLI, sinyal, TurnSaver
│   ├── pdfdocument.* / pdfworker.*  # PDF async + render petak
│   ├── previewsettings.*  # preferensi & histori
│   ├── rotation.*         # rotasi JPEG EXIF & PNG lossless
│   ├── syntax.*           # tokenizer multi-bahasa
│   ├── turnsaver.*        # shutdown tertib saat rotasi berjalan
│   └── views/             # image, pdf, code, video, sidebar, galeri, panel floating, dll.
└── tests/                 # tes core, PDF, rotasi, UI, fitur
```

---

## 11. Stabilitas, batas, dan kejujuran

- **Wayland saja.** Aplikasi terhubung langsung ke kompositor Wayland (`wl_compositor`, `xdg_wm_base`, `wp_viewporter`, `wp_fractional_scale_manager_v1`). Sesi X11 murni tidak didukung. Di **Miyoru OS**, GNOME, KDE Plasma, Sway, dan Hyprland, protokol khusus kompositor bersifat opsional dan degradasi anggun.
- **Anti-freeze / anti-loop.** Tidak ada `while(true)` tanpa jeda; polling minimal interval detik; timer `singleShot`; callback disalin ke stack sebelum array zona diubah; tidak menunggu D-Bus tanpa batas.
- **RAM & CPU.** Tidak ada thread/timer/list yang tumbuh saat idle. Ukuran heap sengaja dibatasi (cache petak PDF 128 MiB, cache baris kode 400).
- **Write aman.** Konfigurasi dan rotasi ditulis atomik (`tmp` + `fsync` + `rename`), symlink tidak diikuti, izin dipertahankan.
- **Tidak ada klaim "nol bug selamanya".** Paket ini memakai mekanisme standar (D-Bus, systemd/Polkit bila relevan), tanpa setuid/backdoor. Jika menemukan masalah, silakan buka issue di repo ini dengan log dan langkah reproduksi.
- **Layar sentuh** tergantung perangkat + sesi Wayland + pengaturan Touchscreen di Settings. Aplikasi hanya menyediakan gestur; kernel/driver harus mengirim event sentuh.

---

## 12. Lisensi & kredit

- Lisensi: **BSD-3-Clause** — lihat [`LICENSE`](LICENSE).
- Kode awal (upstream): Reion Wong.
- **Pengembangan, penyempurnaan, dan seluruh fitur tambahan: Miyoru OS.** Versi bawaan upstream jauh lebih terbatas; lihat "Catatan fitur" di atas.
- Repository rilis: <https://github.com/Wxiszjw2/prievw>

---

### Ringkasan super singkat

> **Satu aplikasi untuk foto, video, PDF, Word, PPT, dan kode. Klik pin supaya tetap tampil di atas, atur transparansi supaya tidak mengganggu, geser dari bawah untuk berpindah file. Ini Miyoru Preview.**
