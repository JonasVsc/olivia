#ifndef OLIVIA_LAUNCHER_PROCESS_H
#define OLIVIA_LAUNCHER_PROCESS_H

#include <stdbool.h>
#include <stdint.h>

typedef struct process {
    intptr_t child, output;
} process;

typedef enum { RUNNING, SUCCEEDED_EXIT, FAILED_EXIT } process_result;
enum { OUTPUT_BYTES = 16384 };

// Start without a shell, borrowing the null-terminated argument vector.
// Poll into an OUTPUT_BYTES buffer until exit, which releases both handles.
bool process_start(process *job, const char *const *args);
process_result process_poll(process *job, char *output);

#endif
