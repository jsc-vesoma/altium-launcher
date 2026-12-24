/* d3d11_churn_probe: makes Direct3D 11 devices and drops them at once, over and over, as
 * Altium Designer does while it says "Starting GUI manager" (it tries each feature level).
 * DXMT ends the worker threads of the device then; if one was just about to wait for work, the
 * wake-up was lost and dropping the device waited for good: about one start of Altium in seven
 * stayed at the splash screen (packaging/dxmt-lost-wakeup.patch).
 *   d3d11_churn_probe.exe [devices]     default 400 */
#include <windows.h>
#include <d3d11.h>
#include <stdio.h>
#include <stdlib.h>

static volatile LONG made;

static DWORD WINAPI watchdog(void *arg)
{
    LONG last = -1;
    for (;;)
    {
        Sleep(10000);
        if (made == last)
        {
            printf("CHURN HANG after %ld devices\n", last);
            fflush(stdout);
            TerminateProcess(GetCurrentProcess(), 1);
        }
        last = made;
    }
}

int main(int argc, char **argv)
{
    int i, count = argc > 1 ? atoi(argv[1]) : 400;

    CreateThread(NULL, 0, watchdog, NULL, 0, NULL);
    for (i = 0; i < count; i++)
    {
        ID3D11Device *device = NULL;
        HRESULT hr = D3D11CreateDevice(NULL, D3D_DRIVER_TYPE_HARDWARE, NULL, 0, NULL, 0, D3D11_SDK_VERSION, &device, NULL, NULL);
        if (FAILED(hr)) { printf("no device, %#lx\n", hr); return 2; }
        device->lpVtbl->Release(device);
        InterlockedIncrement(&made);
    }
    printf("CHURN OK, %d devices\n", count);
    return 0;
}
