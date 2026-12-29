#define _CRT_SECURE_NO_WARNINGS
#include "catalog.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <direct.h>
#include <process.h>
#define make_dir(path) _mkdir(path)
#define remove_dir _rmdir
#define process_id _getpid
#else
#include <sys/stat.h>
#include <unistd.h>
#define make_dir(path) mkdir(path, 0700)
#define remove_dir rmdir
#define process_id getpid
#endif

static int failures;

static void check(const char *name, bool result) {
    if (!result) {
        fprintf(stderr, "%s: expected true, got false\n", name);
        ++failures;
    }
}

static bool write_file(const char *path, const char *text) {
    FILE *file = fopen(path, "wb");
    if (!file) {
        return false;
    }
    const bool ok = fputs(text, file) >= 0;
    return !fclose(file) && ok;
}

static void check_discovery(catalog *list) {
    const char *const files[] = {
        "game/art/small.blend", "game/art/small.glb", "game/art/small.oscene",
        "game/art/small.omesh", "game/art/small.blend1", "game/other/CMakeCache.txt",
        "game/other/copy.omesh", "game/build/other.oscene", "game/.git/private.glb",
    };
    const char *const dirs[] = {"game", "game/art", "game/other", "game/build", "game/.git"};
    for (size_t i = 0; i < sizeof dirs / sizeof *dirs; ++i) {
        check("create directory", make_dir(dirs[i]) == 0);
    }
    check("empty", write_file("manifest", "game\n") && catalog_load(list, "manifest") && !list->count);
    for (size_t i = 0; i < sizeof files / sizeof *files; ++i) {
        check("create file", write_file(files[i], ""));
    }
    check("only assets", catalog_load(list, "manifest") && list->count == 4);
    check("delete", remove(files[3]) == 0);
    check("refresh", catalog_load(list, "manifest") && list->count == 3);
    const char *entries = "game\nscene\ngame/art/small.oscene\n"
                          "mesh\nalias\nout/desktop-alias.omesh\ngame/art/small.glb\n"
                          "mesh\nsecond\nout/desktop-second.omesh\ngame/art/small.glb\n";
    check("merge and deduplicate", write_file("manifest", entries) &&
          catalog_load(list, "manifest") && list->count == 5);
    if (list->count == 5) {
        const catalog_item *items = list->items;
        check("registered alias", items[0].kind == ASSET_MESH && items[0].name &&
              !strcmp(items[0].name, "alias") && !strcmp(items[0].label, "desktop-alias.omesh") &&
              items[0].source && !strcmp(items[0].source, "game/art/small.glb"));
        check("second registration", items[1].name && !strcmp(items[1].name, "second"));
        check("source scene path", items[2].kind == ASSET_SCENE &&
              !strcmp(items[2].path, "game/art/small.oscene") &&
              !strcmp(items[2].label, "art/small.oscene"));
        check("art sources", items[3].kind == ASSET_BLEND && items[4].kind == ASSET_GLB);
    }
#ifdef _WIN32
    const char *aliases = "game\nmesh\none\nout/desktop-one.omesh\nart/\xc3\x93leo.glb\n"
                          "mesh\ntwo\nout/desktop-two.omesh\nart/\xc3\xb3leo.glb\n";
    check("Windows Unicode aliases share one GLB", write_file("manifest", aliases) &&
          catalog_load(list, "manifest") && list->count == 6);
#endif
    check("truncated record", write_file("manifest", "game\nmesh\nalias\n") &&
          !catalog_load(list, "manifest") && !list->items && !list->count);
    check("unexpected suffix", write_file("manifest", "game\nbad") &&
          !catalog_load(list, "manifest") && !list->count);
    check("missing manifest", !catalog_load(list, "missing") && !list->count);
    remove("manifest");
    for (size_t i = 0; i < sizeof files / sizeof *files; ++i) {
        if (i != 3) {
            remove(files[i]);
        }
    }
    for (size_t i = sizeof dirs / sizeof *dirs; i > 0; --i) {
        remove_dir(dirs[i - 1]);
    }
}

int main(int argc, char **argv) {
    catalog list = {0};
    check("configured catalog", argc == 2 && catalog_load(&list, argv[1]));
    catalog_close(&list);
    char dir[64];
    snprintf(dir, sizeof dir, "catalog-test-%ld", (long)process_id());
#ifdef _WIN32
    if (make_dir(dir) || _chdir(dir)) {
#else
    if (make_dir(dir) || chdir(dir)) {
#endif
        perror(dir);
        return EXIT_FAILURE;
    }
    check_discovery(&list);
    catalog_close(&list);
#ifdef _WIN32
    _chdir("..");
#else
    chdir("..");
#endif
    remove_dir(dir);
    return failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
