// Mindustry360 Xbox 360 graphics diagnostic title.
#include <stdint.h>
#include "xsdk/gpu.h"
#include "xsdk/kernel.h"
#include "xsdk/log.h"
#include "xsdk/present.h"

#define BUFFERS 2
#define SWAP_INTERVAL 1
#define DISPLAY_TIMEOUT_MS 5000

int main(void) {
    xsdk_log_write("Mindustry360 diagnostic: start");

    NTSTATUS status = xsdk_gpu_open();
    if (!NT_SUCCESS(status)) {
        xsdk_log_write("DIAGNOSTIC ERROR: gpu open failed: 0x%08X", (unsigned)status);
        return 1;
    }

    uint32_t width = 0;
    uint32_t height = 0;
    status = xsdk_present_open(XSDK_DISPLAY_720P, BUFFERS, SWAP_INTERVAL, &width, &height);
    if (!NT_SUCCESS(status)) {
        xsdk_log_write("DIAGNOSTIC ERROR: present open failed: 0x%08X", (unsigned)status);
        xsdk_gpu_close();
        return 1;
    }

    xsdk_log_write("DIAGNOSTIC READY: display %ux%u", (unsigned)width, (unsigned)height);
    xsdk_log_write("Back button is intentionally ignored; title stays open.");

    uint32_t frame = 0;
    uint32_t begin_failures = 0;

    for (;;) {
        uint32_t address = 0;
        status = xsdk_present_begin(&address, DISPLAY_TIMEOUT_MS);

        if (!NT_SUCCESS(status)) {
            ++begin_failures;
            if ((begin_failures % 12u) == 1u) {
                xsdk_log_write("DIAGNOSTIC WARNING: present_begin failed: 0x%08X (count=%u)",
                               (unsigned)status, (unsigned)begin_failures);
            }
            // Do not exit to the dashboard on a temporary display timeout.
            continue;
        }

        // Alternate clearly distinguishable colors so a frozen frame is obvious.
        // The pattern also confirms that frames continue to reach the display.
        uint32_t color;
        if (((frame / 120u) % 3u) == 0u) {
            color = 0xFF00A0FFu; // blue
        } else if (((frame / 120u) % 3u) == 1u) {
            color = 0xFF20D060u; // green
        } else {
            color = 0xFFFFB020u; // orange
        }

        xsdk_gpu_resolve(address, width, height, color);
        xsdk_present_end();
        ++frame;

        if ((frame % 120u) == 0u) {
            xsdk_log_write("DIAGNOSTIC HEARTBEAT: frames=%u, begin_failures=%u",
                           (unsigned)frame, (unsigned)begin_failures);
        }
    }

    // Intentionally unreachable: this diagnostic must not quit on controller input.
    // The dashboard can be used to terminate the title manually.
    xsdk_present_close();
    xsdk_gpu_close();
    return 0;
}
