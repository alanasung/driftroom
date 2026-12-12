/* The supervisor against children that do not cooperate. The test binary plays the child too:
 * run as "test_child bad MODE". */
#include "../host/child.h"
#include "check.h"

#include <errno.h>
#include <signal.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

static int bad_child(const char *mode)
{
    if (!strcmp(mode, "hang")) for (;;) pause();
    if (!strcmp(mode, "spin")) for (volatile int i = 0;; i++) { }
    if (!strcmp(mode, "quiet")) return 7;
    if (!strcmp(mode, "longline")) for (;;) if (write(1, "xxxxxxxxxxxxxxxx", 16) < 0) return 0;
    if (!strcmp(mode, "hog")) for (;;) {
        volatile char *p = malloc(4 << 20); /* volatile, or the compiler drops the writes */
        for (int i = 0; p && i < 4 << 20; i += 512) p[i] = (char)i;
        usleep(2000);
    }
    if (!strcmp(mode, "chatter")) {
        for (int i = 0; i < 20000; i++) fputs("blah blah blah blah blah blah blah\n", stderr);
        puts("done");
        return 0;
    }
    if (!strcmp(mode, "orphan")) {
        pid_t p = fork();
        if (p == 0) for (;;) pause();
        printf("%d\n", (int)p);
        fflush(stdout);
        for (;;) pause();
    }
    if (!strcmp(mode, "file")) {
        signal(SIGXFSZ, SIG_IGN);
        char path[] = "/tmp/driftroom-test-XXXXXX";
        int fd = mkstemp(path);
        ssize_t n = fd < 0 ? -1 : write(fd, "secret", 6);
        puts(n < 0 && errno == EFBIG ? "refused" : "wrote");
        unlink(path);
        return 0;
    }
    if (!strcmp(mode, "env")) { puts(getenv("DRIFTROOM_SECRET") ? "leaked" : "clean"); return 0; }
    return 1;
}

static double seconds(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (double)t.tv_sec + 1e-9 * (double)t.tv_nsec;
}

static const char *self;
static void start(child *c, const char *mode, child_limits limits)
{
    char *argv[] = { (char *)self, "bad", (char *)mode, NULL };
    if (child_start(c, argv, limits)) { perror("child_start"); exit(2); }
}

int main(int argc, char **argv)
{
    if (argc == 3) return bad_child(argv[2]);
    static char full[4096];
    if (!realpath(argv[0], full)) return 2; /* children run in / */
    self = full;
    child c;
    child_limits none = { 0 };
    char line[CHILD_LINE];
    double t;

    start(&c, "hang", none);
    t = seconds();
    CHECK(child_read(&c, line, 300) == TOO_LATE, "a silent child runs out of time");
    CHECK(seconds() - t < 2, "promptly");
    int status = child_stop(&c, 200);
    CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGKILL, "and is killed");
    CHECK(kill(c.pid, 0) == -1 && errno == ESRCH, "and is gone");

    start(&c, "quiet", none);
    CHECK(child_read(&c, line, 5000) == GOT_EOF, "an early exit is noticed");
    status = child_stop(&c, 200);
    CHECK(WIFEXITED(status) && WEXITSTATUS(status) == 7, "with its own status");

    start(&c, "longline", none);
    CHECK(child_read(&c, line, 5000) == TOO_LONG, "an endless line does not fill our memory");
    child_stop(&c, 200);

    start(&c, "hog", (child_limits){ .max_rss = 100u << 20 });
    CHECK(child_read(&c, line, 20000) == TOO_BIG, "memory outside the Java heap is limited too");
    child_stop(&c, 200);

    start(&c, "spin", (child_limits){ .cpu_s = 1 });
    CHECK(child_read(&c, line, 20000) == GOT_EOF, "the kernel stops a child over its processor time");
    status = child_stop(&c, 200);
    CHECK(WIFSIGNALED(status) && (WTERMSIG(status) == SIGXCPU || WTERMSIG(status) == SIGKILL), "status %d", status);

    start(&c, "chatter", none);
    CHECK(child_read(&c, line, 10000) == GOT_LINE && !strcmp(line, "done"), "700 KB on stderr does not block it");
    CHECK(c.notes_len == CHILD_NOTES, "and only the first part is kept");
    child_stop(&c, 200);

    start(&c, "orphan", none);
    CHECK(child_read(&c, line, 5000) == GOT_LINE, "grandchild started");
    pid_t grandchild = (pid_t)atoi(line);
    CHECK(grandchild > 1 && kill(grandchild, 0) == 0, "and alive");
    child_stop(&c, 200);
    int gone = 0;
    for (int i = 0; i < 200 && !gone; i++) { gone = kill(grandchild, 0) == -1 && errno == ESRCH; usleep(10000); }
    CHECK(gone, "killing the child kills what it started");

    start(&c, "file", none);
    CHECK(child_read(&c, line, 5000) == GOT_LINE && !strcmp(line, "refused"), "cannot write a file: %s", line);
    child_stop(&c, 200);

    setenv("DRIFTROOM_SECRET", "1", 1);
    start(&c, "env", none);
    CHECK(child_read(&c, line, 5000) == GOT_LINE && !strcmp(line, "clean"), "environment is not passed on: %s", line);
    child_stop(&c, 200);

    FINISH("child");
}
