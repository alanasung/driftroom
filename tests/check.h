#ifndef CHECK_H
#define CHECK_H
#include <stdio.h>
static int checks, failed;
#define CHECK(cond, ...) do { checks++; if (!(cond)) { failed++; \
    printf("  FAIL %s:%d %s  ", __FILE__, __LINE__, #cond); printf(__VA_ARGS__); printf("\n"); } } while (0)
#define FINISH(name) do { printf("%s: %d checks, %d failed\n", name, checks, failed); return failed != 0; } while (0)
#endif
