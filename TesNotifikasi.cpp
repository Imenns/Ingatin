
#define WINVER 0x0601
#define _WIN32_WINNT 0x0601
#define _WIN32_IE 0x0600

#include <windows.h>
#include <shellapi.h>
#include <iostream>
#include <cstring>

using namespace std;

#define WM_TRAYICON (WM_USER + 1)

NOTIFYICONDATAW trayIcon;
HWND mainWindow = NULL;

// Menampilkan notifikasi
void showNotification() {
    trayIcon.uFlags = NIF_INFO;

    wcscpy(
        trayIcon.szInfoTitle,
        L"TES NOTIFIKASI"
    );

    wcscpy(
        trayIcon.szInfo,
        L"Notifikasi Windows berhasil ditampilkan!"
    );

    trayIcon.dwInfoFlags = NIIF_INFO;
    trayIcon.uTimeout = 10000;

    BOOL result = Shell_NotifyIconW(
        NIM_MODIFY,
        &trayIcon
    );

    if (result) {
        cout << "Perintah notifikasi berhasil dikirim!\n";
    } else {
        cout << "Gagal mengirim notifikasi!\n";
    }

    trayIcon.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
}

// Prosedur window
LRESULT CALLBACK WindowProcedure(
    HWND hwnd,
    UINT message,
    WPARAM wParam,
    LPARAM lParam
) {
    switch (message) {
        case WM_DESTROY:
            Shell_NotifyIconW(NIM_DELETE, &trayIcon);
            PostQuitMessage(0);
            return 0;

        default:
            return DefWindowProcW(
                hwnd, message, wParam, lParam
            );
    }
}

int main() {
    cout << "===============================\n";
    cout << "     TEST WINDOWS NOTIFICATION\n";
    cout << "===============================\n";

    HINSTANCE instance = GetModuleHandleW(NULL);

    // Membuat window tersembunyi
    WNDCLASSW wc = {};
    wc.lpfnWndProc = WindowProcedure;
    wc.hInstance = instance;
    wc.lpszClassName = L"TestNotificationWindow";

    if (!RegisterClassW(&wc)) {
        cout << "Gagal mendaftarkan window!\n";
        return 1;
    }

    mainWindow = CreateWindowW(
        L"TestNotificationWindow",
        L"Test Notification",
        WS_OVERLAPPEDWINDOW,
        0, 0, 0, 0,
        NULL, NULL, instance, NULL
    );

    if (mainWindow == NULL) {
        cout << "Gagal membuat window!\n";
        return 1;
    }

    // Menyiapkan ikon System Tray
    ZeroMemory(&trayIcon, sizeof(trayIcon));

    trayIcon.cbSize = sizeof(NOTIFYICONDATAW);
    trayIcon.hWnd = mainWindow;
    trayIcon.uID = 1;
    trayIcon.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
    trayIcon.uCallbackMessage = WM_TRAYICON;

    trayIcon.hIcon = LoadIconW(
        NULL,
        MAKEINTRESOURCEW(32512)
    );

    wcscpy(
        trayIcon.szTip,
        L"Test Notification"
    );

    if (!Shell_NotifyIconW(NIM_ADD, &trayIcon)) {
        cout << "Gagal menambahkan ikon System Tray!\n";
        return 1;
    }

    cout << "Ikon System Tray berhasil dibuat.\n";

    // Menampilkan notifikasi
    showNotification();

    cout << "\nTekan ENTER untuk keluar...\n";
    cin.get();

    // Membersihkan ikon
    Shell_NotifyIconW(NIM_DELETE, &trayIcon);

    return 0;
}
