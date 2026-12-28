#ifndef OLIVIA_ENGINE_H
#define OLIVIA_ENGINE_H

enum { ENGINE_TICK_HZ = 120 };

// Start with zero fractional ticks. Drop long pauses after eight ticks.
unsigned engine_steps(double *fraction, double elapsed_s);

#endif
