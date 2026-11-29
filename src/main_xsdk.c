// Mindustry360 diagnostic 22: poll controller at 10 Hz, keep rendering, never shut down.
#include <stdbool.h>
#include <stdint.h>

#include "xsdk/gpu.h"
#include "xsdk/kernel.h"
#include "xsdk/log.h"
#include "xsdk/present.h"

enum {
    BUFFERS = 2,
    SWAP_INTERVAL = 1,
    BEGIN_TIMEOUT_MS = 5000,
    POLL_EVERY_FRAMES = 6,
    SCREEN_CLEAR_NORMAL = 0xFF101018,
    SCREEN_CLEAR_BACK = 0xFFB02020
};

int main(void)
{
    xsdk_log_write("Mindustry360 diagnostic 22: start; controller poll every 6 frames");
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
    bool back_seen = false;
    uint32_t frame = 0;
    uint32_t last_result = ERROR_DEVICE_NOT_CONNECTED;

    for (;;) {
        if (!back_seen && (frame % POLL_EVERY_FRAMES) == 0u) {
            INPUT_STATE state;
            last_result = XamInputGetState(0, 0, &state);
            if (last_result == ERROR_SUCCESS && (state.gamepad.buttons & INPUT_GAMEPAD_BACK) != 0) {
                back_seen = true;
                xsdk_log_write("Mindustry360 diagnostic: Back detected at frame %u", (unsigned)frame);
            }
            if ((frame % 600u) == 0u)
                xsdk_log_write("Mindustry360 diagnostic: input result 0x%08X", (unsigned)last_result);
        }

        uint32_t address = 0;
        status = xsdk_present_begin(&address, BEGIN_TIMEOUT_MS);
        if (!NT_SUCCESS(status)) {
            xsdk_log_write("Mindustry360 diagnostic: present_begin failed 0x%08X", (unsigned)status);
            for (;;) { }
        }

        const uint32_t clear = back_seen ? SCREEN_CLEAR_BACK : SCREEN_CLEAR_NORMAL;
        xsdk_gpu_resolve(address, width, height, clear);
        xsdk_present_end();
        ++frame;
    }
}
