// Mindustry360 diagnostic: verify Back input without entering XSDK shutdown/cleanup.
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
    SCREEN_CLEAR_NORMAL = 0xFF101018,
    SCREEN_CLEAR_BACK = 0xFFB02020
};

static bool back_pressed(void)
{
    INPUT_STATE state = {0};
    if (XamInputGetState(0, 0, &state) != ERROR_SUCCESS)
        return false;
    return (state.gamepad.buttons & INPUT_GAMEPAD_BACK) != 0;
}

int main(void)
{
    xsdk_log_write("Mindustry360 diagnostic 20: start");
    NTSTATUS status = xsdk_gpu_open();
    if (!NT_SUCCESS(status)) {
        xsdk_log_write("Mindustry360 diagnostic: gpu_open failed 0x%08X", (unsigned)status);
        return 1;
    }

    uint32_t width = 0, height = 0;
    status = xsdk_present_open(XSDK_DISPLAY_720P, BUFFERS, SWAP_INTERVAL, &width, &height);
    if (!NT_SUCCESS(status)) {
        xsdk_log_write("Mindustry360 diagnostic: present_open failed 0x%08X", (unsigned)status);
        // Deliberately avoid GPU/presentation teardown in this diagnostic.
        for (;;) { }
    }

    xsdk_log_write("Mindustry360 diagnostic: presentation opened %ux%u", (unsigned)width, (unsigned)height);
    bool back_seen = false;
    uint32_t frame = 0;

    for (;;) {
        if (!back_seen && back_pressed()) {
            back_seen = true;
            xsdk_log_write("Mindustry360 diagnostic: Back input detected; cleanup intentionally disabled");
        }

        uint32_t address = 0;
        status = xsdk_present_begin(&address, BEGIN_TIMEOUT_MS);
        if (!NT_SUCCESS(status)) {
            xsdk_log_write("Mindustry360 diagnostic: present_begin failed 0x%08X", (unsigned)status);
            for (;;) { }
        }

        // A red screen means Back was detected. No close/free/cleanup calls are made.
        const uint32_t clear = back_seen ? SCREEN_CLEAR_BACK : SCREEN_CLEAR_NORMAL;
        xsdk_gpu_resolve(address, width, height, clear);
        xsdk_present_end();

        ++frame;
        if ((frame % 300u) == 0u)
            xsdk_log_write("Mindustry360 diagnostic: running frame %u, Back=%u",
                           (unsigned)frame, back_seen ? 1u : 0u);
    }
}
