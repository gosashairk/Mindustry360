Mindustry360 — XSDK cloud-build boot test

This ZIP is SOURCE ONLY; no compiled XEX is included.

Milestone 0 creates an xsdk CMake title with title ID 4D443336. It initializes the GPU/display at 720p, clears a frame to a solid color, presents repeatedly, logs, and exits on controller Back. The original LibXenon game source remains untouched in src/game.c, src/game.h and src/main_xenon.c; game logic is not yet ported to xsdk graphics/input.

Cloud build:
1) GitHub Actions runs the workflow in .github/workflows/xex-build.yml on push to main.
2) On success, download the Mindustry360-XEX artifact. It contains Mindustry360/default.xex.
3) Copy the Mindustry360 folder to USB or via Aurora FTP into a scanned games folder, then refresh Aurora.

The toolchain build is unproven until Actions succeeds and the console launches the XEX. Check logs and fix errors iteratively.
