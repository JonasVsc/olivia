#include "session.h"
#include "../src/graphics/graphics.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

static int failures;
static bool reject_upload;
static unsigned uploads;

bool graphics_replace(const olivia_mesh *mesh, const olivia_pbr *surface) {
    ++uploads;
    return !reject_upload && mesh && (!surface || mesh == &surface->mesh);
}

static void check(const char *name, double actual, double expected) {
    const double error = actual - expected;
    if (!(error >= -0.00001 && error <= 0.00001)) {
        fprintf(stderr, "%s: expected %.8g, got %.8g\n", name, expected, actual);
        ++failures;
    }
}

typedef struct mock {
    float x, y, transform[4];
} mock;

static void start(void *storage, float x, float y) {
    mock *m = storage;
    m->x = x;
    m->y = y;
}

static const float *frame(void *storage, double dt, input_sample keys, uint32_t w, uint32_t h) {
    mock *m = storage;
    if (keys.held & INPUT_RIGHT) {
        m->x += (float)dt;
    }
    m->transform[2] = w > h ? 0.1f : 0.2f;
    m->transform[3] = 0.2f;
    m->transform[0] = m->x * (1 - m->transform[2]);
    m->transform[1] = m->y * 0.8f;
    return m->transform;
}

static const float *fast(void *state, double dt, input_sample keys, uint32_t w, uint32_t h) {
    return frame(state, dt * 2, keys, w, h);
}

static const float *step(session *s, viewport_input mouse) {
    return session_frame(s, mouse, (input_sample){.held = INPUT_RIGHT}, 0.1, 100, 100);
}

static void start_camera(void *storage, float x, float y) {
    float *matrix = storage;
    matrix[0] = x;
    matrix[1] = y;
    matrix[2] = matrix[3] = 0.2f;
}

static const float *orbit(void *storage, double dt, input_sample keys, uint32_t w, uint32_t h) {
    float *matrix = storage;
    if (w && h && (keys.held & INPUT_RIGHT)) {
        matrix[0] += (float)dt;
    }
    return matrix;
}

static void test_mesh(const olivia_api *triangle) {
    session s = {0};
    float xyz[3][9] = {{0, 0, 0, 1, 0, 0, 0, 1, 0}};
    uint16_t indices[3][3] = {{0, 1, 2}, {0, 1, 2}, {0, 1, 2}};
    olivia_mesh meshes[3];
    olivia_mesh_api modules[3];
    for (size_t i = 0; i < 3; ++i) {
        for (size_t j = 0; j < 9; ++j) {
            xyz[i][j] = xyz[0][j];
        }
        meshes[i] = (olivia_mesh){xyz[i], indices[i], 3, 3};
        modules[i] = (olivia_mesh_api){
            .base = {OLIVIA_MESH_ABI, 1, 16 * sizeof(float), _Alignof(float), start_camera, orbit},
            .mesh = &meshes[i],
        };
    }
    olivia_mesh_api bad = {.base = modules[0].base};
    check("missing mesh", session_install(&s, &bad.base), SESSION_INVALID);
    if (session_install(&s, &modules[0].base) != SESSION_READY) {
        fputs("initial mesh: expected ready, got rejection\n", stderr);
        ++failures;
        return;
    }
    const viewport_input idle = {0}, toggle = {.toggle = true};
    const viewport_input drag = {.pressed = true, .held = true, .press_x = 50, .press_y = 50};
    check("no triangle picking in mesh", step(&s, drag)[0], 0);
    check("no mesh selection", s.selected || s.dragging, false);
    check("switch scene in Edit", session_install(&s, triangle), SESSION_REOPEN);
    check("start camera", step(&s, toggle)[0], 0);
    check("orbit", step(&s, idle)[0], 0.1);
    for (size_t i = 1; i < 3; ++i) {
        check("new address, same geometry", session_install(&s, &modules[i].base), SESSION_READY);
        check("use new descriptor", session_mesh(&s) == &meshes[i], true);
        // Poison retired storage before trying the next replacement.
        indices[i - 1][0] = 2;
    }
    check("preserve pose", step(&s, idle)[0], 0.2);
    check("switch scene in Play", session_install(&s, triangle), SESSION_REOPEN);
    check("changed index", session_install(&s, &modules[0].base), SESSION_REOPEN);
    indices[0][0] = 3;
    check("out of range", session_install(&s, &modules[0].base), SESSION_INVALID);
    indices[0][0] = 0;
    xyz[0][8] = 1;
    check("changed vertex", session_install(&s, &modules[0].base), SESSION_REOPEN);
    xyz[0][8] = NAN;
    check("nonfinite", session_install(&s, &modules[0].base), SESSION_INVALID);
    xyz[0][8] = 0;
    meshes[0].index_count = 2;
    check("partial triangle", session_install(&s, &modules[0].base), SESSION_INVALID);
    meshes[0].index_count = UINT32_MAX;
    check("oversized buffer", session_install(&s, &modules[0].base), SESSION_INVALID);
    check("rejection keeps API", s.api == &modules[2].base, true);
    check("rejection keeps pose", step(&s, idle)[0], 0.3);
    check("restore camera", step(&s, toggle)[0], 0);
    session_close(&s);
}

static void test_pbr(void) {
    session s = {0};
    const float xyz[3] = {0};
    const uint16_t indices[3] = {0};
    float normal_uv[2][5] = {{0, 0, 1}, {0, 0, 1}};
    uint8_t pixels[2][12] = {0};
    olivia_draw draws[2];
    olivia_texture textures[2];
    olivia_pbr surfaces[2];
    olivia_pbr_api modules[2];
    for (size_t i = 0; i < 2; ++i) {
        draws[i] = (olivia_draw){0, 3, UINT32_MAX, 0, {1, 1, 1, 1}, 0.5f, 0.25f};
        textures[i] = (olivia_texture){2, 1, 2, 0, 12, pixels[i]};
        surfaces[i] = (olivia_pbr){
            {xyz, indices, 1, 3}, normal_uv[i], &draws[i], &textures[i], 1, 1,
        };
        modules[i] = (olivia_pbr_api){
            .base = {OLIVIA_PBR_ABI, 2, 20 * sizeof(float), _Alignof(float), start_camera, orbit},
            .surface = &surfaces[i],
        };
    }
    olivia_pbr_api bad = {.base = modules[0].base};
    check("missing surface", session_install(&s, &bad.base), SESSION_INVALID);
    bad.surface = &surfaces[0];
    bad.base.size = 16 * sizeof(float);
    check("missing room for eye", session_install(&s, &bad.base), SESSION_INVALID);
    if (session_install(&s, &modules[0].base) != SESSION_READY) {
        fputs("initial PBR: expected ready, got rejection\n", stderr);
        ++failures;
        return;
    }
    const viewport_input idle = {0}, toggle = {.toggle = true};
    const viewport_input drag = {.pressed = true, .held = true, .press_x = 50, .press_y = 50};
    check("ignore PBR picking", step(&s, drag)[0], 0);
    check("no PBR selection", s.selected || s.dragging, false);
    check("start PBR", step(&s, toggle)[0], 0);
    check("orbit PBR", step(&s, idle)[0], 0.1);
    check("same material and texels", session_install(&s, &modules[1].base), SESSION_READY);
    check("new surface", session_surface(&s) == &surfaces[1], true);
    check("new surface mesh", session_mesh(&s) == &surfaces[1].mesh, true);
    check("preserved PBR pose", step(&s, idle)[0], 0.2);
    const olivia_mesh_api marker = {
        .base = {OLIVIA_MESH_ABI, 1, 16 * sizeof(float), _Alignof(float), start_camera, orbit},
        .mesh = &surfaces[0].mesh,
    };
    check("shorter frame ABI", session_install(&s, &marker.base), SESSION_REOPEN);
    const olivia_api *next = &modules[0].base;
    pixels[0][11] = 1;
    check("changed last mip", session_install(&s, next), SESSION_REOPEN);
    pixels[0][11] = 0;
    textures[0].width = 1;
    textures[0].height = 2;
    check("changed shape", session_install(&s, next), SESSION_REOPEN);
    textures[0].width = 2;
    textures[0].height = 1;
    textures[0].srgb = 1;
    check("sRGB data map", session_install(&s, next), SESSION_INVALID);
    textures[0].srgb = 0;
    draws[0].roughness = 0;
    check("changed roughness", session_install(&s, next), SESSION_REOPEN);
    draws[0].roughness = NAN;
    check("nonfinite roughness", session_install(&s, next), SESSION_INVALID);
    draws[0].roughness = 0.25f;
    draws[0].metallic = 1.01f;
    check("invalid metallic factor", session_install(&s, next), SESSION_INVALID);
    draws[0].metallic = 0.5f;
    normal_uv[0][3] = 1;
    check("changed UV", session_install(&s, next), SESSION_REOPEN);
    normal_uv[0][3] = NAN;
    check("nonfinite UV", session_install(&s, next), SESSION_INVALID);
    normal_uv[0][3] = 0;
    // Length 0.9900000054. Accumulating in float rounds it below the limit.
    normal_uv[0][0] = -0.896522581577301f;
    normal_uv[0][1] = 0.41993722319602966f;
    normal_uv[0][2] = 0;
    check("normal just inside tolerance", session_install(&s, next), SESSION_REOPEN);
    normal_uv[0][0] = -0.8965f;
    check("normal just outside tolerance", session_install(&s, next), SESSION_INVALID);
    normal_uv[0][2] = INFINITY;
    check("nonfinite normal", session_install(&s, next), SESSION_INVALID);
    check("PBR rejection keeps API", s.api == &modules[1].base, true);
    check("PBR rejection keeps pose", step(&s, idle)[0], 0.3);
    check("restore PBR", step(&s, toggle)[0], 0);
    session_close(&s);
}

typedef struct camera {
    float transform[20];
    double fraction;
    unsigned pending;
} camera;

static const float *camera_frame(void *storage, double dt, input_sample keys, uint32_t w, uint32_t h) {
    camera *state = storage;
    state->pending |= keys.pressed;
    state->fraction += dt;
    return orbit(storage, dt, keys, w, h);
}

static void test_live_asset(bool pbr) {
    const float xyz[3] = {0}, shifted[3] = {1};
    const float normal_uv[5] = {0, 0, 1};
    const uint16_t indices[3] = {0};
    const olivia_draw draw = {0, 3, UINT32_MAX, UINT32_MAX, {1, 1, 1, 1}, 0, 1};
    const olivia_pbr original = {
        {xyz, indices, 1, 3}, normal_uv, &draw, NULL, pbr ? 1u : 0u, 0,
    };
    olivia_pbr edited = original;
    edited.mesh.positions = shifted;
    olivia_pbr wrong = original;
    wrong.draw_count = !original.draw_count;
    const olivia_asset_api game = {
        {OLIVIA_ASSET_ABI, 1, sizeof(camera), _Alignof(camera), start_camera, camera_frame},
        pbr ? 20u : 16u,
    };
    session s = {0};
    check("missing host asset", session_install(&s, &game.base), SESSION_INVALID);
    s.asset = &original;
    olivia_asset_api next = game;
    next.frame_floats = pbr ? 16 : 20;
    check("wrong frame", session_install(&s, &next.base), SESSION_INVALID);
    next = game;
    next.base.size = (game.frame_floats - 2) * sizeof(float);
    check("short frame storage", session_install(&s, &next.base), SESSION_INVALID);
    if (session_install(&s, &game.base) != SESSION_READY) {
        fputs("initial live asset: expected ready, got rejection\n", stderr);
        ++failures;
        return;
    }
    check("start live camera", step(&s, (viewport_input){.toggle = true})[0], 0);
    const input_sample keys = {.held = INPUT_RIGHT, .pressed = INPUT_UP};
    const float *pose = session_frame(&s, (viewport_input){0}, keys, 0.125, 960, 540);
    const camera *state = s.state;
    check("live pose", pose[0], 0.125);
    uploads = 0;
    check("wrong binary layout", session_replace_asset(&s, &wrong), ASSET_FAILED);
    check("unchanged", session_replace_asset(&s, &original), ASSET_UNCHANGED);
    check("no upload", uploads, 0);
    reject_upload = true;
    check("upload failure", session_replace_asset(&s, &edited), ASSET_FAILED);
    check("kept asset", session_mesh(&s) == &original.mesh, true);
    check("kept state", s.state == state && s.playing && s.api == &game.base, true);
    reject_upload = false;
    check("retry", session_replace_asset(&s, &edited), ASSET_READY);
    check("live mesh", session_mesh(&s) == &edited.mesh, true);
    check("live materials", session_surface(&s) == (pbr ? &edited : NULL), true);
    const olivia_pbr duplicate = edited;
    check("same new data", session_replace_asset(&s, &duplicate), ASSET_UNCHANGED);
    check("two upload attempts", uploads, 2);
    check("same session", s.state == state && s.playing && s.api == &game.base, true);
    next = game;
    next.base.layout++;
    check("pending layout", session_install(&s, &next.base), SESSION_RESTART);
    next = game;
    check("compatible code", session_install(&s, &next.base), SESSION_READY);
    check("code kept new asset", session_mesh(&s) == &edited.mesh, true);
    check("code kept storage", s.state == state, true);
    state = s.state;
    check("live fraction", state->fraction, 0.125);
    check("live tap", state->pending, INPUT_UP);
    check("live pose after swaps", state->transform[0], 0.125);
    check("continue orbit", step(&s, (viewport_input){0})[0], 0.225);
    check("restore pose", step(&s, (viewport_input){.toggle = true})[0], 0);
    check("reset kept edit", session_mesh(&s) == &edited.mesh, true);

    scene model = {
        .mesh = 3, .count = 3,
        .nodes = {
            {.id = 1, .local.scale = 1},
            {.id = 2, .parent = 1, .local = {{0.2f, 0, 0}, 0.5f}},
            {.id = 3, .parent = 1, .local.scale = 1},
        },
    };
    check("place under offset", scene_edit(&model, 3, 2, (scene_transform){{0.1f}, 1}), true);
    s.model = &model;
    const float *placed = step(&s, (viewport_input){0});
    check("scaled Edit view", placed[2], 0.1);
    check("separate draw storage", placed != ((camera *)s.state)->transform, true);
    check("Play placement", step(&s, (viewport_input){.toggle = true})[2], 0.1);
    check("reload asset with unsaved placement", session_replace_asset(&s, &original), ASSET_READY);
    check("reload code with unsaved placement", session_install(&s, &game.base), SESSION_READY);
    check("stable draw storage", step(&s, (viewport_input){0}) == placed, true);
    check("scaled orbit", placed[0], 0.05);
    check("offset at orbit", placed[3], 0.225);
    check("camera unchanged by scale", ((camera *)s.state)->transform[0], 0.1);
    check("camera unchanged by offset", ((camera *)s.state)->transform[3], 0.2);
    if (pbr) {
        check("eye in object space", placed[16], -0.5);
    }
    check("Edit scale after Play", step(&s, (viewport_input){.toggle = true})[2], 0.1);
    check("Edit parent after Play", scene_find(s.model, 3)->parent, 2);
    check("Edit local after Play", scene_find(s.model, 3)->local.position[0], 0.1);
    session_close(&s);
}

int main(void) {
    viewport_input release = {.held = true};
    viewport_motion(&release, 30, 20);
    release.held = false;
    release.released = true;
    viewport_motion(&release, 80, 90);
    check("motion after release x", release.x, 30);
    check("motion after release y", release.y, 20);

    session s = {0};
    const olivia_api api = {OLIVIA_ABI, 1, sizeof(mock), _Alignof(mock), start, frame};
    if (session_install(&s, &api) != SESSION_READY) {
        fputs("initial module: expected ready, got rejection\n", stderr);
        return EXIT_FAILURE;
    }
    const viewport_input idle = {0}, toggle = {.toggle = true};
    viewport_input drag = {.pressed = true, .held = true, .press_x = 59, .press_y = 41};
    check("miss triangle inside bounding box", step(&s, drag)[0], 0);
    check("no selection", s.selected, false);
    drag.press_x = drag.press_y = 50;
    drag.x = 30;
    drag.y = -50;
    check("drag", step(&s, drag)[0], -0.4);
    check("selected", s.selected, true);
    check("clamp top", step(&s, idle)[1], 0.8);
    check("focus loss cancels", s.dragging, false);
    check("paused", step(&s, idle)[0], -0.4);
    check("resize", session_frame(&s, idle, (input_sample){0}, 0, 200, 100)[0], -0.45);
    check("enter play", step(&s, toggle)[0], -0.4);
    check("first speed", step(&s, idle)[0], -0.32);

    olivia_api next = api;
    next.abi = 99;
    check("bad ABI", session_install(&s, &next), SESSION_INVALID);
    next = api;
    next.frame = NULL;
    check("missing frame", session_install(&s, &next), SESSION_INVALID);
    next.frame = fast;
    next.alignment = 3;
    check("bad alignment", session_install(&s, &next), SESSION_INVALID);
    next = api;
    next.size *= 2;
    check("different size", session_install(&s, &next), SESSION_RESTART);
    next = api;
    next.layout++;
    check("same size new layout", session_install(&s, &next), SESSION_RESTART);
    check("unchanged module and position", step(&s, idle)[0], -0.24);
    next = api;
    next.frame = fast;
    check("compatible", session_install(&s, &next), SESSION_READY);
    check("new speed", step(&s, idle)[0], -0.08);
    check("restore", step(&s, toggle)[0], -0.4);
    next.layout++;
    check("fresh layout", session_install(&s, &next), SESSION_READY);
    check("new session", step(&s, toggle)[0], -0.4);
    check("fresh speed", step(&s, idle)[0], -0.24);
    check("restore twice", step(&s, toggle)[0], -0.4);
    session_close(&s);
    test_mesh(&api);
    test_pbr();
    test_live_asset(false);
    test_live_asset(true);
    return failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
