// Mindustry360 diagnostic 21: GPU/display only, no controller polling or shutdown.
#include <stdint.h>

#include "xsdk/gpu.h"
#include "xsdk/kernel.h"
#include "xsdk/log.h"
#include "xsdk/present.h"

enum {
    BUFFERS = 2,
    SWAP_INTERVAL = 1,
    BEGIN_TIMEOUT_MS = 5000,
    SCREEN_CLEAR_A = 0xFF101018,
    SCREEN_CLEAR_B = 0xFF183020
};

int main(void)
{
    xsdk_log_write("Mindustry360 diagnostic 21: start; controller polling disabled");
    NTSTATUS status = xsdk_gpu_open();
    if (!NT_SUCCESS(status)) {
        xsdk_log_write("Mindustry360 diagnostic: gpu_open failed 0x%08X", (unsigned)status);
        for (;;) { }
    }

    uint32_t width = 0, height = 0;
    status = xsdk_present_open(XSDK_DISPLAY_720P, BUFFERS, SWAP_INTERVAL, &width, &height);
    if (!NT_SUCCESS(status)) {
        xsdk_log_write("Mindustry360 diagnostic: present_open failed 0x%08X", (unsigned)status);
        for (;;) { }
    }

    xsdk_log_write("Mindustry360 diagnostic: presentation opened %ux%u", (unsigned)width, (unsigned)height);

    uint32_t frame = 0;
    for (;;) {
        uint32_t address = 0;
        status = xsdk_present_begin(&address, BEGIN_TIMEOUT_MS);
        if (!NT_SUCCESS(status)) {
            xsdk_log_write("Mindustry360 diagnostic: present_begin failed 0x%08X", (unsigned)status);
            for (;;) { }
        }

        // This diagnostic deliberately ignores every controller button, including Back.
        const uint32_t clear = ((frame / 120u) & 1u) ? SCREEN_CLEAR_B : SCREEN_CLEAR_A;
        xsdk_gpu_resolve(address, width, height, clear);
        xsdk_present_end();

        ++frame;
        if ((frame % 300u) == 0u)
            xsdk_log_write("Mindustry360 diagnostic: still running frame %u", (unsigned)frame);
    }
}
