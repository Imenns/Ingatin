
#define WINVER 0x0601
#define _WIN32_WINNT 0x0601
#define _WIN32_IE 0x0600

#include <windows.h>
#include <shellapi.h>
#include <conio.h>

#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include <algorithm>
#include <ctime>
#include <cstdio>
#include <cstdlib>
#include <iomanip>

using namespace std;

#define TIMER_INTERVAL 1000
#define TRAY_MESSAGE (WM_USER + 1)

struct Task {
    string name;
    string course;
    string category;
    time_t deadline;
    bool reminded3Days;
    bool reminded1Day;
    bool remindedOverdue;
};

struct History {
    string name;
    string course;
    string category;
    time_t deadline;
    time_t completedAt;
};

struct DeletedTask {
    string name;
    string course;
    string category;
    time_t deadline;
    time_t deletedAt;
};

vector<Task> tasks;
vector<History> completedTasks;

NOTIFYICONDATAW trayIcon;
CRITICAL_SECTION taskLock;

HANDLE workerThread = NULL;
volatile bool running = true;
HWND hiddenWindow = NULL;

// =====================================================
// UTILITAS INPUT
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

string toLower(string value) {
    for (size_t i = 0; i < value.size(); i++) {
        if (value[i] >= 'A' && value[i] <= 'Z') {
            value[i] = value[i] - 'A' + 'a';
        }
    }
    return value;
}

bool validText(const string& value) {
    return !value.empty() &&
           value.find('|') == string::npos &&
           value.find('\n') == string::npos &&
           value.find('\r') == string::npos;
}

string timeToString(time_t value) {
    struct tm* temp = localtime(&value);
    if (!temp) return "-";

    struct tm t = *temp;
    char buffer[40];

    strftime(buffer, sizeof(buffer), "%d-%m-%Y %H:%M", &t);
    return buffer;
}

string dateToString(time_t value) {
    struct tm* temp = localtime(&value);
    if (!temp) return "-";

    struct tm t = *temp;
    char buffer[20];

    strftime(buffer, sizeof(buffer), "%Y-%m-%d", &t);
    return buffer;
}

string hourToString(time_t value) {
    struct tm* temp = localtime(&value);
    if (!temp) return "-";

    struct tm t = *temp;
    char buffer[10];

    strftime(buffer, sizeof(buffer), "%H:%M", &t);
    return buffer;
}

// =====================================================
// VALIDASI TANGGAL DAN JAM
// =====================================================

bool isDigits(const string& value) {
    for (size_t i = 0; i < value.size(); i++) {
        if (value[i] < '0' || value[i] > '9') {
            return false;
        }
    }
    return true;
}

time_t parseDateTime(const string& dateText,
                     const string& timeText) {
    if (dateText.size() != 10 ||
        timeText.size() != 5) {
        return (time_t)-1;
    }

    if (dateText[4] != '-' ||
        dateText[7] != '-' ||
        timeText[2] != ':') {
        return (time_t)-1;
    }

    string yearText = dateText.substr(0, 4);
    string monthText = dateText.substr(5, 2);
    string dayText = dateText.substr(8, 2);
    string hourText = timeText.substr(0, 2);
    string minuteText = timeText.substr(3, 2);

    if (!isDigits(yearText) ||
        !isDigits(monthText) ||
        !isDigits(dayText) ||
        !isDigits(hourText) ||
        !isDigits(minuteText)) {
        return (time_t)-1;
    }

    int year = atoi(yearText.c_str());
    int month = atoi(monthText.c_str());
    int day = atoi(dayText.c_str());
    int hour = atoi(hourText.c_str());
    int minute = atoi(minuteText.c_str());

    if (year < 1900 ||
        month < 1 || month > 12 ||
        day < 1 || day > 31 ||
        hour < 0 || hour > 23 ||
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

    if (result == (time_t)-1) {
        return (time_t)-1;
    }

    struct tm* check = localtime(&result);

    if (!check ||
        check->tm_year != year - 1900 ||
        check->tm_mon != month - 1 ||
        check->tm_mday != day ||
        check->tm_hour != hour ||
        check->tm_min != minute) {
        return (time_t)-1;
    }

    return result;
}

// =====================================================
// PERHITUNGAN SISA HARI DAN COUNTDOWN
// =====================================================


int remainingDays(time_t deadline) {
    time_t now = time(NULL);

    // Salin hasil localtime pertama sebelum pemanggilan berikutnya.
    struct tm* nowPtr = localtime(&now);
    if (!nowPtr) return 0;
    struct tm today = *nowPtr;

    struct tm* deadlinePtr = localtime(&deadline);
    if (!deadlinePtr) return 0;
    struct tm target = *deadlinePtr;

    // Mengatur jam, menit, dan detik menjadi nol
    today.tm_hour = 0;
    today.tm_min = 0;
    today.tm_sec = 0;

    target.tm_hour = 0;
    target.tm_min = 0;
    target.tm_sec = 0;

    // Mengubah kembali menjadi time_t
    time_t todayValue = mktime(&today);
    time_t targetValue = mktime(&target);

    // Menghitung selisih hari kalender
    return (int)(difftime(targetValue, todayValue) / 86400);
}


string countdown(time_t deadline) {
    time_t now = time(NULL);
    double difference = difftime(deadline, now);

    if (difference <= 0) {
        return "TERLAMBAT";
    }

    long long seconds = (long long)difference;

    long long days = seconds / 86400;
    seconds %= 86400;

    long long hours = seconds / 3600;
    seconds %= 3600;

    long long minutes = seconds / 60;
    seconds %= 60;

    stringstream ss;

    ss << days << " hari : "
       << hours << " jam : "
       << minutes << " menit : "
       << seconds << " detik";

    return ss.str();
}

// =====================================================
// PENGURUTAN
// =====================================================

bool compareTaskDeadline(const Task& a, const Task& b) {
    return a.deadline < b.deadline;
}

bool compareHistoryCompletedAt(const History& a,
                               const History& b) {
    return a.completedAt > b.completedAt;
}

void sortTasks() {
    if (tasks.size() > 1) {
        std::sort(tasks.begin(), tasks.end(),
                  compareTaskDeadline);
    }
}

void sortHistory() {
    if (completedTasks.size() > 1) {
        std::sort(completedTasks.begin(),
                  completedTasks.end(),
                  compareHistoryCompletedAt);
    }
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
             << tasks[i].category << "|"
             << tasks[i].name << "|"
             << tasks[i].course << "\n";
    }
}

void loadTasks() {
    ifstream file("tasks.txt");
    string line;

    while (getline(file, line)) {
        stringstream ss(line);

        vector<string> fields;
        string field;

        while (getline(ss, field, '|')) {
            fields.push_back(field);
        }

        if (fields.size() < 6) continue;

        Task task;

        task.deadline = (time_t)atoll(fields[0].c_str());
        task.reminded3Days = fields[1] == "1";
        task.reminded1Day = fields[2] == "1";
        task.remindedOverdue = fields[3] == "1";

        if (fields.size() >= 7) {
            task.category = fields[4];
            task.name = fields[5];
            task.course = fields[6];
        } else {
            task.category = "Tugas Pribadi";
            task.name = fields[4];
            task.course = fields[5];
        }

        tasks.push_back(task);
    }
}

void saveCompleted() {
    ofstream file("completed_tasks.txt");

    for (size_t i = 0; i < completedTasks.size(); i++) {
        file << completedTasks[i].completedAt << "|"
             << completedTasks[i].deadline << "|"
             << completedTasks[i].category << "|"
             << completedTasks[i].name << "|"
             << completedTasks[i].course << "\n";
    }
}

void loadCompleted() {
    ifstream file("completed_tasks.txt");
    string line;

    while (getline(file, line)) {
        stringstream ss(line);

        vector<string> fields;
        string field;

        while (getline(ss, field, '|')) {
            fields.push_back(field);
        }

        if (fields.size() < 4) continue;

        History history;

        history.completedAt =
            (time_t)atoll(fields[0].c_str());

        history.deadline =
            (time_t)atoll(fields[1].c_str());

        if (fields.size() >= 5) {
            history.category = fields[2];
            history.name = fields[3];
            history.course = fields[4];
        } else {
            history.category = "Tugas Pribadi";
            history.name = fields[2];
            history.course = fields[3];
        }

        completedTasks.push_back(history);
    }
}

// =====================================================
// NOTIFIKASI WINDOWS DAN SYSTEM TRAY
// =====================================================

wstring toWide(const string& value) {
    int size = MultiByteToWideChar(
        CP_UTF8, 0, value.c_str(), -1, NULL, 0
    );

    if (size <= 0) {
        size = MultiByteToWideChar(
            CP_ACP, 0, value.c_str(), -1, NULL, 0
        );

        if (size <= 0) return L"";

        vector<wchar_t> buffer(size);

        MultiByteToWideChar(
            CP_ACP, 0, value.c_str(), -1,
            &buffer[0], size
        );

        return wstring(&buffer[0]);
    }

    vector<wchar_t> buffer(size);

    MultiByteToWideChar(
        CP_UTF8, 0, value.c_str(), -1,
        &buffer[0], size
    );

    return wstring(&buffer[0]);
}

void showNotification(const string& title,
                      const string& message) {
    if (!hiddenWindow) return;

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

LRESULT CALLBACK windowProcedure(
    HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam
) {
    if (message == TRAY_MESSAGE) {
        if (lParam == WM_LBUTTONDBLCLK) {
            ShowWindow(hwnd, SW_SHOW);
        }
    }

    if (message == WM_DESTROY) {
        PostQuitMessage(0);
        return 0;
    }

    return DefWindowProcW(hwnd, message, wParam, lParam);
}

bool createTrayWindow() {
    WNDCLASSW wc = {};

    wc.lpfnWndProc = windowProcedure;
    wc.hInstance = GetModuleHandleW(NULL);
    wc.lpszClassName = L"SmartTaskReminderWindow";

    RegisterClassW(&wc);

    hiddenWindow = CreateWindowW(
        L"SmartTaskReminderWindow",
        L"Smart Task Reminder",
        WS_OVERLAPPED,
        0, 0, 0, 0,
        NULL, NULL,
        GetModuleHandleW(NULL),
        NULL
    );

    if (!hiddenWindow) return false;

    ZeroMemory(&trayIcon, sizeof(trayIcon));

    trayIcon.cbSize = sizeof(NOTIFYICONDATAW);
    trayIcon.hWnd = hiddenWindow;
    trayIcon.uID = 1;
    trayIcon.uFlags = NIF_ICON | NIF_TIP | NIF_MESSAGE;
    trayIcon.uCallbackMessage = TRAY_MESSAGE;

    trayIcon.hIcon = LoadIconW(
        NULL, MAKEINTRESOURCEW(32512)
    );

    wcscpy(trayIcon.szTip, L"Smart Task Reminder");

    return Shell_NotifyIconW(NIM_ADD, &trayIcon) != FALSE;
}

void removeTrayIcon() {
    Shell_NotifyIconW(NIM_DELETE, &trayIcon);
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
    history.category = tasks[index].category;
    history.deadline = tasks[index].deadline;
    history.completedAt = time(NULL);

    completedTasks.push_back(history);

    tasks.erase(tasks.begin() + index);

    sortHistory();

    saveTasks();
    saveCompleted();

    cout << "\nTugas berhasil dipindahkan ke riwayat selesai!\n";
}

// =====================================================
// PILIH KATEGORI
// =====================================================

string chooseCategory() {
    cout << "\nKategori tugas:\n";
    cout << "1. Tugas Kelompok\n";
    cout << "2. Tugas Pribadi\n";

    int choice = inputNumber("Pilih kategori: ");

    if (choice == 1) return "Tugas Kelompok";
    if (choice == 2) return "Tugas Pribadi";

    return "";
}

string chooseCategoryFilter() {
    cout << "\nPilih jenis tugas:\n";
    cout << "1. Tugas Kelompok\n";
    cout << "2. Tugas Pribadi\n";
    cout << "0. Batal\n";

    int choice = inputNumber("Pilih jenis tugas: ");

    if (choice == 1) return "Tugas Kelompok";
    if (choice == 2) return "Tugas Pribadi";

    return "";
}

// =====================================================
// 1. TAMBAH TUGAS
// =====================================================

void addTask() {
    string answer = "y";

    while (answer == "y") {
        Task task;

        cout << "\n========== TAMBAH TUGAS ==========\n";

        // Jenis tugas dipilih terlebih dahulu.
        task.category = chooseCategory();

        if (task.category.empty()) {
            cout << "Kategori tidak valid. Penambahan tugas dibatalkan.\n";
            return;
        }

        task.name = inputText("Nama tugas: ");

        if (!validText(task.name)) {
            cout << "Nama tugas tidak valid.\n";
            continue;
        }

        task.course = inputText("Mata kuliah: ");

        if (!validText(task.course)) {
            cout << "Mata kuliah tidak valid.\n";
            continue;
        }

        string date = inputText("Tanggal (YYYY-MM-DD): ");
        string hour = inputText("Jam (HH:MM): ");

        task.deadline = parseDateTime(date, hour);

        if (task.deadline == (time_t)-1) {
            cout << "Format tanggal atau jam tidak valid!\n";
            continue;
        }

        if (task.deadline <= time(NULL)) {
            cout << "Deadline harus berada di masa mendatang!\n";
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

        answer = toLower(
            inputText("Tambah tugas lainnya? (y/n): ")
        );
    }
}

// =====================================================
// 2. HAPUS TUGAS
// =====================================================

void deleteTask() {
    string category = chooseCategoryFilter();

    if (category.empty()) {
        cout << "Pemilihan jenis tugas dibatalkan.\n";
        return;
    }

    EnterCriticalSection(&taskLock);
    sortTasks();

    vector<int> filteredIndexes;

    cout << "\n========== HAPUS TUGAS ==========\n";

    for (size_t i = 0; i < tasks.size(); i++) {
        if (tasks[i].category == category) {
            filteredIndexes.push_back((int)i);
            cout << filteredIndexes.size() << ". "
                 << tasks[i].name << "\n";
        }
    }

    LeaveCriticalSection(&taskLock);

    if (filteredIndexes.empty()) {
        cout << "Tidak ada tugas pada jenis tersebut.\n";
        return;
    }

    int number = inputNumber("Nomor tugas yang dihapus (0 untuk batal): ");
    if (number == 0) return;

    EnterCriticalSection(&taskLock);

    if (number < 1 || number > (int)filteredIndexes.size()) {
        LeaveCriticalSection(&taskLock);
        cout << "Nomor tidak valid.\n";
        return;
    }

    int actualIndex = filteredIndexes[number - 1];

    if (actualIndex < 0 || actualIndex >= (int)tasks.size() ||
        tasks[actualIndex].category != category) {
        LeaveCriticalSection(&taskLock);
        cout << "Data tugas berubah. Silakan ulangi menu.\n";
        return;
    }

    Task deleted = tasks[actualIndex];

    ofstream file("deleted_tasks.txt", ios::app);
    file << time(NULL) << "|"
         << deleted.deadline << "|"
         << deleted.category << "|"
         << deleted.name << "|"
         << deleted.course << "\n";
    file.close();

    tasks.erase(tasks.begin() + actualIndex);
    saveTasks();

    LeaveCriticalSection(&taskLock);

    cout << "Tugas berhasil dihapus.\n";
}

// =====================================================
// 3. CEK TUGAS
// =====================================================

void checkTasks() {
    string category = chooseCategoryFilter();

    if (category.empty()) {
        cout << "Pemilihan jenis tugas dibatalkan.\n";
        return;
    }

    EnterCriticalSection(&taskLock);
    sortTasks();

    vector<int> filteredIndexes;
    int overdue = 0;

    cout << "\n========== DAFTAR TUGAS: "
         << category << " ==========\n";

    for (size_t i = 0; i < tasks.size(); i++) {
        if (tasks[i].category != category) continue;

        filteredIndexes.push_back((int)i);
        int days = remainingDays(tasks[i].deadline);

        cout << "\n" << filteredIndexes.size() << ". "
             << tasks[i].name
             << " (sisa " << days << " hari)\n";
        cout << "   Mata kuliah : " << tasks[i].course << "\n";
        cout << "   Kategori    : " << tasks[i].category << "\n";
        cout << "   Deadline    : " << timeToString(tasks[i].deadline) << "\n";

        if (tasks[i].deadline < time(NULL)) overdue++;
    }

    cout << "\n========== STATISTIK ==========\n";
    cout << "Tugas tersisa pada kategori ini : "
         << filteredIndexes.size() << "\n";
    cout << "Tugas terlambat pada kategori ini: "
         << overdue << "\n";
    cout << "Total selesai keseluruhan       : "
         << completedTasks.size() << "\n";

    LeaveCriticalSection(&taskLock);

    if (filteredIndexes.empty()) {
        cout << "Tidak ada tugas pada jenis tersebut.\n";
        return;
    }

    string answer = toLower(
        inputText("\nAda tugas yang sudah selesai? (y/n): ")
    );

    if (answer == "y") {
        int number = inputNumber("Nomor tugas yang selesai (0 untuk batal): ");
        if (number == 0) return;

        if (number < 1 || number > (int)filteredIndexes.size()) {
            cout << "Nomor tugas tidak valid.\n";
            return;
        }

        EnterCriticalSection(&taskLock);
        int actualIndex = filteredIndexes[number - 1];

        if (actualIndex >= 0 && actualIndex < (int)tasks.size() &&
            tasks[actualIndex].category == category) {
            markCompleted(actualIndex);
        } else {
            cout << "Data tugas berubah. Silakan ulangi menu.\n";
        }
        LeaveCriticalSection(&taskLock);
    }
}

// =====================================================
// 4. RIWAYAT SELESAI
// =====================================================

void showHistory() {
    EnterCriticalSection(&taskLock);

    sortHistory();

    if (completedTasks.empty()) {
        LeaveCriticalSection(&taskLock);
        cout << "Belum ada riwayat tugas selesai.\n";
        return;
    }

    cout << "\n========== RIWAYAT SELESAI ==========\n";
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

        cout << "   Kategori    : "
             << completedTasks[i].category << "\n";

        cout << "   Deadline    : "
             << timeToString(completedTasks[i].deadline) << "\n";

        cout << "   Diselesaikan: "
             << timeToString(completedTasks[i].completedAt)
             << "\n";
    }

    LeaveCriticalSection(&taskLock);
}

// =====================================================
// 5. TUGAS TERLAMBAT
// =====================================================

void showOverdue() {
    string category = chooseCategoryFilter();

    if (category.empty()) {
        cout << "Pemilihan jenis tugas dibatalkan.\n";
        return;
    }

    EnterCriticalSection(&taskLock);
    sortTasks();

    vector<int> overdueIndexes;

    cout << "\n========== TUGAS TERLAMBAT: "
         << category << " ==========\n";

    for (size_t i = 0; i < tasks.size(); i++) {
        if (tasks[i].category == category &&
            tasks[i].deadline < time(NULL)) {
            overdueIndexes.push_back((int)i);

            cout << overdueIndexes.size() << ". "
                 << tasks[i].name << "\n";
            cout << "   Mata kuliah: " << tasks[i].course << "\n";
            cout << "   Kategori: " << tasks[i].category << "\n";
            cout << "   Deadline: " << timeToString(tasks[i].deadline) << "\n";
        }
    }

    LeaveCriticalSection(&taskLock);

    if (overdueIndexes.empty()) {
        cout << "Tidak ada tugas terlambat pada jenis tersebut.\n";
        return;
    }

    int number = inputNumber(
        "\nNomor tugas selesai (0 untuk batal): "
    );

    if (number == 0) return;

    if (number < 1 || number > (int)overdueIndexes.size()) {
        cout << "Nomor tidak valid.\n";
        return;
    }

    EnterCriticalSection(&taskLock);
    int actualIndex = overdueIndexes[number - 1];

    if (actualIndex >= 0 && actualIndex < (int)tasks.size() &&
        tasks[actualIndex].category == category &&
        tasks[actualIndex].deadline < time(NULL)) {
        markCompleted(actualIndex);
    } else {
        cout << "Data tugas berubah. Silakan ulangi menu.\n";
    }

    LeaveCriticalSection(&taskLock);
}

// =====================================================
// 6. EDIT TUGAS
// =====================================================

void editTask() {
    string category = chooseCategoryFilter();

    if (category.empty()) {
        cout << "Pemilihan jenis tugas dibatalkan.\n";
        return;
    }

    EnterCriticalSection(&taskLock);
    sortTasks();

    vector<int> filteredIndexes;

    cout << "\n========== EDIT TUGAS: "
         << category << " ==========\n";

    for (size_t i = 0; i < tasks.size(); i++) {
        if (tasks[i].category == category) {
            filteredIndexes.push_back((int)i);
            cout << filteredIndexes.size() << ". "
                 << tasks[i].name << "\n";
        }
    }

    LeaveCriticalSection(&taskLock);

    if (filteredIndexes.empty()) {
        cout << "Tidak ada tugas pada jenis tersebut.\n";
        return;
    }

    int number = inputNumber("Pilih nomor tugas (0 untuk batal): ");
    if (number == 0) return;

    if (number < 1 || number > (int)filteredIndexes.size()) {
        cout << "Nomor tidak valid.\n";
        return;
    }

    int index = filteredIndexes[number - 1];

    cout << "\nBagian yang ingin diubah:\n";
    cout << "1. Nama tugas\n";
    cout << "2. Mata kuliah\n";
    cout << "3. Kategori\n";
    cout << "4. Tanggal deadline\n";
    cout << "5. Jam deadline\n";

    int choice = inputNumber("Pilihan: ");

    if (choice < 1 || choice > 5) {
        cout << "Pilihan tidak valid.\n";
        return;
    }

    string value;
    string newCategory;
    string date;
    string hour;

    EnterCriticalSection(&taskLock);

    if (index < 0 || index >= (int)tasks.size() ||
        tasks[index].category != category) {
        LeaveCriticalSection(&taskLock);
        cout << "Data tugas berubah. Silakan ulangi menu.\n";
        return;
    }

    if (choice == 4 || choice == 5) {
        date = dateToString(tasks[index].deadline);
        hour = hourToString(tasks[index].deadline);
    }

    LeaveCriticalSection(&taskLock);

    if (choice == 1 || choice == 2) {
        value = inputText("Masukkan nilai baru: ");

        if (!validText(value)) {
            cout << "Input tidak valid.\n";
            return;
        }
    }
    else if (choice == 3) {
        newCategory = chooseCategory();

        if (newCategory.empty()) {
            cout << "Kategori tidak valid.\n";
            return;
        }
    }
    else if (choice == 4) {
        date = inputText("Tanggal baru (YYYY-MM-DD): ");
    }
    else if (choice == 5) {
        hour = inputText("Jam baru (HH:MM): ");
    }

    time_t newDeadline = (time_t)-1;

    if (choice == 4 || choice == 5) {
        newDeadline = parseDateTime(date, hour);

        if (newDeadline == (time_t)-1 ||
            newDeadline <= time(NULL)) {
            cout << "Tanggal atau jam tidak valid.\n";
            return;
        }
    }

    EnterCriticalSection(&taskLock);

    if (index < 0 || index >= (int)tasks.size() ||
        tasks[index].category != category) {
        LeaveCriticalSection(&taskLock);
        cout << "Data tugas berubah. Silakan ulangi menu.\n";
        return;
    }

    if (choice == 1) tasks[index].name = value;
    else if (choice == 2) tasks[index].course = value;
    else if (choice == 3) tasks[index].category = newCategory;
    else if (choice == 4 || choice == 5) {
        tasks[index].deadline = newDeadline;
        tasks[index].reminded3Days = false;
        tasks[index].reminded1Day = false;
        tasks[index].remindedOverdue = false;
    }

    sortTasks();
    saveTasks();

    LeaveCriticalSection(&taskLock);

    cout << "Tugas berhasil diperbarui!\n";
}

// =====================================================
// 7. COUNTDOWN DEADLINE
// =====================================================

void showCountdown() {
    while (true) {
        system("cls");

        EnterCriticalSection(&taskLock);

        sortTasks();

        cout << "============================================\n";
        cout << "             COUNTDOWN DEADLINE\n";
        cout << "============================================\n";

        cout << "Waktu sekarang: "
             << timeToString(time(NULL)) << "\n\n";

        if (tasks.empty()) {
            cout << "Belum ada tugas aktif.\n";
        }

        size_t countdownLimit = tasks.size() < 5 ? tasks.size() : 5;

        for (size_t i = 0; i < countdownLimit; i++) {
            cout << i + 1 << ". "
                 << tasks[i].name << "\n";

            cout << "   Mata kuliah : "
                 << tasks[i].course << "\n";

            cout << "   Kategori    : "
                 << tasks[i].category << "\n";

            cout << "   Deadline    : "
                 << timeToString(tasks[i].deadline) << "\n";

            cout << "   Countdown   : "
                 << countdown(tasks[i].deadline) << "\n";

            cout << "--------------------------------------------\n";
        }

        LeaveCriticalSection(&taskLock);

        cout << "\nCountdown diperbarui setiap detik.\n";
        cout << "Tekan Q untuk kembali ke menu.\n";

        for (int i = 0; i < 1; i++) {
            if (_kbhit()) {
                int key = _getch();

                if (key == 'q' || key == 'Q') {
                    while (_kbhit()) _getch();
                    return;
                }
            }

            Sleep(1000);
        }
    }
}

// =====================================================
// PEMERIKSA DEADLINE BACKGROUND
// =====================================================

void checkDeadlineNotifications() {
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
}

DWORD WINAPI deadlineWorker(LPVOID parameter) {
    while (running) {
        // Periksa tiap detik agar proses berhenti cepat saat aplikasi ditutup.
        for (int i = 0; i < TIMER_INTERVAL / 1000 && running; i++) {
            Sleep(1000);
        }

        if (!running) break;

        checkDeadlineNotifications();
    }

    return 0;
}

// =====================================================
// MENU UTAMA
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
    cout << "7. Countdown Deadline\n";
    cout << "0. Keluar\n";
    cout << "========================================\n";
}

// =====================================================
// MAIN PROGRAM
// =====================================================

int main() {
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);

    InitializeCriticalSection(&taskLock);

    loadTasks();
    loadCompleted();

    sortTasks();
    sortHistory();

    if (!createTrayWindow()) {
        cout << "Peringatan: System Tray tidak berhasil dibuat.\n";
    }

    // Pemeriksaan notifikasi saat program dibuka
    checkDeadlineNotifications();

    workerThread = CreateThread(
        NULL,
        0,
        deadlineWorker,
        NULL,
        0,
        NULL
    );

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

            case 7:
                showCountdown();
                break;

            case 0:
                active = false;
                break;

            default:
                cout << "Pilihan tidak tersedia.\n";
                break;
        }

        if (active) {
            string back = toLower(
                inputText("\nKembali ke Beranda? (y/n): ")
            );

            if (back == "n") {
                active = false;
            } else if (back != "y") {
                cout << "Pilihan tidak dikenali. Kembali ke Beranda.\n";
            }
        }
    }

    // Menghentikan thread background
    running = false;

    if (workerThread) {
        // Thread memeriksa flag running setiap detik, sehingga dapat berhenti cepat.
        WaitForSingleObject(workerThread, 5000);
        CloseHandle(workerThread);
        workerThread = NULL;
    }

    EnterCriticalSection(&taskLock);
    saveTasks();
    saveCompleted();
    LeaveCriticalSection(&taskLock);

    removeTrayIcon();

    if (hiddenWindow) {
        DestroyWindow(hiddenWindow);
        hiddenWindow = NULL;
    }

    DeleteCriticalSection(&taskLock);

    cout << "\nSmart Task Reminder ditutup.\n";

    return 0;
}
