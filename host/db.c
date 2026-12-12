#include "db.h"
#include "messages.h"

#include <stdlib.h>
#include <string.h>

static const char SCHEMA[] =
#include "../build/schema.inc"
;

static void must(sqlite3 *db, int rc)
{
    if (rc == SQLITE_OK || rc == SQLITE_DONE || rc == SQLITE_ROW) return;
    fprintf(stderr, "driftroom: database: %s\n", sqlite3_errmsg(db));
    exit(2);
}

static void run_sql(sqlite3 *db, const char *sql) { must(db, sqlite3_exec(db, sql, NULL, NULL, NULL)); }

void db_begin(sqlite3 *db) { run_sql(db, "BEGIN IMMEDIATE"); }
void db_commit(sqlite3 *db) { run_sql(db, "COMMIT"); }

sqlite3 *db_open(const char *path)
{
    sqlite3 *db;
    int rc = sqlite3_open(path, &db);
    if (!db) { fprintf(stderr, "driftroom: out of memory\n"); exit(2); }
    must(db, rc);
    sqlite3_busy_timeout(db, 20000); /* several referees may share one class file */
    run_sql(db, "PRAGMA synchronous = NORMAL; PRAGMA foreign_keys = ON;");
    /* Switching a new file to WAL ignores the busy timeout, so two referees that start together
     * can collide here. Try again instead of giving up. */
    for (int i = 0; (rc = sqlite3_exec(db, "PRAGMA journal_mode = WAL", NULL, NULL, NULL)) == SQLITE_BUSY && i < 500; i++)
        sqlite3_sleep(20);
    must(db, rc);
    db_begin(db);
    run_sql(db, SCHEMA);
    sqlite3_stmt *s;
    must(db, sqlite3_prepare_v2(db, "INSERT OR REPLACE INTO mistake VALUES (?, ?, ?, ?)", -1, &s, NULL));
    for (size_t i = 0; i < N_MESSAGES; i++) {
        const message *m = &MESSAGES[i];
        const char *v[4] = { m->code, m->kind, m->title, m->hint };
        for (int k = 0; k < 4; k++) sqlite3_bind_text(s, k + 1, v[k], -1, SQLITE_STATIC);
        must(db, sqlite3_step(s));
        sqlite3_reset(s);
    }
    sqlite3_finalize(s);
    db_commit(db);
    return db;
}

static void text(sqlite3_stmt *s, int at, const char *v) { sqlite3_bind_text(s, at, v, -1, SQLITE_TRANSIENT); }

static void hex(sqlite3_stmt *s, int at, uint64_t v)
{
    char b[17];
    snprintf(b, sizeof b, "%016llx", (unsigned long long)v);
    text(s, at, b);
}

void db_save(sqlite3 *db, const record *r)
{
    sqlite3_stmt *s;
    const char *reason = "";
    for (int i = r->n_noted - 1; i >= 0; i--) if (!r->noted[i].is_note) reason = r->noted[i].code;
    must(db, sqlite3_prepare_v2(db,
        "INSERT INTO run (class, seat, program, program_hash, level, settings, seed, verdict, reason,"
        " points_held, seconds, hardest_bump, state_hash, replays)"
        " VALUES (?,?,?,?,?,?,?,?,?,?,?,?,?,?)", -1, &s, NULL));
    text(s, 1, r->class_name); text(s, 2, r->seat); text(s, 3, r->program); hex(s, 4, r->program_hash);
    text(s, 5, r->level); text(s, 6, r->settings); sqlite3_bind_int64(s, 7, (sqlite3_int64)r->seed);
    text(s, 8, r->verdict); text(s, 9, reason); sqlite3_bind_int(s, 10, r->points_held);
    sqlite3_bind_double(s, 11, r->seconds); sqlite3_bind_double(s, 12, r->hardest_bump);
    hex(s, 13, r->state_hash); sqlite3_bind_int(s, 14, r->replays);
    must(db, sqlite3_step(s));
    sqlite3_finalize(s);
    sqlite3_int64 id = sqlite3_last_insert_rowid(db);

    must(db, sqlite3_prepare_v2(db, "INSERT INTO finding VALUES (?,?,?,?,?,?)", -1, &s, NULL));
    int rank = 0;
    for (int pass = 0; pass < 2; pass++) { /* notes after causes */
        for (int i = 0; i < r->n_noted; i++) {
            const noted *n = &r->noted[i];
            if (n->is_note != pass) continue;
            sqlite3_bind_int64(s, 1, id);
            /* A note never takes rank 1, which means "the cause". */
            rank = pass && rank == 0 ? 2 : rank + 1;
            sqlite3_bind_int(s, 2, rank);
            text(s, 3, n->code);
            if (n->line) sqlite3_bind_int(s, 4, n->line); else sqlite3_bind_null(s, 4);
            text(s, 5, n->detail);
            sqlite3_bind_double(s, 6, n->value);
            must(db, sqlite3_step(s));
            sqlite3_reset(s);
        }
    }
    sqlite3_finalize(s);
}

int db_has(sqlite3 *db, const record *r)
{
    sqlite3_stmt *s;
    must(db, sqlite3_prepare_v2(db,
        "SELECT 1 FROM run WHERE class = ? AND seat = ? AND level = ? AND settings = ? AND seed = ?"
        " AND program_hash = ?", -1, &s, NULL));
    text(s, 1, r->class_name); text(s, 2, r->seat); text(s, 3, r->level); text(s, 4, r->settings);
    sqlite3_bind_int64(s, 5, (sqlite3_int64)r->seed); hex(s, 6, r->program_hash);
    int rc = sqlite3_step(s);
    must(db, rc);
    sqlite3_finalize(s);
    return rc == SQLITE_ROW;
}

void db_table(sqlite3 *db, const char *sql, const char *class_name)
{
    enum { COLS = 8, ROWS = 64, CELL = 48 };
    static char cell[ROWS + 1][COLS][CELL];
    int width[COLS] = { 0 }, rows = 1;
    sqlite3_stmt *s;
    must(db, sqlite3_prepare_v2(db, sql, -1, &s, NULL));
    if (sqlite3_bind_parameter_count(s)) text(s, 1, class_name);
    int cols = sqlite3_column_count(s);
    if (cols > COLS) cols = COLS;
    for (int c = 0; c < cols; c++) snprintf(cell[0][c], CELL, "%s", sqlite3_column_name(s, c));
    int rc;
    while (rows <= ROWS && (rc = sqlite3_step(s)) == SQLITE_ROW) {
        for (int c = 0; c < cols; c++) {
            const char *v = (const char *)sqlite3_column_text(s, c);
            snprintf(cell[rows][c], CELL, "%s", v ? v : "-");
        }
        rows++;
    }
    if (rows <= ROWS) must(db, rc);
    sqlite3_finalize(s);
    for (int r = 0; r < rows; r++)
        for (int c = 0; c < cols; c++)
            if ((int)strlen(cell[r][c]) > width[c]) width[c] = (int)strlen(cell[r][c]);
    if (rows == 1) { printf("  (none)\n"); return; }
    for (int r = 0; r < rows; r++) {
        for (int c = 0; c < cols; c++) printf("  %-*s", width[c], cell[r][c]);
        printf("\n");
    }
}
