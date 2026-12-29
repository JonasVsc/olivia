#define _CRT_SECURE_NO_WARNINGS
#include "scene.h"
#include "scene_file.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <process.h>
#include <wchar.h>
#else
#include <unistd.h>
#endif

static int failures;

static void check(bool actual, const char *name) {
    if (!actual) {
        fprintf(stderr, "%s: expected true, got false\n", name);
        ++failures;
    }
}

// Reverse order. Mesh (13) under Group (7), then Offset (2), then Root (42).
// Local X = 0.25, 0, 0.5, 0 and scales = 1, 0.5, 1, 1 respectively.
static const unsigned char valid[208] = {
    'O', 'S', 'C', 'N', 1, [8] = 4, [12] = 13, [16] = 't', 'e', 's', 't',
    [48] = 13, [52] = 7, [56] = 'M', 'e', 's', 'h', [74] = 0x80, 0x3e, [86] = 0x80, 0x3f,
    [88] = 7, [92] = 2, [96] = 'G', 'r', 'o', 'u', 'p', [127] = 0x3f,
    [128] = 2, [132] = 42, [136] = 'O', 'f', 'f', 's', 'e', 't', [155] = 0x3f, [166] = 0x80, 0x3f,
    [168] = 42, [176] = 'R', 'o', 'o', 't', [206] = 0x80, 0x3f,
};

static void test_invalid(void) {
    const struct {
        const char *name;
        size_t offset;
        unsigned char value;
        const char *cause;
    } cases[] = {
        {"magic", 0, 'A', "magic"},
        {"version", 7, 1, "version"},
        {"no group", 8, 1, "count"},
        {"excess nodes", 8, 9, "count"},
        {"unknown mesh", 12, 11, "mesh"},
        {"wrong asset", 16, 'p', "match"},
        {"invalid asset", 16, '_', "asset name"},
        {"asset padding", 47, 'a', "asset name"},
        {"zero ID", 48, 0, "node ID"},
        {"duplicate ID", 88, 13, "node ID"},
        {"two roots", 52, 0, "root"},
        {"no root", 172, 2, "root"},
        {"missing parent", 52, 99, "parent"},
        {"mesh as parent", 92, 13, "parent"},
        {"self parent", 92, 7, "Cycle"},
        {"group cycle", 132, 7, "Cycle"},
        {"empty name", 56, 0, "node name"},
        {"node padding", 71, '!', "node name"},
        {"leading space", 56, ' ', "node name"},
        {"control character", 57, 1, "node name"},
        {"infinite scale", 87, 0x7f, "local"},
        {"zero scale", 127, 0, "local"},
        {"negative scale", 87, 0xbf, "local"},
        {"infinite position", 75, 0x7f, "local"},
        {"oversized scale", 207, 0x43, "local"},
    };
    unsigned char bytes[sizeof valid + 1];
    memcpy(bytes, valid, sizeof valid);
    bytes[sizeof valid] = 0;
    scene out = {.count = 99};
    check(scene_decode(&out, bytes, 47, "test") != NULL, "short header");
    check(scene_decode(&out, bytes, sizeof valid - 1, "test") != NULL, "short node");
    check(scene_decode(&out, bytes, sizeof bytes, "test") != NULL, "trailing byte");
    check(scene_decode(&out, bytes, sizeof valid, "") != NULL, "empty expected name is binding");
    for (size_t i = 0; i < sizeof cases / sizeof *cases; ++i) {
        memcpy(bytes, valid, sizeof valid);
        bytes[cases[i].offset] = cases[i].value;
        const char *error = scene_decode(&out, bytes, sizeof valid, "test");
        if (!error || !strstr(error, cases[i].cause)) {
            fprintf(stderr, "%s: expected %s, got %s\n", cases[i].name, cases[i].cause,
                    error ? error : "success");
            ++failures;
        }
        if (strcmp(cases[i].cause, "match")) {
            check(scene_decode(&out, bytes, sizeof valid, NULL) != NULL, cases[i].name);
        }
    }
    memcpy(bytes, valid, sizeof valid);
    bytes[126] = 0xc0;
    bytes[127] = 0x7f;
    check(scene_decode(&out, bytes, sizeof valid, "test") != NULL, "NaN scale");
    memcpy(bytes, valid, sizeof valid);
    bytes[207] = 0x42; // 64 at the root.
    bytes[166] = 0;
    bytes[167] = 0x40; // 2 at Offset, composed scale 128.
    const char *error = scene_decode(&out, bytes, sizeof valid, "test");
    check(error && strstr(error, "world"), "composed scale above maximum");
    memcpy(bytes, valid, sizeof valid);
    memcpy(bytes + 56, "rOot", 4);
    check(scene_decode(&out, bytes, sizeof valid, "test") != NULL, "ambiguous labels");
    check(out.count == 99, "failed decode leaves output intact");
}

static void test_limits(void) {
    scene s = {.asset = "a_12345678901234567890123456789", .count = SCENE_MAX_NODES,
               .mesh = UINT32_MAX};
    for (size_t i = 0; i < s.count; ++i) {
        scene_node *node = &s.nodes[i];
        node->id = UINT32_MAX - (uint32_t)i;
        node->parent = i + 1 == s.count ? 0 : node->id - 1;
        node->local.scale = 1;
        snprintf(node->name, sizeof node->name, "Group %09u", (unsigned)i);
    }
    s.nodes[0].local = (scene_transform){{-1000, 1000, 0}, 100};
    unsigned char bytes[SCENE_MAX_BYTES];
    scene loaded;
    check(scene_encode(&s, bytes) == sizeof bytes &&
          !scene_decode(&loaded, bytes, sizeof bytes, s.asset) &&
          loaded.nodes[0].world.position[0] == -1000 && loaded.nodes[0].world.scale == 100,
          "largest scene, deepest chain, maximum ID, labels and transforms");
}

static void test_edit(scene s) {
    unsigned char bytes[SCENE_MAX_BYTES];
    check(scene_encode(&s, bytes) == sizeof valid && !memcmp(bytes, valid, sizeof valid),
          "exact round trip");
    const scene_node *mesh = scene_find(&s, s.mesh);
    check(mesh && mesh->world.position[0] == 0.625f && mesh->world.scale == 0.5f,
          "compose out-of-order nodes");
    check(!scene_can_parent(&s, 2, 7) && !scene_can_parent(&s, 2, 13) &&
          !scene_can_parent(&s, 42, 7) && scene_can_parent(&s, 13, 2), "valid groups");
    const scene_transform unit = {.scale = 1};
    check(!scene_edit(&s, 10, 42, unit), "unknown node");
    check(!scene_edit(&s, 2, 7, unit), "cycle");
    check(!scene_edit(&s, 42, 0, (scene_transform){.position = {1000}, .scale = 1}),
          "child outside world bounds");
    check(!scene_edit(&s, 42, 0, (scene_transform){.scale = 0.01f}), "child below minimum scale");
    check(!scene_edit(&s, 13, 42, (scene_transform){0}), "zero scale");
    check(scene_encode(&s, bytes) == sizeof valid && !memcmp(bytes, valid, sizeof valid) &&
          s.nodes[0].world.position[0] == 0.625f, "failed edits preserve local and world values");
    check(scene_edit(&s, 13, 2, s.nodes[0].local) && s.nodes[0].parent == 2 &&
          s.nodes[0].local.position[0] == 0.25f && s.nodes[0].world.position[0] == 0.75f,
          "reparent without changing local X");
    check(scene_edit(&s, 42, 0, (scene_transform){{0, -1, 2}, 2}), "edit root");
    const float camera[20] = {
        2, 0, 0, 1, 0, -3, 0, 2, 1, 0, -1, 0, 0, 1, -1, 5, 3, 4, 5, 1,
    };
    const float expected[20] = {
        4, 0, 0, 4, 0, -6, 0, 5, 2, 0, -2, -0.5f, 0, 2, -2, 2, 0.75f, 2.5f, 1.5f, 1,
    };
    float frame[20] = {0};
    scene_draw(&s, camera, false, frame);
    check(!memcmp(frame, expected, 16 * sizeof(float)) && !frame[16], "mesh matrix only");
    scene_draw(&s, camera, true, frame);
    check(!memcmp(frame, expected, sizeof frame), "PBR matrix and eye");
}

static bool matches(const char *path, const scene *expected) {
    scene loaded;
    unsigned char a[SCENE_MAX_BYTES], b[SCENE_MAX_BYTES];
    return scene_file_load(&loaded, path, "test", false) &&
           scene_encode(&loaded, a) == sizeof valid &&
           scene_encode(expected, b) == sizeof valid && !memcmp(a, b, sizeof valid);
}

static void test_save(scene original) {
#ifdef _WIN32
    const unsigned pid = (unsigned)_getpid();
#else
    const unsigned pid = (unsigned)getpid();
#endif
    char path[64], temporary[72];
    snprintf(path, sizeof path, "test-scene-%u.oscene", pid);
    snprintf(temporary, sizeof temporary, "%s.tmp", path);
    FILE *file = fopen(path, "wbx");
    if (!file) {
        check(false, "create scratch file");
        return;
    }
    const size_t written = fwrite(valid, 1, sizeof valid, file);
    check(!fclose(file) && written == sizeof valid, "seed previous scene");
    scene discovered;
    check(scene_file_load(&discovered, path, NULL, false) && !strcmp(discovered.asset, "test") &&
          discovered.nodes[0].world.position[0] == 0.625f, "discover and validate unbound scene");
    check(!scene_file_load(&discovered, path, "other", false), "require project asset match");
    scene edited = original;
    check(scene_edit(&edited, 13, 2, edited.nodes[0].local), "prepare edit");
    FILE *block = fopen(temporary, "wbx");
    check(block != NULL, "create temporary sibling");
    if (block) {
        fclose(block);
        check(scene_file_save(&original, path), "identical bytes bypass temporary file");
        check(!scene_file_save(&edited, path) && matches(path, &original), "blocked temporary file");
        check(scene_file_save_checked(&edited, path, valid, sizeof valid) == SCENE_FILE_ERROR &&
              matches(path, &original), "guarded save honors another writer's temporary file");
        check(!remove(temporary), "other writer's file preserved");
    }
#ifdef _WIN32
    // The open handle allows reads but denies replacement.
    FILE *lock = fopen(path, "rb");
    check(lock != NULL, "lock destination");
    if (lock) {
        check(!scene_file_save(&edited, path), "blocked replacement");
        fclose(lock);
        check(matches(path, &original), "read original after failed replacement");
    }
#endif
    check(scene_file_save(&edited, path) && matches(path, &edited), "retry and reopen edited scene");
    scene pending = original;
    check(scene_edit(&pending, 13, 7, (scene_transform){{2, 3, 4}, 1}), "prepare concurrent edit");
    check(scene_file_save_checked(&pending, path, valid, sizeof valid) == SCENE_FILE_CHANGED &&
          matches(path, &edited), "reject stale baseline and preserve external edit");
    unsigned char saved[SCENE_MAX_BYTES];
    const size_t size = scene_encode(&edited, saved);
    check(scene_file_save_checked(&pending, path, saved, size) == SCENE_FILE_OK &&
          matches(path, &pending), "new baseline permits save after conflict");
    check(scene_file_save_checked(&original, path, saved, size) == SCENE_FILE_CHANGED &&
          matches(path, &pending), "reject stale baseline on later save");
    check(!remove(path), "remove scratch file");
    check(scene_file_save_checked(&edited, path, valid, sizeof valid) == SCENE_FILE_CHANGED,
          "do not recreate deleted scene");
    file = fopen(path, "wbx");
    check(file != NULL, "scene remains absent");
    if (file) {
        fclose(file);
        check(!remove(path), "remove absence probe");
    }
    file = fopen(temporary, "wbx");
    check(file != NULL, "guarded save released temporary sibling");
    if (file) {
        fclose(file);
        check(!remove(temporary), "remove lock probe");
    }

#ifdef _WIN32
    // Seed the native filename independently of the editor's UTF-8 conversion.
    wchar_t wide[64];
    swprintf(wide, 64, L"test-\u00e7 \u5efa-%u.oscene", pid);
    snprintf(path, sizeof path, "test-\xc3\xa7 \xe5\xbb\xba-%u.oscene", pid);
    file = _wfopen(wide, L"wbx");
    check(file != NULL, "create Unicode scene");
    if (file) {
        const size_t seeded = fwrite(valid, 1, sizeof valid, file);
        check(!fclose(file) && seeded == sizeof valid && matches(path, &original) &&
              scene_file_save_checked(&edited, path, valid, sizeof valid) == SCENE_FILE_OK &&
              matches(path, &edited), "edit UTF-8 scene path");
        check(!_wremove(wide), "remove Unicode scene");
    }
#endif
}

int main(void) {
    test_invalid();
    test_limits();
    scene s;
    const char *error = scene_decode(&s, valid, sizeof valid, "test");
    if (error) {
        fprintf(stderr, "valid scene: expected success, got %s\n", error);
        return EXIT_FAILURE;
    }
    test_edit(s);
    test_save(s);
    return failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
