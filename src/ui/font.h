#ifndef OLIVIA_FONT_H
#define OLIVIA_FONT_H
#include <stdint.h>

extern const uint32_t ui_font[128][8];

static inline int ui_has_glyph(uint8_t c) {
    const uint32_t *r = ui_font[c];
    return (r[0] | r[1] | r[2] | r[3] | r[4] | r[5] | r[6] | r[7]) != 0;
}
#endif
