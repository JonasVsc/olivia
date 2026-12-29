#define _CRT_SECURE_NO_WARNINGS
#include "reload.h"
#include "session.h"
#include "panel.h"
#include "browser.h"
#include "blender.h"
#include "../graphics/graphics.h"

#include <stdio.h>
#include <stdlib.h>

#ifdef _WIN32
#include <direct.h>
#include <wchar.h>
#else
#include <unistd.h>
#endif

#ifdef OLIVIA_BENCHMARK
#include "../../benchmarks/ui_replay.h"
// Preserve presentation timestamps without file I/O in the measured loop.
static double trace[1000000];
static size_t samples;
#endif

static void title(const session *s, bool restart, bool dirty) {
    platform_title(restart ? "Olivia Editor - Play - F5 to restart layout" :
                   s->playing ? "Olivia Editor - Play" :
                   dirty ? "Olivia Editor - Edit - Unsaved - F2 Inspector - F3 Content Browser" :
                   s->model ? "Olivia Editor - Edit - F2 Inspector - F3 Content Browser" :
                   s->selected ? "Olivia Editor - Edit - Selected - F3 Content Browser" :
                   "Olivia Editor - Edit - F3 Content Browser");
}

static int run(session *s, module **active, asset_update **asset, double start_s) {
    static panel inspector;
    static browser content;
    catalog assets = {0};
    blender_job *jobs = NULL;
    bool browsing = false, loaded = false;
    static ui_context hud;
    const ui_provider *provider = (*active)->ui;
    if (provider && ui_load(&hud, provider->screen).reason) {
        return EXIT_FAILURE;
    }
    module *pending = NULL;
    int result = EXIT_SUCCESS;
    bool first = true;
    bool asset_changed = false;
    double asset_ms = 0;
    double previous = platform_time_s();
#ifdef OLIVIA_BENCHMARK
    const char *replay = getenv("OLIVIA_UI_REPLAY");
#endif
    title(s, false, false);
    while (platform_poll()) {
        const bool blender_failed = jobs && !blender_poll(&jobs);
        viewport_input mouse = platform_viewport();
        uint32_t w = platform_width(), h = platform_height();
        input_sample keys = platform_input();
#ifdef OLIVIA_BENCHMARK
        if (replay) {
            mouse = replay_input(replay, samples, &w, &h);
            keys = (input_sample){.held = INPUT_RIGHT};
        }
#endif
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
                    // The worker validated this immutable definition before
                    // publishing it. No allocations or module data survive unload.
                    provider = candidate->ui;
                    if (provider) {
                        (void)ui_load(&hud, provider->screen);
                    } else {
                        hud.count = 0;
                    }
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
#ifdef OLIVIA_BENCHMARK
        const double ui_start = platform_time_s();
#endif
        const bool dirty = inspector.dirty;
        const ui_output *overlay = NULL;
        if (provider && s->playing && !mouse.toggle) {
            const bool resized = ui_layout(&hud, w, h, 1);
            if (!resized && !swapped) {
                const ui_action action = ui_route(&hud, viewport_ui(mouse));
                if (action.code) {
                    provider->act(s->state, action);
                }
            }
        } else if (provider && mouse.toggle) {
            (void)ui_route(&hud, (ui_input){.cancel = true});
        }
        // Apply clicks before composing this frame. Discard any click in
        // the same input batch as a transition into or out of Play.
        viewport_input viewport = mouse;
        if (s->playing == mouse.toggle) {
            viewport_input input = mouse.toggle ? (viewport_input){.toggle = true} : mouse;
            if (input.browser) {
                browsing = !browsing;
                inspector.visible = false;
                (void)ui_route(&inspector.ui, (ui_input){.cancel = true});
                if (browsing) {
                    loaded = catalog_load(&assets, "content-" OLIVIA_CONFIG ".txt");
                }
            } else if (input.panel && s->model) {
                browsing = false;
            }
            if (browsing || input.browser) {
                // Also consume clicks batched with F3, including on close.
                viewport = (viewport_input){.toggle = mouse.toggle};
            }
            if (browsing) {
                overlay = browser_update(&content, loaded ? &assets : NULL, input, w, h,
                                         input.browser || input.toggle);
                if (content.activated) {
                    const char *error = blender_open(&jobs, &assets, content.selected,
                                                     inspector.dirty ? reload_scene_path() : NULL);
                    if (error) {
                        fprintf(stderr, "%s: %s\n", content.selected->path, error);
                        overlay = browser_error(&content, content.selected->label, error);
                    }
                } else if (blender_failed) {
                    overlay = browser_error(&content, "See terminal for asset path",
                                            "Blender exited with an error");
                }
            } else if (s->model && !input.browser) {
                overlay = panel_update(&inspector, input, w, h, s->model, reload_scene_path());
            }
        }
        const double now = platform_time_s();
        double elapsed = now - previous;
#ifdef OLIVIA_BENCHMARK
        if (replay) {
            elapsed = 1.0 / 60;
        }
#endif
        const float *t = session_frame(s, viewport, keys, elapsed, w, h);
        if (s->playing && provider) {
            ui_layout(&hud, w, h, 1);
            overlay = ui_read(&hud, provider, s->state);
        }
        previous = now;
        if (mouse.toggle || selected != s->selected || inspector.dirty != dirty) {
            title(s, pending && s->playing, inspector.dirty);
        }
#ifdef OLIVIA_BENCHMARK
        const double submit = platform_time_s();
#endif
        if (!graphics_draw(t, overlay)) {
            result = EXIT_FAILURE;
            break;
        }
        const double end = platform_time_s();
#ifdef OLIVIA_BENCHMARK
        if (replay) {
            if (graphics_wait_s < 0) {
                result = EXIT_FAILURE;
                break;
            }
            double *row = ui_times[samples++];
            row[0] = end;
            row[1] = (submit - ui_start) * 1000;
            row[2] = (end - submit - graphics_wait_s) * 1000;
            row[3] = graphics_wait_s * 1000;
            if (samples == UI_FRAMES) {
                replay_report();
                samples = 0;
                break;
            }
        } else if (samples < sizeof trace / sizeof *trace) {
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
    catalog_close(&assets);
    blender_close(jobs);
    return result;
}

#ifdef _WIN32
int wmain(int argc, wchar_t **argv) {
#else
int main(int argc, char **argv) {
#endif
    const double start_s = platform_time_s();
    asset_update *asset = NULL;
    scene model;
#ifdef _WIN32
    const bool entered = argc == 2 && !_wchdir(argv[1]);
#else
    const bool entered = argc == 2 && !chdir(argv[1]);
#endif
    module *active = entered ? reload_open(&asset, &model) : NULL;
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
            if (graphics_ui_init()) {
                result = run(&s, &active, &asset, start_s);
            }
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
