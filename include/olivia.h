#ifndef OLIVIA_H
#define OLIVIA_H

#include "engine.h"
#include "input.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// Distribution entry point. Return four stable floats until the next call.
const float *olivia_frame(double elapsed_s, input_sample input, uint32_t width, uint32_t height);

enum { OLIVIA_ABI = 1 };

// Native development modules borrow zeroed, host-owned storage. Keep only
// values in it. Bump layout for every incompatible change, even at equal size.
// Start at normalized travel coordinates [-1,1]. Frame returns clip center
// and half-extents in state, valid until the next call. Never retain callbacks,
// start asynchronous work or transfer allocation ownership across this ABI.
typedef struct olivia_api {
    uint32_t abi;
    uint32_t layout;
    size_t size;
    size_t alignment;
    void (*start)(void *state, float x, float y);
    const float *(*frame)(void *state, double elapsed_s, input_sample input,
                          uint32_t width, uint32_t height);
} olivia_api;

typedef const olivia_api *(*olivia_query_fn)(uint32_t abi);

#ifdef OLIVIA_MODULE
#ifdef _WIN32
__declspec(dllexport)
#else
__attribute__((visibility("default")))
#endif
// Return immutable module storage until unload, or null on ABI mismatch.
const olivia_api *olivia_query(uint32_t abi);
#endif
#endif
