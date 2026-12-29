#ifndef OLIVIA_TEST_LAUNCHER_FIXTURE_H
#define OLIVIA_TEST_LAUNCHER_FIXTURE_H

#include "launcher.h"
#include "files.h"
#include "process.h"

// Each test executable owns one isolated controller environment.
extern char work[PATH_BYTES], root[PATH_BYTES], other[PATH_BYTES], game[PATH_BYTES];
extern char moved[PATH_BYTES], chosen[PATH_BYTES], build[PATH_BYTES], source[PATH_BYTES];
extern desktop_result pick_result, trash_result;
extern bool confirm, available, replace, replace_root, reached;
extern unsigned prompts, moves, commands, editors, picks, polls;
extern int fail_step;

// Simulate events delivered inside a modal dialog and one extra running poll.
extern void (*in_dialog)(void *owner);
extern const char *running_output;

void check(bool ok, const char *name);
void path(char *result, const char *dir, const char *name);
void scratch(void);
void move(const char *from, const char *to);

#endif
