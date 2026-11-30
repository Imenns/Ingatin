 
# Smart Task Reminder

Aplikasi pengingat tugas berbasis **C++** yang dirancang untuk membantu pengguna mengelola tugas kuliah, memantau deadline, dan mencatat tugas yang telah diselesaikan.

Aplikasi ini berjalan pada sistem operasi Windows dan menggunakan fitur Windows API untuk menampilkan notifikasi melalui System Tray.

---

## 1. Fitur Aplikasi

### 1.1. Tambah Tugas
Pengguna dapat menambahkan tugas dengan mengisi:
- Nama tugas.
- Mata kuliah.
- Kategori tugas.
- Tanggal deadline.
- Jam deadline.

Kategori tugas terdiri dari:
- **Tugas Kelompok**
- **Tugas Pribadi**

Aplikasi akan memvalidasi tanggal dan jam yang dimasukkan. Deadline harus berada di masa mendatang.

Setelah berhasil menambahkan tugas, pengguna dapat memilih apakah ingin menambahkan tugas lainnya.

### 1.2. Hapus Tugas
Pengguna dapat menghapus tugas yang sudah tidak diperlukan dengan memilih nomor tugas dari daftar.

Tugas yang dihapus:
- Dihilangkan dari daftar tugas aktif.
- Tidak dihitung sebagai tugas selesai.
- Dicatat ke dalam file `deleted_tasks.txt`.

### 1.3. Cek Tugas
Menampilkan seluruh tugas yang masih aktif berdasarkan urutan deadline terdekat.

Informasi yang ditampilkan:
- Nama tugas.
- Mata kuliah.
- Kategori tugas.
- Tanggal dan jam deadline.
- Sisa hari menuju deadline.

Aplikasi juga menampilkan statistik:
- Jumlah tugas tersisa.
- Jumlah tugas terlambat.
- Total tugas yang telah diselesaikan.

Pengguna dapat langsung memindahkan tugas yang telah selesai ke riwayat penyelesaian.

### 1.4. Riwayat Tugas Selesai
Menyimpan dan menampilkan daftar tugas yang telah diselesaikan.

Pengguna dapat memilih jumlah riwayat yang ingin ditampilkan:
- 3 riwayat terakhir.
- 5 riwayat terakhir.
- 10 riwayat terakhir.
- Seluruh riwayat.

Riwayat ditampilkan berdasarkan waktu penyelesaian terbaru.

### 1.5. Tugas Terlambat
Menampilkan tugas yang telah melewati batas deadline tetapi belum diselesaikan.

Pengguna dapat memilih tugas dari daftar tersebut untuk dipindahkan ke riwayat tugas selesai.

### 1.6. Edit Tugas
Pengguna dapat mengubah informasi tugas yang sudah tersimpan, meliputi:
- Nama tugas.
- Mata kuliah.
- Kategori tugas.
- Tanggal deadline.
- Jam deadline.

Setelah perubahan dilakukan, aplikasi akan menyimpan data terbaru dan mengurutkan kembali daftar tugas.

### 1.7. Countdown Deadline
Menampilkan hitung mundur menuju deadline setiap tugas.

Format countdown:

`Hari : Jam : Menit : Detik`

Contoh:

`2 hari : 5 jam : 30 menit : 15 detik`

Countdown diperbarui setiap 5 detik dan tugas ditampilkan berdasarkan deadline terdekat.

Jika deadline telah terlewati, status akan berubah menjadi `TERLAMBAT`.

Tekan `Q` kemudian Enter untuk kembali ke menu utama.

### 1.8. Notifikasi Deadline
Aplikasi memiliki sistem pengingat otomatis untuk memberikan notifikasi ketika:
- Deadline berada dalam rentang 3 hari.
- Deadline berada dalam rentang 1 hari.
- Deadline telah terlewati.

Notifikasi ditampilkan menggunakan Windows Notification melalui Windows API.

Pemeriksaan notifikasi dilakukan saat aplikasi dibuka dan secara berkala ketika aplikasi berjalan.

**Catatan:** Aplikasi harus tetap berjalan agar pemeriksaan deadline di latar belakang dapat dilakukan.

---

## 2. Teknologi yang Digunakan

| Teknologi | Kegunaan |
|---|---|
| C++ | Bahasa pemrograman utama |
| STL Vector | Menyimpan daftar tugas dan riwayat |
| STL Algorithm | Mengurutkan daftar tugas |
| File Handling | Menyimpan dan membaca data |
| Windows API | Mengelola notifikasi Windows |
| System Tray | Menampilkan ikon aplikasi di area notifikasi |
| Multithreading | Menjalankan pemeriksaan deadline di thread terpisah |
| Time Library | Mengelola tanggal, waktu, dan countdown |

---

## 3. Persyaratan Sistem

Sebelum menjalankan aplikasi, pastikan perangkat memiliki:

- Sistem operasi Windows.
- Visual Studio Code atau editor C++ lainnya.
- Compiler MinGW g++.
- Terminal untuk menjalankan program.

Aplikasi disusun menggunakan standar C++11 dan ditujukan agar dapat dikompilasi menggunakan MinGW 6.3.0.

---

## 4. Cara Instalasi dan Menjalankan

### 4.1. Clone Repository

Buka terminal dan jalankan:

```bash
git clone https://github.com/Imenns/Ingatin.git
```

Masuk ke folder proyek:

```bash
cd Ingatin
```

### 4.2. Compile Program

Jalankan perintah berikut:

```bash
g++ main.cpp -o SmartTaskReminder.exe -std=c++11 -O2 -mconsole -luser32 -lshell32
```

### 4.3. Jalankan Program

```bash
.\SmartTaskReminder.exe
```

Jika proses kompilasi berhasil, aplikasi akan berjalan melalui terminal.

---

## 5. Struktur File Proyek

```text
Ingatin/
│
├── main.cpp
├── README.md
│
├── tasks.txt
├── completed_tasks.txt
└── deleted_tasks.txt
```

Keterangan:

| File | Fungsi |
|---|---|
| `main.cpp` | Source code utama aplikasi |
| `README.md` | Dokumentasi proyek |
| `tasks.txt` | Menyimpan tugas yang masih aktif |
| `completed_tasks.txt` | Menyimpan riwayat tugas selesai |
| `deleted_tasks.txt` | Menyimpan catatan tugas yang dihapus |

File penyimpanan data akan dibuat ketika aplikasi menyimpan data. File-file tersebut tidak harus dibuat secara manual.

---

## 6. Penjelasan Struktur Data

### 6.1. Struct Task

Digunakan untuk menyimpan informasi tugas yang masih aktif.

```cpp
struct Task {
    string name;
    string course;
    string category;
    time_t deadline;
    bool reminded3Days;
    bool reminded1Day;
    bool remindedOverdue;
};
```

Penjelasan:

| Variabel | Fungsi |
|---|---|
| `name` | Menyimpan nama tugas |
| `course` | Menyimpan nama mata kuliah |
| `category` | Menyimpan kategori tugas |
| `deadline` | Menyimpan waktu deadline |
| `reminded3Days` | Menandai apakah notifikasi 3 hari sudah dikirim |
| `reminded1Day` | Menandai apakah notifikasi 1 hari sudah dikirim |
| `remindedOverdue` | Menandai apakah notifikasi keterlambatan sudah dikirim |

### 6.2. Struct History

Digunakan untuk menyimpan tugas yang telah diselesaikan.

```cpp
struct History {
    string name;
    string course;
    string category;
    time_t deadline;
    time_t completedAt;
};
```

`completedAt` menyimpan waktu ketika tugas ditandai selesai.

### 6.3. Struct DeletedTask

Digunakan untuk mendefinisikan informasi tugas yang dihapus.

```cpp
struct DeletedTask {
    string name;
    string course;
    string category;
    time_t deadline;
    time_t deletedAt;
};
```

Informasi penghapusan tugas dicatat dalam `deleted_tasks.txt`.

### 6.4. Vector

```cpp
vector<Task> tasks;
vector<History> completedTasks;
```

Vector digunakan untuk menyimpan kumpulan data secara dinamis.

- `tasks` menyimpan tugas aktif.
- `completedTasks` menyimpan riwayat tugas selesai.

---

## 7. Penjelasan Fungsi dalam main.cpp

Bagian ini menjelaskan fungsi-fungsi utama yang digunakan dalam program.

### 7.1. Fungsi Input dan Utilitas

| Fungsi | Penjelasan |
|---|---|
| `inputText()` | Menerima input teks dari pengguna. |
| `inputNumber()` | Menerima input angka dan memeriksa apakah formatnya valid. |
| `toLower()` | Mengubah huruf kapital menjadi huruf kecil. |
| `validText()` | Memeriksa apakah teks kosong atau mengandung karakter pemisah yang tidak diperbolehkan. |
| `timeToString()` | Mengubah waktu menjadi format tanggal dan jam yang mudah dibaca. |
| `dateToString()` | Mengubah waktu menjadi format tanggal `YYYY-MM-DD`. |
| `hourToString()` | Mengubah waktu menjadi format jam `HH:MM`. |

### 7.2. Fungsi Validasi Tanggal dan Waktu

| Fungsi | Penjelasan |
|---|---|
| `isDigits()` | Memeriksa apakah seluruh karakter dalam input merupakan angka. |
| `parseDateTime()` | Mengubah input tanggal dan jam menjadi tipe data `time_t`, sekaligus memvalidasi tanggal dan waktu. |

Format input yang digunakan:

- Tanggal: `YYYY-MM-DD`
- Jam: `HH:MM`

Contoh:

```text
Tanggal: 2026-12-15
Jam: 14:30
```

### 7.3. Fungsi Perhitungan Waktu

| Fungsi | Penjelasan |
|---|---|
| `remainingDays()` | Menghitung selisih hari antara tanggal sekarang dan tanggal deadline. |
| `countdown()` | Menghitung sisa waktu menuju deadline dalam hari, jam, menit, dan detik. |

Fungsi `countdown()` menggunakan `difftime()` untuk menghitung selisih waktu antara deadline dan waktu sekarang.

### 7.4. Fungsi Pengurutan

| Fungsi | Penjelasan |
|---|---|
| `compareTaskDeadline()` | Membandingkan dua tugas berdasarkan waktu deadline. |
| `compareHistoryCompletedAt()` | Membandingkan dua riwayat berdasarkan waktu penyelesaian. |
| `sortTasks()` | Mengurutkan tugas dari deadline paling dekat. |
| `sortHistory()` | Mengurutkan riwayat dari waktu penyelesaian terbaru. |

Pengurutan menggunakan `std::sort()` dari library `<algorithm>`.

### 7.5. Fungsi Penyimpanan Data

| Fungsi | Penjelasan |
|---|---|
| `saveTasks()` | Menyimpan seluruh tugas aktif ke `tasks.txt`. |
| `loadTasks()` | Membaca tugas aktif dari `tasks.txt`. |
| `saveCompleted()` | Menyimpan riwayat tugas selesai ke `completed_tasks.txt`. |
| `loadCompleted()` | Membaca riwayat tugas selesai dari file penyimpanan. |

Penyimpanan menggunakan `ofstream`, sedangkan pembacaan menggunakan `ifstream`.

Dengan mekanisme ini, data tugas tidak langsung hilang ketika aplikasi ditutup.

### 7.6. Fungsi Notifikasi dan System Tray

| Fungsi | Penjelasan |
|---|---|
| `toWide()` | Mengubah string biasa menjadi wide string agar dapat digunakan Windows API. |
| `showNotification()` | Menampilkan notifikasi Windows berisi judul dan pesan. |
| `windowProcedure()` | Menangani pesan Windows yang diterima oleh jendela tersembunyi. |
| `createTrayWindow()` | Membuat jendela tersembunyi dan mendaftarkan ikon System Tray. |
| `removeTrayIcon()` | Menghapus ikon aplikasi dari System Tray. |

Windows API digunakan agar aplikasi dapat menampilkan pemberitahuan melalui sistem operasi Windows.

### 7.7. Fungsi Pengelolaan Tugas

| Fungsi | Penjelasan |
|---|---|
| `markCompleted()` | Memindahkan tugas aktif ke daftar riwayat selesai. |
| `chooseCategory()` | Menampilkan pilihan kategori tugas. |
| `addTask()` | Menambahkan tugas baru ke dalam daftar. |
| `deleteTask()` | Menghapus tugas aktif dan mencatat penghapusannya. |
| `checkTasks()` | Menampilkan daftar tugas, sisa hari, dan statistik tugas. |
| `showHistory()` | Menampilkan riwayat tugas yang sudah diselesaikan. |
| `showOverdue()` | Menampilkan tugas yang telah melewati deadline. |
| `editTask()` | Mengubah informasi tugas yang telah tersimpan. |
| `showCountdown()` | Menampilkan hitung mundur deadline seluruh tugas. |

### 7.8. Fungsi Background dan Notifikasi Otomatis

| Fungsi | Penjelasan |
|---|---|
| `checkDeadlineNotifications()` | Memeriksa deadline dan menentukan apakah notifikasi perlu ditampilkan. |
| `deadlineWorker()` | Menjalankan pemeriksaan deadline secara berkala menggunakan thread terpisah. |

Fungsi `deadlineWorker()` berjalan di latar belakang sehingga pemeriksaan deadline tidak perlu dilakukan secara manual melalui menu.

Interval pemeriksaan ditentukan oleh:

```cpp
#define TIMER_INTERVAL 60000
```

Nilai `60000` menunjukkan interval 60.000 milidetik atau 60 detik.

### 7.9. Fungsi Navigasi dan Program Utama

| Fungsi | Penjelasan |
|---|---|
| `showHome()` | Menampilkan menu utama aplikasi. |
| `main()` | Menjadi titik awal program, memuat data, mengaktifkan thread, menjalankan menu, dan melakukan proses penutupan aplikasi. |

---

## 8. Konsep Pemrograman yang Diterapkan

### 8.1. Struct

Digunakan untuk mengelompokkan beberapa variabel yang saling berhubungan menjadi satu struktur data.

Contohnya adalah `Task`, `History`, dan `DeletedTask`.

### 8.2. Vector

Digunakan untuk menyimpan banyak data tugas tanpa harus menentukan jumlah elemen sejak awal.

### 8.3. Function

Program dibagi menjadi beberapa fungsi agar setiap bagian memiliki tanggung jawab masing-masing dan lebih mudah dipelihara.

### 8.4. File Handling

Digunakan untuk menyimpan dan membaca data dari file teks sehingga data tetap tersedia