#ifndef CLAB_DEMO_H
#define CLAB_DEMO_H
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
typedef int (*clab_process_fn)(const char *, const char *, const char *, FILE *,
                               FILE *);
int clab_demo(const uint8_t *, size_t, int, int, FILE *, FILE *);
int clab_menu(FILE *, FILE *, FILE *, clab_process_fn);
#endif
