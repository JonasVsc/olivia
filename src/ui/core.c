#include "core.h"
#include "font.h"

static int lookup(const ui_node *nodes, size_t count, uint32_t id, uint32_t object) {
    for (size_t i = 0; i < count; ++i) {
        if (nodes[i].id == id && nodes[i].object == object) {
            return (int)i;
        }
    }
    return -1;
}

static ui_error validate(ui_screen screen, int *parents) {
    if (!screen.nodes || !screen.count || screen.count > UI_MAX_NODES ||
        screen.values > UI_MAX_VALUES) {
        return (ui_error){0, "Invalid screen capacity"};
    }
    for (size_t i = 0; i < screen.count; ++i) {
        const ui_node *n = &screen.nodes[i];
        if (!n->id || lookup(screen.nodes, i, n->id, n->object) >= 0) {
            return (ui_error){n->id, "Zero or duplicate key"};
        }
        if ((unsigned)n->kind > UI_BUTTON || (unsigned)n->style > UI_MUTED ||
            (unsigned)n->align > UI_END || (n->kind <= UI_LAYER && n->object)) {
            return (ui_error){n->id, "Invalid control"};
        }
        if ((unsigned)n->x > 65535 || (unsigned)n->y > 65535 ||
            (unsigned)n->width > 65535 || (unsigned)n->height > 65535 ||
            (unsigned)n->padding > 65535 || (unsigned)n->gap > 65535) {
            return (ui_error){n->id, "Invalid design dimensions"};
        }
        if ((n->kind == UI_NUMBER) != (n->value != 0) || n->value > screen.values ||
            (n->kind == UI_BUTTON) != (n->action != 0)) {
            return (ui_error){n->id, "Invalid slot or action"};
        }
        size_t len = 0;
        while (len < UI_LABEL_BYTES && n->label[len]) {
            ++len;
        }
        if (len == UI_LABEL_BYTES) {
            return (ui_error){n->id, "Unterminated label"};
        }
        // Requiring an earlier container rules out cycles, including self links.
        parents[i] = n->parent ? lookup(screen.nodes, i, n->parent, 0) : -1;
        if (n->parent && (parents[i] < 0 || screen.nodes[parents[i]].kind > UI_LAYER)) {
            return (ui_error){n->id, "Expected an earlier parent container"};
        }
    }
    return (ui_error){0};
}

ui_error ui_validate(const ui_provider *provider) {
    if (!provider || provider->abi != OLIVIA_UI_ABI || !provider->read || !provider->act) {
        return (ui_error){0, "Invalid UI version or callbacks"};
    }
    int parents[UI_MAX_NODES];
    return validate(provider->screen, parents);
}

const ui_item *ui_find(const ui_context *ui, uint32_t id, uint32_t object) {
    for (size_t i = 0; i < ui->count; ++i) {
        const ui_node *n = &ui->items[i].node;
        if (n->id == id && n->object == object) {
            return &ui->items[i];
        }
    }
    return NULL;
}

ui_error ui_load(ui_context *ui, ui_screen screen) {
    int parents[UI_MAX_NODES];
    const ui_error error = validate(screen, parents);
    if (error.reason) {
        return error;
    }
    int focus = -1;
    if (ui->count && ui->focus >= 0) {
        const ui_node *old = &ui->items[ui->focus].node;
        const int idx = lookup(screen.nodes, screen.count, old->id, old->object);
        if (idx >= 0 && screen.nodes[idx].kind == old->kind) {
            focus = idx;
        }
    }
    ui->focus = focus;
    ui->hot = ui->capture = -1;
    ui->divisor = 0;
    ui->count = screen.count;
    ui->slots = screen.values;
    ui->bindings = 0;
    ui->initial = true;
    for (size_t i = 0; i < screen.count; ++i) {
        ui_item *item = &ui->items[i];
        item->node = screen.nodes[i];
        if (item->node.value) {
            ui->bindings |= 1u << (item->node.value - 1);
        }
        item->parent = parents[i];
        for (size_t j = 0; j < UI_LABEL_BYTES; ++j) {
            item->text[j] = item->node.label[j];
        }
    }
    return (ui_error){0};
}

static int smaller(int a, int b) {
    return a < b ? a : b;
}

static int larger(int a, int b) {
    return a > b ? a : b;
}

static ui_rect intersect(ui_rect a, ui_rect b) {
    const int x = larger(a.x, b.x);
    const int y = larger(a.y, b.y);
    const int w = smaller(a.x + a.width, b.x + b.width) - x;
    const int h = smaller(a.y + a.height, b.y + b.height) - y;
    return (ui_rect){x, y, larger(w, 0), larger(h, 0)};
}

// Each sibling consumes one share of the remaining main axis.
static ui_rect place(ui_item *parent, const ui_node *n, ui_rect area, int d) {
    const int padding = parent ? parent->node.padding / d : 0;
    area.x += padding;
    area.y += padding;
    area.width = larger(0, area.width - 2 * padding);
    area.height = larger(0, area.height - 2 * padding);
    int x = n->x / d, y = n->y / d;
    int w = n->width ? n->width / d : larger(0, area.width - x);
    int h = n->height ? n->height / d : larger(0, area.height - y);
    if (parent && parent->node.kind != UI_LAYER) {
        const bool row = parent->node.kind == UI_ROW;
        const int gap = parent->node.gap / d;
        const int available = (row ? area.width : area.height) - parent->fixed -
                              gap * (parent->children - 1);
        if (!(row ? n->width : n->height)) {
            const int share = larger(0, available) / parent->flexible;
            --parent->flexible;
            parent->fixed += share;
            if (row) {
                w = share;
            } else {
                h = share;
            }
        }
        if (row) {
            x = parent->cursor;
        } else {
            y = parent->cursor;
        }
        parent->cursor += (row ? w : h) + gap;
    }
    return (ui_rect){area.x + x, area.y + y, w, h};
}

static bool visible(const ui_item *item) {
    return item->clip.width && item->clip.height;
}

bool ui_layout(ui_context *ui, uint32_t width, uint32_t height, uint32_t divisor) {
    if (!ui->count || (ui->width == width && ui->height == height && ui->divisor == divisor)) {
        return false;
    }
    if (!width || !height) {
        ui->output.count = 0;
    }
    ui->width = width;
    ui->height = height;
    ui->divisor = divisor == 2 ? 2 : 1;
    const int d = divisor == 2 ? 2 : 1;
    ui->hot = ui->capture = -1;
    ++ui->layouts;
    ui->changed = true;
    for (size_t i = 0; i < ui->count; ++i) {
        ui_item *item = &ui->items[i];
        item->children = item->cursor = item->fixed = item->flexible = 0;
        if (item->parent >= 0) {
            ui_item *p = &ui->items[item->parent];
            ++p->children;
            const int size = p->node.kind == UI_ROW ? item->node.width : item->node.height;
            p->fixed += size / d;
            p->flexible += !size;
        }
    }
    // Limit viewport arithmetic even for invalid platform extents.
    const ui_rect viewport = {0, 0, width > 65535 ? 65535 : (int)width,
                              height > 65535 ? 65535 : (int)height};
    for (size_t i = 0; i < ui->count; ++i) {
        ui_item *item = &ui->items[i];
        ui_item *parent = item->parent >= 0 ? &ui->items[item->parent] : NULL;
        item->bounds = place(parent, &item->node, parent ? parent->bounds : viewport, d);
        item->clip = intersect(item->bounds, parent ? parent->clip : viewport);
        item->dirty = true;
    }
    if (ui->focus >= 0 && !visible(&ui->items[ui->focus])) {
        ui->focus = -1;
    }
    return true;
}

static int hit(const ui_context *ui, int x, int y) {
    for (int i = (int)ui->count - 1; i >= 0; --i) {
        const ui_item *item = &ui->items[i];
        const ui_rect r = item->clip;
        if (item->node.action && x >= r.x && y >= r.y &&
            x < r.x + r.width && y < r.y + r.height) {
            return i;
        }
    }
    return -1;
}

static void change(ui_context *ui, int *field, int next) {
    if (*field == next) {
        return;
    }
    if (*field >= 0) {
        ui->items[*field].dirty = true;
    }
    if (next >= 0) {
        ui->items[next].dirty = true;
    }
    *field = next;
    ui->changed = true;
}

bool ui_focus(ui_context *ui, uint32_t id, uint32_t object) {
    const ui_item *item = ui_find(ui, id, object);
    if (!ui->divisor || !item || !item->node.action || !visible(item)) {
        return false;
    }
    change(ui, &ui->focus, (int)(item - ui->items));
    return true;
}

ui_action ui_route(ui_context *ui, ui_input input) {
    if (!ui->count || !ui->divisor || !ui->width || !ui->height) {
        return (ui_action){0};
    }
    if (input.cancel) {
        change(ui, &ui->hot, -1);
        change(ui, &ui->capture, -1);
        change(ui, &ui->focus, -1);
        return (ui_action){0};
    }
    if (input.tab) {
        const int count = (int)ui->count;
        int i = input.reverse && ui->focus < 0 ? 0 : ui->focus;
        for (int step = 0; step < count; ++step) {
            i = (i + (input.reverse ? count - 1 : 1)) % count;
            if (ui->items[i].node.action && visible(&ui->items[i])) {
                change(ui, &ui->focus, i);
                break;
            }
        }
    }
    int active = input.enter ? ui->focus : -1;
    if (input.pressed) {
        active = hit(ui, input.press_x, input.press_y);
        change(ui, &ui->capture, active);
        change(ui, &ui->focus, active);
        change(ui, &ui->hot, active);
    }
    if (input.moved) {
        change(ui, &ui->hot, hit(ui, input.x, input.y));
    }
    if (input.released) {
        change(ui, &ui->capture, -1);
    }
    if (active >= 0) {
        const ui_node *n = &ui->items[active].node;
        return (ui_action){n->action, n->id, n->object};
    }
    return (ui_action){0};
}

bool ui_paint_item(ui_context *ui, uint32_t id, uint32_t object, const char *label,
                   uint32_t foreground, uint32_t background) {
    const ui_item *found = ui_find(ui, id, object);
    if (!found || (found->node.kind != UI_LABEL && found->node.kind != UI_BUTTON)) {
        return false;
    }
    ui_item *item = &ui->items[found - ui->items];
    size_t length = 0;
    bool dirty = foreground != item->node.foreground || background != item->node.background;
    while (length < UI_LABEL_BYTES && label[length]) {
        dirty |= label[length] != item->text[length];
        ++length;
    }
    if (length == UI_LABEL_BYTES) {
        return false;
    }
    if (dirty || item->text[length]) {
        for (size_t j = 0; j <= length; ++j) {
            item->text[j] = label[j];
            item->node.label[j] = label[j];
        }
        item->node.foreground = foreground;
        item->node.background = background;
        item->dirty = ui->changed = true;
    }
    return true;
}

static void format_number(ui_item *item, int32_t value) {
    char *p = item->text;
    while (*p && p - item->text < UI_LABEL_BYTES - 1) {
        ++p;
    }
    if (p != item->text) {
        *p++ = ' ';
    }
    uint32_t magnitude = (uint32_t)value;
    if (value < 0) {
        *p++ = '-';
        magnitude = 0u - magnitude;
    }
    uint32_t whole = magnitude / 100;
    char reverse[10];
    int count = 0;
    do {
        reverse[count++] = (char)('0' + whole % 10);
        whole /= 10;
    } while (whole);
    while (count) {
        *p++ = reverse[--count];
    }
    *p++ = '.';
    *p++ = (char)('0' + magnitude / 10 % 10);
    *p++ = (char)('0' + magnitude % 10);
    *p = 0;
}

// Clip before submission. Pack the cropped glyph origin with its atlas
// index so a complete screen fits in a single instanced draw.
static void quad(ui_output *out, ui_rect rect, ui_rect clip, uint32_t color,
                 uint32_t glyph, int scale) {
    const ui_rect r = intersect(rect, clip);
    if (r.width && r.height) {
        const uint32_t sample = glyph | (uint32_t)(r.x - rect.x) << 8 |
                                (uint32_t)(r.y - rect.y) << 16 | (uint32_t)scale << 24;
        out->quads[out->count++] = (ui_quad){r, color, sample};
    }
}

static void paint(ui_context *ui, int i) {
    const ui_item *item = &ui->items[i];
    if (!visible(item)) {
        return;
    }
    const ui_node *n = &item->node;
    const ui_rect r = item->bounds;
    const uint32_t backgrounds[] = {0, 0xff131c28, 0xff1f2c3d, 0xff164049, 0xff69e5cc, 0};
    uint32_t bg = n->background ? n->background : backgrounds[n->style];
    uint32_t fg = n->foreground ? n->foreground : n->style == UI_MUTED ? 0xffa7bada : 0xffe7eff9;
    if (n->kind == UI_BUTTON) {
        if (!bg) {
            bg = 0xff33465e;
        }
        if (ui->capture == i || ui->focus == i || ui->hot == i) {
            bg = ui->capture == i ? 0xff246477 : ui->focus == i ? 0xff235375 : 0xff3e5876;
            fg = 0xffffffff;
        }
    }
    if (bg) {
        quad(&ui->output, r, item->clip, bg, 0, 0);
    }
    int len = 0;
    while (item->text[len]) {
        ++len;
    }
    const int scale = ui->divisor == 2 ? 1 : 2;
    const int free_width = r.width - len * 6 * scale;
    const int padding = n->padding / (int)ui->divisor;
    int x = r.x + (n->align == UI_END ? free_width - padding :
                   n->align == UI_CENTER ? free_width / 2 + padding : padding);
    const int y = r.y + (r.height == 8 * scale ? 0 : (r.height - 7 * scale) / 2);
    for (int j = 0; j < len; ++j, x += 6 * scale) {
        unsigned char c = (unsigned char)item->text[j];
        if (c != ' ') {
            if (c >= 128 || c < 32 || !ui_has_glyph(c)) {
                c = '?';
            }
            quad(&ui->output, (ui_rect){x, y, 5 * scale, 8 * scale}, item->clip, fg, c, scale);
        }
    }
}

const ui_output *ui_draw(ui_context *ui, const int32_t *values) {
    if (!ui->count || !ui->width || !ui->height || !ui->divisor) {
        return NULL;
    }
    uint32_t changes = 0;
    for (uint32_t i = 0; i < ui->slots; ++i) {
        if (ui->initial || ui->values[i] != values[i]) {
            changes |= 1u << i;
            ui->values[i] = values[i];
        }
    }
    if ((changes & ui->bindings) || ui->changed) {
        ui_output *out = &ui->output;
        out->count = 0;
        for (size_t i = 0; i < ui->count; ++i) {
            ui_item *item = &ui->items[i];
            const uint32_t slot = item->node.value;
            if (slot && (changes & (1u << (slot - 1)))) {
                for (size_t j = 0; j < UI_LABEL_BYTES; ++j) {
                    item->text[j] = item->node.label[j];
                }
                format_number(item, values[slot - 1]);
                item->dirty = true;
            }
            // A length change shifts the start of subsequent draw ranges.
            if (item->dirty || item->first != out->count) {
                item->first = out->count;
                paint(ui, (int)i);
                item->length = out->count - item->first;
                item->dirty = false;
            } else {
                out->count += item->length;
            }
        }
        ++out->generation;
        ui->initial = ui->changed = false;
    }
    return ui->output.count ? &ui->output : NULL;
}

const ui_output *ui_read(ui_context *ui, const ui_provider *provider, const void *state) {
    int32_t values[UI_MAX_VALUES] = {0};
    provider->read(state, values);
    return ui_draw(ui, values);
}
