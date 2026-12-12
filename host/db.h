#ifndef DRIFTROOM_DB_H
#define DRIFTROOM_DB_H

#include "record.h"

#include <sqlite3.h>

sqlite3 *db_open(const char *path); /* exits with a message if it cannot */
void db_save(sqlite3 *db, const record *r);
/* Has this exact run been stored already? */
int db_has(sqlite3 *db, const record *r);
void db_begin(sqlite3 *db);
void db_commit(sqlite3 *db);
/* Print a query as an aligned table. */
void db_table(sqlite3 *db, const char *sql, const char *class_name);

#endif
