#include "text.h"

#include <stdint.h>
#include <string.h>

static bool continuation(char c) {
    return ((unsigned char)c & 0xc0) == 0x80;
}

// Called with at least one byte. Exclude NUL, overlong encodings,
// surrogates and values above U+10FFFF.
static size_t scalar_bytes(const char *s, size_t available) {
    const unsigned char a = (unsigned char)s[0];
    if (a < 0x80) {
        return a != 0;
    }
    if (a < 0xc2 || a > 0xf4) {
        return 0;
    }
    const size_t n = a < 0xe0 ? 2 : a < 0xf0 ? 3 : 4;
    if (available < n) {
        return 0;
    }
    for (size_t i = 1; i < n; ++i) {
        if (!continuation(s[i])) {
            return 0;
        }
    }
    const unsigned char b = (unsigned char)s[1];
    if ((a == 0xe0 && b < 0xa0) || (a == 0xed && b >= 0xa0) ||
        (a == 0xf0 && b < 0x90) || (a == 0xf4 && b >= 0x90)) {
        return 0;
    }
    return n;
}

size_t ui_sanitize(char *out, const char *input, size_t length) {
    size_t written = 0;
    for (size_t i = 0; i < length;) {
        const size_t n = scalar_bytes(input + i, length - i);
        if (n) {
            memcpy(out + written, input + i, n);
            written += n;
            i += n;
        } else {
            memcpy(out + written, "\xef\xbf\xbd", 3);
            written += 3;
            ++i;
        }
    }
    out[written] = 0;
    return written;
}

bool ui_insert(ui_edit *edit, char *buffer, size_t capacity, const char *text, size_t length) {
    const size_t start = edit->caret < edit->anchor ? edit->caret : edit->anchor;
    const size_t end = edit->caret > edit->anchor ? edit->caret : edit->anchor;
    const size_t size = strlen(buffer);
    const size_t kept = size - (end - start);
    if (!text || !length || kept >= capacity || length >= capacity - kept) {
        return false;
    }
    for (size_t i = 0; i < length;) {
        const char *s = text + i;
        const size_t n = scalar_bytes(s, length - i);
        // Also reject NEL, line separator and paragraph separator.
        if (!n || (unsigned char)*s < 32 || (n == 2 && !memcmp(s, "\xc2\x85", 2)) ||
            (n == 3 && (!memcmp(s, "\xe2\x80\xa8", 3) || !memcmp(s, "\xe2\x80\xa9", 3)))) {
            return false;
        }
        i += n;
    }
    memmove(buffer + start + length, buffer + end, size - end + 1);
    memcpy(buffer + start, text, length);
    edit->caret = edit->anchor = start + length;
    return true;
}

static size_t previous(const char *buffer, size_t i) {
    if (i) {
        --i;
        while (continuation(buffer[i])) {
            --i;
        }
    }
    return i;
}

static size_t next(const char *buffer, size_t i) {
    if (buffer[i]) {
        ++i;
        while (continuation(buffer[i])) {
            ++i;
        }
    }
    return i;
}

bool ui_edit_key(ui_edit *edit, char *buffer, ui_key key, bool shift, bool ctrl) {
    const size_t caret = edit->caret, anchor = edit->anchor;
    size_t start = caret < anchor ? caret : anchor;
    size_t end = caret > anchor ? caret : anchor;
    switch (key) {
    case UI_KEY_A:
        if (!ctrl) {
            return false;
        }
        edit->anchor = 0;
        edit->caret = strlen(buffer);
        break;
    case UI_KEY_BACKSPACE:
    case UI_KEY_DELETE:
        if (start == end) {
            if (key == UI_KEY_BACKSPACE) {
                start = previous(buffer, start);
            } else {
                end = next(buffer, end);
            }
        }
        memmove(buffer + start, buffer + end, strlen(buffer + end) + 1);
        edit->caret = edit->anchor = start;
        return start != end;
    case UI_KEY_LEFT:
        edit->caret = !shift && start != end ? start : previous(buffer, caret);
        break;
    case UI_KEY_RIGHT:
        edit->caret = !shift && start != end ? end : next(buffer, caret);
        break;
    case UI_KEY_HOME:
        edit->caret = 0;
        break;
    case UI_KEY_END:
        edit->caret = strlen(buffer);
        break;
    default:
        return false;
    }
    if (!shift && key != UI_KEY_A) {
        edit->anchor = edit->caret;
    }
    return caret != edit->caret || anchor != edit->anchor;
}

void ui_edit_click(ui_edit *edit, const char *buffer, ui_metrics font, int x, bool shift) {
    // Bisect at scalar boundaries to limit calls to the host font renderer.
    const int64_t target = (int64_t)x + edit->scroll;
    size_t lo = 0, hi = strlen(buffer);
    while (lo < hi) {
        const size_t left = previous(buffer, lo + (hi - lo) / 2 + 1);
        const size_t right = next(buffer, left);
        const int a = font.width(font.context, buffer, left);
        const int b = font.width(font.context, buffer, right);
        if (2 * target < (int64_t)a + b) {
            hi = left;
        } else {
            lo = right;
        }
    }
    edit->caret = lo;
    if (!shift) {
        edit->anchor = lo;
    }
}

void ui_edit_reveal(ui_edit *edit, const char *buffer, ui_metrics font, int width) {
    if (width <= 0) {
        return;
    }
    const int caret = font.width(font.context, buffer, edit->caret);
    const int limit = font.width(font.context, buffer, strlen(buffer)) - width + 1;
    if (edit->scroll > limit) {
        edit->scroll = limit > 0 ? limit : 0;
    }
    if (caret < edit->scroll) {
        edit->scroll = caret;
    } else if (caret - edit->scroll >= width) {
        edit->scroll = caret - width + 1;
    }
}
