/* tall_window_probe: a window that insists on being taller than the screen (its smallest
 * size, WM_GETMINMAXINFO, does not fit). macOS shortens it, the program puts its height
 * back, and with patch 22 alone the Mac driver sent that back to macOS again without end:
 * the program hung as soon as the window opened (patch 48). */
#include <windows.h>
#include <stdio.h>

static int min_height;

static LRESULT CALLBACK proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    if (msg == WM_GETMINMAXINFO)
    {
        MINMAXINFO *info = (MINMAXINFO *)lp;
        info->ptMinTrackSize.x = 500;
        info->ptMinTrackSize.y = min_height;
        info->ptMaxTrackSize.y = min_height + 1000;
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

static DWORD WINAPI watchdog(void *arg)
{
    Sleep(12000);
    printf("TALL WINDOW HANG: the window's thread does not come back\n");
    fflush(stdout);
    TerminateProcess(GetCurrentProcess(), 1);
    return 0;
}

int main(void)
{
    WNDCLASSW wc = {0};
    DWORD start;
    MSG msg;
    HWND hwnd;
    RECT rc;

    CreateThread(NULL, 0, watchdog, NULL, 0, NULL);
    min_height = GetSystemMetrics(SM_CYSCREEN) + 300;
    wc.lpfnWndProc = proc; wc.hInstance = GetModuleHandleW(NULL);
    wc.lpszClassName = L"TallWindow"; wc.hbrBackground = GetStockObject(WHITE_BRUSH);
    RegisterClassW(&wc);
    hwnd = CreateWindowW(L"TallWindow", L"tall window probe", WS_OVERLAPPEDWINDOW | WS_VISIBLE,
                         100, 60, 500, min_height, NULL, NULL, wc.hInstance, NULL);
    for (start = GetTickCount(); GetTickCount() - start < 3000; Sleep(5))
    {
        while (PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE)) { TranslateMessage(&msg); DispatchMessageW(&msg); }
        if (GetTickCount() - start > 1000 && GetTickCount() - start < 1010)
            SetWindowPos(hwnd, NULL, 140, 90, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
    }
    GetWindowRect(hwnd, &rc);
    printf("TALL WINDOW OK: %ldx%ld, at least %d high wanted\n", rc.right - rc.left, rc.bottom - rc.top, min_height);
    return 0;
}
