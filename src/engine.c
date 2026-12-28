#include "engine.h"

unsigned engine_steps(double *fraction, double elapsed_s) {
    if (!(elapsed_s > 0.0)) {
        return 0;
    }

    const double ticks = elapsed_s * ENGINE_TICK_HZ;
    if (ticks >= 8.0) {
        return 8;
    }
    const double total = *fraction + ticks;
    const unsigned whole = (unsigned)total;
    *fraction = total - whole;
    return whole;
}
