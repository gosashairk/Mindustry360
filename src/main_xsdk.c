// Mindustry360 playable tile-map renderer for the Xbox 360 XSDK.
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "game.h"
#include "mindustry360_shaders.h"
#include "xsdk/gpu.h"
#include "xsdk/kernel.h"
#include "xsdk/log.h"
#include "xsdk/present.h"
#include "xsdk/shader.h"
#include "xsdk/texture.h"

enum {
    BUFFERS = 2,
    SWAP_INTERVAL = 1,
    BEGIN_TIMEOUT_MS = 5000,
    CLEAR_ARGB = 0xFF101018,
    VERTEX_FLOATS = 6,
    VERTEX_COUNT = 6,
    VERTEX_BYTES = VERTEX_FLOATS * VERTEX_COUNT * 4
};

static Game game;
static uint32_t framebuffer[SCREEN_W * SCREEN_H];

typedef struct {
    float x, y, z, w, u, v;
} Vertex;

static const Vertex quad[VERTEX_COUNT] = {
    {-1.0f,  1.0f, 0.0f, 1.0f, 0.0f, 0.0f},
    {-1.0f, -1.0f, 0.0f, 1.0f, 0.0f, 1.0f},
    { 1.0f,  1.0f, 0.0f, 1.0f, 1.0f, 0.0f},
    { 1.0f,  1.0f, 0.0f, 1.0f, 1.0f, 0.0f},
    {-1.0f, -1.0f, 0.0f, 1.0f, 0.0f, 1.0f},
    { 1.0f, -1.0f, 0.0f, 1.0f, 1.0f, 1.0f}
};

static const XsdkVertexElement vertex_layout[] = {
    {.usage = XSDK_USAGE_POSITION, .format = XSDK_VERTEX_FLOAT4, .offset_bytes = 0},
    {.usage = XSDK_USAGE_TEXCOORD, .format = XSDK_VERTEX_FLOAT2, .usage_index = 0, .offset_bytes = 16}
};

static void put_pixel(int x, int y, uint8_t r, uint8_t g, uint8_t b)
{
    if ((unsigned)x >= SCREEN_W || (unsigned)y >= SCREEN_H)
        return;
    framebuffer[(uint32_t)y * SCREEN_W + (uint32_t)x] =
        0xFF000000u | ((uint32_t)r << 16) | ((uint32_t)g << 8) | (uint32_t)b;
}

static void read_input(Input *in, bool *back)
{
    INPUT_STATE state = {0};
    *in = (Input){0};
    *back = false;
    if (XamInputGetState(0, 0, &state) != ERROR_SUCCESS)
        return;

    const INPUT_GAMEPAD *pad = &state.gamepad;
    const int deadzone = 12000;
    if (pad->thumb_lx > deadzone || (pad->buttons & INPUT_GAMEPAD_DPAD_RIGHT))
        in->dx = 1;
    else if (pad->thumb_lx < -deadzone || (pad->buttons & INPUT_GAMEPAD_DPAD_LEFT))
        in->dx = -1;

    if (pad->thumb_ly > deadzone || (pad->buttons & INPUT_GAMEPAD_DPAD_UP))
        in->dy = -1;
    else if (pad->thumb_ly < -deadzone || (pad->buttons & INPUT_GAMEPAD_DPAD_DOWN))
        in->dy = 1;

    in->a = (pad->buttons & INPUT_GAMEPAD_A) != 0;
    in->b = (pad->buttons & INPUT_GAMEPAD_B) != 0;
    in->lb = (pad->buttons & INPUT_GAMEPAD_LEFT_SHOULDER) != 0;
    in->rb = (pad->buttons & INPUT_GAMEPAD_RIGHT_SHOULDER) != 0;
    *back = (pad->buttons & INPUT_GAMEPAD_BACK) != 0;
}

int main(void)
{
    xsdk_log_write("Mindustry360: starting playable map renderer");

    NTSTATUS status = xsdk_gpu_open();
    if (!NT_SUCCESS(status)) {
        xsdk_log_write("Mindustry360: gpu_open failed 0x%08X", (unsigned)status);
        return 1;
    }

    XsdkShader vertex_shader = {0};
    XsdkShader pixel_shader = {0};
    status = xsdk_shader_load(&vertex_shader, game_vert.container, game_vert.container_bytes);
    if (NT_SUCCESS(status))
        status = xsdk_shader_load(&pixel_shader, game_frag.container, game_frag.container_bytes);
    if (NT_SUCCESS(status))
        status = xsdk_shader_set_vertex_layout(
            &vertex_shader, vertex_layout, sizeof(vertex_layout) / sizeof(vertex_layout[0]),
            (const uint32_t[]){sizeof(Vertex)});
    if (!NT_SUCCESS(status)) {
        xsdk_log_write("Mindustry360: shader setup failed 0x%08X", (unsigned)status);
        xsdk_shader_free(&pixel_shader);
        xsdk_shader_free(&vertex_shader);
        xsdk_gpu_close();
        return 1;
    }

    volatile uint32_t *vertices = xsdk_gpu_alloc(VERTEX_BYTES);
    if (!vertices) {
        xsdk_log_write("Mindustry360: vertex allocation failed");
        xsdk_shader_free(&pixel_shader);
        xsdk_shader_free(&vertex_shader);
        xsdk_gpu_close();
        return 1;
    }
    uint32_t vertex_words[VERTEX_BYTES / 4];
    memcpy(vertex_words, quad, sizeof(quad));
    for (uint32_t i = 0; i < VERTEX_BYTES / 4; ++i)
        vertices[i] = vertex_words[i];
    xsdk_gpu_invalidate(xsdk_gpu_address(vertices), VERTEX_BYTES);

    XsdkTexture texture = {0};
    status = xsdk_texture_create(&texture, XSDK_FORMAT_A8R8G8B8, SCREEN_W, SCREEN_H, 1, true);
    if (!NT_SUCCESS(status)) {
        xsdk_log_write("Mindustry360: texture creation failed 0x%08X", (unsigned)status);
        xsdk_gpu_free(vertices);
        xsdk_shader_free(&pixel_shader);
        xsdk_shader_free(&vertex_shader);
        xsdk_gpu_close();
        return 1;
    }

    XsdkSampler sampler = {
        .mag_filter = XSDK_FILTER_POINT,
        .min_filter = XSDK_FILTER_POINT,
        .mip_filter = XSDK_FILTER_POINT,
        .address_u = XSDK_ADDRESS_CLAMP,
        .address_v = XSDK_ADDRESS_CLAMP,
        .address_w = XSDK_ADDRESS_CLAMP,
        .level_count = 1
    };
    XsdkSamplerState sampler_state;
    xsdk_texture_sampler_state(&sampler_state, &sampler);

    uint32_t width = 0, height = 0;
    status = xsdk_present_open(XSDK_DISPLAY_720P, BUFFERS, SWAP_INTERVAL, &width, &height);
    if (!NT_SUCCESS(status)) {
        xsdk_log_write("Mindustry360: present_open failed 0x%08X", (unsigned)status);
        xsdk_texture_free(&texture);
        xsdk_gpu_free(vertices);
        xsdk_shader_free(&pixel_shader);
        xsdk_shader_free(&vertex_shader);
        xsdk_gpu_close();
        return 1;
    }

    xsdk_log_write("Mindustry360: game renderer active, display %ux%u, map %ux%u",
                   (unsigned)width, (unsigned)height, (unsigned)MAP_W, (unsigned)MAP_H);
    game_init(&game, 0x3602026u);
    memset(framebuffer, 0, sizeof(framebuffer));

    uint32_t frame = 0;
    for (;;) {
        Input input;
        bool back;
        read_input(&input, &back);
        if (back)
            break;

        game_update(&game, &input);
        game_render(&game, put_pixel);

        xsdk_texture_upload(&texture, 0, framebuffer, SCREEN_W * 4);
        xsdk_gpu_invalidate(texture.address, texture.size_bytes);

        uint32_t address = 0;
        status = xsdk_present_begin(&address, BEGIN_TIMEOUT_MS);
        if (!NT_SUCCESS(status)) {
            xsdk_log_write("Mindustry360: present_begin failed 0x%08X", (unsigned)status);
            break;
        }

        xsdk_gpu_set_target(width, height);
        xsdk_gpu_set_shaders(&vertex_shader, &pixel_shader);
        xsdk_built_shader_set_literals(&game_vert);
        xsdk_built_shader_set_literals(&game_frag);
        xsdk_gpu_set_texture(0, &texture, &sampler_state);
        xsdk_gpu_set_vertices(0, xsdk_gpu_address(vertices), VERTEX_BYTES);
        xsdk_gpu_draw(XSDK_PRIMITIVE_TRIANGLE_LIST, VERTEX_COUNT);
        xsdk_gpu_resolve(address, width, height, CLEAR_ARGB);
        xsdk_present_end();

        ++frame;
        if ((frame % 600u) == 0u)
            xsdk_log_write("Mindustry360: game frames=%u", (unsigned)frame);
    }

    xsdk_present_close();
    xsdk_texture_free(&texture);
    xsdk_gpu_free(vertices);
    xsdk_shader_free(&pixel_shader);
    xsdk_shader_free(&vertex_shader);
    status = xsdk_gpu_close();
    if (!NT_SUCCESS(status))
        xsdk_log_write("Mindustry360: gpu_close failed 0x%08X", (unsigned)status);
    xsdk_log_write("Mindustry360: stopped after %u frames", (unsigned)frame);
    return 0;
}
