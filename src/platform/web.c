#include "olivia.h"

// One instance per canvas. JavaScript borrows the same four floats each frame.
const float *frame(double elapsed_s, unsigned held, unsigned pressed, uint32_t width, uint32_t height) {
    return olivia_frame(elapsed_s, (input_sample){held, pressed}, width, height);
}
