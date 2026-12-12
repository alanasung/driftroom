#include "messages.h"

#include <stdio.h>
#include <string.h>

/* Written for a 13-year-old: what happened first, then one thing to try. No error names, no
 * blame, and no claim to be sure where the program is only guessing from the flight. */
const message MESSAGES[] = {
    /* the program itself */
    { "compile", "code", "Did not compile", "Java could not understand this line.", "Compare it with the example programs." },
    { "exception", "code", "Crashed", "Your program crashed on this line.", "Print the values used on this line just before it, with System.out.println." },
    { "bad_number", "code", "Sent a number that is not a number",
      "Your program asked for a push or turn that is not a real number.",
      "This usually comes from dividing by zero, or the square root of a negative number. Check the value before you use it." },
    { "never_finished", "code", "Loop never finished",
      "loop() started but never finished. It was still running this line when we stopped it.",
      "The robot cannot move while loop() is running, so waiting inside it waits forever. Use if instead of while: loop() is called again 5 times a second." },
    { "too_slow", "code", "Used too much computer time", "Your program used more than its share of computer time.", "Do less work in each call of loop()." },
    { "out_of_memory", "code", "Ran out of memory", "Your program filled up all the memory it is allowed.",
      "Look for a list or a text that grows every time loop() runs and never gets shorter." },
    { "calls_itself_forever", "code", "Method calls itself forever", "A method kept calling itself until there was no room left.",
      "Make sure the method has an if that stops it calling itself." },
    { "not_allowed", "code", "Used something not allowed", "Your program uses something that is switched off here.",
      "Programs here can use the robot, maths, text and lists." },
    { "not_a_program", "code", "Not a FlyerProgram", "This file does not contain a flyer program.",
      "The first line of the class should look like: public class MyName extends FlyerProgram" },
    { "bad_constructor", "code", "Cannot be started", "The robot could not start your program, because its constructor needs values.",
      "Delete the constructor, or give it empty brackets and make the class public." },
    { "stopped_early", "code", "Stopped unexpectedly", "Your program stopped without saying why.", "Show this to your teacher." },
    { "broke_protocol", "code", "Sent an unreadable command", "Your program sent something the robot could not read.", "Show this to your teacher." },
    { "not_repeatable", "code", "Does something different each time",
      "We ran your program twice with exactly the same readings, and it gave different commands.",
      "Something in it is random. To keep random numbers but get the same ones every time, write new Random(42)." },
    { "uses_random", "note", "Uses random numbers", "Your program uses random numbers, so it may fly differently each time.",
      "To get the same ones every time, write new Random(42)." },
    /* the flight */
    { "wrong_frame", "flying", "Mixed up room and robot directions",
      "Your push was aimed using the room's directions, but the fans turn with the robot. Once the robot had turned, it pushed the wrong way.",
      "Wrap your push like this: me.push(me.toRobotFrame(yourPush));" },
    { "turn_too_strong", "flying", "Turn command far too strong (degrees?)",
      "Your turn command was far stronger than the fans can manage for %.0f%% of the flight. Turning and pushing share the same fans, so there was little left to push with.",
      "aimError() and spin() are in radians, not degrees. A full circle is about 6.28 radians. If you changed them to degrees, change them back, or use a much smaller number to multiply by." },
    { "never_faced", "flying", "Never turned to face the right way (degrees?)",
      "The robot reached the point, but its nose was never closer than %.0f degrees to the way it should face.",
      "Use me.turn(...) with aimError(). If you compare aimError() with a number, remember it is in radians: 10 degrees is about 0.17." },
    { "spin_not_stopped", "flying", "Spin not braked (degrees?)",
      "The robot started turning and kept swinging past the way it should face. It got up to %.1f radians per second.",
      "Push back against spin() as well as turning towards aimError(). If you compare spin() with a number, remember it is in radians: 5 would be nearly a full turn every second." },
    { "no_brakes", "flying", "Forgot to brake",
      "You were still moving at %.2f metres per second at your closest to the point, so you flew past it.",
      "There is no friction here, so the robot keeps moving after the push stops. Push backwards before you arrive: take away velocity() times a number from your push." },
    { "hit_wall", "flying", "Hit a wall hard", "The robot hit a wall at %.2f metres per second. Anything over 0.10 ends the run.",
      "Fly more slowly, or start braking sooner. If the robot was swinging back and forth, use smaller numbers: the readings are slightly old, so strong corrections overshoot." },
    { "blew_up", "flying", "Numbers grew without limit", "The robot's speed grew until the simulator could not continue.", "Use much smaller numbers in push and turn." },
    { "barely_pushed", "flying", "Hardly pushed at all",
      "Your program hardly pushed. Only the moving air carried the robot.",
      "Call me.push(...) every time loop() runs: the push lasts until the next call, not forever. Forwards, the fans can give up to about 0.8 newtons." },
    { "full_power", "flying", "Fans at full power most of the time",
      "Your program asked for more than the fans can give for %.0f%% of the flight, so the robot could not follow it.",
      "Use smaller numbers. Forwards, the fans can push with about 0.8 newtons." },
    { "drifted_off", "flying", "Arrived, then drifted away",
      "The robot reached the point, then your program stopped pushing and it drifted away. It ended %.2f metres off.",
      "Moving air and small leftover speeds carry the robot. Keep correcting until the point is done." },
    { "never_arrived", "flying", "Never reached the point", "The robot never got to the first point. The closest was %.2f metres away.",
      "Check that push points towards the goal, and that it is strong enough to arrive in time." },
    { "never_settled", "flying", "Did not hold still long enough",
      "The robot got within %.2f metres of the point, but did not hold still and face the right way for 5 seconds.",
      "If it wobbles, push more gently or brake more. The readings are slightly old and slightly wrong, so strong corrections overshoot." },
};
const size_t N_MESSAGES = sizeof MESSAGES / sizeof *MESSAGES;

const message *message_find(const char *code)
{
    for (size_t i = 0; i < N_MESSAGES; i++)
        if (strcmp(MESSAGES[i].code, code) == 0) return &MESSAGES[i];
    return NULL;
}

static void crash_text(const char *detail, char *what, size_t nw, char *hint, size_t nh)
{
    const char *colon = strstr(detail, ": ");
    const char *rest = colon ? colon + 2 : "";
    if (strncmp(detail, "NullPointer", 11) == 0) {
        /* The JVM's own wording: Cannot invoke "X" because "name" is null */
        const char *q = strstr(rest, "because \"");
        const char *name = q ? q + 9 : NULL, *end = name ? strchr(name, '"') : NULL;
        if (end) {
            if (strncmp(name, "this.", 5) == 0) name += 5;
            snprintf(what, nw, "\"%.*s\" is empty (null) on this line, so there is nothing to use.", (int)(end - name), name);
            snprintf(hint, nh, "Give %.*s a value before this line runs.", (int)(end - name), name);
        } else {
            snprintf(what, nw, "Something on this line is empty (null), so there is nothing to use.");
        }
    } else if (strncmp(detail, "ArrayIndexOutOfBounds", 21) == 0 || strncmp(detail, "IndexOutOfBounds", 16) == 0) {
        int index, length;
        if (sscanf(rest, "Index %d out of bounds for length %d", &index, &length) == 2 && length > 0) {
            snprintf(what, nw, "You asked for item %d, but there are only %d. Counting starts at 0, so the last one is item %d.", index, length, length - 1);
            snprintf(hint, nh, "In a loop, use i < length, not i <= length.");
        } else if (sscanf(rest, "Index %d out of bounds for length %d", &index, &length) == 2) {
            snprintf(what, nw, "You asked for item %d of a list that is still empty.", index);
            snprintf(hint, nh, "Check that the list has something in it first.");
        }
    } else if (strstr(detail, "/ by zero")) {
        snprintf(what, nw, "This line divides a whole number by zero.");
        snprintf(hint, nh, "Check that the number underneath is not 0 before you divide.");
    } else {
        snprintf(what, nw, "Your program crashed on this line. Java says: %s", detail);
    }
}

void message_text(const char *code, const char *detail, double value, char *what, size_t nw,
                  char *hint, size_t nh)
{
    const message *m = message_find(code);
    if (!m) m = message_find("stopped_early");
    snprintf(hint, nh, "%s", m->hint);
    if (strchr(m->what, '%')) {
        double shown = strstr(m->what, "%%") ? 100 * value : value;
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wformat-nonliteral"
        snprintf(what, nw, m->what, shown); /* formats come only from the table above */
#pragma GCC diagnostic pop
    } else {
        snprintf(what, nw, "%s", m->what);
    }
    if (strcmp(code, "exception") == 0) crash_text(detail, what, nw, hint, nh);
    if (strcmp(code, "bad_number") == 0) {
        char part[8] = "", axis = 0, number[32] = "";
        if (sscanf(detail, "%7s %c %31s", part, &axis, number) == 3) {
            if (strcmp(number, "NaN") == 0)
                snprintf(what, nw, "The %c part of your %s is not a number (Java calls it NaN), so the robot cannot use it.", axis, part);
            else
                snprintf(what, nw, "The %c part of your %s is %s, which is far too big to be a real command.", axis, part, number);
        }
    }
    if (strcmp(code, "not_allowed") == 0) {
        snprintf(what, nw, "Your program uses %s, which is switched off here.", detail);
        if (strstr(detail, "Thread") || strstr(detail, "wait"))
            snprintf(hint, nh, "You do not need to wait: loop() is already called 5 times a second. To do something later, check me.time().");
        else if (strstr(detail, "Time") || strstr(detail, "nano") || strstr(detail, "java.time"))
            snprintf(hint, nh, "Use me.time() instead. It gives the seconds since the start.");
        else if (strstr(detail, "exit"))
            snprintf(hint, nh, "To stop pushing, just return from loop().");
    }
}
