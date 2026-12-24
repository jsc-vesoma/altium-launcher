/* cross_paint_lock_probe: a process paints into another process's window while it moves a
 * child window of its own in there, as the browser processes of WebView2 and CefSharp do
 * inside Altium Designer. Moving the child drops cached DCs of the other process's window.
 * With patch 30 alone, dropping one flushed the shared surface while the USER lock was held:
 * the flush sends a message, and Wine ended the painter with "BUG: holding USER lock"
 * (patch 48).
 *
 *   cross_paint_lock_probe.exe              host
 *   cross_paint_lock_probe.exe paint <hwnd> painter; exit status 0 if it survived
 */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>

static void pump(int ms)
{
    DWORD end = GetTickCount() + ms; MSG msg;
    do { while (PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE)) { TranslateMessage(&msg); DispatchMessageW(&msg); } Sleep(5); }
    while (GetTickCount() < end);
}

static int paint(HWND target)
{
    HBRUSH red = CreateSolidBrush(RGB(255, 0, 0));
    HWND child = CreateWindowW(L"Static", L"", WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS, 0, 0, 40, 40,
                               target, NULL, GetModuleHandleW(NULL), NULL);
    RECT rc;
    int i;

    if (!child) { printf("painter: no child window, error %lu\n", GetLastError()); return 2; }
    GetClientRect(target, &rc);
    for (i = 0; i < 20; i++)
    {
        /* two DCs share the surface; one goes back to the cache, the other draws */
        HDC used = GetDCEx(target, NULL, DCX_CACHE | DCX_CLIPCHILDREN);
        HDC cached = GetDCEx(target, NULL, DCX_CACHE | DCX_CLIPCHILDREN);
        ReleaseDC(target, cached);
        FillRect(used, &rc, red);
        SetWindowPos(child, NULL, 5 * i, 5 * i, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
        ReleaseDC(target, used);
    }
    DestroyWindow(child);
    return 0;
}

int main(int argc, char **argv)
{
    char cmd[MAX_PATH + 64], self[MAX_PATH];
    STARTUPINFOA si = { sizeof(si) };
    PROCESS_INFORMATION pi;
    WNDCLASSW wc = {0};
    DWORD code = 99;
    HWND hwnd;
    int i;

    if (argc > 2 && !strcmp(argv[1], "paint")) return paint((HWND)(ULONG_PTR)strtoull(argv[2], NULL, 16));

    wc.lpfnWndProc = DefWindowProcW; wc.hInstance = GetModuleHandleW(NULL);
    wc.lpszClassName = L"CrossPaintLock"; wc.hbrBackground = GetStockObject(WHITE_BRUSH);
    RegisterClassW(&wc);
    hwnd = CreateWindowW(L"CrossPaintLock", L"cross-process paint probe", WS_OVERLAPPEDWINDOW | WS_VISIBLE,
                         200, 200, 400, 300, NULL, NULL, wc.hInstance, NULL);
    pump(500);
    GetModuleFileNameA(NULL, self, sizeof(self));
    snprintf(cmd, sizeof(cmd), "\"%s\" paint %p", self, (void *)hwnd);
    if (!CreateProcessA(NULL, cmd, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi)) { printf("cannot start painter\n"); return 2; }
    for (i = 0; i < 1500 && WaitForSingleObject(pi.hProcess, 0) == WAIT_TIMEOUT; i++) pump(10);
    if (i == 1500) TerminateProcess(pi.hProcess, 98);
    WaitForSingleObject(pi.hProcess, 2000);
    GetExitCodeProcess(pi.hProcess, &code);
    if (!code) printf("PAINT LOCK OK\n");
    else printf("painter died or hung, exit status %#lx\n", code);
    return code ? 1 : 0;
}
