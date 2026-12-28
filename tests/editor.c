#include "session.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

static int failures;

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
    return failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
