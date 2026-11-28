// Mindustry360 first XEX smoke-test title for xsdk.
#include <stdint.h>
#include "xsdk/gpu.h"
#include "xsdk/kernel.h"
#include "xsdk/log.h"
#include "xsdk/present.h"
#define BUFFERS 2
#define SWAP_INTERVAL 1
#define DISPLAY_TIMEOUT_MS 5000
#define CLEAR_ARGB 0xFF102030u
int main(void) {
    xsdk_log_write("Mindustry360 boot: start");
    NTSTATUS status = xsdk_gpu_open();
    if (!NT_SUCCESS(status)) { xsdk_log_write("gpu open failed: 0x%08X", (unsigned)status); return 1; }
    uint32_t width=0, height=0;
    status=xsdk_present_open(XSDK_DISPLAY_720P, BUFFERS, SWAP_INTERVAL, &width, &height);
    if (!NT_SUCCESS(status)) { xsdk_log_write("present open failed: 0x%08X", (unsigned)status); xsdk_gpu_close(); return 1; }
    xsdk_log_write("display %ux%u", (unsigned)width, (unsigned)height);
    for (;;) {
        INPUT_STATE input={0};
        if (XamInputGetState(0,0,&input)==ERROR_SUCCESS && (input.gamepad.buttons & INPUT_GAMEPAD_BACK)) break;
        uint32_t address=0;
        status=xsdk_present_begin(&address,DISPLAY_TIMEOUT_MS);
        if (!NT_SUCCESS(status)) { xsdk_log_write("present begin failed: 0x%08X", (unsigned)status); break; }
        xsdk_gpu_resolve(address,width,height,CLEAR_ARGB);
        xsdk_present_end();
    }
    xsdk_present_close();
    status=xsdk_gpu_close();
    if (!NT_SUCCESS(status)) xsdk_log_write("gpu close failed: 0x%08X", (unsigned)status);
    xsdk_log_write("Mindustry360 boot: exit");
    return 0;
}
