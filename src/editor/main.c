#include "reload.h"
#include "session.h"
#include "../graphics/graphics.h"

#include <stdio.h>
#include <stdlib.h>

#ifdef OLIVIA_BENCHMARK
// Preserve presentation timestamps without file I/O in the measured loop.
static double trace[1000000];
static size_t samples;
#endif

static void title(const session *s, bool restart) {
    platform_title(restart ? "Olivia Editor - Play - F5 to restart layout" :
                   s->playing ? "Olivia Editor - Play" :
                   s->selected ? "Olivia Editor - Edit - Selected" : "Olivia Editor - Edit");
}

static int run(session *s, module **active, double start_s) {
    module *pending = NULL;
    int result = EXIT_SUCCESS;
    bool first = true;
    double previous = platform_time_s();
    title(s, false);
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
                title(s, pending && s->playing);
            }
        }
        const double now = platform_time_s();
        const float *t = session_frame(s, mouse, platform_input(), now - previous,
                                       platform_width(), platform_height());
        previous = now;
        if (mouse.toggle || selected != s->selected) {
            title(s, pending && s->playing);
        }
        if (!graphics_draw(t)) {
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
    module *active = argc == 2 ? reload_open(argv[1]) : NULL;
    if (!active) {
        fputs("Usage: olivia_editor <built project directory> (matching configuration required)\n", stderr);
        return EXIT_FAILURE;
    }
    session s = {0};
    int result = EXIT_FAILURE;
    if (session_install(&s, active->api) != SESSION_READY) {
        fputs("Invalid initial game ABI, storage or mesh.\n", stderr);
    } else if (platform_init()) {
        if (graphics_init(session_mesh(&s), session_surface(&s))) {
            result = run(&s, &active, start_s);
            graphics_shutdown();
        }
        platform_shutdown();
    }
    reload_stop();
    session_close(&s);
    reload_release(active);
#ifdef OLIVIA_BENCHMARK
    for (size_t i = 0; i < samples; ++i) {
        printf("present_s=%.7f\n", trace[i]);
    }
#endif
    return result;
}
