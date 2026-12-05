// Mindustry360: first XSDK build wired to the actual game loop.
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "mindustry360_shaders.h"
#include "game.h"
#include "xsdk/gpu.h"
#include "xsdk/kernel.h"
#include "xsdk/log.h"
#include "xsdk/present.h"
#include "xsdk/shader.h"
#include "xsdk/texture.h"

enum {
    BUFFERS = 2, SWAP_INTERVAL = 1, BEGIN_TIMEOUT_MS = 5000,
    FENCE_TIMEOUT_MS = 1000, VERTEX_FLOATS = 4,
    VERTEX_STRIDE = VERTEX_FLOATS * 4, VERTICES_BYTES = 4 * VERTEX_STRIDE,
    CLEAR_ARGB = 0xFF101018, STICK_DEAD_ZONE = 8000
};

static Game game_state;
static uint32_t framebuffer[SCREEN_H][SCREEN_W];

static const XsdkVertexElement vertex_layout[] = {
    { .usage = XSDK_USAGE_POSITION, .format = XSDK_VERTEX_FLOAT2, .offset_bytes = 0 },
    { .usage = XSDK_USAGE_TEXCOORD, .format = XSDK_VERTEX_FLOAT2, .offset_bytes = 8 }
};

static void put_pixel(int x, int y, uint8_t r, uint8_t g, uint8_t b)
{
    if (x >= 0 && y >= 0 && x < SCREEN_W && y < SCREEN_H)
        framebuffer[y][x] = 0xFF000000u | ((uint32_t)r << 16) | ((uint32_t)g << 8) | b;
}

static int stick_direction(int16_t value)
{
    if (value > STICK_DEAD_ZONE) return 1;
    if (value < -STICK_DEAD_ZONE) return -1;
    return 0;
}

static void read_game_input(Input *out, bool *back)
{
    INPUT_STATE state = { 0 };
    *out = (Input){ 0 };
    *back = false;
    if (XamInputGetState(0, 0, &state) != ERROR_SUCCESS)
        return;

    const INPUT_GAMEPAD *pad = &state.gamepad;
    out->dx = stick_direction(pad->thumb_lx);
    out->dy = -stick_direction(pad->thumb_ly);
    if (out->dx == 0) {
        if (pad->buttons & INPUT_GAMEPAD_DPAD_RIGHT) out->dx = 1;
        else if (pad->buttons & INPUT_GAMEPAD_DPAD_LEFT) out->dx = -1;
    }
    if (out->dy == 0) {
        if (pad->buttons & INPUT_GAMEPAD_DPAD_UP) out->dy = -1;
        else if (pad->buttons & INPUT_GAMEPAD_DPAD_DOWN) out->dy = 1;
    }
    out->a = (pad->buttons & INPUT_GAMEPAD_A) != 0;
    out->b = (pad->buttons & INPUT_GAMEPAD_B) != 0;
    out->lb = (pad->buttons & INPUT_GAMEPAD_LEFT_SHOULDER) != 0;
    out->rb = (pad->buttons & INPUT_GAMEPAD_RIGHT_SHOULDER) != 0;
    *back = (pad->buttons & INPUT_GAMEPAD_BACK) != 0;
}

static void write_quad(volatile uint32_t *vertices)
{
    static const float quad[4][VERTEX_FLOATS] = {
        { -0.8f, -0.97777778f, 0.0f, 1.0f },
        {  0.8f, -0.97777778f, 1.0f, 1.0f },
        { -0.8f,  0.97777778f, 0.0f, 0.0f },
        {  0.8f,  0.97777778f, 1.0f, 0.0f }
    };
    uint32_t words[VERTICES_BYTES / 4];
    memcpy(words, quad, sizeof quad);
    for (uint32_t i = 0; i < VERTICES_BYTES / 4; ++i)
        vertices[i] = words[i];
    xsdk_gpu_invalidate(xsdk_gpu_address(vertices), VERTICES_BYTES);
}

static bool run_game(XsdkShader *vertex, XsdkShader *pixel, XsdkTexture *texture,
                     const XsdkSamplerState *sampler, volatile uint32_t *vertices,
                     uint32_t width, uint32_t height)
{
    game_init(&game_state, 0x3602026u);
    for (uint32_t frame = 0;; ++frame) {
        Input input;
        bool back = false;
        read_game_input(&input, &back);
        if (back) {
            xsdk_log_write("Mindustry360: Back pressed; leaving game loop");
            return true;
        }

        game_update(&game_state, &input);
        game_render(&game_state, put_pixel);

        // Reuse one texture only after the previous frame has stopped sampling it.
        NTSTATUS status = xsdk_gpu_wait(xsdk_gpu_fence(), FENCE_TIMEOUT_MS);
        if (!NT_SUCCESS(status)) {
            xsdk_log_write("Mindustry360: GPU fence wait failed: 0x%08X", (unsigned)status);
            return false;
        }
        xsdk_texture_upload(texture, 0, framebuffer, sizeof framebuffer[0]);
        xsdk_gpu_invalidate(texture->address, texture->size_bytes);

        uint32_t address = 0;
        status = xsdk_present_begin(&address, BEGIN_TIMEOUT_MS);
        if (!NT_SUCCESS(status)) {
            xsdk_log_write("Mindustry360: present_begin failed: 0x%08X", (unsigned)status);
            return false;
        }

        xsdk_gpu_set_target(width, height);
        xsdk_gpu_set_shaders(vertex, pixel);
        xsdk_built_shader_set_literals(&game_vert);
        xsdk_built_shader_set_literals(&game_frag);
        xsdk_gpu_set_texture(GAME_FRAG_SAMPLER_0_0, texture, sampler);
        xsdk_gpu_set_vertices(0, xsdk_gpu_address(vertices), VERTICES_BYTES);
        xsdk_gpu_draw(XSDK_PRIMITIVE_TRIANGLE_STRIP, 4);
        xsdk_gpu_resolve(address, width, height, CLEAR_ARGB);
        xsdk_present_end();

        if (frame == 0)
            xsdk_log_write("Mindustry360: first game frame submitted (%ux%u)", (unsigned)width, (unsigned)height);
    }
}

int main(void)
{
    xsdk_log_write("Mindustry360: starting XSDK game build");
    NTSTATUS status = xsdk_gpu_open();
    if (!NT_SUCCESS(status)) {
        xsdk_log_write("Mindustry360: gpu_open failed: 0x%08X", (unsigned)status);
        return 1;
    }

    XsdkShader vertex = { 0 }, pixel = { 0 };
    XsdkTexture texture = { 0 };
    XsdkSamplerState sampler_state = { 0 };
    volatile uint32_t *vertices = NULL;
    bool vertex_loaded = false, pixel_loaded = false;
    bool texture_created = false, presentation_open = false;
    int result = 1;

    status = xsdk_shader_load(&vertex, game_vert.container, game_vert.container_bytes);
    if (!NT_SUCCESS(status)) {
        xsdk_log_write("Mindustry360: vertex shader load failed: 0x%08X", (unsigned)status);
        goto cleanup;
    }
    vertex_loaded = true;

    status = xsdk_shader_load(&pixel, game_frag.container, game_frag.container_bytes);
    if (!NT_SUCCESS(status)) {
        xsdk_log_write("Mindustry360: pixel shader load failed: 0x%08X", (unsigned)status);
        goto cleanup;
    }
    pixel_loaded = true;

    status = xsdk_shader_set_vertex_layout(
        &vertex, vertex_layout, sizeof vertex_layout / sizeof vertex_layout[0],
        (const uint32_t[]){ VERTEX_STRIDE });
    if (!NT_SUCCESS(status)) {
        xsdk_log_write("Mindustry360: vertex layout failed: 0x%08X", (unsigned)status);
        goto cleanup;
    }

    status = xsdk_texture_create(&texture, XSDK_FORMAT_A8R8G8B8, SCREEN_W, SCREEN_H, 1, true);
    if (!NT_SUCCESS(status)) {
        xsdk_log_write("Mindustry360: game texture creation failed: 0x%08X", (unsigned)status);
        goto cleanup;
    }
    texture_created = true;

    const XsdkSampler sampler = {
        .mag_filter = XSDK_FILTER_POINT, .min_filter = XSDK_FILTER_POINT,
        .mip_filter = XSDK_FILTER_POINT,
        .address_u = XSDK_ADDRESS_CLAMP, .address_v = XSDK_ADDRESS_CLAMP
    };
    xsdk_texture_sampler_state(&sampler_state, &sampler);

    vertices = xsdk_gpu_alloc(VERTICES_BYTES);
    if (!vertices) {
        xsdk_log_write("Mindustry360: quad vertex allocation failed");
        goto cleanup;
    }
    write_quad(vertices);

    uint32_t width = 0, height = 0;
    status = xsdk_present_open(XSDK_DISPLAY_720P, BUFFERS, SWAP_INTERVAL, &width, &height);
    if (!NT_SUCCESS(status)) {
        xsdk_log_write("Mindustry360: present_open failed: 0x%08X", (unsigned)status);
        goto cleanup;
    }
    presentation_open = true;
    xsdk_log_write("Mindustry360: presentation ready %ux%u; entering game loop", (unsigned)width, (unsigned)height);
    result = run_game(&vertex, &pixel, &texture, &sampler_state, vertices, width, height) ? 0 : 1;

cleanup:
    if (presentation_open) xsdk_present_close();
    if (vertices) xsdk_gpu_free(vertices);
    if (texture_created) xsdk_texture_free(&texture);
    if (pixel_loaded) xsdk_shader_free(&pixel);
    if (vertex_loaded) xsdk_shader_free(&vertex);
    status = xsdk_gpu_close();
    if (!NT_SUCCESS(status))
        xsdk_log_write("Mindustry360: gpu_close failed: 0x%08X", (unsigned)status);
    xsdk_log_write("Mindustry360: exit status %d", result);
    return result;
}
