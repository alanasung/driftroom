#if defined(__linux__)
#define _GNU_SOURCE
#endif
#include "child.h"

#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/resource.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
#if defined(__APPLE__)
#include <libproc.h>
#endif

extern char **environ;

static size_t resident(pid_t pid)
{
#if defined(__APPLE__)
    struct proc_taskinfo t;
    if (proc_pidinfo(pid, PROC_PIDTASKINFO, 0, &t, sizeof t) == (int)sizeof t) return t.pti_resident_size;
    return 0;
#else
    char path[64];
    unsigned long pages = 0, rss = 0;
    snprintf(path, sizeof path, "/proc/%d/statm", (int)pid);
    FILE *f = fopen(path, "r");
    if (!f) return 0;
    if (fscanf(f, "%lu %lu", &pages, &rss) != 2) rss = 0;
    fclose(f);
    return rss * (size_t)sysconf(_SC_PAGESIZE);
#endif
}

static long now_ms(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec * 1000L + t.tv_nsec / 1000000L;
}

static void limit(int what, rlim_t value)
{
    struct rlimit r = { value, value };
    setrlimit(what, &r);
}

int child_start(child *c, char *const argv[], child_limits limits)
{
    int in[2], out[2], err[2];
    memset(c, 0, sizeof *c);
    c->limits = limits;
    c->in = c->out = c->err = -1;
    if (pipe(in)) return -1;
    if (pipe(out)) { close(in[0]); close(in[1]); return -1; }
    if (pipe(err)) { close(in[0]); close(in[1]); close(out[0]); close(out[1]); return -1; }
    signal(SIGPIPE, SIG_IGN); /* a dead child shows up as a failed write */

    c->pid = fork();
    if (c->pid == 0) {
        setpgid(0, 0); /* its own group, so that child_stop reaches grandchildren */
        dup2(in[0], 0);
        dup2(out[1], 1);
        dup2(err[1], 2);
        for (int fd = 3; fd < 256; fd++) close(fd);
        signal(SIGPIPE, SIG_DFL);
        /* Nothing from the referee's environment (tokens, options) leaks into student code. */
        const char *path = getenv("PATH");
        static char keep[4096];
        snprintf(keep, sizeof keep, "PATH=%s", path ? path : "/usr/bin:/bin");
        char *env[] = { keep, NULL };
        environ = env;
        limit(RLIMIT_CORE, 0);
        if (!limits.may_write) limit(RLIMIT_FSIZE, 0); /* pipes are unaffected */
        if (limits.cpu_s) limit(RLIMIT_CPU, limits.cpu_s);
        if (chdir("/") != 0) _exit(127);
        execvp(argv[0], argv);
        _exit(127);
    }
    close(in[0]); close(out[1]); close(err[1]);
    c->in = in[1]; c->out = out[0]; c->err = err[0];
    if (c->pid < 0) {
        close(c->in); close(c->out); close(c->err);
        return -1;
    }
    setpgid(c->pid, c->pid); /* also here, in case the child has not run yet */
    fcntl(c->in, F_SETFL, O_NONBLOCK);
    fcntl(c->out, F_SETFD, FD_CLOEXEC);
    fcntl(c->err, F_SETFD, FD_CLOEXEC);
    fcntl(c->in, F_SETFD, FD_CLOEXEC);
    return 0;
}

int child_send(child *c, const char *text, size_t n)
{
    /* One line per tick is far below a pipe's capacity, so a full pipe means nobody is reading. */
    ssize_t w = write(c->in, text, n);
    return w == (ssize_t)n ? 0 : -1;
}

static void read_notes(child *c)
{
    char chunk[4096];
    ssize_t n = read(c->err, chunk, sizeof chunk);
    if (n <= 0) {
        if (n < 0 && errno == EINTR) return;
        close(c->err);
        c->err = -1;
        return;
    }
    size_t room = CHILD_NOTES - c->notes_len, take = (size_t)n < room ? (size_t)n : room;
    memcpy(c->notes + c->notes_len, chunk, take);
    c->notes_len += take; /* anything past the cap is read and dropped, so the child never blocks */
}

child_event child_read(child *c, char line[CHILD_LINE], int ms)
{
    long end = now_ms() + ms;
    for (;;) {
        char *nl = memchr(c->buf, '\n', c->have);
        if (nl) {
            size_t n = (size_t)(nl - c->buf);
            memcpy(line, c->buf, n);
            line[n] = 0;
            c->have -= n + 1;
            memmove(c->buf, nl + 1, c->have);
            return GOT_LINE;
        }
        if (c->have == sizeof c->buf) return TOO_LONG;
        long left = end - now_ms();
        if (left <= 0) return TOO_LATE;
        struct pollfd p[2] = { { c->out, POLLIN, 0 }, { c->err, POLLIN, 0 } };
        int n = poll(p, 2, left > 50 ? 50 : (int)left);
        if (n < 0 && errno != EINTR) return GOT_EOF;
        if (n == 0 && c->limits.max_rss && resident(c->pid) > c->limits.max_rss) return TOO_BIG;
        if (n <= 0) continue;
        if (c->err >= 0 && p[1].revents) read_notes(c);
        if (p[0].revents) {
            ssize_t got = read(c->out, c->buf + c->have, sizeof c->buf - c->have);
            if (got < 0 && errno == EINTR) continue;
            if (got <= 0) return GOT_EOF;
            c->have += (size_t)got;
        }
    }
}

int child_stop(child *c)
{
    int status = 0;
    /* A child that is already exiting gets a moment, so its own exit status is kept. */
    long end = now_ms() + 200;
    if (c->in >= 0) close(c->in);
    c->in = -1;
    pid_t done = 0;
    while ((done = waitpid(c->pid, &status, WNOHANG)) == 0 && now_ms() < end) {
        struct timespec nap = { 0, 1000000 };
        nanosleep(&nap, NULL);
    }
    kill(-c->pid, SIGKILL);
    if (done == 0) waitpid(c->pid, &status, 0);
    while (c->err >= 0 && c->notes_len < CHILD_NOTES) {
        struct pollfd p = { c->err, POLLIN, 0 };
        if (poll(&p, 1, 0) <= 0) break;
        read_notes(c);
    }
    if (c->err >= 0) close(c->err);
    close(c->out);
    c->out = c->err = -1;
    return status;
}
