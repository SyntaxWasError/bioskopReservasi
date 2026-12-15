#include <stdio.h>
#include <stdlib.h> // system()
#include <string.h>
#include <ctype.h>
#include <limits.h>
#include <stddef.h> // offsetof() untuk membaca film.dat format lama
#include <time.h>   // waktu pemesanan tiket (menu 2)
#include <windows.h>
#include <conio.h> // _getch() untuk input password admin (huruf disembunyikan jadi '*')

/*
 * CATATAN PENGEMBANGAN:
 * - Nama seat diisi dengan format (baris = A-Z), (kolom = 1-9)
 * - UserChoice * Normal price rumus untuk pembelian tiket bioskop
 * - Katalog dan tiga film awal dibaca dari film.dat saat program mulai
 * - Harga tiket per film (Regular & VIP) disimpan di film.dat dan diatur admin, discount avail 20%
 *   (film.dat format lama yang belum ada harganya tetap bisa dibaca: harganya 150k / 225k)
 * - Role Admin DONE: login username & password, tambah / edit / hapus film (termasuk harga) -> film.dat,
 *   kelola pesanan (pakai menu riwayat yang sama dengan user)
 * - Sudah dibuat: menu input kursi, format judul, struct data untuk film
 * - Fitur utama: lihat film sedang tayang, pesan tiket film, cek ulang detail tiket
 * - Menu 2 (pesan tiket) DONE: pesanan -> tiket.dat (struct data_tiket), kursi per tanggal, film & jam -> kursi.dat
 * - Jam tayang otomatis dari durasi film (mulai 10:00, jeda 30 menit, terakhir mulai <= 21:00)
 * - Pilihan tanggal nonton otomatis berganti tiap hari: mulai hari ini s/d JML_HARI hari ke depan (time.h)
 * - Fitur cari film (judul / genre / author) di menu 1 (lihat film) & menu 2 (pesan tiket)
 * - Menu 3 (riwayat pemesanan) DONE: baca tiket.dat, cari (sequential + binary search), urut (merge sort),
 *   ubah & batalkan pesanan (CRUD), cetak invoice pemesanan di layar
 */

// ==========================================
// KONFIGURASI UI & PALET WARNA ANSI
// ==========================================

#define UI_WIDTH 46 // Lebar standar tampilan UI (bisa diubah di satu tempat)

#define CLR_RESET "\033[0m"
#define CLR_BOLD "\033[1m"
#define CLR_CYAN "\033[96m"   // Bingkai, garis utama, prompt
#define CLR_YELLOW "\033[93m" // Judul, nomor menu, layar bioskop
#define CLR_GREEN "\033[92m"  // Kursi tersedia, pesan sukses
#define CLR_RED "\033[91m"    // Kursi terisi, pesan error
#define CLR_WHITE "\033[97m"  // Teks utama (opsi menu, nama film)
#define CLR_GRAY "\033[90m"   // Label sekunder, garis pemisah tipis

// ==========================================
// KONFIGURASI TIKET (MENU 2: PESAN TIKET)
// ==========================================

#define MAKS_FILM 10 // kapasitas array film
#define JML_KURSI 30 // 5 baris (A-E) x 6 kolom, sama dengan format_bioskop
#define MAKS_TIKET 6 // maksimal tiket dalam 1 kali pesan
#define HARGA_REGULAR_AWAL 150000   // harga untuk film dari film.dat format lama (belum ada harga)
#define HARGA_VIP_AWAL 225000
#define PERSEN_DISKON 20            // diskon 20% ...
#define MIN_TIKET_DISKON 3          // ... berlaku kalau beli minimal 3 tiket
#define NAMA_FILE_TIKET "tiket.dat" // riwayat pesanan (bisa dibaca menu 3)
#define NAMA_FILE_FILM "film.dat"   // record biner data_film, sesuai urutan slot film

// Jam tayang dibuat otomatis dari durasi film (lihat fungsi buat_jadwal)
#define MAKS_JADWAL 6          // maksimal jam tayang per film dalam sehari
#define JAM_BUKA (10 * 60)     // tayang pertama jam 10:00 (dihitung dalam menit)
#define BATAS_TAYANG (21 * 60) // tayang terakhir paling lambat mulai jam 21:00
#define JEDA_TAYANG 30         // jeda antar tayang (bersih-bersih studio + iklan), menit
#define JML_HARI 3             // jumlah pilihan tanggal nonton (mulai hari ini)

// ==========================================
// KONFIGURASI ADMIN
// ==========================================

#define ADMIN_USERNAME "admin"
#define ADMIN_PASSWORD "ngawi123"
#define MAKS_LOGIN 3       // kesempatan login, kalau salah terus kembali ke pilih role
#define DURASI_MIN 30      // batas durasi film (menit) waktu tambah / edit film
#define DURASI_MAKS 300
#define HARGA_MIN 10000    // batas harga tiket waktu diisi admin
#define HARGA_MAKS 1000000

// ==========================================
// STRUCT & VARIABEL GLOBAL
// ==========================================

typedef struct
{
    // data film
    char judul[50];
    char author[20];
    char genre[20];

    // durasi film
    int menit;

    // informasi penciptaan film
    int dd;
    int mm;
    int yyyy;

    // sinopsis
    char sinopsis[200];

    // harga tiket film ini (diatur admin). Sengaja ditaruh paling akhir supaya
    // film.dat format lama (tanpa harga) masih bisa dibaca, lihat muat_film()
    int harga_regular;
    int harga_vip;

} data_film;

// Ukuran 1 record film.dat format lama = data_film tanpa 2 kolom harga di akhir
#define UKURAN_FILM_LAMA offsetof(data_film, harga_regular)

int availKursi[30] = {0}; // global array of index kursi

data_film film[MAKS_FILM];

// Data 1 pesanan tiket (menu 2). Tiap pesanan disimpan sebagai 1 record di tiket.dat
// (mode append). Menu 3 (riwayat) tinggal baca pakai fread(&t, sizeof(data_tiket), 1, fp)
typedef struct
{
    char kode[16];             // kode booking, contoh: NGW-0001
    char waktu[20];            // waktu pesan, contoh: 07/12/2026 12:30
    char nama[30];             // nama pemesan
    char judul[50];            // judul film
    char tanggal[32];          // tanggal nonton, contoh: Selasa, 08 Desember 2026
    char jam_tayang[20];       // jam tayang, contoh: 14:00 - 17:18
    char tipe[10];             // "Regular" / "VIP"
    int jumlah;                // jumlah tiket
    char kursi[MAKS_TIKET][4]; // kode kursi, contoh: "A1"
    int harga_satuan;          // harga normal per tiket
    int subtotal;              // jumlah tiket x harga normal
    int diskon;                // persen diskon (0 kalau tidak dapat)
    int total;                 // total bayar setelah diskon
} data_tiket;

// Denah kursi untuk 1 tanggal -> kursi[film][jam tayang][kursi] (0 = kosong, 1 = terisi)
typedef struct
{
    int tanggal; // kode tanggal, contoh: 20261208
    int kursi[MAKS_FILM][MAKS_JADWAL][JML_KURSI];
} data_kursi_harian;

// Denah kursi untuk tiap pilihan tanggal: [0] = hari ini, [1] = besok, dst.
// Disimpan ke kursi.dat lewat simpan_kursi() / muat_kursi()
data_kursi_harian kursiHarian[JML_HARI];

// ==========================================
// PROTOTIPE FUNGSI
// ==========================================

void main_menu();
int convert(char c, int d);
void ipt_kursi(int *avail_kursi, data_film flm);
void pesan_tiket(void);
void lihat_film(void);
void format_input_teks(const char *label, char *hasil, int ukuran);
void tolak_input(const char *pesan);
void format_rupiah(int nilai, char *hasil); // dipakai disp_film untuk harga film

// ==========================================
// FUNGSI UTILITAS TERMINAL
// ==========================================

// membantu menguras sisa karakter (termasuk '\n') di input buffer
void bersihkan_buffer()
{
    int c;
    while ((c = getchar()) != '\n' && c != EOF)
    {
    }
}

// untuk menjeda display
void tekan_enter(void)
{
    printf("%sTekan Enter untuk melanjutkan...%s", CLR_GRAY, CLR_RESET);
    fflush(stdout);
    bersihkan_buffer();
}

// hapus baris kursi sebanyak jumlah_baris_naik di terminal
void hapus_area_bawah(int jumlah_baris_naik)
{
    printf("\033[%dA", jumlah_baris_naik); // Naik N baris
    printf("\r");                          // Mentok ke kiri
    printf("\033[J");                      // Sapu bersih dari sini ke bawah
    fflush(stdout);
}

// ==========================================
// KOMPONEN DASAR UI (DINAMIS & BERWARNA)
// ==========================================

// Mencetak garis horizontal berwarna dengan karakter & lebar tertentu
void garis(char karakter, int lebar, const char *warna)
{
    printf("%s", warna);
    for (int i = 0; i < lebar; i++)
    {
        putchar(karakter);
    }
    printf("%s\n", CLR_RESET);
}

// Mencetak satu baris teks rata tengah di dalam bingkai | ... |
void teks_tengah(const char *teks, int lebar, const char *warna_teks)
{
    int len = (int)strlen(teks);
    int ruang = lebar - 2;
    int pad_kiri = (ruang - len) / 2;
    int pad_kanan = ruang - len - pad_kiri;

    printf("%s|%s%*s%s%s%s%*s%s|%s\n",
           CLR_CYAN, CLR_RESET,
           pad_kiri, "",
           warna_teks, teks, CLR_RESET,
           pad_kanan, "",
           CLR_CYAN, CLR_RESET);
}

// Template judul dinamis (otomatis melebar jika judul melebihi UI_WIDTH)
void judul(const char *s)
{
    int lebar = UI_WIDTH;
    int panjang_min = (int)strlen(s) + 6;
    if (panjang_min > lebar)
    {
        lebar = panjang_min;
    }

    garis('=', lebar, CLR_CYAN);
    teks_tengah(s, lebar, CLR_BOLD CLR_YELLOW);
    garis('=', lebar, CLR_CYAN);
}

// Template menu dinamis: cukup kirim judul menu, array opsi, dan jumlahnya
void menu(const char *judul_menu, const char *opsi[], int uk_menu)
{
    int lebar = UI_WIDTH;

    if ((int)strlen(judul_menu) + 6 > lebar)
    {
        lebar = (int)strlen(judul_menu) + 6;
    }
    for (int i = 0; i < uk_menu; i++)
    {
        int panjang_opsi = (int)strlen(opsi[i]) + 10; // ruang untuk "|  99. ...  |"
        if (panjang_opsi > lebar)
        {
            lebar = panjang_opsi;
        }
    }

    garis('=', lebar, CLR_CYAN);
    teks_tengah(judul_menu, lebar, CLR_BOLD CLR_YELLOW);
    garis('=', lebar, CLR_CYAN);

    int ruang_teks = lebar - 10;
    for (int i = 0; i < uk_menu; i++)
    {
        printf("%s|%s  %s%2d.%s %s%-*s%s  %s|%s\n",
               CLR_CYAN, CLR_RESET,
               CLR_BOLD CLR_YELLOW, i + 1, CLR_RESET,
               CLR_WHITE, ruang_teks, opsi[i], CLR_RESET,
               CLR_CYAN, CLR_RESET);
    }

    garis('=', lebar, CLR_CYAN);
}

// ==========================================
// UI FORMAT INPUT
// ==========================================

// Input angka (int) di dalam tabel dengan validasi rentang [min..max] & pesan error otomatis
int format_input(const char *label, int min, int max)
{
    int nilai;
    int col = (int)strlen(label) + 6;    // Posisi kursor tepat setelah "|  <label> : "
    int sisa_spasi = UI_WIDTH - col - 1; // Sisa ruang sampai garis '|' kanan

    char pesan_error[64];
    snprintf(pesan_error, sizeof(pesan_error), "Pilihan tidak valid! Pilih %d - %d.", min, max);

    while (1)
    {
        // 1. Gambar baris input + garis penutup bawah
        printf("%s|%s  %s%s : %s%*s%s|%s\n",
               CLR_CYAN, CLR_RESET,
               CLR_YELLOW, label, CLR_WHITE,
               sisa_spasi, "",
               CLR_CYAN, CLR_RESET);
        garis('=', UI_WIDTH, CLR_CYAN);

        // 2. Pindahkan kursor masuk ke dalam kotak setelah ": "
        printf("\033[2A\033[%dC", col);
        fflush(stdout);

        // 3. Baca input dengan aman (tahan huruf & Enter kosong)
        char buf[32];
        if (fgets(buf, sizeof(buf), stdin) == NULL)
        {
            continue;
        }
        if (strchr(buf, '\n') == NULL)
        {
            bersihkan_buffer();
        }

        if (sscanf(buf, "%d", &nilai) == 1 && nilai >= min && nilai <= max)
        {
            printf("\033[1B\r"); // Turun ke bawah garis penutup tabel
            return nilai;
        }

        // 4. Jika invalid: timpa garis bawah dengan pesan error di dalam tabel
        printf("%s|%s  %s%-*s%s  %s|%s\n",
               CLR_CYAN, CLR_RESET,
               CLR_RED, UI_WIDTH - 6, pesan_error, CLR_RESET,
               CLR_CYAN, CLR_RESET);
        garis('=', UI_WIDTH, CLR_CYAN);

        // 5. Jeda lalu hapus 4 baris (input, error, garis, enter) dan ulangi kotak inputnya saja
        tekan_enter();
        hapus_area_bawah(4);
    }
}

// ==========================================
// TANGGAL & JAM TAYANG
// ==========================================

const char *NAMA_HARI[] = {"Minggu", "Senin", "Selasa", "Rabu", "Kamis", "Jumat", "Sabtu"};
const char *NAMA_BULAN[] = {"Januari", "Februari", "Maret", "April", "Mei", "Juni", "Juli",
                            "Agustus", "September", "Oktober", "November", "Desember"};

// Ambil tanggal "hari ini + tambah_hari" pakai library time.h (0 = hari ini, 1 = besok, dst.).
// mktime() otomatis membereskan ganti bulan/tahun (31 Desember + 1 hari = 1 Januari)
// sekaligus mengisi nama harinya (tm_wday).
struct tm ambil_tanggal(int tambah_hari)
{
    time_t sekarang = time(NULL);
    struct tm tgl = *localtime(&sekarang);

    tgl.tm_mday += tambah_hari;
    tgl.tm_hour = 12; // pakai jam 12 siang supaya aman waktu dinormalisasi
    tgl.tm_min = 0;
    tgl.tm_sec = 0;
    tgl.tm_isdst = -1;
    mktime(&tgl);
    return tgl;
}

// Teks tanggal, contoh: "Selasa, 08 Desember"      (pakai_tahun = 0, untuk pilihan menu)
//                  atau "Selasa, 08 Desember 2026" (pakai_tahun = 1, untuk tiket)
void format_tanggal(struct tm tgl, char *hasil, int pakai_tahun)
{
    if (pakai_tahun)
    {
        snprintf(hasil, 32, "%s, %02d %s %d",
                 NAMA_HARI[tgl.tm_wday], tgl.tm_mday, NAMA_BULAN[tgl.tm_mon], tgl.tm_year + 1900);
    }
    else
    {
        snprintf(hasil, 32, "%s, %02d %s",
                 NAMA_HARI[tgl.tm_wday], tgl.tm_mday, NAMA_BULAN[tgl.tm_mon]);
    }
}

// Kode angka tanggal untuk disimpan di file, contoh: 20261208
int kode_tanggal(struct tm tgl)
{
    return (tgl.tm_year + 1900) * 10000 + (tgl.tm_mon + 1) * 100 + tgl.tm_mday;
}

// Jam sekarang dalam menit sejak 00:00 (untuk cek jam tayang hari ini yang sudah lewat)
int menit_sekarang(void)
{
    time_t sekarang = time(NULL);
    struct tm *jam = localtime(&sekarang);
    return jam->tm_hour * 60 + jam->tm_min;
}

// ---------- Jam tayang (dibuat otomatis dari durasi film) ----------

// Ubah menit sejak 00:00 jadi teks jam, contoh: 840 -> "14:00"
void format_jam(int menit, char *hasil)
{
    snprintf(hasil, 8, "%02d:%02d", (menit / 60) % 24, menit % 60);
}

// Isi array jadwal dengan jam mulai tiap tayang (dalam menit), lalu kembalikan jumlahnya.
// Tayang pertama 10:00. Tayang berikutnya = jam mulai + durasi film + jeda 30 menit,
// lalu dibulatkan ke atas ke kelipatan 15 menit. Tayang terakhir paling lambat mulai 21:00.
// Contoh: durasi 198 menit -> 10:00, 14:00, 18:00
int buat_jadwal(int durasi, int jadwal[])
{
    int jumlah = 0;
    int mulai = JAM_BUKA;

    while (mulai <= BATAS_TAYANG && jumlah < MAKS_JADWAL)
    {
        jadwal[jumlah] = mulai;
        jumlah++;

        mulai = mulai + durasi + JEDA_TAYANG;
        if (mulai % 15 != 0)
        {
            mulai = mulai + (15 - mulai % 15); // bulatkan ke atas ke kelipatan 15 menit
        }
    }
    return jumlah;
}

// Gabungkan semua jam tayang 1 film jadi 1 teks, contoh: "10:00, 14:00, 18:00"
void teks_jam_tayang(int durasi, char *hasil)
{
    int jadwal[MAKS_JADWAL];
    int n = buat_jadwal(durasi, jadwal);
    char jam[8];

    hasil[0] = '\0';
    for (int i = 0; i < n; i++)
    {
        format_jam(jadwal[i], jam);
        if (i > 0)
        {
            strcat(hasil, ", ");
        }
        strcat(hasil, jam);
    }
}

// ==========================================
// TAMPILAN HALAMAN (KURSI & FILM)
// ==========================================

void format_bioskop(int *p, data_film flm)
{
    judul("RESERVASI KURSI BIOSKOP");
    printf(" %s%-13s :%s %s%s%s\n", CLR_GRAY, "Judul Film", CLR_RESET, CLR_BOLD CLR_WHITE, flm.judul, CLR_RESET);
    printf(" %s%-13s :%s %s%s%s\n", CLR_GRAY, "Author", CLR_RESET, CLR_WHITE, flm.author, CLR_RESET);
    printf(" %s%-13s :%s %s%02d/%02d/%04d%s\n", CLR_GRAY, "Tanggal Rilis", CLR_RESET, CLR_WHITE, flm.dd, flm.mm, flm.yyyy, CLR_RESET);
    garis('-', UI_WIDTH, CLR_GRAY);

    printf("\n      %s[ ======= LAYAR BIOSKOP ======= ]%s\n\n", CLR_BOLD CLR_YELLOW, CLR_RESET);

    for (int i = 0; i < 5; i++)
    {
        printf("      "); // margin kiri agar sejajar dengan layar
        for (int j = 0; j < 6; j++)
        {
            if (j == 3)
            {
                printf("    "); // lorong tengah
            }

            int idx = (i * 6) + j;
            if (p[idx] == 0)
            {
                printf("%s[%c%d]%s", CLR_GREEN, 'A' + i, j + 1, CLR_RESET);
            }
            else
            {
                printf("%s[XX]%s", CLR_RED, CLR_RESET);
            }

            if (j != 2 && j != 5)
            {
                printf(" ");
            }
        }
        printf("\n");
    }

    printf("\n   %sKeterangan:%s %s[A1]%s Tersedia  %s|%s  %s[XX]%s Terisi\n",
           CLR_GRAY, CLR_RESET,
           CLR_GREEN, CLR_RESET,
           CLR_GRAY, CLR_RESET,
           CLR_RED, CLR_RESET);
    garis('=', UI_WIDTH, CLR_CYAN);
}

// Mencetak teks panjang dengan word-wrap dan indentasi kiri yang rapi
void cetak_paragraf(const char *teks, int indent, int lebar_total)
{
    int maks = lebar_total - indent;
    int len = (int)strlen(teks);
    int pos = 0;
    int baris_pertama = 1;

    while (pos < len)
    {
        while (pos < len && teks[pos] == ' ')
        {
            pos++;
        }
        if (pos >= len)
            break;

        int sisa = len - pos;
        int potong = (sisa <= maks) ? sisa : maks;

        if (sisa > maks)
        {
            int cari = pos + potong;
            while (cari > pos && teks[cari] != ' ')
            {
                cari--;
            }
            if (cari > pos)
            {
                potong = cari - pos;
            }
        }

        if (baris_pertama)
        {
            printf(" %s%.*s%s\n", CLR_WHITE, potong, teks + pos, CLR_RESET);
            baris_pertama = 0;
        }
        else
        {
            printf("%*s%s%.*s%s\n", indent, "", CLR_WHITE, potong, teks + pos, CLR_RESET);
        }

        pos += potong;
    }
}

void disp_film(data_film data[])
{
    judul("LIST FILM NGAWIFLIX");
    int ada_film = 0;

    for (int i = 0; i < MAKS_FILM; i++)
    {
        if (strlen(data[i].judul) != 0)
        {
            ada_film = 1;
            printf(" %s[%d]%s %s%s%s\n", CLR_BOLD CLR_YELLOW, i + 1, CLR_RESET, CLR_BOLD CLR_WHITE, data[i].judul, CLR_RESET);
            printf("     %s%-13s :%s %s%s%s\n", CLR_GRAY, "Author", CLR_RESET, CLR_WHITE, data[i].author, CLR_RESET);
            printf("     %s%-13s :%s %s%s%s\n", CLR_GRAY, "Genre", CLR_RESET, CLR_WHITE, data[i].genre, CLR_RESET);
            printf("     %s%-13s :%s %s%d%s%d%s%s\n", CLR_GRAY, "Durasi", CLR_RESET, CLR_WHITE, data[i].menit / 60, " Jam ", data[i].menit % 60, " Menit", CLR_RESET);

            char teks_jadwal[64]; // jam tayang dihitung dari durasi film
            teks_jam_tayang(data[i].menit, teks_jadwal);
            printf("     %s%-13s :%s", CLR_GRAY, "Jam Tayang", CLR_RESET);
            cetak_paragraf(teks_jadwal, 21, UI_WIDTH);

            char rp[20]; // harga tiket film ini
            format_rupiah(data[i].harga_regular, rp);
            printf("     %s%-13s :%s %s%s%s\n", CLR_GRAY, "Harga Regular", CLR_RESET, CLR_WHITE, rp, CLR_RESET);
            format_rupiah(data[i].harga_vip, rp);
            printf("     %s%-13s :%s %s%s%s\n", CLR_GRAY, "Harga VIP", CLR_RESET, CLR_WHITE, rp, CLR_RESET);
            printf("     %s%-13s :%s %s%02d/%02d/%04d%s\n", CLR_GRAY, "Tanggal Rilis", CLR_RESET, CLR_WHITE, data[i].dd, data[i].mm, data[i].yyyy, CLR_RESET);

            printf("     %s%-13s :%s", CLR_GRAY, "Sinopsis", CLR_RESET);
            cetak_paragraf(data[i].sinopsis, 21, UI_WIDTH);
            printf("\n");

            garis('-', UI_WIDTH, CLR_GRAY);
        }
    }

    if (ada_film == 0)
    {
        printf(" %sTidak ada film yang tersedia.%s\n", CLR_RED, CLR_RESET);
        garis('=', UI_WIDTH, CLR_CYAN);
    }
}

// ==========================================
// DATABASE STORAGE
// ==========================================

// Slot kosong ditandai judul[0] == '\0'. Pertahankan posisinya karena kursi
// memakai indeks film yang sama. File V2 yang berisi 10 slot masih bisa dibaca.
static int data_film_valid(const data_film data[], size_t jumlah)
{
    for (size_t i = 0; i < jumlah; i++)
    {
        const data_film *f = &data[i];
        if (f->judul[0] == '\0')
        {
            continue;
        }
        // Sisakan ruang untuk jam mulai, jeda, dan pembulatan ke 15 menit.
        // Harga harus positif dan tidak lebih dari HARGA_MAKS (supaya total bayar muat di int).
        if (memchr(f->judul, '\0', sizeof(f->judul)) == NULL ||
            memchr(f->author, '\0', sizeof(f->author)) == NULL ||
            memchr(f->genre, '\0', sizeof(f->genre)) == NULL ||
            memchr(f->sinopsis, '\0', sizeof(f->sinopsis)) == NULL ||
            f->menit <= 0 || f->menit > INT_MAX - BATAS_TAYANG - JEDA_TAYANG - 14 ||
            f->harga_regular <= 0 || f->harga_regular > HARGA_MAKS ||
            f->harga_vip <= 0 || f->harga_vip > HARGA_MAKS)
        {
            return 0;
        }
    }
    return 1;
}

// Kembalikan 1 jika penyimpanan berhasil. Ganti file lama hanya setelah
// semua record selesai ditulis dan file sementara berhasil ditutup.
int simpan_film(const data_film data[], size_t jumlah)
{
    char sementara[MAX_PATH];
    if (jumlah > MAKS_FILM || !data_film_valid(data, jumlah))
    {
        return 0;
    }
    if (GetTempFileNameA(".", "flm", 0, sementara) == 0)
    {
        return 0;
    }

    FILE *fp = fopen(sementara, "wb");
    int berhasil = 0;
    if (fp != NULL)
    {
        size_t ditulis = fwrite(data, sizeof(*data), jumlah, fp);
        berhasil = (fclose(fp) == 0 && ditulis == jumlah);
    }

    if (!berhasil || !MoveFileExA(sementara, NAMA_FILE_FILM,
                                 MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
    {
        remove(sementara);
        return 0;
    }
    return 1;
}

// Baca hingga MAKS_FILM record. Isi array hanya setelah seluruh file lolos cek.
// Format lama (record tanpa harga, UKURAN_FILM_LAMA byte) juga bisa dibaca: harga
// filmnya diisi HARGA_REGULAR_AWAL & HARGA_VIP_AWAL, lalu ikut tersimpan dengan format
// baru waktu admin menyimpan film.
int muat_film(data_film data[MAKS_FILM])
{
    data_film dari_file[MAKS_FILM] = {0};
    unsigned char isi[sizeof(dari_file)]; // isi mentah film.dat
    size_t jumlah;
    FILE *fp = fopen(NAMA_FILE_FILM, "rb");
    if (fp == NULL)
    {
        perror(NAMA_FILE_FILM);
        return 0;
    }

    size_t byte_dibaca = fread(isi, 1, sizeof(isi), fp);
    int byte_tambahan = fgetc(fp);
    int galat_baca = ferror(fp);
    int galat_tutup = fclose(fp) != 0;

    if (galat_baca || galat_tutup)
    {
        fprintf(stderr, "Gagal membaca %s.\n", NAMA_FILE_FILM);
        return 0;
    }

    if (byte_tambahan == EOF && byte_dibaca % sizeof(data_film) == 0)
    { // format baru: tiap film sudah punya harga
        jumlah = byte_dibaca / sizeof(data_film);
        memcpy(dari_file, isi, byte_dibaca);
    }
    else if (byte_tambahan == EOF && byte_dibaca % UKURAN_FILM_LAMA == 0)
    { // format lama: belum ada harga -> pakai harga awal
        jumlah = byte_dibaca / UKURAN_FILM_LAMA;
        for (size_t i = 0; i < jumlah; i++)
        {
            memcpy(&dari_file[i], isi + i * UKURAN_FILM_LAMA, UKURAN_FILM_LAMA);
            dari_file[i].harga_regular = HARGA_REGULAR_AWAL;
            dari_file[i].harga_vip = HARGA_VIP_AWAL;
        }
    }
    else
    {
        jumlah = MAKS_FILM + 1; // ukuran file tidak cocok dengan format mana pun
    }

    if (jumlah > MAKS_FILM || !data_film_valid(dari_file, jumlah))
    {
        fprintf(stderr, "Format %s tidak valid.\n", NAMA_FILE_FILM);
        return 0;
    }

    memcpy(data, dari_file, sizeof(dari_file));
    return 1;
}

// KURSI DATA

void simpan_kursi(int kursi[], int jumlah)
{
    FILE *fp = fopen("kursi.dat", "wb");
    if (fp == NULL)
    {
        printf("%sGagal menyimpan data kursi!%s\n", CLR_RED, CLR_RESET);
        return;
    }
    fwrite(kursi, sizeof(int), jumlah, fp);
    fclose(fp);
}

void muat_kursi(int kursi[], int jumlah)
{
    FILE *fp = fopen("kursi.dat", "rb");
    if (fp == NULL)
    {
        return; // Jika belum ada file, pakai default semua 0
    }
    fread(kursi, sizeof(int), jumlah, fp);
    fclose(fp);
}

// ==========================================
// FUNGSI LOGIKA & INPUT
// ==========================================

// discount
float discount(float x, int disc)
{
    return x - (x * (disc * 0.01));
}

int convert(char c, int d)
{                 // udah complete
    int asci = c; // ambil nilai asci

    // nilai asci kapital berawal dari 65, nilai angka maks adalah 6.
    // berarti rumus index si array adalah (c-64) * (d-1)
    return ((asci - 'A') * 6) + (d - 1);
}

void ipt_kursi(int *p, data_film flm)
{ // file process
    int val, idx;
    char code, validate;
    int mode = 0; // default mode (input)

    while (1)
    {
        format_bioskop(p, flm);

        printf("%sAnda saat ini sedang dalam mode%s", CLR_GRAY, CLR_RESET);
        printf("\nPilih kursi anda %s(ketik '99' untuk exit)%s\n%s>> %s", CLR_GRAY, CLR_RESET, CLR_BOLD CLR_CYAN, CLR_RESET);
        fflush(stdout);

        // 1. Validasi format input 1 huruf + 1 angka
        if (scanf(" %c%d", &code, &val) != 2)
        {
            printf("%sFormat salah! Masukkan kode kursi (contoh: A1) atau 99.%s\n", CLR_RED, CLR_RESET);
            tekan_enter();
            system("cls");
            continue;
        }
        bersihkan_buffer(); // Buang sisa '\n' agar tekan_enter() tidak ke-skip

        // Cek kondisi exit '99'
        if (code == '9' && val == 9)
        {
            printf("%sKeluar dari pemilihan kursi.%s\n", CLR_YELLOW, CLR_RESET);
            break;
        }

        // ubah huruf kecil menjadi kapital, bila perlu
        code = toupper((unsigned char)code);
        // convert kode char dan int val menjadi index array (0-24)
        idx = convert(code, val);

        // Cek ketersediaan kursi dan validitas kursi
        if (toascii(code) < 65 || toascii(code) >= 70 || val < 1 || val > 6)
        {
            printf("%sMasukkan kode yang valid!%s\n", CLR_RED, CLR_RESET);
            tekan_enter();
            hapus_area_bawah(3);
            continue;
        }
        else if (availKursi[idx] == 1)
        {
            printf("%sKursi %c%d sudah terambil!%s\n", CLR_RED, code, val, CLR_RESET);
            tekan_enter();
            hapus_area_bawah(3);
            continue; // Langsung ulang pilih kursi tanpa tanya Y/n
        }

        availKursi[idx] = 1;
        simpan_kursi(availKursi, 30);
        printf("%sAnda berhasil memilih kursi %c%d.%s\n", CLR_GREEN, code, val, CLR_RESET);
        tekan_enter();
        hapus_area_bawah(3);

        // 4. Konfirmasi isi ulang
        printf("Apakah ingin mengisi kembali? %s(Y/n)%s\n%s>> %s", CLR_GRAY, CLR_RESET, CLR_BOLD CLR_CYAN, CLR_RESET);
        fflush(stdout);
        scanf(" %c", &validate);
        bersihkan_buffer();
        system("cls");

        if (tolower((unsigned char)validate) != 'y')
        {
            break;
        }
    }
}

// ==========================================
// FITUR CARI FILM (MENU 1 & MENU 2)
// ==========================================
// Cari film berdasarkan judul, genre, atau author (huruf besar/kecil tidak berpengaruh).
// Hasilnya tetap ditampilkan pakai disp_film, dengan nomor film yang sama seperti aslinya.

// Cek apakah teks mengandung kata kunci (huruf besar & kecil dianggap sama)
int mengandung(const char *teks, const char *kunci)
{
    char a[64], b[64];
    int i;

    for (i = 0; teks[i] != '\0' && i < 63; i++)
    { // salin teks dalam huruf kecil
        a[i] = (char)tolower((unsigned char)teks[i]);
    }
    a[i] = '\0';
    for (i = 0; kunci[i] != '\0' && i < 63; i++)
    { // salin kata kunci dalam huruf kecil
        b[i] = (char)tolower((unsigned char)kunci[i]);
    }
    b[i] = '\0';

    return strstr(a, b) != NULL; // strstr: cari potongan teks b di dalam teks a
}

// Cek apakah 1 film cocok dengan kata kunci (dicek di judul, genre, dan author)
int film_cocok(const data_film *f, const char *kunci)
{
    return mengandung(f->judul, kunci) || mengandung(f->genre, kunci) || mengandung(f->author, kunci);
}

// Cek apakah teks isinya angka semua (untuk membedakan "pilih nomor film" dan "cari judul")
int semua_angka(const char *teks)
{
    if (teks[0] == '\0')
    {
        return 0;
    }
    for (int i = 0; teks[i] != '\0'; i++)
    {
        if (!isdigit((unsigned char)teks[i]))
        {
            return 0;
        }
    }
    return 1;
}

// Tampilkan film yang cocok dengan kata kunci memakai disp_film.
// Caranya: array film disalin, lalu judul film yang TIDAK cocok dikosongkan di salinan itu,
// jadi disp_film melewatinya dan nomor film tetap sama dengan nomor aslinya.
// Kata kunci kosong = tampilkan semua film. Mengembalikan jumlah film yang tampil.
int tampilkan_hasil_cari(const char *kunci)
{
    data_film hasil[MAKS_FILM];
    int jumlah = 0;

    for (int i = 0; i < MAKS_FILM; i++)
    {
        hasil[i] = film[i];
        if (strlen(film[i].judul) == 0)
        {
            continue; // slot film kosong
        }
        if (strlen(kunci) == 0 || film_cocok(&film[i], kunci))
        {
            jumlah++;
        }
        else
        {
            hasil[i].judul[0] = '\0'; // sembunyikan film yang tidak cocok
        }
    }

    if (strlen(kunci) > 0 && jumlah == 0)
    {
        judul("LIST FILM NGAWIFLIX");
        printf(" %sFilm \"%s\" tidak ditemukan.%s\n", CLR_RED, kunci, CLR_RESET);
    }
    else
    {
        disp_film(hasil);
        if (strlen(kunci) > 0)
        {
            printf(" %sHasil pencarian \"%s\": %d film%s\n", CLR_GREEN, kunci, jumlah, CLR_RESET);
        }
    }
    if (strlen(kunci) > 0)
    {
        printf(" %s(kosongkan lalu Enter untuk lihat semua film)%s\n", CLR_GRAY, CLR_RESET);
    }
    return jumlah;
}

// MENU 1: lihat daftar film + fitur cari.
// Ketik kata kunci untuk mencari, Enter kosong = tampilkan semua lagi, 0 = kembali ke menu.
void lihat_film(void)
{
    char kunci[30] = "", input[30];

    while (1)
    {
        system("cls");
        if (tampilkan_hasil_cari(kunci) == 0 && strlen(kunci) == 0)
        {
            tekan_enter(); // belum ada film sama sekali
            return;
        }

        printf("\n %sCari berdasarkan judul / genre / author%s\n", CLR_GRAY, CLR_RESET);
        judul("CARI FILM");
        format_input_teks("Kata kunci (0 = kembali)", input, sizeof(input));
        if (strcmp(input, "0") == 0)
        {
            return;
        }
        strcpy(kunci, input);
    }
}

// ==========================================
// MENU 2: PESAN TIKET FILM
// ==========================================
// Alur : pilih film (disp_film + fitur cari film)
//        -> pilih tanggal, daftarnya otomatis mulai hari ini (menu + format_input)
//        -> pilih jam tayang (menu + format_input)
//        -> isi nama, tipe & jumlah tiket (menu + format_input)
//        -> pilih kursi di denah (format_bioskop)
//        -> ringkasan harga + konfirmasi bayar
//        -> simpan ke file & tampilkan e-tiket
// File : film.dat  -> data film, dimuat saat program mulai
//        kursi.dat -> status kursi per tanggal, film & jam (muat_kursi / simpan_kursi)
//        tiket.dat -> riwayat semua pesanan               (simpan_tiket)

// ---------- Helper tampilan ----------

// Cetak 1 baris info "Label : nilai" (gaya sama dengan disp_film & format_bioskop)
void baris_info(const char *label, const char *nilai)
{
    printf(" %s%-13s :%s %s%s%s\n", CLR_GRAY, label, CLR_RESET, CLR_WHITE, nilai, CLR_RESET);
}

// Ubah angka jadi format rupiah, contoh: 540000 -> "Rp 540.000"
void format_rupiah(int nilai, char *hasil)
{
    char angka[16];
    int len, j;

    snprintf(angka, sizeof(angka), "%d", nilai);
    len = (int)strlen(angka);

    strcpy(hasil, "Rp ");
    j = 3;
    for (int i = 0; i < len; i++)
    {
        hasil[j++] = angka[i];
        int sisa_digit = len - i - 1;
        if (sisa_digit > 0 && sisa_digit % 3 == 0)
        {
            hasil[j++] = '.'; // titik pemisah ribuan
        }
    }
    hasil[j] = '\0';
}

// Input teks (string) di dalam tabel -> tampilannya sama dengan format_input.
// Spasi di awal & akhir dibuang. Cek isinya dilakukan pemanggil (pakai tolak_input).
void format_input_teks(const char *label, char *hasil, int ukuran)
{
    int col = (int)strlen(label) + 6;    // posisi kursor tepat setelah "|  <label> : "
    int sisa_spasi = UI_WIDTH - col - 1; // sisa ruang sampai garis '|' kanan
    char buf[64];
    int awal = 0, akhir;

    // 1. gambar baris input + garis penutup, lalu pindahkan kursor ke dalam kotak
    printf("%s|%s  %s%s : %s%*s%s|%s\n",
           CLR_CYAN, CLR_RESET,
           CLR_YELLOW, label, CLR_WHITE,
           sisa_spasi, "",
           CLR_CYAN, CLR_RESET);
    garis('=', UI_WIDTH, CLR_CYAN);
    printf("\033[2A\033[%dC", col);
    fflush(stdout);

    // 2. baca 1 baris input
    if (fgets(buf, sizeof(buf), stdin) == NULL)
    {
        buf[0] = '\0';
    }
    else if (strchr(buf, '\n') == NULL)
    {
        bersihkan_buffer(); // input kepanjangan -> buang sisanya
    }
    buf[strcspn(buf, "\r\n")] = '\0';

    // 3. buang spasi di awal & akhir
    while (buf[awal] == ' ')
    {
        awal++;
    }
    akhir = (int)strlen(buf) - 1;
    while (akhir >= awal && buf[akhir] == ' ')
    {
        akhir--;
    }
    buf[akhir + 1] = '\0';

    strncpy(hasil, buf + awal, ukuran - 1);
    hasil[ukuran - 1] = '\0';

    printf("\033[1B\r"); // turun ke bawah garis penutup tabel (sama seperti format_input)
}

// Tampilkan pesan error di dalam kotak input yang BARU SAJA diisi (gaya sama dengan
// error di format_input), lalu hapus kotaknya supaya input bisa diulang di tempat yang sama.
// Dipakai kalau isi format_input / format_input_teks tidak lolos pengecekan tambahan.
void tolak_input(const char *pesan)
{
    printf("\033[1A\r"); // naik ke garis penutup kotak input
    printf("%s|%s  %s%-*s%s  %s|%s\n",
           CLR_CYAN, CLR_RESET,
           CLR_RED, UI_WIDTH - 6, pesan, CLR_RESET,
           CLR_CYAN, CLR_RESET);
    garis('=', UI_WIDTH, CLR_CYAN);

    tekan_enter();
    hapus_area_bawah(4); // hapus 4 baris (input, error, garis, enter) -> siap input ulang
}

// ---------- Helper data kursi & file tiket ----------

// Hitung kursi yang masih kosong (0) pada 1 film
int hitung_kursi_kosong(int *kursi)
{
    int kosong = 0;
    for (int i = 0; i < JML_KURSI; i++)
    {
        if (kursi[i] == 0)
        {
            kosong++;
        }
    }
    return kosong;
}

// Cek jam tayang sudah lewat: hanya berlaku untuk hari ini (jam mulai <= jam sekarang)
int sudah_lewat(int idx_hari, int jam_mulai)
{
    return idx_hari == 0 && jam_mulai <= menit_sekarang();
}

// Hitung jam tayang 1 film di 1 tanggal yang masih bisa dipesan (belum lewat & ada kursi kosong)
int jadwal_tersedia(int idx_film, int idx_hari)
{
    int jadwal[MAKS_JADWAL], ada = 0;
    int n = buat_jadwal(film[idx_film].menit, jadwal);

    for (int j = 0; j < n; j++)
    {
        if (!sudah_lewat(idx_hari, jadwal[j]) &&
            hitung_kursi_kosong(kursiHarian[idx_hari].kursi[idx_film][j]) > 0)
        {
            ada++;
        }
    }
    return ada;
}

// Hitung jam tayang 1 film yang masih bisa dipesan di semua pilihan tanggal
int film_tersedia(int idx_film)
{
    int total = 0;
    for (int h = 0; h < JML_HARI; h++)
    {
        total += jadwal_tersedia(idx_film, h);
    }
    return total;
}

// Muat denah kursi dari kursi.dat, lalu cocokkan dengan pilihan tanggal (mulai hari ini).
// Data tanggal yang sudah lewat otomatis dibuang, tanggal baru mulai dengan kursi kosong.
void muat_kursi_harian(void)
{
    data_kursi_harian dari_file[JML_HARI];

    memset(dari_file, 0, sizeof(dari_file));
    // isinya int semua (1 kode tanggal + 10 film x 6 jam x 30 kursi per hari) -> pakai muat_kursi
    muat_kursi((int *)dari_file, JML_HARI * (int)(sizeof(data_kursi_harian) / sizeof(int)));

    memset(kursiHarian, 0, sizeof(kursiHarian));
    for (int h = 0; h < JML_HARI; h++)
    {
        kursiHarian[h].tanggal = kode_tanggal(ambil_tanggal(h));
        for (int f = 0; f < JML_HARI; f++)
        {
            if (dari_file[f].tanggal == kursiHarian[h].tanggal)
            {
                kursiHarian[h] = dari_file[f]; // tanggalnya sama -> pakai denah dari file
            }
        }
    }
}

// Simpan denah kursi semua pilihan tanggal ke kursi.dat (pakai simpan_kursi karena isinya int semua)
void simpan_kursi_harian(void)
{
    simpan_kursi((int *)kursiHarian, JML_HARI * (int)(sizeof(data_kursi_harian) / sizeof(int)));
}

// Kosongkan lagi kursi yang tadi dipilih (dipakai kalau pesanan dibatalkan)
void lepas_kursi(int *kursi, int idx_dipilih[], int jumlah)
{
    for (int i = 0; i < jumlah; i++)
    {
        kursi[idx_dipilih[i]] = 0;
    }
}

// Tambahkan 1 pesanan di akhir tiket.dat
void simpan_tiket(const data_tiket *t)
{
    FILE *fp = fopen(NAMA_FILE_TIKET, "ab"); // ab = append binary (tambah di akhir file)
    if (fp == NULL)
    {
        printf("%sGagal menyimpan data tiket!%s\n", CLR_RED, CLR_RESET);
        return;
    }
    fwrite(t, sizeof(data_tiket), 1, fp);
    fclose(fp);
}

// Hitung jumlah pesanan di tiket.dat (dipakai untuk nomor kode booking)
int hitung_tiket(void)
{
    data_tiket tmp;
    int jumlah = 0;
    FILE *fp = fopen(NAMA_FILE_TIKET, "rb");
    if (fp == NULL)
    {
        return 0; // belum ada pesanan sama sekali
    }
    while (fread(&tmp, sizeof(data_tiket), 1, fp) == 1)
    {
        jumlah++;
    }
    fclose(fp);
    return jumlah;
}

// Cetak detail tiket: dipakai untuk ringkasan sebelum bayar & e-tiket sesudah bayar.
// (Menu 3 / riwayat juga bisa pakai fungsi ini untuk menampilkan tiap pesanan)
void cetak_tiket(const data_tiket *t, const char *judul_halaman)
{
    char teks[64], rp[20], label[24];

    judul(judul_halaman);
    if (strlen(t->kode) > 0)
    { // kode & waktu baru ada setelah dibayar
        baris_info("Kode Booking", t->kode);
        baris_info("Waktu Pesan", t->waktu);
    }
    baris_info("Nama Pemesan", t->nama);
    baris_info("Judul Film", t->judul);
    baris_info("Hari/Tanggal", t->tanggal);
    baris_info("Jam Tayang", t->jam_tayang);
    baris_info("Tipe Tiket", t->tipe);

    teks[0] = '\0'; // gabungkan kode kursi -> "A1, A2, A3"
    for (int i = 0; i < t->jumlah; i++)
    {
        if (i > 0)
        {
            strcat(teks, ", ");
        }
        strcat(teks, t->kursi[i]);
    }
    baris_info("Kursi", teks);
    garis('-', UI_WIDTH, CLR_GRAY);

    format_rupiah(t->harga_satuan, rp);
    snprintf(teks, sizeof(teks), "%d x %s", t->jumlah, rp);
    baris_info("Harga Tiket", teks);

    format_rupiah(t->subtotal, rp);
    baris_info("Subtotal", rp);

    if (t->diskon > 0)
    {
        format_rupiah(t->subtotal - t->total, rp);
        snprintf(label, sizeof(label), "Diskon %d%%", t->diskon);
        snprintf(teks, sizeof(teks), "- %s", rp);
        baris_info(label, teks);
    }
    else
    {
        baris_info("Diskon", "Rp 0");
    }
    garis('-', UI_WIDTH, CLR_GRAY);

    format_rupiah(t->total, rp);
    printf(" %s%-13s :%s %s%s%s\n", CLR_BOLD CLR_YELLOW, "TOTAL BAYAR", CLR_RESET, CLR_BOLD CLR_GREEN, rp, CLR_RESET);
    garis('=', UI_WIDTH, CLR_CYAN);
}

// ---------- Langkah-langkah pesan tiket ----------

// Langkah 1: tampilkan daftar film (disp_film) lalu pilih nomor film.
// Bisa sambil mencari: kalau yang diketik bukan angka, daftar film disaring (fitur cari).
// Mengembalikan indeks film (0..9), atau -1 kalau user pilih kembali.
int pilih_film_tiket(void)
{
    char kunci[30] = "", input[30];
    int idx;

    while (1)
    {
        system("cls");
        if (tampilkan_hasil_cari(kunci) == 0 && strlen(kunci) == 0)
        {
            tekan_enter(); // belum ada film sama sekali
            return -1;
        }

        printf("\n %sKetik nomor film untuk memilih film\n dan ketik judul/genre untuk cari film%s\n", CLR_GRAY, CLR_RESET);
        judul("PILIH FILM YANG MAU DITONTON");
        while (1)
        {
            format_input_teks("Nomor / judul (0 = kembali)", input, sizeof(input));

            if (!semua_angka(input))
            { // huruf / kosong -> cari film (kosong = semua film)
                strcpy(kunci, input);
                break; // gambar ulang daftar film sesuai hasil cari
            }

            // angka -> pilih nomor film (maks 2 digit, karena film paling banyak 10)
            idx = (strlen(input) <= 2) ? atoi(input) - 1 : -2;
            if (idx == -1)
            {
                return -1; // 0 = kembali
            }
            if (idx < 0 || idx >= MAKS_FILM || strlen(film[idx].judul) == 0)
            {
                tolak_input("Film nomor itu tidak tersedia!");
            }
            else if (film_tersedia(idx) == 0)
            {
                tolak_input("Semua jadwal film ini sudah penuh!");
            }
            else
            {
                return idx;
            }
        }
    }
}

// Langkah 2: pilih tanggal nonton pakai menu + format_input.
// Daftar tanggal otomatis berganti tiap hari: mulai hari ini sampai JML_HARI hari ke depan.
// Tanggal yang dipilih disimpan ke tiket, contoh "Selasa, 08 Desember 2026".
// Mengembalikan indeks hari (0 = hari ini, 1 = besok, dst.), atau -1 kalau mau ganti film.
int pilih_tanggal_tiket(data_tiket *t, int idx_film)
{
    char opsi_teks[JML_HARI][48], teks_tgl[32];
    const char *opsi[JML_HARI];
    int pil;

    // susun pilihan menu, contoh: "Senin, 07 Desember (hari ini)", "Selasa, 08 Desember", ...
    for (int h = 0; h < JML_HARI; h++)
    {
        format_tanggal(ambil_tanggal(h), teks_tgl, 0);
        if (h == 0)
        {
            snprintf(opsi_teks[h], sizeof(opsi_teks[h]), "%s (hari ini)", teks_tgl);
        }
        else
        {
            snprintf(opsi_teks[h], sizeof(opsi_teks[h]), "%s", teks_tgl);
        }
        opsi[h] = opsi_teks[h];
    }

    printf("\n");
    menu("PILIH TANGGAL NONTON", opsi, JML_HARI);
    while (1)
    {
        pil = format_input("Tanggal (0 = ganti film)", 0, JML_HARI);
        if (pil == 0)
        {
            return -1;
        }
        if (jadwal_tersedia(idx_film, pil - 1) == 0)
        { // semua jam lewat / penuh
            tolak_input("Tidak ada jam tayang yang tersedia!");
            continue;
        }

        format_tanggal(ambil_tanggal(pil - 1), t->tanggal, 1);
        return pil - 1;
    }
}

// Langkah 3: tampilkan jam tayang film di tanggal yang dipilih (menu) lalu pilih jamnya.
// Jam yang dipilih disimpan ke tiket, contoh "14:00 - 17:18".
// Mengembalikan indeks jam tayang, atau -1 kalau user mau ganti film.
int pilih_jadwal_tiket(data_tiket *t, int idx_film, int idx_hari)
{
    int jadwal[MAKS_JADWAL], pil, sisa;
    int n = buat_jadwal(film[idx_film].menit, jadwal);
    char opsi_teks[MAKS_JADWAL][48], mulai[8], selesai[8];
    const char *opsi[MAKS_JADWAL];

    // susun pilihan menu, contoh: "14:00 - 17:18  (sisa 27 kursi)"
    for (int i = 0; i < n; i++)
    {
        format_jam(jadwal[i], mulai);
        format_jam(jadwal[i] + film[idx_film].menit, selesai); // jam selesai = mulai + durasi
        sisa = hitung_kursi_kosong(kursiHarian[idx_hari].kursi[idx_film][i]);
        if (sudah_lewat(idx_hari, jadwal[i]))
        {
            snprintf(opsi_teks[i], sizeof(opsi_teks[i]), "%s - %s  (sudah lewat)", mulai, selesai);
        }
        else if (sisa == 0)
        {
            snprintf(opsi_teks[i], sizeof(opsi_teks[i]), "%s - %s  (PENUH)", mulai, selesai);
        }
        else
        {
            snprintf(opsi_teks[i], sizeof(opsi_teks[i]), "%s - %s  (sisa %d kursi)", mulai, selesai, sisa);
        }
        opsi[i] = opsi_teks[i];
    }

    printf("\n");
    menu("PILIH JAM TAYANG", opsi, n);
    while (1)
    {
        pil = format_input("Jam tayang (0 = ganti film)", 0, n);
        if (pil == 0)
        {
            return -1;
        }
        if (sudah_lewat(idx_hari, jadwal[pil - 1]))
        {
            tolak_input("Jam tayang ini sudah lewat!");
            continue;
        }
        if (hitung_kursi_kosong(kursiHarian[idx_hari].kursi[idx_film][pil - 1]) == 0)
        {
            tolak_input("Jam tayang ini sudah penuh!");
            continue;
        }

        format_jam(jadwal[pil - 1], mulai);
        format_jam(jadwal[pil - 1] + film[idx_film].menit, selesai);
        snprintf(t->jam_tayang, sizeof(t->jam_tayang), "%s - %s", mulai, selesai);
        return pil - 1;
    }
}

// Langkah 4: isi nama pemesan, tipe tiket (Regular/VIP), dan jumlah tiket
void isi_detail_tiket(data_tiket *t, int idx, int *kursi)
{
    char teks[48], label[32], rp_reg[20], rp_vip[20], opsi_reg[48], opsi_vip[48];
    int sisa = hitung_kursi_kosong(kursi);
    int maks = (sisa < MAKS_TIKET) ? sisa : MAKS_TIKET; // tidak boleh lebih dari sisa kursi

    strcpy(t->judul, film[idx].judul);

    system("cls");
    judul("DETAIL PEMESANAN TIKET");
    baris_info("Judul Film", film[idx].judul);
    baris_info("Hari/Tanggal", t->tanggal);
    baris_info("Jam Tayang", t->jam_tayang);
    snprintf(teks, sizeof(teks), "%d dari %d kursi", sisa, JML_KURSI);
    baris_info("Sisa Kursi", teks);
    snprintf(teks, sizeof(teks), "Diskon %d%% min. beli %d tiket", PERSEN_DISKON, MIN_TIKET_DISKON);
    baris_info("Promo", teks);
    garis('=', UI_WIDTH, CLR_CYAN);

    // a. nama pemesan (tidak boleh kosong)
    while (1)
    {
        format_input_teks("Nama pemesan", t->nama, sizeof(t->nama));
        if (strlen(t->nama) > 0)
        {
            break;
        }
        tolak_input("Nama pemesan tidak boleh kosong!");
    }

    // b. tipe tiket (harga mengikuti film yang dipilih)
    format_rupiah(film[idx].harga_regular, rp_reg);
    format_rupiah(film[idx].harga_vip, rp_vip);
    snprintf(opsi_reg, sizeof(opsi_reg), "Regular  -  %s / tiket", rp_reg);
    snprintf(opsi_vip, sizeof(opsi_vip), "VIP      -  %s / tiket", rp_vip);
    const char *opsi_tipe[] = {opsi_reg, opsi_vip};

    printf("\n");
    menu("PILIH TIPE TIKET", opsi_tipe, 2);
    if (format_input("Tipe tiket", 1, 2) == 1)
    {
        strcpy(t->tipe, "Regular");
        t->harga_satuan = film[idx].harga_regular;
    }
    else
    {
        strcpy(t->tipe, "VIP");
        t->harga_satuan = film[idx].harga_vip;
    }

    // c. jumlah tiket
    snprintf(label, sizeof(label), "Jumlah tiket (maks %d)", maks);
    t->jumlah = format_input(label, 1, maks);
}

// Langkah 5: pilih kursi satu per satu di denah bioskop (format_bioskop).
// Kursi yang dipilih langsung ditandai terisi di memori, tapi BARU disimpan ke file setelah bayar.
// Mengembalikan 1 kalau semua kursi sudah dipilih, 0 kalau user batal (ketik 0).
int pilih_kursi_tiket(data_tiket *t, int idx_film, int *kursi, int idx_dipilih[])
{
    char label[48], status[48], teks_jam[64], input[16], pesan[64];

    for (int i = 0; i < t->jumlah; i++)
    {
        system("cls");
        format_bioskop(kursi, film[idx_film]);

        // status kursi yang sudah dipilih, contoh: "Dipilih (2/3): A1, A2"
        snprintf(status, sizeof(status), "Dipilih (%d/%d): ", i, t->jumlah);
        if (i == 0)
        {
            strcat(status, "-");
        }
        for (int j = 0; j < i; j++)
        {
            if (j > 0)
            {
                strcat(status, ", ");
            }
            strcat(status, t->kursi[j]);
        }
        snprintf(teks_jam, sizeof(teks_jam), "%s | %s", t->tanggal, t->jam_tayang);
        teks_tengah(teks_jam, UI_WIDTH, CLR_YELLOW);
        teks_tengah(status, UI_WIDTH, CLR_GREEN);
        garis('=', UI_WIDTH, CLR_CYAN);

        snprintf(label, sizeof(label), "Kursi ke-%d (0 = batal)", i + 1);
        while (1)
        {
            char baris;
            int kolom, idx;

            format_input_teks(label, input, sizeof(input));

            if (strcmp(input, "0") == 0)
            { // batal -> kursi yang sudah dipilih dikosongkan lagi
                lepas_kursi(kursi, idx_dipilih, i);
                return 0;
            }
            if (sscanf(input, " %c%d", &baris, &kolom) != 2)
            {
                tolak_input("Format salah! Contoh: A1");
                continue;
            }
            baris = toupper((unsigned char)baris);
            if (baris < 'A' || baris > 'E' || kolom < 1 || kolom > 6)
            { // studio 5 baris x 6 kolom
                tolak_input("Kursi tidak ada! Pilih A1 - E6.");
                continue;
            }
            idx = convert(baris, kolom);
            if (kursi[idx] != 0)
            {
                snprintf(pesan, sizeof(pesan), "Kursi %c%d sudah terisi! Pilih yang lain.", baris, kolom);
                tolak_input(pesan);
                continue;
            }

            kursi[idx] = 1; // tandai terisi
            idx_dipilih[i] = idx;
            t->kursi[i][0] = baris; // simpan kode kursi, contoh "A1"
            t->kursi[i][1] = (char)('0' + kolom);
            t->kursi[i][2] = '\0';
            break;
        }
    }
    return 1;
}

// Langkah 6: hitung harga -> subtotal = jumlah tiket x harga normal, lalu diskon (fungsi discount)
void hitung_harga_tiket(data_tiket *t)
{
    t->subtotal = t->jumlah * t->harga_satuan;

    if (t->jumlah >= MIN_TIKET_DISKON)
    {
        t->diskon = PERSEN_DISKON;
        t->total = (int)(discount((float)t->subtotal, PERSEN_DISKON) + 0.5f); // dibulatkan
    }
    else
    {
        t->diskon = 0;
        t->total = t->subtotal;
    }
}

// MENU 2: gabungan semua langkah di atas
void pesan_tiket(void)
{
    data_tiket t;
    int idx_film, idx_hari, idx_jadwal, idx_dipilih[MAKS_TIKET] = {0};
    int *kursi;
    const char *opsi_konfirmasi[] = {"Bayar & Cetak Tiket", "Batalkan Pesanan"};

    memset(&t, 0, sizeof(t));

    // 0. muat denah kursi terbaru dari kursi.dat
    muat_kursi_harian();

    // 1-3. pilih film -> tanggal -> jam tayang (ketik 0 = balik ke daftar film)
    while (1)
    {
        idx_film = pilih_film_tiket();
        if (idx_film == -1)
        {
            return;
        }
        idx_hari = pilih_tanggal_tiket(&t, idx_film);
        if (idx_hari == -1)
        {
            continue;
        }
        idx_jadwal = pilih_jadwal_tiket(&t, idx_film, idx_hari);
        if (idx_jadwal != -1)
        {
            break;
        }
    }
    kursi = kursiHarian[idx_hari].kursi[idx_film][idx_jadwal]; // denah kursi tanggal, film & jam ini

    // 4. nama, tipe & jumlah tiket
    isi_detail_tiket(&t, idx_film, kursi);

    // 5. pilih kursi
    if (pilih_kursi_tiket(&t, idx_film, kursi, idx_dipilih) == 0)
    {
        printf("%s Pemesanan dibatalkan.%s\n", CLR_YELLOW, CLR_RESET);
        tekan_enter();
        return;
    }

    // 6. hitung harga & tampilkan ringkasan
    hitung_harga_tiket(&t);
    system("cls");
    cetak_tiket(&t, "RINGKASAN PESANAN");

    // 7. konfirmasi pembayaran
    printf("\n");
    menu("KONFIRMASI PEMBAYARAN", opsi_konfirmasi, 2);
    if (format_input("Pilihan Anda", 1, 2) == 2)
    {
        lepas_kursi(kursi, idx_dipilih, t.jumlah);
        printf("%s Pesanan dibatalkan, kursi dikembalikan.%s\n", CLR_YELLOW, CLR_RESET);
        tekan_enter();
        return;
    }

    // 8. lengkapi waktu & kode booking, lalu simpan ke file
    time_t sekarang = time(NULL);
    strftime(t.waktu, sizeof(t.waktu), "%d/%m/%Y %H:%M", localtime(&sekarang));
    snprintf(t.kode, sizeof(t.kode), "NGW-%04d", hitung_tiket() + 1);

    simpan_kursi_harian();
    simpan_tiket(&t);

    // 9. tampilkan e-tiket
    system("cls");
    cetak_tiket(&t, "E-TIKET NGAWIFLIX");
    printf(" %sPembayaran berhasil! Tiket sudah tersimpan.%s\n", CLR_GREEN, CLR_RESET);
    printf(" %sCek lagi di menu 3 (Lihat Riwayat Pemesanan).%s\n", CLR_GRAY, CLR_RESET);
    tekan_enter();
}

// ==========================================
// MENU 3: LIHAT RIWAYAT PEMESANAN
// ==========================================
// Alur : baca semua pesanan dari tiket.dat -> saring (cari) -> urutkan (merge sort) -> tampilkan
//        -> menu: detail / cari / urutkan / ubah / batalkan / cetak invoice
// CRUD : Create = pesan_tiket (menu 2)
//        Read   = daftar riwayat & detail tiket (cetak_tiket)
//        Update = ubah nama pemesan / tipe tiket (harga dihitung ulang pakai hitung_harga_tiket)
//        Delete = batalkan pesanan (kursi dikembalikan ke kursi.dat)
// File : tiket.dat   -> dibaca semua ke memori (malloc), ditulis ulang setelah ubah / batal
//        kursi.dat   -> kursi dikosongkan lagi waktu pesanan dibatalkan
//        (invoice juga dibuat dari data tiket.dat yang dibaca)
// Cari : cari kata kunci (kode / nama / film / tanggal)  -> sequential search + mengandung()
//        cari kode booking (NGW-0003)                    -> binary search rekursif
// Urut : merge sort rekursif, 6 pilihan urutan (lihat NAMA_URUTAN)
//
// CATATAN: pesanan yang dibatalkan TIDAK dihapus fisik dari tiket.dat, tapi ditandai jumlah = 0
// dan disembunyikan dari riwayat. Alasannya: kode booking di pesan_tiket dibuat dari
// hitung_tiket() + 1. Kalau recordnya benar-benar dihapus, jumlah record berkurang dan kode
// booking baru bisa SAMA dengan kode yang pernah dipakai. Dengan cara ini kode selalu unik
// dan record di file tetap terurut naik berdasarkan kode (syarat binary search).

#define NAMA_FILE_SEMENTARA "tiket.tmp" // file sementara waktu menulis ulang tiket.dat
#define JML_URUTAN 6

const char *NAMA_URUTAN[JML_URUTAN] = {
    "Terbaru dulu", "Terlama dulu", "Total bayar termahal",
    "Total bayar termurah", "Nama pemesan (A-Z)", "Judul film (A-Z)"};

// ---------- File processing: baca & tulis ulang tiket.dat ----------

// Baca SEMUA pesanan di tiket.dat ke array di memori (malloc). Jumlah record dikembalikan lewat
// parameter. Hasilnya harus di-free() oleh pemanggil. NULL kalau belum ada pesanan.
data_tiket *muat_semua_tiket(int *jumlah)
{
    int n = hitung_tiket(); // pakai fungsi yang sudah ada
    data_tiket *arr;
    FILE *fp;

    *jumlah = 0;
    if (n == 0)
    {
        return NULL;
    }
    arr = (data_tiket *)malloc(n * sizeof(data_tiket));
    if (arr == NULL)
    {
        return NULL;
    }
    fp = fopen(NAMA_FILE_TIKET, "rb");
    if (fp == NULL)
    {
        free(arr);
        return NULL;
    }
    *jumlah = (int)fread(arr, sizeof(data_tiket), n, fp);
    fclose(fp);
    return arr;
}

// Tulis ulang seluruh isi tiket.dat dari array. Ditulis dulu ke file sementara, baru
// menggantikan file lama, supaya data lama tidak rusak kalau penulisan gagal di tengah jalan.
// Mengembalikan 1 kalau berhasil, 0 kalau gagal.
int simpan_semua_tiket(const data_tiket *arr, int jumlah)
{
    FILE *fp = fopen(NAMA_FILE_SEMENTARA, "wb");
    if (fp == NULL)
    {
        printf("%sGagal menyimpan data tiket!%s\n", CLR_RED, CLR_RESET);
        return 0;
    }
    if ((int)fwrite(arr, sizeof(data_tiket), jumlah, fp) != jumlah)
    {
        fclose(fp);
        remove(NAMA_FILE_SEMENTARA);
        printf("%sGagal menyimpan data tiket!%s\n", CLR_RED, CLR_RESET);
        return 0;
    }
    fclose(fp);

    remove(NAMA_FILE_TIKET); // di Windows rename() gagal kalau file tujuan masih ada
    if (rename(NAMA_FILE_SEMENTARA, NAMA_FILE_TIKET) != 0)
    {
        printf("%sGagal menyimpan data tiket!%s\n", CLR_RED, CLR_RESET);
        return 0;
    }
    return 1;
}

// ---------- Helper data tiket ----------

// Pesanan yang sudah dibatalkan ditandai jumlah = 0 (lihat catatan di atas)
int tiket_aktif(const data_tiket *t)
{
    return t->jumlah > 0;
}

// Cek 1 pesanan cocok dengan kata kunci (dicek di kode, nama, judul film, dan tanggal)
int tiket_cocok(const data_tiket *t, const char *kunci)
{
    return mengandung(t->kode, kunci) || mengandung(t->nama, kunci) ||
           mengandung(t->judul, kunci) || mengandung(t->tanggal, kunci);
}

// Cari tanggal nonton tiket di pilihan tanggal sekarang (0 = hari ini, 1 = besok, dst.).
// -1 kalau tidak ketemu, artinya tanggal nonton sudah lewat.
int cari_hari_tiket(const data_tiket *t)
{
    char teks_tgl[32];

    for (int h = 0; h < JML_HARI; h++)
    {
        format_tanggal(ambil_tanggal(h), teks_tgl, 1);
        if (strcmp(t->tanggal, teks_tgl) == 0)
        {
            return h;
        }
    }
    return -1;
}

// Cari indeks film dari judul di tiket (dipakai untuk harga film waktu tipe tiket diubah).
// -1 kalau filmnya sudah tidak ada.
int cari_film_tiket(const data_tiket *t)
{
    for (int f = 0; f < MAKS_FILM; f++)
    {
        if (strlen(film[f].judul) > 0 && strcmp(film[f].judul, t->judul) == 0)
        {
            return f;
        }
    }
    return -1;
}

// Cek jam tayang tiket sudah lewat (tanggal lewat, atau hari ini & jam mulai sudah lewat)
int tiket_sudah_lewat(const data_tiket *t)
{
    int hari = cari_hari_tiket(t);
    int jam, menit;

    if (hari == -1)
    {
        return 1;
    }
    if (sscanf(t->jam_tayang, "%d:%d", &jam, &menit) != 2)
    {
        return 1;
    }
    return sudah_lewat(hari, jam * 60 + menit); // fungsi yang sudah ada
}

// Kembalikan kursi milik 1 tiket ke denah kursi.dat (jadi kosong lagi).
// Film, tanggal & jam dicocokkan dari data di tiket. Mengembalikan 1 kalau berhasil.
int kembalikan_kursi_tiket(const data_tiket *t)
{
    int jadwal[MAKS_JADWAL], n;
    int idx_hari, idx_film = -1, idx_jadwal = -1;
    char jam[8];

    muat_kursi_harian();

    idx_hari = cari_hari_tiket(t);
    for (int f = 0; f < MAKS_FILM; f++)
    {
        if (strcmp(film[f].judul, t->judul) == 0)
        {
            idx_film = f;
        }
    }
    if (idx_hari == -1 || idx_film == -1)
    {
        return 0;
    }

    n = buat_jadwal(film[idx_film].menit, jadwal);
    for (int j = 0; j < n; j++)
    {
        format_jam(jadwal[j], jam);
        if (strncmp(t->jam_tayang, jam, 5) == 0)
        { // "14:00 - 17:18" -> cocokkan "14:00"
            idx_jadwal = j;
        }
    }
    if (idx_jadwal == -1)
    {
        return 0;
    }

    for (int i = 0; i < t->jumlah; i++)
    {
        int baris = t->kursi[i][0] - 'A';
        int kolom = t->kursi[i][1] - '0';
        if (baris >= 0 && baris < 5 && kolom >= 1 && kolom <= 6)
        {
            kursiHarian[idx_hari].kursi[idx_film][idx_jadwal][convert(t->kursi[i][0], kolom)] = 0;
        }
    }
    simpan_kursi_harian();
    return 1;
}

// ---------- Sorting: merge sort rekursif ----------
// Yang diurutkan adalah array indeks (urut[]), bukan array tiketnya. Jadi urutan record
// di tiket.dat tidak berubah, dan menu ubah / batal tetap tahu record mana yang dimaksud.

// Bandingkan teks tanpa peduli huruf besar / kecil (negatif: a dulu, positif: b dulu)
int banding_teks(const char *a, const char *b)
{
    int i = 0;

    while (a[i] != '\0' && b[i] != '\0')
    {
        int ca = tolower((unsigned char)a[i]);
        int cb = tolower((unsigned char)b[i]);
        if (ca != cb)
        {
            return ca - cb;
        }
        i++;
    }
    return tolower((unsigned char)a[i]) - tolower((unsigned char)b[i]);
}

// Bandingkan 2 pesanan (indeks a & b di array) sesuai mode urutan.
// Negatif / nol = a boleh tampil lebih dulu, positif = b lebih dulu.
int bandingkan_riwayat(const data_tiket *arr, int a, int b, int mode)
{
    switch (mode)
    {
    case 0:
        return b - a; // terbaru dulu (record paling akhir di file)
    case 1:
        return a - b; // terlama dulu
    case 2:
        return arr[b].total - arr[a].total; // total termahal dulu
    case 3:
        return arr[a].total - arr[b].total; // total termurah dulu
    case 4:
        return banding_teks(arr[a].nama, arr[b].nama);
    case 5:
        return banding_teks(arr[a].judul, arr[b].judul);
    }
    return 0;
}

// Gabungkan 2 bagian urut[kiri..tengah] dan urut[tengah+1..kanan] yang sudah terurut
void gabung_urut(const data_tiket *arr, int urut[], int tmp[], int kiri, int tengah, int kanan, int mode)
{
    int i = kiri, j = tengah + 1, k = kiri;

    while (i <= tengah && j <= kanan)
    {
        if (bandingkan_riwayat(arr, urut[i], urut[j], mode) <= 0)
        {
            tmp[k++] = urut[i++];
        }
        else
        {
            tmp[k++] = urut[j++];
        }
    }
    while (i <= tengah)
    {
        tmp[k++] = urut[i++];
    }
    while (j <= kanan)
    {
        tmp[k++] = urut[j++];
    }
    for (k = kiri; k <= kanan; k++)
    {
        urut[k] = tmp[k];
    }
}

// Merge sort: bagi dua -> urutkan kiri -> urutkan kanan -> gabung (stabil, O(n log n))
void merge_sort_riwayat(const data_tiket *arr, int urut[], int tmp[], int kiri, int kanan, int mode)
{
    if (kiri >= kanan)
    {
        return; // 0 atau 1 elemen -> sudah urut
    }
    int tengah = (kiri + kanan) / 2;

    merge_sort_riwayat(arr, urut, tmp, kiri, tengah, mode);
    merge_sort_riwayat(arr, urut, tmp, tengah + 1, kanan, mode);
    gabung_urut(arr, urut, tmp, kiri, tengah, kanan, mode);
}

// Susun daftar tampilan: ambil pesanan aktif yang cocok dengan kata kunci (kosong = semua),
// lalu urutkan sesuai mode. Hasilnya berupa indeks di urut[]. Mengembalikan jumlah yang tampil.
int susun_riwayat(const data_tiket *arr, int jumlah, const char *kunci, int mode, int urut[])
{
    int tampil = 0;
    int *tmp;

    for (int i = 0; i < jumlah; i++)
    {
        if (tiket_aktif(&arr[i]) && (strlen(kunci) == 0 || tiket_cocok(&arr[i], kunci)))
        {
            urut[tampil++] = i;
        }
    }

    if (tampil > 1)
    {
        tmp = (int *)malloc(tampil * sizeof(int));
        if (tmp != NULL)
        {
            merge_sort_riwayat(arr, urut, tmp, 0, tampil - 1, mode);
            free(tmp);
        }
    }
    return tampil;
}

// ---------- Searching: binary search kode booking ----------

// Ambil angka dari kode booking, contoh: "NGW-0003" -> 3 (huruf besar / kecil sama saja).
// Mengembalikan -1 kalau teksnya bukan kode booking.
int nomor_dari_kode(const char *kode)
{
    const char *awalan = "NGW-";
    int nomor = 0;

    if (strlen(kode) <= 4 || strlen(kode) > 10)
    {
        return -1;
    }
    for (int i = 0; i < 4; i++)
    {
        if (toupper((unsigned char)kode[i]) != awalan[i])
        {
            return -1;
        }
    }
    if (!semua_angka(kode + 4))
    { // fungsi yang sudah ada
        return -1;
    }
    for (int i = 4; kode[i] != '\0'; i++)
    {
        nomor = nomor * 10 + (kode[i] - '0');
    }
    return nomor;
}

// Binary search rekursif: cari record dengan nomor kode tertentu di arr[kiri..kanan].
// Bisa dipakai karena record di tiket.dat selalu terurut naik berdasarkan kode booking.
// Mengembalikan indeks di array, atau -1 kalau tidak ada.
int cari_biner_kode(const data_tiket *arr, int kiri, int kanan, int nomor)
{
    int tengah, nomor_tengah;

    if (kiri > kanan)
    {
        return -1;
    }
    tengah = (kiri + kanan) / 2;
    nomor_tengah = nomor_dari_kode(arr[tengah].kode);

    if (nomor_tengah == nomor)
    {
        return tengah;
    }
    if (nomor < nomor_tengah)
    {
        return cari_biner_kode(arr, kiri, tengah - 1, nomor);
    }
    return cari_biner_kode(arr, tengah + 1, kanan, nomor);
}

// ---------- Cek tiket.dat ----------

// Cek isi tiket.dat cocok dengan struct data_tiket versi ini. tiket.dat dari versi program lain
// (ukuran / urutan isi struct beda) terbaca acak di riwayat (nama kosong, harga & diskon aneh),
// dan pesanan baru ikut rusak karena ditambahkan di belakangnya.
// Mengembalikan 1 kalau aman (atau belum ada pesanan), 0 kalau tidak cocok.
int tiket_dat_valid(void)
{
    int jumlah = 0, valid = 1;
    long ukuran;
    data_tiket *arr;
    FILE *fp = fopen(NAMA_FILE_TIKET, "rb");

    if (fp == NULL)
    {
        return 1; // belum ada pesanan sama sekali
    }
    fseek(fp, 0, SEEK_END);
    ukuran = ftell(fp);
    fclose(fp);
    if (ukuran < 0 || ukuran % (long)sizeof(data_tiket) != 0)
    {
        return 0; // ukuran file bukan kelipatan ukuran 1 pesanan
    }

    arr = muat_semua_tiket(&jumlah);
    for (int i = 0; i < jumlah && valid; i++)
    {
        const data_tiket *t = &arr[i];
        // tiap pesanan: teks berakhiran '\0', kode urut (NGW-0001, NGW-0002, ...),
        // jumlah tiket 0 (dibatalkan) s/d MAKS_TIKET, tipe Regular / VIP
        if (memchr(t->kode, '\0', sizeof(t->kode)) == NULL ||
            memchr(t->waktu, '\0', sizeof(t->waktu)) == NULL ||
            memchr(t->nama, '\0', sizeof(t->nama)) == NULL ||
            memchr(t->judul, '\0', sizeof(t->judul)) == NULL ||
            memchr(t->tanggal, '\0', sizeof(t->tanggal)) == NULL ||
            memchr(t->jam_tayang, '\0', sizeof(t->jam_tayang)) == NULL ||
            memchr(t->tipe, '\0', sizeof(t->tipe)) == NULL ||
            nomor_dari_kode(t->kode) != i + 1 ||
            t->jumlah < 0 || t->jumlah > MAKS_TIKET ||
            (strcmp(t->tipe, "Regular") != 0 && strcmp(t->tipe, "VIP") != 0))
        {
            valid = 0;
        }
    }
    free(arr);
    return valid;
}

// ---------- Tampilan riwayat ----------

// Tampilkan daftar riwayat (yang sudah disaring & diurutkan). Gaya sama dengan disp_film.
// Harga per tiket yang tampil = harga waktu dipesan (tersimpan di tiket.dat), jadi pesanan lama
// tidak ikut berubah kalau admin mengganti harga film sesudahnya.
void tampilkan_riwayat(const data_tiket *arr, const int urut[], int tampil, const char *kunci, int mode)
{
    char teks[48], rp[20], rp_satuan[20];
    int total_bayar = 0;

    for (int i = 0; i < tampil; i++)
    {
        total_bayar += arr[urut[i]].total;
    }

    judul("RIWAYAT PEMESANAN TIKET");
    baris_info("Urutan", NAMA_URUTAN[mode]);
    if (strlen(kunci) > 0)
    {
        baris_info("Pencarian", kunci);
    }
    snprintf(teks, sizeof(teks), "%d pesanan", tampil);
    baris_info("Ditampilkan", teks);
    format_rupiah(total_bayar, rp);
    baris_info("Total Bayar", rp);
    garis('-', UI_WIDTH, CLR_GRAY);

    if (tampil == 0)
    {
        if (strlen(kunci) > 0)
        {
            printf(" %sPesanan \"%s\" tidak ditemukan.%s\n", CLR_RED, kunci, CLR_RESET);
        }
        else
        {
            printf(" %sBelum ada riwayat pemesanan.%s\n", CLR_RED, CLR_RESET);
        }
        return;
    }

    for (int i = 0; i < tampil; i++)
    {
        const data_tiket *t = &arr[urut[i]];

        format_rupiah(t->harga_satuan, rp_satuan);
        format_rupiah(t->total, rp);
        printf(" %s[%d]%s %s%s%s - %s%s%s\n", CLR_BOLD CLR_YELLOW, i + 1, CLR_RESET,
               CLR_BOLD CLR_WHITE, t->kode, CLR_RESET, CLR_WHITE, t->nama, CLR_RESET);
        printf("     %s%s%s\n", CLR_WHITE, t->judul, CLR_RESET);
        printf("     %s%s, %.5s%s\n", CLR_GRAY, t->tanggal, t->jam_tayang, CLR_RESET); // jam mulai saja
        // harga per tiket & total bayar ditulis terpisah supaya tidak tertukar
        printf("     %s%d tiket %s x %s%s\n", CLR_GRAY, t->jumlah, t->tipe, rp_satuan, CLR_RESET);
        if (t->diskon > 0)
        {
            printf("     %sTotal bayar%s %s%s%s %s(diskon %d%%)%s\n", CLR_GRAY, CLR_RESET,
                   CLR_WHITE, rp, CLR_RESET, CLR_GRAY, t->diskon, CLR_RESET);
        }
        else
        {
            printf("     %sTotal bayar%s %s%s%s\n", CLR_GRAY, CLR_RESET, CLR_WHITE, rp, CLR_RESET);
        }
        garis('-', UI_WIDTH, CLR_GRAY);
    }
}

// Pilih 1 pesanan: ketik nomor di daftar (1, 2, ...) ATAU kode booking (NGW-0003 -> binary search).
// Mengembalikan indeks record di array arr, atau -1 kalau user batal (ketik 0).
int pilih_riwayat(const data_tiket *arr, int jumlah, const int urut[], int tampil, const char *label)
{
    char input[30];

    while (1)
    {
        format_input_teks(label, input, sizeof(input));

        if (strcmp(input, "0") == 0)
        {
            return -1;
        }

        if (semua_angka(input))
        { // angka -> nomor urut di daftar
            int no = (strlen(input) <= 4) ? atoi(input) : -1;
            if (no >= 1 && no <= tampil)
            {
                return urut[no - 1];
            }
            tolak_input("Nomor pesanan tidak ada di daftar!");
        }
        else
        { // selain angka -> anggap kode booking, cari pakai binary search
            int nomor = nomor_dari_kode(input);
            int idx = (nomor > 0) ? cari_biner_kode(arr, 0, jumlah - 1, nomor) : -1;
            if (idx != -1 && tiket_aktif(&arr[idx]))
            {
                return idx;
            }
            tolak_input("Kode booking tidak ditemukan!");
        }
    }
}

// ---------- UPDATE: ubah pesanan ----------

// Ubah nama pemesan atau tipe tiket (Regular / VIP). Harga dihitung ulang kalau tipe berubah.
// Hanya bisa untuk tiket yang jam tayangnya belum lewat.
void ubah_pesanan(data_tiket *arr, int jumlah, const int urut[], int tampil)
{
    const char *opsi_ubah[] = {"Nama pemesan", "Tipe tiket (Regular / VIP)"};
    char baru[30], rp_reg[20], rp_vip[20], opsi_reg[48], opsi_vip[48];
    int idx, pil;

    printf("\n");
    judul("UBAH PESANAN");
    idx = pilih_riwayat(arr, jumlah, urut, tampil, "Nomor / kode (0 = batal)");
    if (idx == -1)
    {
        return;
    }
    if (tiket_sudah_lewat(&arr[idx]))
    {
        printf(" %sTiket %s sudah lewat jam tayang, tidak bisa diubah.%s\n", CLR_RED, arr[idx].kode, CLR_RESET);
        tekan_enter();
        return;
    }

    system("cls");
    cetak_tiket(&arr[idx], "DETAIL PESANAN");
    printf("\n");
    menu("YANG MAU DIUBAH?", opsi_ubah, 2);
    pil = format_input("Pilihan (0 = batal)", 0, 2);
    if (pil == 0)
    {
        return;
    }

    if (pil == 1)
    {
        // a. nama baru (tidak boleh kosong)
        while (1)
        {
            format_input_teks("Nama baru (0 = batal)", baru, sizeof(baru));
            if (strcmp(baru, "0") == 0)
            {
                return;
            }
            if (strlen(baru) > 0)
            {
                break;
            }
            tolak_input("Nama pemesan tidak boleh kosong!");
        }
        strcpy(arr[idx].nama, baru);
    }
    else
    {
        // b. tipe tiket baru -> subtotal, diskon & total dihitung ulang pakai harga film tiket ini
        int idx_film = cari_film_tiket(&arr[idx]);
        if (idx_film == -1)
        {
            printf(" %sFilm pesanan ini sudah tidak ada, tipe tidak bisa diubah.%s\n", CLR_RED, CLR_RESET);
            tekan_enter();
            return;
        }
        format_rupiah(film[idx_film].harga_regular, rp_reg);
        format_rupiah(film[idx_film].harga_vip, rp_vip);
        snprintf(opsi_reg, sizeof(opsi_reg), "Regular  -  %s / tiket", rp_reg);
        snprintf(opsi_vip, sizeof(opsi_vip), "VIP      -  %s / tiket", rp_vip);
        const char *opsi_tipe[] = {opsi_reg, opsi_vip};

        printf("\n");
        menu("PILIH TIPE TIKET BARU", opsi_tipe, 2);
        pil = format_input("Tipe baru (0 = batal)", 0, 2);
        if (pil == 0)
        {
            return;
        }
        if (strcmp(arr[idx].tipe, (pil == 1) ? "Regular" : "VIP") == 0)
        {
            printf(" %sTipe tiket tidak berubah.%s\n", CLR_YELLOW, CLR_RESET);
            tekan_enter();
            return;
        }
        if (pil == 1)
        {
            strcpy(arr[idx].tipe, "Regular");
            arr[idx].harga_satuan = film[idx_film].harga_regular;
        }
        else
        {
            strcpy(arr[idx].tipe, "VIP");
            arr[idx].harga_satuan = film[idx_film].harga_vip;
        }
        hitung_harga_tiket(&arr[idx]); // fungsi yang sudah ada
    }

    if (simpan_semua_tiket(arr, jumlah))
    {
        system("cls");
        cetak_tiket(&arr[idx], "PESANAN SETELAH DIUBAH");
        printf(" %sPesanan berhasil diubah.%s\n", CLR_GREEN, CLR_RESET);
    }
    tekan_enter();
}

// ---------- DELETE: batalkan pesanan ----------

// Batalkan 1 pesanan: kursinya dikosongkan lagi di kursi.dat, pesanannya ditandai batal di tiket.dat.
// Hanya bisa untuk tiket yang jam tayangnya belum lewat.
void batalkan_pesanan(data_tiket *arr, int jumlah, const int urut[], int tampil)
{
    const char *opsi_batal[] = {"Ya, batalkan pesanan", "Tidak, kembali"};
    data_tiket salinan;
    int idx;

    printf("\n");
    judul("BATALKAN PESANAN");
    idx = pilih_riwayat(arr, jumlah, urut, tampil, "Nomor / kode (0 = batal)");
    if (idx == -1)
    {
        return;
    }
    if (tiket_sudah_lewat(&arr[idx]))
    {
        printf(" %sTiket %s sudah lewat jam tayang, tidak bisa dibatalkan.%s\n", CLR_RED, arr[idx].kode, CLR_RESET);
        tekan_enter();
        return;
    }

    system("cls");
    cetak_tiket(&arr[idx], "PESANAN YANG AKAN DIBATALKAN");
    printf("\n");
    menu("YAKIN BATALKAN PESANAN?", opsi_batal, 2);
    if (format_input("Pilihan Anda", 1, 2) == 2)
    {
        return;
    }

    salinan = arr[idx];  // data kursi disimpan dulu, karena jumlah tiket akan di-nol-kan
    arr[idx].jumlah = 0; // tanda pesanan batal (lihat catatan di atas)
    if (!simpan_semua_tiket(arr, jumlah))
    {
        tekan_enter();
        return;
    }

    if (kembalikan_kursi_tiket(&salinan))
    {
        printf(" %sPesanan %s dibatalkan, kursi dikembalikan.%s\n", CLR_GREEN, salinan.kode, CLR_RESET);
    }
    else
    {
        printf(" %sPesanan %s dibatalkan, kursi tidak ditemukan di denah.%s\n", CLR_YELLOW, salinan.kode, CLR_RESET);
    }
    tekan_enter();
}

// ---------- Cetak invoice di layar ----------

// Tampilkan invoice 1 pesanan di layar (template sederhana)
void cetak_invoice(const data_tiket *t)
{
    char teks[64], rp[20], label[24];

    system("cls");
    judul("INVOICE BIOSKOP NGAWIFLIX");
    snprintf(teks, sizeof(teks), "INV-%s", t->kode); // contoh: INV-NGW-0003
    baris_info("No. Invoice", teks);
    baris_info("Tanggal", t->waktu);
    baris_info("Pemesan", t->nama);
    garis('-', UI_WIDTH, CLR_GRAY);

    baris_info("Film", t->judul);
    baris_info("Hari/Tanggal", t->tanggal);
    baris_info("Jam Tayang", t->jam_tayang);
    teks[0] = '\0'; // gabungkan kode kursi -> "A1, A2, A3"
    for (int i = 0; i < t->jumlah; i++)
    {
        if (i > 0)
        {
            strcat(teks, ", ");
        }
        strcat(teks, t->kursi[i]);
    }
    baris_info("Kursi", teks);
    garis('-', UI_WIDTH, CLR_GRAY);

    format_rupiah(t->harga_satuan, rp);
    snprintf(teks, sizeof(teks), "%d x Tiket %s @ %s", t->jumlah, t->tipe, rp);
    baris_info("Rincian", teks);
    format_rupiah(t->subtotal, rp);
    baris_info("Subtotal", rp);
    if (t->diskon > 0)
    {
        format_rupiah(t->subtotal - t->total, rp);
        snprintf(label, sizeof(label), "Diskon %d%%", t->diskon);
        snprintf(teks, sizeof(teks), "- %s", rp);
        baris_info(label, teks);
    }
    else
    {
        baris_info("Diskon", "Rp 0");
    }
    garis('-', UI_WIDTH, CLR_GRAY);

    format_rupiah(t->total, rp);
    printf(" %s%-13s :%s %s%s%s\n", CLR_BOLD CLR_YELLOW, "TOTAL BAYAR", CLR_RESET, CLR_BOLD CLR_GREEN, rp, CLR_RESET);
    baris_info("Status", "LUNAS");
    garis('=', UI_WIDTH, CLR_CYAN);
    teks_tengah("Terima kasih sudah memesan di Ngawiflix!", UI_WIDTH, CLR_GRAY);
    garis('=', UI_WIDTH, CLR_CYAN);
}

// ---------- MENU 3: gabungan semua fitur riwayat ----------

void riwayat_pesanan(void)
{
    const char *opsi[] = {"Lihat detail tiket", "Cari pesanan", "Urutkan pesanan", "Ubah pesanan",
                          "Batalkan pesanan", "Cetak invoice pemesanan", "Kembali ke menu utama"};
    char kunci[30] = "", input[30];
    int mode = 0, selesai = 0;

    while (!selesai)
    {
        int jumlah = 0, tampil = 0, pil, idx;
        data_tiket *arr = muat_semua_tiket(&jumlah); // ambil data terbaru dari tiket.dat
        int *urut = NULL;

        if (jumlah > 0)
        {
            urut = (int *)malloc(jumlah * sizeof(int));
            if (urut == NULL)
            {
                free(arr);
                printf("%sMemori tidak cukup!%s\n", CLR_RED, CLR_RESET);
                tekan_enter();
                return;
            }
            tampil = susun_riwayat(arr, jumlah, kunci, mode, urut);
        }

        system("cls");
        tampilkan_riwayat(arr, urut, tampil, kunci, mode);
        printf("\n");
        menu("MENU RIWAYAT", opsi, 7);
        pil = format_input("Pilihan Anda", 1, 7);

        switch (pil)
        {
        case 1: // READ: detail 1 tiket
            if (tampil == 0)
            {
                printf(" %sTidak ada pesanan pada daftar.%s\n", CLR_YELLOW, CLR_RESET);
                tekan_enter();
                break;
            }
            printf("\n");
            judul("DETAIL TIKET");
            idx = pilih_riwayat(arr, jumlah, urut, tampil, "Nomor / kode (0 = batal)");
            if (idx != -1)
            {
                system("cls");
                cetak_tiket(&arr[idx], "DETAIL TIKET"); // fungsi yang sudah ada
                tekan_enter();
            }
            break;

        case 2: // SEARCH: kata kunci (kosong = tampilkan semua lagi)
            printf("\n %sCari berdasarkan kode / nama / film / tanggal%s\n", CLR_GRAY, CLR_RESET);
            judul("CARI PESANAN");
            format_input_teks("Kata kunci (kosong = semua)", input, sizeof(input));
            strcpy(kunci, input);
            break;

        case 3: // SORT: pilih urutan
            system("cls");
            menu("URUTKAN PESANAN", NAMA_URUTAN, JML_URUTAN);
            pil = format_input("Urutkan (0 = batal)", 0, JML_URUTAN);
            if (pil != 0)
            {
                mode = pil - 1;
            }
            break;

        case 4: // UPDATE
            if (tampil == 0)
            {
                printf(" %sTidak ada pesanan yang bisa diubah.%s\n", CLR_YELLOW, CLR_RESET);
                tekan_enter();
            }
            else
            {
                ubah_pesanan(arr, jumlah, urut, tampil);
            }
            break;

        case 5: // DELETE
            if (tampil == 0)
            {
                printf(" %sTidak ada pesanan yang bisa dibatalkan.%s\n", CLR_YELLOW, CLR_RESET);
                tekan_enter();
            }
            else
            {
                batalkan_pesanan(arr, jumlah, urut, tampil);
            }
            break;

        case 6: // cetak invoice 1 pesanan
            if (tampil == 0)
            {
                printf(" %sTidak ada pesanan untuk dicetak.%s\n", CLR_YELLOW, CLR_RESET);
                tekan_enter();
                break;
            }
            printf("\n");
            judul("CETAK INVOICE");
            idx = pilih_riwayat(arr, jumlah, urut, tampil, "Nomor / kode (0 = batal)");
            if (idx != -1)
            {
                cetak_invoice(&arr[idx]);
                tekan_enter();
            }
            break;

        case 7:
            selesai = 1;
            break;
        }

        free(arr);
        free(urut);
    }
}

// ==========================================
// ROLE ADMIN: LOGIN & KELOLA DATA
// ==========================================
// Alur : pilih role Admin -> login (username & password, salah maks 3x)
//        -> menu admin: lihat film / tambah / edit / hapus film / kelola pesanan
// File : film.dat  -> ditulis ulang tiap film ditambah, diedit (termasuk harga tiketnya),
//                     atau dihapus (simpan_film)
//        kursi.dat -> denah kursi film yang dihapus / diganti durasinya dikosongkan
//        tiket.dat -> judul film di pesanan ikut diganti kalau judul filmnya diedit
// Aturan: film yang masih punya pesanan aktif (jam tayang belum lewat) tidak bisa dihapus
//         dan durasinya tidak bisa diubah, supaya kursi & jam tayang pesanan itu tidak kacau.
//         Batalkan dulu pesanannya lewat menu Kelola Pesanan Tiket.

// ---------- Login ----------

// Input password di dalam tabel (tampilan sama dengan format_input_teks), tapi huruf yang
// diketik disembunyikan jadi '*'. Pakai _getch() dari conio.h supaya ketikan tidak tampil.
void format_input_password(const char *label, char *hasil, int ukuran)
{
    int col = (int)strlen(label) + 6;    // posisi kursor tepat setelah "|  <label> : "
    int sisa_spasi = UI_WIDTH - col - 1; // sisa ruang sampai garis '|' kanan
    int len = 0;

    // 1. gambar baris input + garis penutup, lalu pindahkan kursor ke dalam kotak
    printf("%s|%s  %s%s : %s%*s%s|%s\n",
           CLR_CYAN, CLR_RESET,
           CLR_YELLOW, label, CLR_WHITE,
           sisa_spasi, "",
           CLR_CYAN, CLR_RESET);
    garis('=', UI_WIDTH, CLR_CYAN);
    printf("\033[2A\033[%dC", col);
    fflush(stdout);

    // 2. baca huruf satu per satu sampai Enter
    while (1)
    {
        int c = _getch();

        if (c == '\r' || c == '\n' || c == EOF)
        {
            break;
        }
        if (c == 0 || c == 224)
        { // tombol khusus (panah, F1, dll.) -> buang kode keduanya
            _getch();
            continue;
        }
        if (c == '\b')
        { // backspace -> hapus 1 huruf terakhir
            if (len > 0)
            {
                len--;
                printf("\b \b");
                fflush(stdout);
            }
            continue;
        }
        if (isprint(c) && len < ukuran - 1)
        {
            hasil[len++] = (char)c;
            putchar('*');
            fflush(stdout);
        }
    }
    hasil[len] = '\0';

    printf("\033[2B\r"); // Enter tidak tercetak, jadi turun 2 baris ke bawah garis penutup tabel
}

// Login admin: username & password harus sama dengan ADMIN_USERNAME & ADMIN_PASSWORD.
// Mengembalikan 1 kalau berhasil, 0 kalau salah MAKS_LOGIN kali atau user pilih kembali.
int login_admin(void)
{
    char username[30], password[30], pesan[48];

    system("cls");
    judul("LOGIN ADMIN NGAWIFLIX");
    printf(" %sMasukkan username & password admin.%s\n", CLR_GRAY, CLR_RESET);
    garis('=', UI_WIDTH, CLR_CYAN);

    for (int coba = 1; coba <= MAKS_LOGIN; coba++)
    {
        format_input_teks("Username (0 = kembali)", username, sizeof(username));
        if (strcmp(username, "0") == 0)
        {
            return 0;
        }
        format_input_password("Password", password, sizeof(password));

        if (strcmp(username, ADMIN_USERNAME) == 0 && strcmp(password, ADMIN_PASSWORD) == 0)
        {
            printf(" %sLogin berhasil! Selamat bekerja, admin.%s\n", CLR_GREEN, CLR_RESET);
            tekan_enter();
            return 1;
        }

        if (coba < MAKS_LOGIN)
        {
            snprintf(pesan, sizeof(pesan), "Username/password salah! Sisa %d kali.", MAKS_LOGIN - coba);
            tolak_input(pesan);  // error di kotak password, lalu kotak password dihapus
            hapus_area_bawah(2); // hapus juga kotak username -> ulang dari username
        }
    }

    printf(" %sLogin gagal %d kali, kembali ke pilih role.%s\n", CLR_RED, MAKS_LOGIN, CLR_RESET);
    tekan_enter();
    return 0;
}

// ---------- Helper data film ----------

// Cari slot film kosong pertama (judul kosong). -1 kalau semua slot sudah terisi.
int cari_slot_kosong(void)
{
    for (int i = 0; i < MAKS_FILM; i++)
    {
        if (strlen(film[i].judul) == 0)
        {
            return i;
        }
    }
    return -1;
}

// Hitung slot film yang terisi
int hitung_film(void)
{
    int jumlah = 0;
    for (int i = 0; i < MAKS_FILM; i++)
    {
        if (strlen(film[i].judul) > 0)
        {
            jumlah++;
        }
    }
    return jumlah;
}

// Cari film lain yang judulnya sama (huruf besar / kecil dianggap sama), selain slot 'kecuali'.
// Judul film tidak boleh kembar, karena tiket & kursi mencocokkan film lewat judulnya.
int cari_judul_film(const char *judul_film, int kecuali)
{
    for (int i = 0; i < MAKS_FILM; i++)
    {
        if (i != kecuali && strlen(film[i].judul) > 0 && banding_teks(film[i].judul, judul_film) == 0)
        {
            return i;
        }
    }
    return -1;
}

// Hitung pesanan aktif 1 film: belum dibatalkan & jam tayangnya belum lewat
int hitung_pesanan_aktif(const char *judul_film)
{
    int jumlah = 0, aktif = 0;
    data_tiket *arr = muat_semua_tiket(&jumlah); // fungsi menu 3

    for (int i = 0; i < jumlah; i++)
    {
        if (tiket_aktif(&arr[i]) && strcmp(arr[i].judul, judul_film) == 0 && !tiket_sudah_lewat(&arr[i]))
        {
            aktif++;
        }
    }
    free(arr);
    return aktif;
}

// Ganti judul film di semua pesanan (tiket.dat) waktu judul filmnya diedit, supaya pesanan
// tetap cocok dengan filmnya (misalnya waktu dibatalkan, kursinya bisa dikembalikan)
void ganti_judul_di_tiket(const char *judul_lama, const char *judul_baru)
{
    int jumlah = 0, berubah = 0;
    data_tiket *arr = muat_semua_tiket(&jumlah);

    for (int i = 0; i < jumlah; i++)
    {
        if (strcmp(arr[i].judul, judul_lama) == 0)
        {
            strcpy(arr[i].judul, judul_baru);
            berubah = 1;
        }
    }
    if (berubah)
    {
        simpan_semua_tiket(arr, jumlah);
    }
    free(arr);
}

// Kosongkan denah kursi 1 slot film di semua tanggal (kursi.dat). Dipakai waktu film
// dihapus, ditambah ke slot kosong, atau durasinya diubah (jam tayangnya jadi beda)
void kosongkan_kursi_film(int idx_film)
{
    muat_kursi_harian();
    for (int h = 0; h < JML_HARI; h++)
    {
        memset(kursiHarian[h].kursi[idx_film], 0, sizeof(kursiHarian[h].kursi[idx_film]));
    }
    simpan_kursi_harian();
}

// Tampilkan detail 1 film (gaya sama dengan disp_film & cetak_tiket)
void cetak_detail_film(const data_film *f)
{
    char teks[64];

    baris_info("Judul Film", f->judul);
    baris_info("Author", f->author);
    baris_info("Genre", f->genre);
    snprintf(teks, sizeof(teks), "%d Jam %d Menit", f->menit / 60, f->menit % 60);
    baris_info("Durasi", teks);
    teks_jam_tayang(f->menit, teks); // jam tayang otomatis dari durasi
    printf(" %s%-13s :%s", CLR_GRAY, "Jam Tayang", CLR_RESET);
    cetak_paragraf(teks, 17, UI_WIDTH);
    format_rupiah(f->harga_regular, teks);
    baris_info("Harga Regular", teks);
    format_rupiah(f->harga_vip, teks);
    baris_info("Harga VIP", teks);
    snprintf(teks, sizeof(teks), "%02d/%02d/%04d", f->dd, f->mm, f->yyyy);
    baris_info("Tanggal Rilis", teks);
    printf(" %s%-13s :%s", CLR_GRAY, "Sinopsis", CLR_RESET);
    cetak_paragraf(f->sinopsis, 17, UI_WIDTH);
    garis('=', UI_WIDTH, CLR_CYAN);
}

// ---------- Input data film ----------

// Input teks wajib diisi dengan batas panjang (ukuran = ukuran array, termasuk '\0')
void input_teks_film(const char *label, char *hasil, int ukuran)
{
    char buf[64], pesan[48];

    while (1)
    {
        format_input_teks(label, buf, sizeof(buf));
        if (strlen(buf) == 0)
        {
            tolak_input("Tidak boleh kosong!");
        }
        else if ((int)strlen(buf) > ukuran - 1)
        {
            snprintf(pesan, sizeof(pesan), "Maksimal %d karakter!", ukuran - 1);
            tolak_input(pesan);
        }
        else
        {
            strcpy(hasil, buf);
            return;
        }
    }
}

// Input judul film: wajib diisi, maks 49 karakter, dan tidak boleh sama dengan film lain.
// 'kecuali' = slot film yang sedang diedit (-1 waktu tambah film). Mengembalikan 0 kalau batal.
int input_judul_film(const char *label, char *hasil, int kecuali)
{
    char buf[64], pesan[48];
    int maks = (int)sizeof(film[0].judul) - 1;

    while (1)
    {
        format_input_teks(label, buf, sizeof(buf));
        if (strcmp(buf, "0") == 0)
        {
            return 0;
        }
        if (strlen(buf) == 0)
        {
            tolak_input("Judul film tidak boleh kosong!");
        }
        else if ((int)strlen(buf) > maks)
        {
            snprintf(pesan, sizeof(pesan), "Judul maksimal %d karakter!", maks);
            tolak_input(pesan);
        }
        else if (cari_judul_film(buf, kecuali) != -1)
        {
            tolak_input("Judul film itu sudah ada!");
        }
        else
        {
            strcpy(hasil, buf);
            return 1;
        }
    }
}

// Cek tanggal valid (termasuk 29 Februari di tahun kabisat)
int tanggal_valid(int dd, int mm, int yyyy)
{
    int hari_bulan[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};

    if (yyyy < 1900 || yyyy > 2100 || mm < 1 || mm > 12)
    {
        return 0;
    }
    if ((yyyy % 4 == 0 && yyyy % 100 != 0) || yyyy % 400 == 0)
    {
        hari_bulan[1] = 29;
    }
    return dd >= 1 && dd <= hari_bulan[mm - 1];
}

// Input tanggal rilis dengan format dd/mm/yyyy, contoh 13/11/2025
void input_tanggal_rilis(data_film *f)
{
    char buf[32], sisa;
    int dd, mm, yyyy;

    while (1)
    {
        format_input_teks("Tgl rilis (dd/mm/yyyy)", buf, sizeof(buf));
        if (sscanf(buf, "%d/%d/%d %c", &dd, &mm, &yyyy, &sisa) == 3 && tanggal_valid(dd, mm, yyyy))
        {
            f->dd = dd;
            f->mm = mm;
            f->yyyy = yyyy;
            return;
        }
        tolak_input("Tanggal tidak valid! Contoh: 13/11/2025");
    }
}

// Input sinopsis (maks 199 karakter). Tidak pakai kotak tabel karena teksnya lebih panjang
// dari lebar tabel, jadi diketik di baris ">>" seperti input kursi.
void input_sinopsis(char *hasil, int ukuran)
{
    char buf[256];
    int awal, akhir;

    while (1)
    {
        printf(" %sSinopsis%s %s(maks %d karakter)%s\n %s>> %s",
               CLR_YELLOW, CLR_RESET, CLR_GRAY, ukuran - 1, CLR_RESET, CLR_BOLD CLR_CYAN, CLR_RESET);
        fflush(stdout);

        if (fgets(buf, sizeof(buf), stdin) == NULL)
        {
            buf[0] = '\0';
        }
        else if (strchr(buf, '\n') == NULL)
        {
            bersihkan_buffer(); // kepanjangan -> buang sisanya
        }
        buf[strcspn(buf, "\r\n")] = '\0';

        // buang spasi di awal & akhir (sama seperti format_input_teks)
        awal = 0;
        while (buf[awal] == ' ')
        {
            awal++;
        }
        akhir = (int)strlen(buf) - 1;
        while (akhir >= awal && buf[akhir] == ' ')
        {
            akhir--;
        }
        buf[akhir + 1] = '\0';

        if (strlen(buf + awal) == 0)
        {
            printf(" %sSinopsis tidak boleh kosong!%s\n", CLR_RED, CLR_RESET);
        }
        else if ((int)strlen(buf + awal) > ukuran - 1)
        {
            printf(" %sSinopsis maksimal %d karakter!%s\n", CLR_RED, ukuran - 1, CLR_RESET);
        }
        else
        {
            strcpy(hasil, buf + awal);
            return;
        }
    }
}

// Input 1 harga tiket, boleh pakai titik (contoh 150.000). Harus HARGA_MIN - HARGA_MAKS.
int input_harga(const char *label)
{
    char buf[32], angka[32], rp_min[20], rp_maks[20], pesan[64];

    format_rupiah(HARGA_MIN, rp_min);
    format_rupiah(HARGA_MAKS, rp_maks);
    snprintf(pesan, sizeof(pesan), "Harga harus %s - %s!", rp_min, rp_maks);

    while (1)
    {
        int j = 0;

        format_input_teks(label, buf, sizeof(buf));
        for (int i = 0; buf[i] != '\0'; i++)
        {
            if (buf[i] != '.')
            { // buang titik pemisah ribuan
                angka[j++] = buf[i];
            }
        }
        angka[j] = '\0';

        if (semua_angka(angka) && strlen(angka) <= 7 &&
            atoi(angka) >= HARGA_MIN && atoi(angka) <= HARGA_MAKS)
        {
            return atoi(angka);
        }
        tolak_input(pesan);
    }
}

// Input harga tiket Regular & VIP untuk 1 film (VIP tidak boleh lebih murah dari Regular)
void input_harga_film(data_film *f)
{
    f->harga_regular = input_harga("Harga Regular (Rp)");
    while (1)
    {
        f->harga_vip = input_harga("Harga VIP (Rp)");
        if (f->harga_vip >= f->harga_regular)
        {
            return;
        }
        tolak_input("Harga VIP tidak boleh di bawah Regular!");
    }
}

// Tampilkan semua film lalu pilih nomornya. Mengembalikan indeks film, atau -1 kalau kembali.
int pilih_film_admin(const char *judul_halaman)
{
    int no;

    system("cls");
    if (tampilkan_hasil_cari("") == 0)
    {
        tekan_enter(); // belum ada film sama sekali
        return -1;
    }
    printf("\n");
    judul(judul_halaman);
    while (1)
    {
        no = format_input("Nomor film (0 = kembali)", 0, MAKS_FILM);
        if (no == 0)
        {
            return -1;
        }
        if (strlen(film[no - 1].judul) == 0)
        {
            tolak_input("Film nomor itu tidak ada!");
            continue;
        }
        return no - 1;
    }
}

// ---------- CREATE: tambah film ----------

void tambah_film(void)
{
    const char *opsi_simpan[] = {"Ya, simpan film ini", "Tidak, batalkan"};
    data_film baru;
    char teks[48];
    int slot = cari_slot_kosong();

    if (slot == -1)
    {
        printf(" %sSlot film penuh (maks %d film). Hapus film lain dulu.%s\n", CLR_RED, MAKS_FILM, CLR_RESET);
        tekan_enter();
        return;
    }
    memset(&baru, 0, sizeof(baru));

    system("cls");
    judul("TAMBAH FILM BARU");
    snprintf(teks, sizeof(teks), "%d dari %d film", hitung_film(), MAKS_FILM);
    baris_info("Film tayang", teks);
    snprintf(teks, sizeof(teks), "%d - %d menit", DURASI_MIN, DURASI_MAKS);
    baris_info("Batas durasi", teks);
    baris_info("Jam tayang", "otomatis dari durasi");
    baris_info("Harga tiket", "diisi per film");
    garis('=', UI_WIDTH, CLR_CYAN);

    if (!input_judul_film("Judul film (0 = batal)", baru.judul, -1))
    {
        return;
    }
    input_teks_film("Author", baru.author, sizeof(baru.author));
    input_teks_film("Genre", baru.genre, sizeof(baru.genre));
    baru.menit = format_input("Durasi (menit)", DURASI_MIN, DURASI_MAKS);
    input_tanggal_rilis(&baru);
    input_sinopsis(baru.sinopsis, sizeof(baru.sinopsis));
    input_harga_film(&baru);

    // cek ulang sebelum disimpan
    system("cls");
    judul("CEK DATA FILM BARU");
    cetak_detail_film(&baru);
    printf("\n");
    menu("SIMPAN FILM INI?", opsi_simpan, 2);
    if (format_input("Pilihan Anda", 1, 2) == 2)
    {
        printf(" %sFilm batal ditambahkan.%s\n", CLR_YELLOW, CLR_RESET);
        tekan_enter();
        return;
    }

    film[slot] = baru;
    if (!simpan_film(film, MAKS_FILM))
    {
        memset(&film[slot], 0, sizeof(film[slot])); // gagal -> kembalikan seperti semula
        printf(" %sGagal menyimpan %s!%s\n", CLR_RED, NAMA_FILE_FILM, CLR_RESET);
        tekan_enter();
        return;
    }
    kosongkan_kursi_film(slot); // film baru mulai dengan kursi kosong semua

    printf(" %sFilm berhasil ditambahkan sebagai film nomor %d.%s\n", CLR_GREEN, slot + 1, CLR_RESET);
    tekan_enter();
}

// ---------- UPDATE: edit film ----------

void edit_film(void)
{
    const char *opsi_edit[] = {"Judul", "Author", "Genre", "Durasi (jam tayang ikut berubah)",
                               "Tanggal rilis", "Sinopsis", "Harga tiket (Regular & VIP)",
                               "Selesai, kembali ke menu admin"};
    data_film lama;
    int idx, pil, aktif;

    idx = pilih_film_admin("EDIT FILM");
    if (idx == -1)
    {
        return;
    }

    while (1)
    {
        system("cls");
        judul("EDIT FILM");
        cetak_detail_film(&film[idx]);
        printf("\n");
        menu("BAGIAN YANG MAU DIEDIT", opsi_edit, 8);
        pil = format_input("Pilihan Anda", 1, 8);
        if (pil == 8)
        {
            return;
        }

        lama = film[idx]; // cadangan, dikembalikan kalau gagal menyimpan
        switch (pil)
        {
        case 1:
            if (!input_judul_film("Judul baru (0 = batal)", film[idx].judul, idx))
            {
                continue;
            }
            break;
        case 2:
            input_teks_film("Author baru", film[idx].author, sizeof(film[idx].author));
            break;
        case 3:
            input_teks_film("Genre baru", film[idx].genre, sizeof(film[idx].genre));
            break;
        case 4:
            aktif = hitung_pesanan_aktif(film[idx].judul);
            if (aktif > 0)
            {
                printf(" %sMasih ada %d pesanan aktif untuk film ini.%s\n", CLR_RED, aktif, CLR_RESET);
                printf(" %sBatalkan dulu lewat menu Kelola Pesanan Tiket.%s\n", CLR_GRAY, CLR_RESET);
                tekan_enter();
                continue;
            }
            film[idx].menit = format_input("Durasi baru (menit)", DURASI_MIN, DURASI_MAKS);
            break;
        case 5:
            input_tanggal_rilis(&film[idx]);
            break;
        case 6:
            input_sinopsis(film[idx].sinopsis, sizeof(film[idx].sinopsis));
            break;
        case 7:
            input_harga_film(&film[idx]); // pesanan lama tetap pakai harga waktu dipesan
            break;
        }

        if (!simpan_film(film, MAKS_FILM))
        {
            film[idx] = lama;
            printf(" %sGagal menyimpan %s!%s\n", CLR_RED, NAMA_FILE_FILM, CLR_RESET);
            tekan_enter();
            continue;
        }
        if (strcmp(lama.judul, film[idx].judul) != 0)
        {
            ganti_judul_di_tiket(lama.judul, film[idx].judul); // pesanan ikut judul baru
        }
        if (lama.menit != film[idx].menit)
        {
            kosongkan_kursi_film(idx); // jam tayang berubah -> denah kursi lama tidak dipakai lagi
        }
        printf(" %sData film berhasil diubah.%s\n", CLR_GREEN, CLR_RESET);
        tekan_enter();
    }
}

// ---------- DELETE: hapus film ----------

void hapus_film(void)
{
    const char *opsi_hapus[] = {"Ya, hapus film ini", "Tidak, kembali"};
    data_film lama;
    int idx, aktif;

    idx = pilih_film_admin("HAPUS FILM");
    if (idx == -1)
    {
        return;
    }
    aktif = hitung_pesanan_aktif(film[idx].judul);

    system("cls");
    judul("FILM YANG AKAN DIHAPUS");
    cetak_detail_film(&film[idx]);
    if (aktif > 0)
    {
        printf(" %sFilm ini masih punya %d pesanan aktif, jadi%s\n", CLR_RED, aktif, CLR_RESET);
        printf(" %sbelum bisa dihapus. Batalkan dulu pesanannya%s\n", CLR_RED, CLR_RESET);
        printf(" %slewat menu Kelola Pesanan Tiket.%s\n", CLR_RED, CLR_RESET);
        tekan_enter();
        return;
    }

    printf("\n");
    menu("YAKIN HAPUS FILM INI?", opsi_hapus, 2);
    if (format_input("Pilihan Anda", 1, 2) == 2)
    {
        return;
    }

    lama = film[idx];
    memset(&film[idx], 0, sizeof(film[idx])); // slot kosong = judul kosong (nomor film lain tetap)
    if (!simpan_film(film, MAKS_FILM))
    {
        film[idx] = lama;
        printf(" %sGagal menyimpan %s!%s\n", CLR_RED, NAMA_FILE_FILM, CLR_RESET);
        tekan_enter();
        return;
    }
    kosongkan_kursi_film(idx);

    printf(" %sFilm \"%s\" berhasil dihapus.%s\n", CLR_GREEN, lama.judul, CLR_RESET);
    tekan_enter();
}

// ==========================================
// ROLE USER FUNC
// ==========================================

enum role
{
    ADMIN,
    USER
};

int userRole = -1; // guest

void role()
{
    const char *mn[] = {"User", "Admin"};
    int uk_menu = 2;

    system("cls");
    judul("PILIH ROLE ANDA SAAT INI");
    printf("\n\n");

    // 1. Tampilkan tabel menu + kotak input (1 = User, 2 = Admin)
    menu("ROLE YANG TERSEDIA", mn, uk_menu);
    userRole = (format_input("Pilihan anda", 1, 2) == 1) ? USER : ADMIN;

    tekan_enter();
    system("cls");
}

void roleUser()
{
    // di-loop supaya setelah lihat film / pesan tiket kembali lagi ke menu ini
    while (1)
    {
        system("cls");
        judul("ANDA BERTINDAK SEBAGAI USER");
        printf("\n\n");

        const char *mn[] = {"Lihat Daftar Film", "Pesan Tiket Film", "Lihat Riwayat Pemesanan", "Keluar dari Aplikasi"};
        menu("LAGI PENGEN APA NIH?", mn, 4);
        int choice = format_input("Pilihan Anda", 1, 4);

        switch (choice)
        {
        case 1:
            lihat_film(); // daftar film + fitur cari
            break;
        case 2:
            pesan_tiket();
            break;
        case 3:
            riwayat_pesanan(); // riwayat pesanan: baca file, cari, urutkan, ubah, batalkan, cetak invoice
            break;
        case 4:
            return;
        }
    }
}

void roleAdmin()
{
    const char *mn[] = {"Lihat Daftar Film", "Tambah Film", "Edit Film (termasuk harga)", "Hapus Film",
                        "Kelola Pesanan Tiket", "Logout"};

    if (!login_admin())
    {
        return; // gagal login / pilih kembali -> balik ke pilih role
    }

    // di-loop supaya setelah tiap fitur kembali lagi ke menu admin
    while (1)
    {
        system("cls");
        judul("ANDA BERTINDAK SEBAGAI ADMIN");
        printf("\n\n");

        menu("MENU ADMIN NGAWIFLIX", mn, 6);
        int choice = format_input("Pilihan Anda", 1, 6);

        switch (choice)
        {
        case 1:
            lihat_film(); // sama dengan menu 1 user (daftar film + cari)
            break;
        case 2:
            tambah_film();
            break;
        case 3:
            edit_film();
            break;
        case 4:
            hapus_film();
            break;
        case 5:
            riwayat_pesanan(); // sama dengan menu 3 user: lihat, cari, ubah, batalkan pesanan
            break;
        case 6:
            return; // logout
        }
    }
}

// ==========================================
// PROGRAM UTAMA
// ==========================================

void main_menu()
{
    while (1)
    {
        if (userRole == -1)
        {
            role(); // pilih role dulu
        }
        else if (userRole == USER)
        {
            roleUser();
            return; // user pilih "Keluar dari Aplikasi"
        }
        else if (userRole == ADMIN)
        {
            roleAdmin();   // selesai kalau logout / gagal login
            userRole = -1; // balik ke pilih role
        }
    }
}

int main(void)
{
    if (!muat_film(film))
    {
        fprintf(stderr, "Pastikan %s tersedia di folder kerja program.\n", NAMA_FILE_FILM);
        return EXIT_FAILURE;
    }
    if (!tiket_dat_valid())
    {
        fprintf(stderr, "Isi %s tidak cocok dengan versi program ini (data pesanan dari versi lama).\n", NAMA_FILE_TIKET);
        fprintf(stderr, "Hapus %s dan kursi.dat di folder program ini, lalu jalankan lagi.\n", NAMA_FILE_TIKET);
        tekan_enter(); // supaya pesannya sempat terbaca sebelum jendela tertutup
        return EXIT_FAILURE;
    }

    judul("SELAMAT DATANG DI BIOSKOP NGAWIFLIX");
    tekan_enter();
    hapus_area_bawah(5);

    main_menu();
    return EXIT_SUCCESS;
}
