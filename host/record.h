/* Everything known about one run. */
#ifndef DRIFTROOM_RECORD_H
#define DRIFTROOM_RECORD_H

#include "../core/sim.h"

#include <stdio.h>

enum { MAX_TICKS = 4096, MAX_NOTED = 6, NAME = 128 };

typedef struct {
    char code[32], file[NAME], detail[512];
    int line;
    double value;
    int is_note;
} noted;

typedef struct {
    char class_name[NAME], seat[NAME], program[NAME], level[NAME], settings[256];
    uint64_t program_hash, seed;
    unsigned features;
    params p;

    int ticks;
    double (*commands)[6];  /* [ticks] */
    uint64_t *hashes;       /* [ticks] state hash after each tick */

    char verdict[8];
    int points_held, replays, n_noted;
    double seconds, hardest_bump;
    uint64_t state_hash;
    noted noted[MAX_NOTED];
} record;

void record_init(record *r);
void record_free(record *r);
noted *record_note(record *r, const char *code);

/* Re-simulate from the recorded commands. Returns the first tick whose state differs, or -1. */
int record_replay(const record *r, world *end);

int log_write(const record *r, const char *path);
int log_read(record *r, const char *path);

#endif
