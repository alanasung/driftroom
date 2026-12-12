#ifndef DRIFTROOM_MESSAGES_H
#define DRIFTROOM_MESSAGES_H

#include <stddef.h>

typedef struct {
    const char *code;  /* stored in the database */
    const char *kind;  /* "code" or "flying" */
    const char *title; /* for the teacher's table */
    const char *what;  /* for the student; may use one %.*f-style number, see message_what */
    const char *hint;
} message;

extern const message MESSAGES[];
extern const size_t N_MESSAGES;
const message *message_find(const char *code);
/* Specialise a message using the detail string, such as "ArithmeticException: / by zero". */
void message_text(const char *code, const char *detail, double value, char *what, size_t nw,
                  char *hint, size_t nh);

#endif
