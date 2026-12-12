/* driftroom: the referee. Compiles and runs student programs, flies the simulated robot, writes
 * logs and the class database. */
#include "child.h"
#include "db.h"
#include "diagnose.h"
#include "messages.h"
#include "record.h"

#include <ctype.h>
#include <limits.h>
#include <signal.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

enum { MB = 1024 * 1024, START_MS = 30000, TICK_MS = 15000 };
static const child_limits LIMITS = { .max_rss = 400u * MB, .cpu_s = 60 };

static char java_classes[PATH_MAX]; /* build/java, absolute */

static void die(const char *what, const char *which)
{
    fprintf(stderr, "driftroom: %s%s%s\n", what, which ? ": " : "", which ? which : "");
    exit(2);
}

/* ---- simulator levels ---- */

static const struct { const char *name; unsigned bit; } FEATURES[] = {
    { "fine", F_FINE }, { "turning", F_ATT }, { "walls", F_WALL }, { "limits", F_SAT },
    { "lag", F_LAG }, { "air", F_AIR }, { "delay", F_DELAY }, { "noise", F_NOISE },
};

/* "full", "ideal", "full-lag" or "ideal+noise+delay". */
static unsigned parse_level(const char *text)
{
    char copy[NAME];
    snprintf(copy, sizeof copy, "%s", text);
    size_t n = strcspn(copy, "+-");
    unsigned f;
    if (n == 4 && !strncmp(copy, "full", 4)) f = F_ALL;
    else if (n == 5 && !strncmp(copy, "ideal", 5)) f = 0;
    else die("a level starts with full or ideal", text);
    char *at = copy + n;
    while (*at) {
        char sign = *at++;
        n = strcspn(at, "+-");
        unsigned bit = 0;
        for (int i = 0; i < F_COUNT; i++)
            if (strlen(FEATURES[i].name) == n && !strncmp(FEATURES[i].name, at, n)) bit = FEATURES[i].bit;
        if (!bit) die("unknown feature in level", text);
        f = sign == '+' ? f | bit : f & ~bit;
        at += n;
    }
    return f;
}

/* "lag=0.3,delay=0.4" */
static void parse_settings(params *p, const char *text)
{
    char copy[256], *save = NULL;
    snprintf(copy, sizeof copy, "%s", text);
    for (char *item = strtok_r(copy, ",", &save); item; item = strtok_r(NULL, ",", &save)) {
        char *eq = strchr(item, '='), *end;
        if (!eq) die("settings look like lag=0.3", item);
        *eq = 0;
        double v = strtod(eq + 1, &end);
        int found = 0;
        for (int i = 0; i < N_PARAMS; i++)
            if (!strcmp(params_name(i), item)) { ((double *)p)[i] = v; found = 1; }
        if (!found || *end || end == eq + 1) die("unknown setting or bad number", item);
    }
}

/* ---- running one program ---- */

static uint64_t hash_file(const char *path)
{
    uint64_t h = 0xcbf29ce484222325u;
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    for (int c; (c = fgetc(f)) != EOF; ) { h ^= (uint64_t)c; h *= 0x100000001b3u; }
    fclose(f);
    return h;
}

static int start_program(child *c, const char *dir, const char *name)
{
    char *argv[] = { "java", "-Xmx64m", "-Xms8m", "-Xss1m", "-XX:MaxMetaspaceSize=64m",
                     "-XX:ReservedCodeCacheSize=32m", "-XX:+UseSerialGC", "-XX:TieredStopAtLevel=1",
                     "-XX:-UsePerfData", "-XX:ActiveProcessorCount=1", "-cp", java_classes,
                     "driftroom.runner.Main", (char *)dir, (char *)name, NULL };
    return child_start(c, argv, LIMITS);
}

static const char *failure_code(child_event ev, int status)
{
    if (ev == TOO_LATE) return "never_finished";
    if (ev == TOO_BIG) return "out_of_memory";
    if (ev == TOO_LONG) return "broke_protocol";
    if (WIFSIGNALED(status) && (WTERMSIG(status) == SIGXCPU || WTERMSIG(status) == SIGKILL)) return "too_slow";
    return "stopped_early";
}

/* "E code TAB file TAB line TAB detail" */
static void note_error(record *r, char *line)
{
    char *part[4] = { line + 2, "", "0", "" }, *tab = line;
    for (int i = 1; i < 4 && (tab = strchr(tab, '\t')); i++) { *tab++ = 0; part[i] = tab; }
    const message *m = message_find(part[0]);
    noted *n = record_note(r, m ? m->code : "broke_protocol");
    snprintf(n->file, sizeof n->file, "%s", part[1]);
    n->line = atoi(part[2]);
    snprintf(n->detail, sizeof n->detail, "%s", part[3]);
}

static int parse_command(const char *line, double command[6])
{
    if (line[0] != 'C' || strlen(line) != 1 + 6 * 17) return -1;
    for (int i = 0; i < 6; i++) {
        const char *h = line + 1 + 17 * i;
        if (*h++ != ' ') return -1;
        uint64_t bits = 0;
        for (int k = 0; k < 16; k++) {
            if (!isxdigit((unsigned char)h[k])) return -1;
            int c = tolower((unsigned char)h[k]);
            bits = bits << 4 | (uint64_t)(c <= '9' ? c - '0' : c - 'a' + 10);
        }
        memcpy(&command[i], &bits, sizeof bits);
        /* Checked again here: the Java side is in the student's process. The test also catches NaN. */
        if (!(command[i] >= -1e6 && command[i] <= 1e6)) return -2;
    }
    return 0;
}

static size_t format_reading(const world *w, const reading *r, char out[CHILD_LINE])
{
    vec3 g = world_goal(w), a = world_aim(w);
    const double v[20] = { w->tick * w->p.tick, g.x, g.y, g.z, a.x, a.y, a.z, r->pos.x, r->pos.y,
                           r->pos.z, r->vel.x, r->vel.y, r->vel.z, r->att.w, r->att.x, r->att.y,
                           r->att.z, r->spin.x, r->spin.y, r->spin.z };
    size_t n = (size_t)snprintf(out, CHILD_LINE, "S %d", w->leg + 1);
    for (int i = 0; i < 20; i++) {
        uint64_t bits;
        memcpy(&bits, &v[i], sizeof bits);
        n += (size_t)snprintf(out + n, CHILD_LINE - n, " %016llx", (unsigned long long)bits);
    }
    out[n++] = '\n';
    return n;
}

static void set_verdict(record *r, const char *v) { snprintf(r->verdict, sizeof r->verdict, "%s", v); }

/* Wait for a line that is not a warning. Returns 0 and the line, or -1 after noting the error. */
static int next_line(record *r, child *c, char line[CHILD_LINE], int ms, int *status)
{
    for (;;) {
        child_event ev = child_read(c, line, ms);
        if (ev != GOT_LINE) {
            *status = child_stop(c, 200);
            record_note(r, failure_code(ev, *status));
            return -1;
        }
        if (line[0] == 'W' && line[1] == ' ') {
            const message *m = message_find(line + 2);
            if (m && !strcmp(m->kind, "note")) record_note(r, m->code)->is_note = 1;
            continue;
        }
        if (line[0] == 'E' && line[1] == ' ') {
            note_error(r, line);
            *status = child_stop(c, 200);
            return -1;
        }
        return 0;
    }
}

/* Fly one run. `notes` receives what the program printed. */
static void fly(record *r, const char *dir, char *notes, size_t notes_size)
{
    child c;
    world w;
    evidence e = { 0 };
    char line[CHILD_LINE];
    int status = 0, alive = 0;
    if (start_program(&c, dir, r->program)) die("cannot start java", NULL);
    world_init(&w, &r->p, r->features, r->seed);
    if (next_line(r, &c, line, START_MS, &status) == 0) {
        alive = 1;
        if (strcmp(line, "R")) {
            record_note(r, "broke_protocol");
            child_stop(&c, 200);
            alive = 0;
        }
    }
    while (alive && w.result == RUNNING && r->ticks < MAX_TICKS) {
        reading seen = world_sense(&w);
        size_t n = format_reading(&w, &seen, line);
        child_send(&c, line, n); /* if it fails, the read below reports why */
        if (next_line(r, &c, line, TICK_MS, &status)) { alive = 0; break; }
        double *command = r->commands[r->ticks];
        int bad = parse_command(line, command);
        if (bad) {
            noted *why = record_note(r, bad == -2 ? "bad_number" : "broke_protocol");
            snprintf(why->detail, sizeof why->detail, "%s", bad == -2 ? "command" : "");
            child_stop(&c, 200);
            alive = 0;
            break;
        }
        evidence_add(&e, &w, &seen, command);
        world_step(&w, command);
        r->hashes[r->ticks++] = w.hash;
    }
    if (alive) child_stop(&c, 0);
    if (notes) snprintf(notes, notes_size, "%.*s", (int)c.notes_len, c.notes);

    r->points_held = w.leg;
    r->seconds = w.tick * w.p.tick;
    r->hardest_bump = w.hardest_bump;
    r->state_hash = w.hash;
    if (!alive) {
        set_verdict(r, "error");
    } else if (w.result == PASSED) {
        set_verdict(r, "pass");
    } else {
        set_verdict(r, "fail");
        finding found[MAX_FINDINGS];
        int n = diagnose(&e, &w, found);
        for (int i = 0; i < n; i++) record_note(r, found[i].code)->value = found[i].value;
    }
    world again;
    r->replays = record_replay(r, &again) == -1 && again.hash == w.hash;
}

/* Feed the same readings to a second process. Returns the first tick that differs, or -1. */
static int differs_second_time(const record *r, const char *dir)
{
    record again;
    record_init(&again);
    again.p = r->p;
    again.features = r->features;
    again.seed = r->seed;
    memcpy(again.program, r->program, sizeof again.program);
    fly(&again, dir, NULL, 0);
    int at = -1;
    for (int i = 0; i < r->ticks && at < 0; i++)
        if (i >= again.ticks || memcmp(r->commands[i], again.commands[i], sizeof r->commands[i])) at = i;
    if (at < 0 && again.ticks != r->ticks) at = r->ticks;
    record_free(&again);
    return at;
}

/* ---- compiling ---- */

/* Returns 0 if compiled, else notes the error with detail "what TAB hint". */
static int compile(record *r, const char *source, const char *out)
{
    char *argv[] = { "java", "-Xmx256m", "-XX:+UseSerialGC", "-XX:TieredStopAtLevel=1", "-XX:-UsePerfData",
                     "-cp", java_classes, "driftroom.runner.Compile", (char *)source, (char *)out, NULL };
    child c;
    char line[CHILD_LINE];
    if (child_start(&c, argv, (child_limits){ .max_rss = 700u * MB, .cpu_s = 60, .may_write = 1 }))
        die("cannot start java", NULL);
    child_event ev = child_read(&c, line, 2 * START_MS);
    int status = child_stop(&c, 200);
    if (ev == GOT_EOF && WIFEXITED(status) && WEXITSTATUS(status) == 0) return 0;
    if (ev != GOT_LINE || strncmp(line, "E compile\t", 10)) die("the compiler failed to run", c.notes);
    note_error(r, line);
    /* drop the rule name in front of the message */
    noted *why = &r->noted[r->n_noted - 1];
    char *tab = strchr(why->detail, '\t');
    if (tab) memmove(why->detail, tab + 1, strlen(tab + 1) + 1);
    set_verdict(r, "error");
    r->replays = 1; /* nothing flew */
    return -1;
}

/* ---- talking to the student ---- */

static void print_source_line(const char *source, int line)
{
    FILE *f = source ? fopen(source, "r") : NULL;
    if (!f) return;
    char text[512];
    for (int i = 1; fgets(text, sizeof text, f); i++) {
        if (i == line) {
            char *t = text;
            while (isspace((unsigned char)*t)) t++;
            t[strcspn(t, "\r\n")] = 0;
            printf("    %s\n", t);
        }
    }
    fclose(f);
}

/* What the program printed, first 12 lines. */
static void print_notes(const char *notes)
{
    if (!notes[0]) return;
    printf("Your program printed:\n");
    for (int i = 0; *notes; i++) {
        if (i == 12) { printf("    (and more)\n"); break; }
        int n = (int)strcspn(notes, "\n");
        printf("    %.*s\n", n, notes);
        notes += n + (notes[n] == '\n');
    }
    printf("\n");
}

static void wrap(const char *label, const char *text)
{
    enum { WIDTH = 84 };
    int at = printf("  %s ", label), indent = at;
    while (*text) {
        size_t n = strcspn(text, " ");
        if (at + (int)n > WIDTH) { printf("\n%*s", indent, ""); at = indent; }
        at += printf("%.*s ", (int)n, text);
        text += n;
        while (*text == ' ') text++;
    }
    printf("\n");
}

static void explain(const record *r, const char *source)
{
    if (!strcmp(r->verdict, "pass")) {
        printf("PASSED: held both points in %.1f seconds.\n", r->seconds);
    } else if (!strcmp(r->verdict, "error")) {
        if (r->ticks) printf("STOPPED after %.1f seconds: there is a problem in the program.\n", r->seconds);
        else printf("NOT FLOWN: there is a problem in the program.\n");
    } else {
        printf("NOT YET: held %d of 2 points in %.1f seconds.\n", r->points_held, r->seconds);
    }
    for (int k = 0; k < 2 * r->n_noted; k++) { /* causes first, then notes */
        const noted *n = &r->noted[k % r->n_noted];
        if (n->is_note != k / r->n_noted) continue;
        char what[700], hint[700];
        message_text(n->code, n->detail, n->value, what, sizeof what, hint, sizeof hint);
        if (!strcmp(n->code, "compile")) {
            const char *tab = strchr(n->detail, '\t');
            snprintf(what, sizeof what, "%.*s", tab ? (int)(tab - n->detail) : (int)strlen(n->detail), n->detail);
            if (tab) snprintf(hint, sizeof hint, "%s", tab + 1);
        }
        printf("\n");
        if (n->line) {
            printf("  Line %d of %s:\n", n->line, n->file);
            print_source_line(source, n->line);
        }
        wrap("What happened:", what);
        wrap("Try this:     ", hint);
    }
}

/* ---- commands ---- */

static int usage(void)
{
    fprintf(stderr,
        "driftroom run FILE.java [--class C --seat S --db FILE] [--level full] [--seed 1]\n"
        "                        [--set lag=0.3,...] [--log FILE] [--twice]\n"
        "driftroom replay LOG          check that a log reproduces its flight bit for bit\n"
        "driftroom trace LOG           print the flight as CSV\n"
        "driftroom class DB CLASS      what a class is getting wrong\n"
        "driftroom batch JOBS --db FILE [--part I/N]\n"
        "                              tab-separated: classes-dir, program, label, level, settings, seed\n"
        "levels: full or ideal, then +feature or -feature from\n"
        "        fine turning walls limits lag air delay noise\n");
    return 2;
}

static int cmd_run(int argc, char **argv)
{
    record r;
    record_init(&r);
    const char *source = NULL, *db = NULL, *log = NULL, *settings = "", *level = "full";
    int twice = 0;
    r.seed = 1;
    snprintf(r.class_name, NAME, "none");
    snprintf(r.seat, NAME, "0");
    for (int i = 0; i < argc; i++) {
        const char *a = argv[i], *v = i + 1 < argc ? argv[i + 1] : NULL;
        if (a[0] != '-') { source = a; continue; }
        if (!strcmp(a, "--twice")) { twice = 1; continue; }
        if (!v) return usage();
        i++;
        if (!strcmp(a, "--class")) snprintf(r.class_name, NAME, "%s", v);
        else if (!strcmp(a, "--seat")) snprintf(r.seat, NAME, "%s", v);
        else if (!strcmp(a, "--db")) db = v;
        else if (!strcmp(a, "--log")) log = v;
        else if (!strcmp(a, "--level")) level = v;
        else if (!strcmp(a, "--set")) settings = v;
        else if (!strcmp(a, "--seed")) r.seed = strtoull(v, NULL, 10);
        else return usage();
    }
    if (!source) return usage();
    char full[PATH_MAX], dir[] = "/tmp/driftroom-XXXXXX";
    if (!realpath(source, full)) die("cannot find", source);
    const char *slash = strrchr(full, '/') + 1;
    size_t n = strlen(slash);
    if (n < 6 || n >= NAME || strcmp(slash + n - 5, ".java")) die("the program must be a .java file", source);
    snprintf(r.program, NAME, "%.*s", (int)(n - 5), slash);
    r.program_hash = hash_file(full);
    params_default(&r.p);
    parse_settings(&r.p, settings);
    snprintf(r.settings, sizeof r.settings, "%s", settings);
    r.features = parse_level(level);
    snprintf(r.level, NAME, "%s", level);
    if (!mkdtemp(dir)) die("cannot make a temporary folder", dir);

    char notes[CHILD_NOTES + 1] = "";
    if (compile(&r, full, dir) == 0) {
        fly(&r, dir, notes, sizeof notes);
        if (twice && strcmp(r.verdict, "error")) {
            int at = differs_second_time(&r, dir);
            if (at >= 0) {
                noted *d = record_note(&r, "not_repeatable");
                d->value = at * r.p.tick;
                d->is_note = !strcmp(r.verdict, "pass");
            }
        }
    }
    char clean[PATH_MAX];
    snprintf(clean, sizeof clean, "rm -rf '%s'", dir); /* dir came from mkdtemp */
    if (system(clean)) fprintf(stderr, "driftroom: could not remove %s\n", dir);

    print_notes(notes);
    explain(&r, full);
    if (log && log_write(&r, log)) die("cannot write", log);
    if (db) {
        sqlite3 *d = db_open(db);
        db_begin(d);
        db_save(d, &r);
        db_commit(d);
        sqlite3_close(d);
    }
    if (!r.replays) printf("\nWARNING: this run did not replay identically. Please report it.\n");
    int failed = strcmp(r.verdict, "pass") != 0;
    record_free(&r);
    return failed;
}

static int cmd_replay(const char *path)
{
    record r;
    world w;
    record_init(&r);
    if (log_read(&r, path)) die("not a complete driftroom log", path);
    int bad = record_replay(&r, &w);
    if (bad >= 0) {
        printf("DIFFERENT: tick %d of %d does not match the log.\n", bad, r.ticks);
    } else {
        printf("IDENTICAL: %d of %d ticks match bit for bit, final hash %016llx, %s with %d of 2 points held.\n",
               r.ticks, r.ticks, (unsigned long long)w.hash, r.verdict, w.leg);
    }
    record_free(&r);
    return bad >= 0;
}

static int cmd_trace(const char *path)
{
    record r;
    world w;
    record_init(&r);
    if (log_read(&r, path)) die("not a complete driftroom log", path);
    world_init(&w, &r.p, r.features, r.seed);
    printf("time,point,x,y,z,speed,nose_x,nose_y,nose_z,seen_x,seen_y,seen_z,push_x,push_y,push_z,delivered_share\n");
    for (int t = 0; t < r.ticks; t++) {
        reading seen = world_sense(&w);
        vec3 nose = rotate(w.s.q, v3(1, 0, 0));
        state s = w.s;
        int leg = w.leg;
        world_step(&w, r.commands[t]);
        printf("%.1f,%d,%.5f,%.5f,%.5f,%.5f,%.4f,%.4f,%.4f,%.5f,%.5f,%.5f,%.4f,%.4f,%.4f,%.4f\n",
               t * r.p.tick, leg + 1, s.p.x, s.p.y, s.p.z, norm(s.v), nose.x, nose.y, nose.z, seen.pos.x,
               seen.pos.y, seen.pos.z, r.commands[t][0], r.commands[t][1], r.commands[t][2], w.last_scale);
    }
    record_free(&r);
    return 0;
}

static int cmd_class(const char *path, const char *name)
{
    if (access(path, R_OK)) die("cannot read", path);
    sqlite3 *db = db_open(path);
    printf("Class %s\n\n", name);
    db_table(db, "SELECT COUNT(DISTINCT seat) AS seats, COUNT(*) AS runs,"
                 " COUNT(DISTINCT CASE WHEN verdict = 'pass' THEN seat END) AS seats_passed"
                 " FROM run WHERE class = ?", name);
    printf("\nMost common mistakes (by seat)\n");
    db_table(db, "SELECT c.title, c.seats, c.percent_of_class || '%' AS of_class, c.runs,"
                 " r.later_passed, ROUND(r.mean_runs_to_pass, 1) AS runs_to_pass"
                 " FROM common_mistakes c JOIN recovery r USING (class, code) WHERE class = ?"
                 " ORDER BY c.seats DESC, c.runs DESC", name);
    printf("\nVisit first (same problem three runs in a row)\n");
    db_table(db, "SELECT s.seat, m.title FROM stuck s JOIN mistake m USING (code) WHERE class = ? ORDER BY seat", name);
    sqlite3_close(db);
    return 0;
}

static int cmd_batch(int argc, char **argv)
{
    const char *jobs = NULL, *db = NULL;
    int part = 0, parts = 1;
    for (int i = 0; i < argc; i++) {
        if (!strcmp(argv[i], "--db") && i + 1 < argc) db = argv[++i];
        else if (!strcmp(argv[i], "--part") && i + 1 < argc) {
            if (sscanf(argv[++i], "%d/%d", &part, &parts) != 2 || part < 0 || part >= parts) return usage();
        } else jobs = argv[i];
    }
    if (!jobs || !db) return usage();
    FILE *f = fopen(jobs, "r");
    if (!f) die("cannot read", jobs);
    sqlite3 *d = db_open(db);
    char line[2048], dir[PATH_MAX], program[NAME], label[NAME], level[NAME], settings[256], seed[32];
    int n = 0, done = 0, skipped = 0, unreplayable = 0;
    while (fgets(line, sizeof line, f)) {
        line[strcspn(line, "\n")] = 0;
        if (n++ % parts != part) continue;
        char *field[6] = { line }, *tab = line;
        int k = 1;
        while (k < 6 && (tab = strchr(tab, '\t'))) { *tab++ = 0; field[k++] = tab; }
        if (k != 6) die("a job needs six tab-separated fields", line);
        if (!realpath(field[0], dir)) die("cannot find", field[0]);
        snprintf(program, NAME, "%s", field[1]);
        snprintf(label, NAME, "%s", field[2]);
        snprintf(level, NAME, "%s", field[3]);
        snprintf(settings, sizeof settings, "%s", field[4]);
        snprintf(seed, sizeof seed, "%s", field[5]);
        record r;
        record_init(&r);
        char class_file[PATH_MAX + NAME + 16];
        snprintf(class_file, sizeof class_file, "%s/%s.class", dir, program);
        memcpy(r.program, program, NAME);
        memcpy(r.seat, label, NAME);
        memcpy(r.level, level, NAME);
        memcpy(r.settings, settings, sizeof r.settings);
        snprintf(r.class_name, NAME, "study");
        r.program_hash = hash_file(class_file);
        r.seed = strtoull(seed, NULL, 10);
        r.features = parse_level(level);
        params_default(&r.p);
        parse_settings(&r.p, settings);
        if (db_has(d, &r)) { record_free(&r); skipped++; continue; } /* resuming */
        fly(&r, dir, NULL, 0);
        unreplayable += !r.replays;
        db_begin(d);
        db_save(d, &r);
        db_commit(d);
        record_free(&r);
        if (++done % 500 == 0) fprintf(stderr, "part %d: %d runs\n", part, done);
    }
    fclose(f);
    sqlite3_close(d);
    printf("part %d/%d: %d runs, %d already stored, %d did not replay\n", part, parts, done, skipped, unreplayable);
    return unreplayable != 0;
}

/* build/driftroom sits beside build/java. */
static void find_java_classes(const char *self)
{
    char path[PATH_MAX], joined[PATH_MAX + 8];
    if (!realpath(self, path)) die("run driftroom by its path, for example build/driftroom", NULL);
    *strrchr(path, '/') = 0;
    snprintf(joined, sizeof joined, "%s/java", path);
    if (!realpath(joined, java_classes)) die("missing Java classes; run make", joined);
}

int main(int argc, char **argv)
{
    if (argc < 2) return usage();
    const char *c = argv[1];
    if (!strcmp(c, "replay") && argc == 3) return cmd_replay(argv[2]);
    if (!strcmp(c, "trace") && argc == 3) return cmd_trace(argv[2]);
    if (!strcmp(c, "class") && argc == 4) return cmd_class(argv[2], argv[3]);
    find_java_classes(argv[0]);
    if (!strcmp(c, "run")) return cmd_run(argc - 2, argv + 2);
    if (!strcmp(c, "batch")) return cmd_batch(argc - 2, argv + 2);
    return usage();
}
