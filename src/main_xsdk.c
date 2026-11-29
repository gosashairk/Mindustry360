// Mindustry360 staged boot diagnostic: isolate XSDK GPU/display presentation from shaders and textures.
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
    SCREEN_CLEAR_A = 0xFF101018,
    SCREEN_CLEAR_B = 0xFF183020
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
    xsdk_log_write("Mindustry360 diagnostic 18: start");
    NTSTATUS status = xsdk_gpu_open();
    if (!NT_SUCCESS(status)) {
        xsdk_log_write("Mindustry360 diagnostic: gpu_open failed 0x%08X", (unsigned)status);
        return 1;
    }
    xsdk_log_write("Mindustry360 diagnostic: GPU opened");

    uint32_t width = 0, height = 0;
    status = xsdk_present_open(XSDK_DISPLAY_720P, BUFFERS, SWAP_INTERVAL, &width, &height);
    if (!NT_SUCCESS(status)) {
        xsdk_log_write("Mindustry360 diagnostic: present_open failed 0x%08X", (unsigned)status);
        xsdk_gpu_close();
        return 1;
    }
    xsdk_log_write("Mindustry360 diagnostic: presentation opened %ux%u", (unsigned)width, (unsigned)height);

    uint32_t frame = 0;
    for (;;) {
        if (back_pressed())
            break;

        uint32_t address = 0;
        status = xsdk_present_begin(&address, BEGIN_TIMEOUT_MS);
        if (!NT_SUCCESS(status)) {
            xsdk_log_write("Mindustry360 diagnostic: present_begin failed 0x%08X at frame %u",
                           (unsigned)status, (unsigned)frame);
            break;
        }

        // No shaders, vertex buffers, textures, or game code: only clear and present.
        const uint32_t clear = ((frame / 120u) & 1u) ? SCREEN_CLEAR_B : SCREEN_CLEAR_A;
        xsdk_gpu_resolve(address, width, height, clear);
        xsdk_present_end();

        ++frame;
        if ((frame % 60u) == 0u)
            xsdk_log_write("Mindustry360 diagnostic: presented %u frames", (unsigned)frame);
    }

    xsdk_log_write("Mindustry360 diagnostic: Back detected after %u frames", (unsigned)frame);
    xsdk_log_write("Mindustry360 diagnostic: before present_close");
    xsdk_present_close();
    xsdk_log_write("Mindustry360 diagnostic: after present_close");
    xsdk_log_write("Mindustry360 diagnostic: before gpu_close");
    status = xsdk_gpu_close();
    xsdk_log_write("Mindustry360 diagnostic: after gpu_close status 0x%08X", (unsigned)status);
    if (!NT_SUCCESS(status))
        xsdk_log_write("Mindustry360 diagnostic: gpu_close failed 0x%08X", (unsigned)status);
    xsdk_log_write("Mindustry360 diagnostic: stopped after %u frames", (unsigned)frame);
    return 0;
}
