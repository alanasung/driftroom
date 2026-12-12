/* A child process with a deadline on every line, and limits on memory, processor time and output. */
#ifndef DRIFTROOM_CHILD_H
#define DRIFTROOM_CHILD_H

#include <stddef.h>
#include <sys/types.h>

enum { CHILD_LINE = 1024, CHILD_NOTES = 16 * 1024 };

typedef struct {
    size_t max_rss;      /* bytes resident, checked while waiting; 0 = no limit */
    unsigned cpu_s;      /* total processor seconds, enforced by the kernel */
    int may_write;       /* 0 = files cannot grow */
} child_limits;

typedef struct {
    pid_t pid;
    int in, out, err;    /* our ends of its stdin, stdout, stderr; -1 once closed */
    child_limits limits;
    char buf[CHILD_LINE];
    size_t have;
    char notes[CHILD_NOTES + 1]; /* the start of what it printed on stderr */
    size_t notes_len;
} child;

typedef enum { GOT_LINE, GOT_EOF, TOO_LATE, TOO_LONG, TOO_BIG } child_event;

int child_start(child *c, char *const argv[], child_limits limits);
/* 0 on success, -1 if the child is no longer reading. */
int child_send(child *c, const char *text, size_t n);
/* Wait up to ms for one line; the newline is removed. */
child_event child_read(child *c, char line[CHILD_LINE], int ms);
/* Kill the child and everything it started, then return its wait status. A child that is already
 * on its way out gets grace_ms first, so that its own exit status is not lost. */
int child_stop(child *c, int grace_ms);

#endif
