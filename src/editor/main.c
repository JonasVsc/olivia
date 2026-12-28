#include "reload.h"
#include "session.h"
#include "panel.h"
#include "../graphics/graphics.h"

#include <stdio.h>
#include <stdlib.h>

#ifdef OLIVIA_BENCHMARK
// Preserve presentation timestamps without file I/O in the measured loop.
static double trace[1000000];
static size_t samples;
#endif

static void title(const session *s, bool restart, bool dirty) {
    platform_title(restart ? "Olivia Editor - Play - F5 to restart layout" :
                   s->playing ? "Olivia Editor - Play" :
                   dirty ? "Olivia Editor - Edit - Unsaved - F2 Inspector" :
                   s->model ? "Olivia Editor - Edit - F2 Inspector" :
                   s->selected ? "Olivia Editor - Edit - Selected" : "Olivia Editor - Edit");
}

static int run(session *s, module **active, asset_update **asset, double start_s) {
    static panel inspector;
    module *pending = NULL;
    int result = EXIT_SUCCESS;
    bool first = true;
    bool asset_changed = false;
    double asset_ms = 0;
    double previous = platform_time_s();
    title(s, false, false);
    while (platform_poll()) {
        const viewport_input mouse = platform_viewport();
        const bool selected = s->selected;
        module *candidate = reload_poll();
        if (!candidate && pending && !s->playing) {
            candidate = pending;
            pending = NULL;
        }
        bool swapped = false;
        double pause_ms = 0;
        if (candidate) {
            const bool was_pending = pending != NULL;
            const double begin = platform_time_s();
            const session_result status = session_install(s, candidate->api);
            if (status == SESSION_REOPEN) {
                reload_release(candidate);
                fputs("Scene or assets changed. Reopen the project to install.\n", stderr);
            } else if (status == SESSION_INVALID) {
                reload_release(candidate);
                fputs("Rejected module ABI, callbacks, storage or mesh. Keeping current game.\n", stderr);
            } else {
                reload_release(pending);
                pending = NULL;
                if (status == SESSION_RESTART) {
                    pending = candidate;
                    fputs("Layout changed. Stop Play with F5 to install.\n", stderr);
                } else {
                    reload_retire(*active);
                    *active = candidate;
                    swapped = true;
                    pause_ms = (platform_time_s() - begin) * 1000;
                }
            }
            if (was_pending != (pending != NULL)) {
                title(s, pending && s->playing, inspector.dirty);
            }
        }
        asset_update *update = *asset ? reload_poll_asset() : NULL;
        if (update) {
            const double begin = platform_time_s();
            const asset_result status = session_replace_asset(s, &update->file.surface);
            if (status == ASSET_READY) {
                reload_release_asset(*asset);
                *asset = update;
                asset_changed = true;
                asset_ms = (platform_time_s() - begin) * 1000;
            } else {
                reload_release_asset(update);
                fprintf(stderr, status == ASSET_UNCHANGED ? "Unchanged asset %s\n" :
                        "Upload failed for %s. Keeping current asset.\n", reload_asset_path());
            }
        }
        const bool dirty = inspector.dirty;
        const graphics_overlay *overlay = NULL;
        // Apply clicks before composing this frame. Discard any click in
        // the same input batch as a transition into or out of Play.
        if (s->model && s->playing == mouse.toggle) {
            overlay = panel_update(&inspector, mouse.toggle ? (viewport_input){.toggle = true} : mouse,
                                   platform_width(), platform_height(), s->model, reload_scene_path());
        }
        const double now = platform_time_s();
        const float *t = session_frame(s, mouse, platform_input(), now - previous,
                                       platform_width(), platform_height());
        previous = now;
        if (mouse.toggle || selected != s->selected || inspector.dirty != dirty) {
            title(s, pending && s->playing, inspector.dirty);
        }
        if (!graphics_draw(t, overlay)) {
            result = EXIT_FAILURE;
            break;
        }
        const double end = platform_time_s();
#ifdef OLIVIA_BENCHMARK
        if (samples < sizeof trace / sizeof *trace) {
            trace[samples++] = end;
        }
        if (graphics_wait_s < 0) {
            fputs("Skipped presentation.\n", stderr);
        }
#endif
        if (asset_changed && graphics_presented()) {
            fprintf(stderr, "Asset %s m00=%.7f m02=%.7f end_s=%.7f swap_ms=%.4f prepare_ms=%.4f path=%s\n",
                    s->playing ? "Play" : "Edit", t[0], t[2], end, asset_ms,
                    (*asset)->prepare_ms, reload_asset_path());
            asset_changed = false;
        }
        if (first || swapped || mouse.toggle || mouse.released) {
            const bool mesh = session_mesh(s) != NULL;
            fprintf(stderr, "%s %s %s=%.7f %s=%.7f end_s=%.7f swap_ms=%.4f startup_ms=%.3f\n",
                    first ? "Opened" : swapped ? "Reloaded" : "Input",
                    s->playing ? "Play" : "Edit", mesh ? "m00" : "x", t[0],
                    mesh ? "m02" : "y", mesh ? t[2] : t[1], end, pause_ms,
                    first ? (end - start_s) * 1000 : 0);
            first = false;
        }
    }
    reload_release(pending);
    return result;
}

int main(int argc, char **argv) {
    const double start_s = platform_time_s();
    asset_update *asset = NULL;
    scene model;
    module *active = argc == 2 ? reload_open(argv[1], &asset, &model) : NULL;
    if (!active) {
        fputs("Usage: olivia_editor <built project directory> (matching configuration required)\n", stderr);
        return EXIT_FAILURE;
    }
    session s = {
        .asset = asset ? &asset->file.surface : NULL,
        .model = reload_scene_path() ? &model : NULL,
    };
    int result = EXIT_FAILURE;
    if (session_install(&s, active->api) != SESSION_READY) {
        fputs("Invalid initial game ABI, storage or mesh.\n", stderr);
    } else if (platform_init()) {
        if (graphics_init(session_mesh(&s), session_surface(&s))) {
            result = run(&s, &active, &asset, start_s);
            graphics_shutdown();
        }
        platform_shutdown();
    }
    reload_stop();
    session_close(&s);
    reload_release_asset(asset);
    reload_release(active);
#ifdef OLIVIA_BENCHMARK
    for (size_t i = 0; i < samples; ++i) {
        printf("present_s=%.7f\n", trace[i]);
    }
#endif
    return result;
}
