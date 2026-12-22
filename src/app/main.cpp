#include "app/tray_app.h"

#include <commctrl.h>
#include <objbase.h>

#include <cwchar>

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR commandLine, int) {
    // "--background" is used by the Start with Windows entry: start silently.
    const bool startedAtSignIn = wcsstr(commandLine, L"--background") != nullptr;

    // One instance per user session; a second launch shows the running one.
    HANDLE mutex = CreateMutexW(nullptr, TRUE, L"Local\\ObexPasswordVault.SingleInstance");
    const DWORD mutexError = GetLastError();
    // Access denied: the running one was started as administrator. Two at once
    // would overwrite each other's vault.
    const bool elevated = !mutex && mutexError == ERROR_ACCESS_DENIED;
    if (mutexError == ERROR_ALREADY_EXISTS || elevated) {
        if (startedAtSignIn) return 0;
        bool shown = false;
        if (HWND running = FindWindowW(obex::kTrayWindowClass, nullptr)) {
            AllowSetForegroundWindow(ASFW_ANY);
            // Windows doesn't let this message reach an elevated window.
            shown = PostMessageW(running, obex::WM_APP_SHOW, 0, 0) != FALSE;
        }
        if (elevated && !shown) {
            MessageBoxW(nullptr, L"Obex is already open as administrator. Open it from its icon in the notification area.",
                        L"Obex Password Vault", MB_OK | MB_ICONINFORMATION | MB_SETFOREGROUND);
        }
        return 0;
    }

    if (FAILED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE))) return 1;
    INITCOMMONCONTROLSEX controls{sizeof(controls), ICC_STANDARD_CLASSES | ICC_BAR_CLASSES | ICC_TAB_CLASSES};
    InitCommonControlsEx(&controls);

    int exitCode = 0;
    {
        obex::TrayApp app;
        if (app.Initialize(instance, startedAtSignIn)) {
            MSG message;
            while (GetMessageW(&message, nullptr, 0, 0) > 0) {
                if (app.PreTranslate(message)) continue;
                TranslateMessage(&message);
                DispatchMessageW(&message);
            }
        } else {
            exitCode = 1;
        }
    }
    CoUninitialize();
    ReleaseMutex(mutex);
    CloseHandle(mutex);
    return exitCode;
}
