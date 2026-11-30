
#define WINVER 0x0601
#define _WIN32_WINNT 0x0601
#define _WIN32_IE 0x0600

#include <windows.h>
#include <shellapi.h>

#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include <algorithm>
#include <ctime>
#include <cstdio>
#include <cstdlib>
#include <cctype>
#include <cwchar>

using namespace std;

#define TIMER_INTERVAL 60000

struct Task {
    string name;
    string course;
    time_t deadline;
    bool reminded3Days;
    bool reminded1Day;
    bool remindedOverdue;
};

struct History {
    string name;
    string course;
    time_t deadline;
    time_t completedAt;
};

struct DeletedTask {
    string name;
    string course;
    time_t deadline;
    time_t deletedAt;
};

vector<Task> tasks;
vector<History> completedTasks;

NOTIFYICONDATAW trayIcon;
CRITICAL_SECTION taskLock;

HANDLE workerThread = NULL;
volatile bool running = true;

// =====================================================
// UTILITAS
// =====================================================

string inputText(const string& label) {
    string value;
    cout << label;
    getline(cin, value);
    return value;
}

int inputNumber(const string& label) {
    string value;
    cout << label;
    getline(cin, value);

    stringstream ss(value);
    int number;
    char extra;

    if (!(ss >> number) || (ss >> extra)) {
        return -1;
    }

    return number;
}

string timeToString(time_t value) {
    struct tm* t = localtime(&value);

    if (!t) return "-";

    char buffer[30];
    strftime(buffer, sizeof(buffer), "%d-%m-%Y %H:%M", t);

    return buffer;
}

string dateToString(time_t value) {
    struct tm* t = localtime(&value);

    if (!t) return "-";

    char buffer[20];
    strftime(buffer, sizeof(buffer), "%Y-%m-%d", t);

    return buffer;
}

string hourToString(time_t value) {
    struct tm* t = localtime(&value);

    if (!t) return "-";

    char buffer[10];
    strftime(buffer, sizeof(buffer), "%H:%M", t);

    return buffer;
}

string toLower(string text) {
    for (size_t i = 0; i < text.size(); i++) {
        if (text[i] >= 'A' && text[i] <= 'Z') {
            text[i] = text[i] - 'A' + 'a';
        }
    }

    return text;
}

bool validText(const string& text) {
    return !text.empty() &&
           text.find('|') == string::npos &&
           text.find('\n') == string::npos &&
           text.find('\r') == string::npos;
}

// Mengubah tanggal dan jam menjadi timestamp

bool isDigits(const string& value, size_t start, size_t length) {
    if (start + length > value.size()) return false;

    for (size_t i = start; i < start + length; ++i) {
        if (!isdigit((unsigned char)value[i])) return false;
    }

    return true;
}

// Format wajib: tanggal YYYY-MM-DD dan jam HH:MM.
time_t parseDateTime(const string& dateText,
                     const string& timeText) {
    if (dateText.size() != 10 || timeText.size() != 5) {
        return (time_t)-1;
    }

    if (dateText[4] != '-' || dateText[7] != '-' ||
        timeText[2] != ':') {
        return (time_t)-1;
    }

    if (!isDigits(dateText, 0, 4) ||
        !isDigits(dateText, 5, 2) ||
        !isDigits(dateText, 8, 2) ||
        !isDigits(timeText, 0, 2) ||
        !isDigits(timeText, 3, 2)) {
        return (time_t)-1;
    }

    int year = atoi(dateText.substr(0, 4).c_str());
    int month = atoi(dateText.substr(5, 2).c_str());
    int day = atoi(dateText.substr(8, 2).c_str());
    int hour = atoi(timeText.substr(0, 2).c_str());
    int minute = atoi(timeText.substr(3, 2).c_str());

    if (year < 1900 || month < 1 || month > 12 ||
        day < 1 || day > 31 || hour < 0 || hour > 23 ||
        minute < 0 || minute > 59) {
        return (time_t)-1;
    }

    struct tm value = {};
    value.tm_year = year - 1900;
    value.tm_mon = month - 1;
    value.tm_mday = day;
    value.tm_hour = hour;
    value.tm_min = minute;
    value.tm_sec = 0;
    value.tm_isdst = -1;

    time_t result = mktime(&value);
    if (result == (time_t)-1) return (time_t)-1;

    struct tm* check = localtime(&result);
    if (!check || check->tm_year != year - 1900 ||
        check->tm_mon != month - 1 || check->tm_mday != day ||
        check->tm_hour != hour || check->tm_min != minute) {
        return (time_t)-1;
    }

    return result;
}

// Menghitung sisa hari berdasarkan tanggal kalender
int remainingDays(time_t deadline) {
    time_t now = time(NULL);

    struct tm* todayPtr = localtime(&now);
    if (todayPtr == NULL) return 0;
    struct tm today = *todayPtr;

    struct tm* targetPtr = localtime(&deadline);
    if (targetPtr == NULL) return 0;
    struct tm target = *targetPtr;

    today.tm_hour = 0;
    today.tm_min = 0;
    today.tm_sec = 0;

    target.tm_hour = 0;
    target.tm_min = 0;
    target.tm_sec = 0;

    time_t todayValue = mktime(&today);
    time_t targetValue = mktime(&target);

    return (int)(difftime(targetValue, todayValue) / 86400);
}

// =====================================================
// NOTIFIKASI WINDOWS
// =====================================================

wstring toWide(const string& text) {
    int size = MultiByteToWideChar(
        CP_UTF8, 0, text.c_str(), -1, NULL, 0
    );

    if (size <= 0) {
        size = MultiByteToWideChar(
            CP_ACP, 0, text.c_str(), -1, NULL, 0
        );

        if (size <= 0) return L"";

        vector<wchar_t> buffer(size);

        MultiByteToWideChar(
            CP_ACP, 0, text.c_str(), -1,
            &buffer[0], size
        );

        return wstring(&buffer[0]);
    }

    vector<wchar_t> buffer(size);

    MultiByteToWideChar(
        CP_UTF8, 0, text.c_str(), -1,
        &buffer[0], size
    );

    return wstring(&buffer[0]);
}

void showNotification(const string& title,
                      const string& message) {
    wstring wideTitle = toWide(title);
    wstring wideMessage = toWide(message);

    trayIcon.uFlags = NIF_INFO;

    wcsncpy(
        trayIcon.szInfoTitle,
        wideTitle.c_str(),
        sizeof(trayIcon.szInfoTitle) / sizeof(wchar_t) - 1
    );

    trayIcon.szInfoTitle[
        sizeof(trayIcon.szInfoTitle) / sizeof(wchar_t) - 1
    ] = L'\0';

    wcsncpy(
        trayIcon.szInfo,
        wideMessage.c_str(),
        sizeof(trayIcon.szInfo) / sizeof(wchar_t) - 1
    );

    trayIcon.szInfo[
        sizeof(trayIcon.szInfo) / sizeof(wchar_t) - 1
    ] = L'\0';

    trayIcon.dwInfoFlags = NIIF_INFO;
    trayIcon.uTimeout = 10000;

    Shell_NotifyIconW(NIM_MODIFY, &trayIcon);

    trayIcon.uFlags = NIF_ICON | NIF_TIP;
}

void addTrayIcon() {
    ZeroMemory(&trayIcon, sizeof(trayIcon));

    trayIcon.cbSize = sizeof(NOTIFYICONDATAW);
    trayIcon.hWnd = NULL;
    trayIcon.uID = 1;
    trayIcon.uFlags = NIF_ICON | NIF_TIP;

    trayIcon.hIcon = LoadIconW(
        NULL,
        MAKEINTRESOURCEW(32512)
    );

    wcscpy(trayIcon.szTip, L"Smart Task Reminder");

    Shell_NotifyIconW(NIM_ADD, &trayIcon);
}

void removeTrayIcon() {
    Shell_NotifyIconW(NIM_DELETE, &trayIcon);
}

// =====================================================
// PENYIMPANAN DATA
// =====================================================

void saveTasks() {
    ofstream file("tasks.txt");

    for (size_t i = 0; i < tasks.size(); i++) {
        file << tasks[i].deadline << "|"
             << tasks[i].reminded3Days << "|"
             << tasks[i].reminded1Day << "|"
             << tasks[i].remindedOverdue << "|"
             << tasks[i].name << "|"
             << tasks[i].course << "\n";
    }
}

void loadTasks() {
    ifstream file("tasks.txt");

    string line;

    while (getline(file, line)) {
        stringstream ss(line);

        string deadline, r3, r1, overdue, name, course;

        if (!getline(ss, deadline, '|')) continue;
        if (!getline(ss, r3, '|')) continue;
        if (!getline(ss, r1, '|')) continue;
        if (!getline(ss, overdue, '|')) continue;
        if (!getline(ss, name, '|')) continue;
        if (!getline(ss, course)) continue;

        Task task;

        task.deadline = (time_t)atoll(deadline.c_str());
        task.reminded3Days = r3 == "1";
        task.reminded1Day = r1 == "1";
        task.remindedOverdue = overdue == "1";
        task.name = name;
        task.course = course;

        tasks.push_back(task);
    }
}

void saveCompleted() {
    ofstream file("completed_tasks.txt");

    for (size_t i = 0; i < completedTasks.size(); i++) {
        file << completedTasks[i].completedAt << "|"
             << completedTasks[i].deadline << "|"
             << completedTasks[i].name << "|"
             << completedTasks[i].course << "\n";
    }
}

void loadCompleted() {
    ifstream file("completed_tasks.txt");

    string line;

    while (getline(file, line)) {
        stringstream ss(line);

        string completedAt, deadline, name, course;

        if (!getline(ss, completedAt, '|')) continue;
        if (!getline(ss, deadline, '|')) continue;
        if (!getline(ss, name, '|')) continue;
        if (!getline(ss, course)) continue;

        History history;

        history.completedAt = (time_t)atoll(completedAt.c_str());
        history.deadline = (time_t)atoll(deadline.c_str());
        history.name = name;
        history.course = course;

        completedTasks.push_back(history);
    }
}

// =====================================================
// PENGURUTAN
// =====================================================

// Comparator dibuat sebagai fungsi biasa agar kompatibel dengan
// MinGW 6.3.0 dan menghindari masalah parsing lambda pada konfigurasi lama.
bool compareTaskDeadline(const Task& a, const Task& b) {
    return a.deadline < b.deadline;
}

bool compareHistoryCompletedAt(const History& a, const History& b) {
    return a.completedAt > b.completedAt;
}

void sortTasks() {
    if (tasks.size() > 1) {
        std::sort(tasks.begin(), tasks.end(), compareTaskDeadline);
    }
}

void sortHistory() {
    if (completedTasks.size() > 1) {
        std::sort(completedTasks.begin(), completedTasks.end(),
                  compareHistoryCompletedAt);
    }
}

// =====================================================
// TUGAS SELESAI
// =====================================================

void markCompleted(int index) {
    if (index < 0 || index >= (int)tasks.size()) {
        cout << "Nomor tugas tidak valid.\n";
        return;
    }

    History history;

    history.name = tasks[index].name;
    history.course = tasks[index].course;
    history.deadline = tasks[index].deadline;
    history.completedAt = time(NULL);

    completedTasks.push_back(history);

    tasks.erase(tasks.begin() + index);

    saveTasks();
    saveCompleted();

    cout << "\nTugas berhasil dipindahkan ke riwayat selesai!\n";
}

// =====================================================
// BERANDA 1: TAMBAH TUGAS
// =====================================================

void addTask() {
    char answer = 'y';

    while (answer == 'y') {
        Task task;

        cout << "\n========== TAMBAH TUGAS ==========\n";

        task.name = inputText("Nama tugas       : ");
        if (!validText(task.name)) {
            cout << "Nama tugas tidak valid.\n";
            continue;
        }

        task.course = inputText("Mata kuliah      : ");
        if (!validText(task.course)) {
            cout << "Nama mata kuliah tidak valid.\n";
            continue;
        }

        string date = inputText("Tanggal (YYYY-MM-DD): ");
        string hour = inputText("Jam (HH:MM)      : ");

        task.deadline = parseDateTime(date, hour);

        if (task.deadline == (time_t)-1 ||
            task.deadline <= time(NULL)) {
            cout << "Tanggal atau jam tidak valid.\n";
            continue;
        }

        task.reminded3Days = false;
        task.reminded1Day = false;
        task.remindedOverdue = false;

        EnterCriticalSection(&taskLock);

        tasks.push_back(task);
        sortTasks();
        saveTasks();

        LeaveCriticalSection(&taskLock);

        cout << "\nTugas berhasil ditambahkan!\n";

        string choice = toLower(
            inputText("Masih ada tugas lain? (y/n): ")
        );

        answer = choice.empty() ? 'n' : choice[0];
    }
}

// =====================================================
// BERANDA 2: HAPUS TUGAS
// =====================================================

void deleteTask() {
    EnterCriticalSection(&taskLock);

    sortTasks();

    if (tasks.empty()) {
        LeaveCriticalSection(&taskLock);
        cout << "\nTidak ada tugas aktif.\n";
        return;
    }

    cout << "\n========== HAPUS TUGAS ==========\n";

    for (size_t i = 0; i < tasks.size(); i++) {
        cout << i + 1 << ". "
             << tasks[i].name
             << " (" << tasks[i].course << ")\n";
    }

    LeaveCriticalSection(&taskLock);

    int number = inputNumber("\nNomor tugas yang dihapus: ");

    EnterCriticalSection(&taskLock);

    if (number < 1 || number > (int)tasks.size()) {
        LeaveCriticalSection(&taskLock);
        cout << "Nomor tidak valid.\n";
        return;
    }

    Task deleted = tasks[number - 1];

    ofstream file("deleted_tasks.txt", ios::app);

    file << time(NULL) << "|"
         << deleted.deadline << "|"
         << deleted.name << "|"
         << deleted.course << "\n";

    file.close();

    tasks.erase(tasks.begin() + number - 1);

    saveTasks();

    LeaveCriticalSection(&taskLock);

    cout << "Tugas berhasil dihapus.\n";
}

// =====================================================
// BERANDA 3: CEK TUGAS
// =====================================================

void checkTasks() {
    EnterCriticalSection(&taskLock);

    sortTasks();

    cout << "\n========== DAFTAR TUGAS ==========\n";

    int overdue = 0;

    if (tasks.empty()) {
        cout << "Tidak ada tugas aktif.\n";
    }

    for (size_t i = 0; i < tasks.size(); i++) {
        int days = remainingDays(tasks[i].deadline);

        cout << i + 1 << ". "
             << tasks[i].name
             << " (sisa " << days << " hari)\n";

        cout << "   Mata kuliah : " << tasks[i].course << "\n";
        cout << "   Deadline    : "
             << timeToString(tasks[i].deadline) << "\n";

        if (tasks[i].deadline < time(NULL)) {
            overdue++;
        }
    }

    int totalActive = (int)tasks.size();
    int totalCompleted = (int)completedTasks.size();

    cout << "\n========== STATISTIK ==========\n";
    cout << "Tugas tersisa          : " << totalActive << "\n";
    cout << "Tugas terlambat        : " << overdue << "\n";
    cout << "Total selesai keseluruhan: "
         << totalCompleted << "\n";

    LeaveCriticalSection(&taskLock);

    string answer = toLower(
        inputText("\nAda tugas yang sudah selesai? (y/n): ")
    );

    if (answer == "y") {
        int number = inputNumber("Nomor tugas yang selesai: ");

        EnterCriticalSection(&taskLock);
        markCompleted(number - 1);
        LeaveCriticalSection(&taskLock);
    }
}

// =====================================================
// BERANDA 4: RIWAYAT SELESAI
// =====================================================

void showHistory() {
    EnterCriticalSection(&taskLock);

    sortHistory();

    cout << "\n========== RIWAYAT SELESAI ==========\n";

    if (completedTasks.empty()) {
        cout << "Belum ada tugas yang selesai.\n";
        LeaveCriticalSection(&taskLock);
        return;
    }

    cout << "1. Tampilkan 3 terakhir\n";
    cout << "2. Tampilkan 5 terakhir\n";
    cout << "3. Tampilkan 10 terakhir\n";
    cout << "4. Tampilkan semua\n";

    LeaveCriticalSection(&taskLock);

    int choice = inputNumber("Pilihan: ");

    if (choice < 1 || choice > 4) {
        cout << "Pilihan tidak valid.\n";
        return;
    }

    EnterCriticalSection(&taskLock);

    sortHistory();

    int limit = (int)completedTasks.size();

    if (choice == 1) limit = 3;
    if (choice == 2) limit = 5;
    if (choice == 3) limit = 10;

    if (limit > (int)completedTasks.size()) {
        limit = (int)completedTasks.size();
    }

    for (int i = 0; i < limit; i++) {
        cout << "\n" << i + 1 << ". "
             << completedTasks[i].name << "\n";

        cout << "   Mata kuliah : "
             << completedTasks[i].course << "\n";

        cout << "   Deadline    : "
             << timeToString(completedTasks[i].deadline) << "\n";

        cout << "   Diselesaikan: "
             << timeToString(completedTasks[i].completedAt)
             << "\n";
    }

    LeaveCriticalSection(&taskLock);
}

// =====================================================
// BERANDA 5: TUGAS TERLAMBAT
// =====================================================

void showOverdue() {
    EnterCriticalSection(&taskLock);

    sortTasks();

    vector<int> overdueIndexes;

    cout << "\n========== TUGAS TERLAMBAT ==========\n";

    for (size_t i = 0; i < tasks.size(); i++) {
        if (tasks[i].deadline < time(NULL)) {
            overdueIndexes.push_back((int)i);

            cout << overdueIndexes.size() << ". "
                 << tasks[i].name << "\n";

            cout << "   Mata kuliah: "
                 << tasks[i].course << "\n";

            cout << "   Deadline: "
                 << timeToString(tasks[i].deadline) << "\n";
        }
    }

    LeaveCriticalSection(&taskLock);

    if (overdueIndexes.empty()) {
        cout << "Tidak ada tugas terlambat.\n";
        return;
    }

    int number = inputNumber(
        "\nNomor tugas yang sudah selesai (0 jika tidak ada): "
    );

    if (number == 0) return;

    if (number < 1 || number > (int)overdueIndexes.size()) {
        cout << "Nomor tidak valid.\n";
        return;
    }

    EnterCriticalSection(&taskLock);

    markCompleted(overdueIndexes[number - 1]);

    LeaveCriticalSection(&taskLock);
}

// =====================================================
// BERANDA 6: EDIT TUGAS
// =====================================================

void editTask() {
    EnterCriticalSection(&taskLock);

    sortTasks();

    if (tasks.empty()) {
        LeaveCriticalSection(&taskLock);
        cout << "Tidak ada tugas untuk diedit.\n";
        return;
    }

    cout << "\n========== EDIT TUGAS ==========\n";

    for (size_t i = 0; i < tasks.size(); i++) {
        cout << i + 1 << ". "
             << tasks[i].name
             << " (" << tasks[i].course << ")\n";
    }

    LeaveCriticalSection(&taskLock);

    int number = inputNumber("\nPilih nomor tugas: ");

    EnterCriticalSection(&taskLock);

    if (number < 1 || number > (int)tasks.size()) {
        LeaveCriticalSection(&taskLock);
        cout << "Nomor tidak valid.\n";
        return;
    }

    int index = number - 1;

    cout << "\nBagian yang ingin diubah:\n";
    cout << "1. Nama tugas\n";
    cout << "2. Mata kuliah\n";
    cout << "3. Tanggal deadline\n";
    cout << "4. Jam deadline\n";

    LeaveCriticalSection(&taskLock);

    int choice = inputNumber("Pilihan: ");

    EnterCriticalSection(&taskLock);

    if (choice == 1) {
        string value = inputText("Nama baru: ");

        if (!validText(value)) {
            LeaveCriticalSection(&taskLock);
            cout << "Nama tidak valid.\n";
            return;
        }

        tasks[index].name = value;
    }
    else if (choice == 2) {
        string value = inputText("Mata kuliah baru: ");

        if (!validText(value)) {
            LeaveCriticalSection(&taskLock);
            cout << "Mata kuliah tidak valid.\n";
            return;
        }

        tasks[index].course = value;
    }
    else if (choice == 3 || choice == 4) {
        string date = dateToString(tasks[index].deadline);
        string hour = hourToString(tasks[index].deadline);

        LeaveCriticalSection(&taskLock);

        if (choice == 3) {
            date = inputText("Tanggal baru (YYYY-MM-DD): ");
        } else {
            hour = inputText("Jam baru (HH:MM): ");
        }

        time_t newDeadline = parseDateTime(date, hour);

        if (newDeadline == (time_t)-1 ||
            newDeadline <= time(NULL)) {
            cout << "Tanggal atau jam tidak valid.\n";
            return;
        }

        EnterCriticalSection(&taskLock);

        tasks[index].deadline = newDeadline;

        // Pengingat dihitung ulang setelah deadline diubah
        tasks[index].reminded3Days = false;
        tasks[index].reminded1Day = false;
        tasks[index].remindedOverdue = false;
    }
    else {
        LeaveCriticalSection(&taskLock);
        cout << "Pilihan tidak valid.\n";
        return;
    }

    sortTasks();
    saveTasks();

    LeaveCriticalSection(&taskLock);

    cout << "\nTugas berhasil diperbarui!\n";
}

// =====================================================
// PEMERIKSA DEADLINE BACKGROUND
// =====================================================

DWORD WINAPI deadlineWorker(LPVOID parameter) {
    while (running) {
        Sleep(TIMER_INTERVAL);

        if (!running) break;

        EnterCriticalSection(&taskLock);

        time_t now = time(NULL);
        bool changed = false;

        for (size_t i = 0; i < tasks.size(); i++) {
            double remaining = difftime(
                tasks[i].deadline, now
            );

            if (remaining > 0 &&
                remaining <= 3 * 86400 &&
                !tasks[i].reminded3Days) {

                showNotification(
                    "Deadline 3 Hari Lagi",
                    tasks[i].name + " - " + tasks[i].course
                );

                tasks[i].reminded3Days = true;
                changed = true;
            }

            if (remaining > 0 &&
                remaining <= 86400 &&
                !tasks[i].reminded1Day) {

                showNotification(
                    "Deadline 1 Hari Lagi",
                    tasks[i].name + " - " + tasks[i].course
                );

                tasks[i].reminded1Day = true;
                changed = true;
            }

            if (remaining <= 0 &&
                !tasks[i].remindedOverdue) {

                showNotification(
                    "Tugas Terlambat!",
                    tasks[i].name + " - " + tasks[i].course
                );

                tasks[i].remindedOverdue = true;
                changed = true;
            }
        }

        if (changed) {
            saveTasks();
        }

        LeaveCriticalSection(&taskLock);
    }

    return 0;
}

// =====================================================
// NAVIGASI UTAMA
// =====================================================

void showHome() {
    cout << "\n";
    cout << "========================================\n";
    cout << "          SMART TASK REMINDER\n";
    cout << "========================================\n";
    cout << "1. Tambah Tugas\n";
    cout << "2. Hapus Tugas\n";
    cout << "3. Cek Tugas\n";
    cout << "4. Riwayat Selesai\n";
    cout << "5. Tugas Terlambat\n";
    cout << "6. Edit Tugas\n";
    cout << "0. Keluar\n";
    cout << "========================================\n";
}

// =====================================================
// MAIN
// =====================================================

int main() {
    SetConsoleOutputCP(CP_UTF8);

    InitializeCriticalSection(&taskLock);

    loadTasks();
    loadCompleted();

    sortTasks();
    sortHistory();

    addTrayIcon();

    // Pemeriksaan pertama langsung saat aplikasi dibuka
    EnterCriticalSection(&taskLock);

    time_t now = time(NULL);
    bool changed = false;

    for (size_t i = 0; i < tasks.size(); i++) {
        double remaining = difftime(tasks[i].deadline, now);

        if (remaining > 0 &&
            remaining <= 3 * 86400 &&
            !tasks[i].reminded3Days) {

            showNotification(
                "Deadline 3 Hari Lagi",
                tasks[i].name + " - " + tasks[i].course
            );

            tasks[i].reminded3Days = true;
            changed = true;
        }

        if (remaining > 0 &&
            remaining <= 86400 &&
            !tasks[i].reminded1Day) {

            showNotification(
                "Deadline 1 Hari Lagi",
                tasks[i].name + " - " + tasks[i].course
            );

            tasks[i].reminded1Day = true;
            changed = true;
        }

        if (remaining <= 0 &&
            !tasks[i].remindedOverdue) {

            showNotification(
                "Tugas Terlambat!",
                tasks[i].name + " - " + tasks[i].course
            );

            tasks[i].remindedOverdue = true;
            changed = true;
        }
    }

    if (changed) saveTasks();

    LeaveCriticalSection(&taskLock);

    // Menjalankan pemeriksaan deadline di background
    workerThread = CreateThread(
        NULL,
        0,
        deadlineWorker,
        NULL,
        0,
        NULL
    );

    if (workerThread == NULL) {
        cout << "Gagal menjalankan pemeriksa deadline.\n";
        removeTrayIcon();
        DeleteCriticalSection(&taskLock);
        return 1;
    }

    bool active = true;

    while (active) {
        showHome();

        int choice = inputNumber("Pilih menu: ");

        switch (choice) {
            case 1:
                addTask();
                break;

            case 2:
                deleteTask();
                break;

            case 3:
                checkTasks();
                break;

            case 4:
                showHistory();
                break;

            case 5:
                showOverdue();
                break;

            case 6:
                editTask();
                break;

            case 0:
                active = false;
                break;

            default:
                cout << "Pilihan tidak tersedia.\n";
        }

        if (active) {
            cout << "\nTekan ENTER untuk kembali ke beranda...";
            string pause;
            getline(cin, pause);
        }
    }

    running = false;

    // Menunggu thread berhenti
    WaitForSingleObject(workerThread, INFINITE);
    CloseHandle(workerThread);

    EnterCriticalSection(&taskLock);
    saveTasks();
    saveCompleted();
    LeaveCriticalSection(&taskLock);

    removeTrayIcon();

    DeleteCriticalSection(&taskLock);

    cout << "\nSmart Task Reminder berhasil ditutup.\n";

    return 0;
}
