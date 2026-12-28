#ifndef OLIVIA_INPUT_H
#define OLIVIA_INPUT_H

enum {
    INPUT_LEFT = 1,
    INPUT_RIGHT = 2,
    INPUT_UP = 4,
    INPUT_DOWN = 8
};

typedef struct input_sample {
    unsigned held;
    unsigned pressed;
} input_sample;

#endif
