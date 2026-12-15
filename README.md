# Ngawiflix V3

Aplikasi terminal Windows untuk melihat katalog film dan memesan tiket.

## Instalasi dan cara menjalankan

1. Simpan `ProjectRemonHekerMainV3.c` dan `film.dat` dalam satu folder.
2. Buka PowerShell di folder tersebut dan cek dengan `gcc --version`. Jika GCC belum tersedia, instal [MSYS2](https://www.msys2.org/), lalu buka **MSYS2 UCRT64** dan jalankan perintah berikut. Jika terminal ditutup saat pembaruan, buka kembali dan ulangi perintah pembaruan.

   ```bash
   pacman -Suy
   pacman -S --needed mingw-w64-ucrt-x86_64-gcc
   ```

   Jika GCC baru dipasang lewat MSYS2, jalankan perintah ini di PowerShell. Sesuaikan jalurnya jika MSYS2 dipasang di folder lain.

   ```powershell
   $env:Path = "C:\msys64\ucrt64\bin;$env:Path"
   ```

3. Kompilasi lalu jalankan aplikasi dari folder kedua file.

   ```powershell
   gcc -std=gnu11 ProjectRemonHekerMainV3.c -o Ngawiflix.exe
   .\Ngawiflix.exe
   ```

## Cara memakai

Tekan **Enter** di layar sambutan, ketik **1** untuk **User** atau **2** untuk **Admin**, lalu tekan **Enter** lagi saat diminta.

### User

| Menu | Yang bisa dilakukan |
| --- | --- |
| **1. Lihat Daftar Film** | Lihat detail dan harga tiket tiap film. Cari berdasarkan judul, genre, atau author. Ketik `0` untuk kembali. |
| **2. Pesan Tiket Film** | Pilih film, tanggal, dan jam tayang. Isi nama, tipe, jumlah tiket, dan kode kursi seperti `A1`, lalu konfirmasi. Harga Regular/VIP mengikuti film yang dipilih. |
| **3. Lihat Riwayat Pemesanan** | Lihat, cari, ubah, batalkan pesanan, atau tampilkan invoice. Daftarnya menampilkan harga per tiket (harga waktu dipesan) dan total bayar setelah diskon. |
| **4. Keluar dari Aplikasi** | Tutup program. |

### Admin

Admin wajib login dulu. Akun bawaan: username `admin`, password `ngawi123` (bisa diganti di `#define ADMIN_USERNAME` dan `ADMIN_PASSWORD`). Password tampil sebagai `*`. Salah 3 kali akan kembali ke pilih role.

| Menu | Yang bisa dilakukan |
| --- | --- |
| **1. Lihat Daftar Film** | Sama seperti menu user, bisa cari film. |
| **2. Tambah Film** | Isi judul, author, genre, durasi (30-300 menit), tanggal rilis `dd/mm/yyyy`, sinopsis, lalu harga Regular dan VIP film itu (contoh `50000` atau `50.000`). Cek ulang, lalu simpan. Maksimal 10 film. |
| **3. Edit Film (termasuk harga)** | Pilih nomor film, lalu ubah judul, author, genre, durasi, tanggal rilis, sinopsis, atau harga Regular/VIP. Jam tayang otomatis mengikuti durasi. |
| **4. Hapus Film** | Pilih nomor film lalu konfirmasi. |
| **5. Kelola Pesanan Tiket** | Lihat, cari, ubah, dan batalkan pesanan (sama seperti menu riwayat user). |
| **6. Logout** | Kembali ke pilih role. |

Harga tiket diatur per film: harga Rp 10.000 - Rp 1.000.000, dan harga VIP tidak boleh di bawah Regular. Pesanan yang sudah dibuat tetap memakai harga waktu dipesan.

Film yang masih punya pesanan aktif (jam tayangnya belum lewat) tidak bisa dihapus atau diubah durasinya. Batalkan dulu pesanannya lewat **Kelola Pesanan Tiket**.

## File data

`film.dat` berisi data dan harga tiket tiap film, dan ditulis ulang setiap admin menambah, mengedit, atau menghapus film. `film.dat` bawaan masih memakai format lama tanpa harga; file ini tetap bisa dibaca, dan ketiga film memakai harga awal Regular Rp 150.000 dan VIP Rp 225.000 sampai harganya diedit admin. Setelah admin menyimpan, `film.dat` berganti ke format baru yang hanya bisa dibaca versi program ini.

Setelah pemesanan berhasil, aplikasi menyimpan tiket di `tiket.dat` dan status kursi di `kursi.dat`. Semua file ada di folder kerja yang sama.

Kalau saat dibuka program menampilkan pesan bahwa `tiket.dat` tidak cocok, file itu berisi data pesanan dari versi program lain. Hapus `tiket.dat` dan `kursi.dat` di folder program, lalu jalankan lagi.
