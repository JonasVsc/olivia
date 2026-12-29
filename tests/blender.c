#define _POSIX_C_SOURCE 200809L
#define _CRT_SECURE_NO_WARNINGS
#include "blender.h"
#include "../src/platform/asset.h"
#include "../src/scene_file.h"

#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <windows.h>
#include <direct.h>
#else
#include <time.h>
#include <unistd.h>
#endif

static void check(bool ok, const char *name) {
    if (!ok) {
        fprintf(stderr, "%s: expected true, got false\n", name);
        exit(EXIT_FAILURE);
    }
}

// The test executable doubles as Blender. Check the actual argument
// boundaries delivered by CreateProcessW or posix_spawn.
static int probe(int argc, char **argv) {
    const char *expected = getenv("OLIVIA_EXPECT");
    if (!expected || argc < 7) {
        return EXIT_FAILURE;
    }
    const bool blend = !strcmp(argv[1], "--disable-autoexec");
    if (blend) {
        return !(argc == 7 && !strcmp(argv[2], "--python-exit-code") && !strcmp(argv[3], "1") &&
                 strstr(argv[4], expected) && !strcmp(argv[5], "--python") &&
                 strstr(argv[6], "/tools/blender.py"));
    }
    return !((argc == 9 || argc == 11) && !strcmp(argv[1], "--factory-startup") &&
             !strcmp(argv[2], "--disable-autoexec") && !strcmp(argv[3], "--python-exit-code") &&
             !strcmp(argv[4], "1") && !strcmp(argv[5], "--python") &&
             strstr(argv[6], "/tools/blender_scene.py") && !strcmp(argv[7], "--") &&
             strstr(argv[8], expected) && (argc == 9 ||
             (strstr(argv[9], "/Level 1.oscene") && !strcmp(argv[10], "tree"))));
}

static void expect_open(const catalog *list, const catalog_item *item, const char *expected, bool success) {
#ifdef _WIN32
    check(!_putenv_s("OLIVIA_EXPECT", expected), "select expectation");
#else
    check(!setenv("OLIVIA_EXPECT", expected, 1), "select expectation");
#endif
    blender_job *jobs = NULL;
    const char *error = blender_open(&jobs, list, item, NULL);
    check(!error && jobs, error ? error : "started Blender probe");
    bool result = true;
    for (int i = 0; i < 500 && jobs; ++i) {
#ifdef _WIN32
        Sleep(10);
#else
        nanosleep(&(struct timespec){.tv_nsec = 10000000}, NULL);
#endif
        result = blender_poll(&jobs);
    }
    check(!jobs && result == success, expected);
}

static void touch(const char *path) {
    FILE *file = fopen(path, "wbx");
    check(file && !fclose(file), "create fixture");
}

#ifdef _WIN32
int wmain(int argc, wchar_t **wide) {
    char args[12][ASSET_PATH_BYTES];
    char *argv[12];
    check(argc <= 12, "argument count");
    for (int i = 0; i < argc; ++i) {
        argv[i] = args[i];
        check(WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, wide[i], -1,
                                  argv[i], sizeof args[i], NULL, NULL), "convert argument");
    }
#else
int main(int argc, char **argv) {
#endif
    if (argc != 2) {
        return probe(argc, argv);
    }
    char dir[ASSET_PATH_CAPACITY];
#ifdef _WIN32
    check(!_wputenv_s(L"OLIVIA_BLENDER", wide[1]), "use probe");
    wchar_t cwd[ASSET_PATH_CAPACITY];
    const DWORD n = GetCurrentDirectoryW(ASSET_PATH_CAPACITY, cwd);
    check(n && n < ASSET_PATH_CAPACITY - 40, "working directory");
    swprintf(cwd + n, 40, L"\\Blender \u00e7 %lu", GetCurrentProcessId());
    check(CreateDirectoryW(cwd, NULL) && !_wchdir(cwd) &&
          WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, cwd, -1, dir, sizeof dir, NULL, NULL),
          "create scratch directory");
#else
    check(!setenv("OLIVIA_BLENDER", argv[1], 1), "use probe");
    check(getcwd(dir, sizeof dir - 40), "working directory");
    strcat(dir, "/Blender \xc3\xa7 XXXXXX");
    check(mkdtemp(dir) && !chdir(dir), "create scratch directory");
#endif
    char glb[ASSET_PATH_CAPACITY], blend[ASSET_PATH_CAPACITY], level[ASSET_PATH_CAPACITY];
    check(strlen(dir) < sizeof dir - 40, "fixture paths fit");
    snprintf(glb, sizeof glb, "%s/Oak & pine.glb", dir);
    snprintf(blend, sizeof blend, "%s/Oak & pine.blend", dir);
    snprintf(level, sizeof level, "%s/Level 1.oscene", dir);
    catalog_item items[] = {
        {.kind = ASSET_MESH, .name = "tree", .path = "desktop-tree.omesh", .source = glb},
        {.kind = ASSET_SCENE, .path = level},
        {.kind = ASSET_BLEND, .path = blend},
        {.kind = ASSET_GLB, .path = glb},
    };
    catalog list = {.items = items, .count = 4};
    const scene model = {.asset = "tree", .mesh = 2, .count = 2, .nodes = {
        {.id = 1, .name = "Root", .local.scale = 1},
        {.id = 2, .name = "Tree", .parent = 1, .local.scale = 1},
    }};
    check(scene_file_save(&model, level), "seed scene with different basename");
    blender_job *jobs = NULL;
    check(blender_open(&jobs, &list, items, NULL) && !jobs, "no mesh source");
    touch("Oak & pine.glb");
    expect_open(&list, items, "/Oak & pine.glb", true);
    touch("Oak & pine.blend");
    expect_open(&list, items, "/Oak & pine.blend", true);
    expect_open(&list, items + 2, "/Oak & pine.blend", true);
    expect_open(&list, items + 3, "/Oak & pine.glb", true);
    check(blender_open(&jobs, &list, items + 1, level) && !jobs, "unsaved inspector scene");
    expect_open(&list, items + 1, "/Oak & pine.glb", true);
    list.count = 0;
    check(blender_open(&jobs, &list, items + 1, NULL) && !jobs, "missing adjacent GLB");
    touch("tree.glb");
    expect_open(&list, items + 1, "/tree.glb", true);
    expect_open(&list, items + 1, "simulate import failure", false);
    remove("Level 1.oscene");
    remove("tree.glb");
    remove("Oak & pine.glb");
    remove("Oak & pine.blend");
#ifdef _WIN32
    check(!_wchdir(L"..") && RemoveDirectoryW(cwd), "remove fixture");
#else
    check(!chdir("..") && !rmdir(dir), "remove fixture");
#endif
    return EXIT_SUCCESS;
}
