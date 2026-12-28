#include "benchmark.h"
#include "input.h"

#include <stdio.h>
#include <stdlib.h>

enum { WARMUP = 60, SAMPLES = 300 };
static unsigned frames;
static double first_ms;
static double previous_s;
static double intervals[SAMPLES], work[SAMPLES], waits[SAMPLES];

unsigned benchmark_input(void) {
    const unsigned pattern[] = {INPUT_RIGHT, INPUT_UP, INPUT_LEFT, INPUT_DOWN};
    return pattern[(frames / 30) % 4];
}

static int compare(const void *a, const void *b) {
    const double x = *(const double *)a;
    const double y = *(const double *)b;
    return (x > y) - (x < y);
}

static void report(const char *name, double *values) {
    qsort(values, SAMPLES, sizeof(*values), compare);
    const double median = (values[SAMPLES / 2 - 1] + values[SAMPLES / 2]) / 2;
    printf("%s_ms median=%.4f p99=%.4f\n", name, median, values[SAMPLES * 99 / 100 - 1]);
}

bool benchmark_record(double start_s, double end_s, double wait_s) {
    if (frames == 0) {
        first_ms = (end_s - start_s) * 1000;
    }
    if (frames >= WARMUP) {
        const unsigned i = frames - WARMUP;
        intervals[i] = (end_s - previous_s) * 1000;
        waits[i] = wait_s * 1000;
        work[i] = intervals[i] - waits[i];
    }
    previous_s = end_s;
    if (++frames < WARMUP + SAMPLES) {
        return false;
    }
    printf("first_present_ms=%.3f samples=%d\n", first_ms, SAMPLES);
    report("frame", intervals);
    report("host_outside_waits", work);
    report("fence_acquire_present", waits);
    return true;
}
