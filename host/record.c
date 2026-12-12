#include "record.h"

#include <stdlib.h>
#include <string.h>

void record_init(record *r)
{
    memset(r, 0, sizeof *r);
    r->commands = calloc(MAX_TICKS, sizeof *r->commands);
    r->hashes = calloc(MAX_TICKS, sizeof *r->hashes);
    if (!r->commands || !r->hashes) { fprintf(stderr, "out of memory\n"); exit(2); }
}

void record_free(record *r)
{
    free(r->commands);
    free(r->hashes);
    r->commands = NULL;
    r->hashes = NULL;
}

noted *record_note(record *r, const char *code)
{
    if (r->n_noted == MAX_NOTED) r->n_noted--;
    noted *n = &r->noted[r->n_noted++];
    memset(n, 0, sizeof *n);
    snprintf(n->code, sizeof n->code, "%s", code);
    return n;
}

int record_replay(const record *r, world *end)
{
    int bad = -1;
    world_init(end, &r->p, r->features, r->seed);
    for (int i = 0; i < r->ticks && bad < 0; i++) {
        world_step(end, r->commands[i]);
        if (end->hash != r->hashes[i]) bad = i;
    }
    return bad;
}

/* The log is text so that it can be read and compared, but every double is written as its
 * 64 bits in hex. It holds all that the flight depends on: parameters, features, seed and the
 * commands. The student's program is not needed to replay it. */
static void put(FILE *f, double v)
{
    uint64_t bits;
    memcpy(&bits, &v, sizeof bits);
    fprintf(f, " %016llx", (unsigned long long)bits);
}

static int get(FILE *f, double *v)
{
    unsigned long long bits;
    if (fscanf(f, " %16llx", &bits) != 1) return -1;
    uint64_t b = bits;
    memcpy(v, &b, sizeof b);
    return 0;
}

int log_write(const record *r, const char *path)
{
    FILE *f = fopen(path, "w");
    if (!f) return -1;
    fprintf(f, "driftroom-log 1\nprogram %016llx %s\nlevel %s\nfeatures %u\nseed %llu\nparams %d\n",
            (unsigned long long)r->program_hash, r->program, r->level, r->features,
            (unsigned long long)r->seed, N_PARAMS);
    const double *v = (const double *)&r->p;
    for (int i = 0; i < N_PARAMS; i++) {
        fprintf(f, "%s", params_name(i));
        put(f, v[i]);
        fprintf(f, " %.17g\n", v[i]);
    }
    fprintf(f, "ticks %d\n", r->ticks);
    for (int t = 0; t < r->ticks; t++) {
        fprintf(f, "%d", t);
        for (int i = 0; i < 6; i++) put(f, r->commands[t][i]);
        fprintf(f, " %016llx\n", (unsigned long long)r->hashes[t]);
    }
    fprintf(f, "end %s %d\n", r->verdict, r->points_held);
    return fclose(f);
}

int log_read(record *r, const char *path)
{
    FILE *f = fopen(path, "r");
    if (!f) return -1;
    unsigned long long hash, seed;
    int version, n, ok = 0;
    if (fscanf(f, "driftroom-log %d program %llx %127s level %127s features %u seed %llu params %d",
               &version, &hash, r->program, r->level, &r->features, &seed, &n) != 7
        || version != 1 || n != N_PARAMS) goto done;
    r->program_hash = hash;
    r->seed = seed;
    for (int i = 0; i < N_PARAMS; i++) {
        char name[32];
        if (fscanf(f, "%31s", name) != 1 || strcmp(name, params_name(i)) != 0
            || get(f, (double *)&r->p + i) || fscanf(f, "%*s") != 0) goto done;
    }
    if (fscanf(f, " ticks %d", &r->ticks) != 1 || r->ticks < 0 || r->ticks > MAX_TICKS) goto done;
    for (int t = 0; t < r->ticks; t++) {
        int at;
        if (fscanf(f, "%d", &at) != 1 || at != t) goto done;
        for (int i = 0; i < 6; i++) if (get(f, &r->commands[t][i])) goto done;
        if (fscanf(f, " %llx", &hash) != 1) goto done;
        r->hashes[t] = hash;
    }
    ok = fscanf(f, " end %7s %d", r->verdict, &r->points_held) == 2;
done:
    fclose(f);
    return ok ? 0 : -1;
}
