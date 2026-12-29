#include "scene.h"

#include <float.h>

enum { HEADER_BYTES = 48, NODE_BYTES = 40 };
static_assert(SCENE_MAX_BYTES == HEADER_BYTES + SCENE_MAX_NODES * NODE_BYTES);
static_assert(sizeof(float) == 4 && FLT_RADIX == 2 && FLT_MANT_DIG == 24 && FLT_MAX_EXP == 128);

typedef union float_bits {
    float value;
    uint32_t bits;
} float_bits;

static uint32_t read_u32(const unsigned char *p) {
    return p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

static void write_u32(unsigned char *p, uint32_t value) {
    for (size_t i = 0; i < 4; ++i) {
        p[i] = (unsigned char)(value >> (8 * i));
    }
}

// Accept only label characters the inspector can display. Require one
// terminator and zero padding, so unchanged fields round-trip exactly.
static bool read_name(char *out, const unsigned char *bytes, size_t capacity, bool asset) {
    size_t i = 0;
    while (i < capacity && bytes[i]) {
        const unsigned char c = bytes[i];
        const bool lower = 'a' <= c && c <= 'z';
        const bool common = lower || c == '_' || ('0' <= c && c <= '9');
        const bool label = ('A' <= c && c <= 'Z') || c == '-' || c == '\'' || c == ' ';
        if ((asset && !i && !lower) || (!common && (asset || !label))) {
            return false;
        }
        out[i++] = (char)c;
    }
    if (!i || i == capacity || out[0] == ' ' || out[i - 1] == ' ') {
        return false;
    }
    for (; i < capacity; ++i) {
        if (bytes[i]) {
            return false;
        }
        out[i] = 0;
    }
    return true;
}

static char lower_case(char c) {
    return 'A' <= c && c <= 'Z' ? (char)(c + 'a' - 'A') : c;
}

static bool same_label(const char *a, const char *b) {
    while (*a && lower_case(*a) == lower_case(*b)) {
        ++a;
        ++b;
    }
    return *a == *b;
}

const scene_node *scene_find(const scene *s, uint32_t id) {
    for (size_t i = 0; i < s->count; ++i) {
        if (s->nodes[i].id == id) {
            return &s->nodes[i];
        }
    }
    return NULL;
}

static bool valid_transform(scene_transform t) {
    for (size_t i = 0; i < 3; ++i) {
        if (!(t.position[i] >= -1000 && t.position[i] <= 1000)) {
            return false;
        }
    }
    return t.scale >= 0.01f && t.scale <= 100;
}

static const char *compose(scene *s) {
    size_t roots = 0;
    const scene_node *parents[SCENE_MAX_NODES];
    for (size_t i = 0; i < s->count; ++i) {
        const scene_node *node = &s->nodes[i];
        if (!valid_transform(node->local)) {
            return "Invalid local transform";
        }
        parents[i] = scene_find(s, node->parent);
        if (!node->parent) {
            ++roots;
        } else if (!parents[i] || node->parent == s->mesh) {
            return "Expected a group as parent";
        }
    }
    if (roots != 1) {
        return "Expected one root";
    }

    // Resolve each node once its parent is ready, independent of file order.
    bool ready[SCENE_MAX_NODES] = {0};
    size_t resolved = 0;
    while (resolved < s->count) {
        const size_t before = resolved;
        for (size_t i = 0; i < s->count; ++i) {
            const scene_node *p = parents[i];
            if (ready[i] || (p && !ready[p - s->nodes])) {
                continue;
            }
            scene_node *node = &s->nodes[i];
            node->world = node->local;
            if (p) {
                node->world.scale *= p->world.scale;
                for (size_t j = 0; j < 3; ++j) {
                    node->world.position[j] = p->world.position[j] +
                                              p->world.scale * node->local.position[j];
                }
                if (!valid_transform(node->world)) {
                    return "Invalid world transform";
                }
            }
            ready[i] = true;
            ++resolved;
        }
        if (resolved == before) {
            return "Cycle in scene hierarchy";
        }
    }
    return NULL;
}

const char *scene_decode(scene *out, const unsigned char *bytes, size_t length, const char *asset) {
    if (length < HEADER_BYTES) {
        return "Incomplete scene header";
    }
    if (bytes[0] != 'O' || bytes[1] != 'S' || bytes[2] != 'C' || bytes[3] != 'N') {
        return "Invalid scene magic";
    }
    if (read_u32(bytes + 4) != 1) {
        return "Unsupported scene version";
    }
    scene s = {.count = read_u32(bytes + 8), .mesh = read_u32(bytes + 12)};
    if (s.count < 2 || s.count > SCENE_MAX_NODES) {
        return "Invalid scene node count";
    }
    if (length != HEADER_BYTES + s.count * NODE_BYTES) {
        return "Invalid scene length";
    }
    if (!read_name(s.asset, bytes + 16, sizeof s.asset, true)) {
        return "Invalid asset name";
    }
    if (asset) {
        for (size_t i = 0; asset[i] || s.asset[i]; ++i) {
            if (asset[i] != s.asset[i]) {
                return "Scene asset does not match the project";
            }
        }
    }
    for (size_t i = 0; i < s.count; ++i) {
        const unsigned char *p = bytes + HEADER_BYTES + i * NODE_BYTES;
        scene_node *node = &s.nodes[i];
        node->id = read_u32(p);
        node->parent = read_u32(p + 4);
        if (!node->id) {
            return "Zero node ID";
        }
        if (!read_name(node->name, p + 8, sizeof node->name, false)) {
            return "Invalid node name";
        }
        for (size_t j = 0; j < i; ++j) {
            if (node->id == s.nodes[j].id) {
                return "Duplicate node ID";
            }
            if (same_label(node->name, s.nodes[j].name)) {
                return "Duplicate node name";
            }
        }
        for (size_t j = 0; j < 3; ++j) {
            node->local.position[j] = (float_bits){.bits = read_u32(p + 24 + 4 * j)}.value;
        }
        node->local.scale = (float_bits){.bits = read_u32(p + 36)}.value;
    }
    if (!scene_find(&s, s.mesh)) {
        return "Missing mesh node";
    }
    const char *error = compose(&s);
    if (!error) {
        *out = s;
    }
    return error;
}

size_t scene_encode(const scene *s, unsigned char bytes[SCENE_MAX_BYTES]) {
    bytes[0] = 'O';
    bytes[1] = 'S';
    bytes[2] = 'C';
    bytes[3] = 'N';
    write_u32(bytes + 4, 1);
    write_u32(bytes + 8, (uint32_t)s->count);
    write_u32(bytes + 12, s->mesh);
    for (size_t i = 0; i < sizeof s->asset; ++i) {
        bytes[16 + i] = (unsigned char)s->asset[i];
    }
    for (size_t i = 0; i < s->count; ++i) {
        const scene_node *node = &s->nodes[i];
        unsigned char *p = bytes + HEADER_BYTES + i * NODE_BYTES;
        write_u32(p, node->id);
        write_u32(p + 4, node->parent);
        for (size_t j = 0; j < sizeof node->name; ++j) {
            p[8 + j] = (unsigned char)node->name[j];
        }
        for (size_t j = 0; j < 3; ++j) {
            write_u32(p + 24 + 4 * j, (float_bits){.value = node->local.position[j]}.bits);
        }
        write_u32(p + 36, (float_bits){.value = node->local.scale}.bits);
    }
    return HEADER_BYTES + NODE_BYTES * s->count;
}

bool scene_edit(scene *s, uint32_t id, uint32_t parent, scene_transform local) {
    const scene_node *node = scene_find(s, id);
    if (!node) {
        return false;
    }
    scene next = *s;
    scene_node *edit = &next.nodes[node - s->nodes];
    edit->parent = parent;
    edit->local = local;
    if (compose(&next)) {
        return false;
    }
    *s = next;
    return true;
}

bool scene_can_parent(const scene *s, uint32_t id, uint32_t parent) {
    const scene_node *node = scene_find(s, id);
    if (!node || !parent) {
        return false;
    }
    scene next = *s;
    next.nodes[node - s->nodes].parent = parent;
    return !compose(&next);
}

void scene_draw(const scene *s, const float *camera, bool pbr, float out[20]) {
    const scene_transform *t = &scene_find(s, s->mesh)->world;
    for (size_t i = 0; i < 16; i += 4) {
        float offset = camera[i + 3];
        for (size_t j = 0; j < 3; ++j) {
            out[i + j] = camera[i + j] * t->scale;
            offset += camera[i + j] * t->position[j];
        }
        out[i + 3] = offset;
    }
    if (pbr) {
        // The shader still sees the original object-space vertices.
        for (size_t j = 0; j < 3; ++j) {
            out[16 + j] = (camera[16 + j] - t->position[j]) / t->scale;
        }
        out[19] = camera[19];
    }
}
