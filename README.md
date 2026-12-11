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

Tekan **Enter** di layar sambutan, ketik **1** untuk memilih **User**, lalu tekan **Enter** lagi saat diminta.

| Menu | Yang bisa dilakukan |
| --- | --- |
| **1. Lihat Daftar Film** | Cari berdasarkan judul, genre, atau author. Ketik `0` untuk kembali. |
| **2. Pesan Tiket Film** | Pilih film, tanggal, dan jam tayang. Isi nama, tipe, jumlah tiket, dan kode kursi seperti `A1`, lalu konfirmasi. |
| **3. Lihat Riwayat Pemesanan** | Lihat, cari, ubah, batalkan pesanan, atau tampilkan invoice. |
| **4. Keluar dari Aplikasi** | Tutup program. |

`film.dat` berisi tiga film bawaan. Setelah pemesanan berhasil, aplikasi menyimpan tiket di `tiket.dat` dan status kursi di `kursi.dat` dalam folder kerja yang sama.
