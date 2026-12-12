# driftroom

A simulator for a small robot that flies inside a room in weightlessness, for school students to program in Java.
It was built to answer one question:

**Which shortcuts in a simulator change whether a student's program passes?** A program that passes in an easy
simulator and fails on the robot is the worst outcome for a student, because the simulator told them they were done.

Everything here is simulation. Nothing has run on a robot, on Android, or with real students. The robot's
size, mass and nozzles follow public figures for NASA's Astrobee ([docs/parameters.md](docs/parameters.md)), but this
project is not connected with NASA, Zero Robotics or MIT, and it uses none of their code, games or artwork.

## The answer

**Leaving out turning. Nothing else comes close.** Of 232 runs that passed in a simulator where the robot only slides and never
turns, 152 failed in the full one. Nearly all came from two mistakes that such a simulator cannot show: pushing in the room's directions
instead of the robot's, and mixing up degrees and radians. Those students would see a pass every time.

**The other shortcuts move the boundary, not the lesson.** Leaving out fan limits, thrust lag, delay, noise, air or walls changed
the verdict for 2 to 4 programs out of 54 each. Those programs were near an edge already:

- Too strong: numbers so large that the robot swings wider and wider. An ideal simulator accepts them, because its readings are never late and its
  fans never run out. Lag, delay, fan limits and walls each expose some of them.
- Too gentle: the weakest controller pushes with 0.096 N for each metre of error. The cooling fan pushes steadily with 0.017 N, so the
  robot settles 18 cm off target, outside the 10 cm allowed. Only the air model exposes that.

**Small accurate time steps hardly mattered.** Euler steps of 20 ms gave the same verdict as RK4 at 4 ms in all but 4 of 540 runs. If time is short,
spend it on rotation and not on the integrator.

**The simplest simulator is wrong most of the time it says yes:** 283 of its 365 passes fail at full. It was never wrong the other way.

![Percent of runs that pass, by kind of program and simulator level](results/pass_by_level.svg)

![False passes caused by leaving out one feature](results/false_passes.svg)

<!-- flips:begin -->

| Simplification | Passes there | of which fail at full | Share (95 % interval) | Fails there, passes at full | Programs affected |
|---|---:|---:|---:|---:|---:|
| without small accurate time steps | 82 | 2 | 2 % (0 to 9) | 2 | 2 of 54 |
| without turning | 232 | 152 | 66 % (45 to 85) | 2 | 17 of 54 |
| without walls | 100 | 18 | 18 % (0 to 45) | 0 | 2 of 54 |
| without fan limits | 100 | 18 | 18 % (0 to 45) | 0 | 2 of 54 |
| without thrust lag | 93 | 11 | 12 % (0 to 32) | 0 | 3 of 54 |
| without drag, airflow, cooling fan | 100 | 20 | 20 % (0 to 50) | 2 | 3 of 54 |
| without delayed readings | 100 | 18 | 18 % (2 to 43) | 0 | 4 of 54 |
| without noisy readings | 84 | 5 | 6 % (0 to 19) | 3 | 3 of 54 |
| ideal (none of the eight) | 365 | 283 | 78 % (63 to 91) | 0 | 31 of 54 |

<!-- flips:end -->

How to read the first row: take the full simulator, use one large time step instead of many small accurate ones, and run all
programs from all starts. "Share" is how often a pass there is wrong. Intervals come from resampling whole programs, since ten starts of one
program are not ten independent programs. In 234 of the 17,820 runs, all at levels without fan limits, a broken program ran away until its
command was no longer a valid number; those count as not passing. The programs, starts, levels and measures were fixed in
[study/PLAN.md](study/PLAN.md) before any study run.

### By kind of program

Nine kinds of controller with six settings each, each flown from ten starts.

<!-- kinds:begin -->

| Kind of program | ideal | full | What fails at full was told |
|---|---:|---:|---|
| balanced | 60 of 60 | 32 of 60 | hit wall 18, never settled 10 |
| own speed | 60 of 60 | 30 of 60 | hit wall 18, never settled 11, never faced 1 |
| on-off | 49 of 60 | 20 of 60 | never settled 34, no brakes 4, never faced 2 |
| by the clock | 16 of 60 | 0 of 60 | never arrived 59, drifted off 1 |
| spring only | 0 of 60 | 0 of 60 | no brakes 60 |
| no brakes | 0 of 60 | 0 of 60 | no brakes 38, drifted off 15, never arrived 5, never settled 2 |
| wrong frame | 60 of 60 | 0 of 60 | wrong frame 60 |
| degrees gain | 60 of 60 | 0 of 60 | turn too strong 60 |
| degrees limit | 60 of 60 | 0 of 60 | never faced 60 |

Of 300 failed runs at `full` with a planted mistake, the first cause reported was that mistake in 218 (73 %).

<!-- kinds:end -->

What this shows:

- The two sound designs always pass in the ideal simulator and pass about half the time at `full`. Their design is right, but some of
  their numbers are too strong or too gentle, and only the fuller simulator shows that.
- `by the clock` (push for a worked-out time, then brake for the same time) is what a physics class would suggest. It never passed at `full`.
- Always-fail mistakes (`spring only`, `no brakes`) need no realism at all. The ideal simulator already catches them.
- More realism does not always mean fewer passes. `degrees gain` passes more often once fan limits are added (the figure above), because
  the limits stop the spin from running away. Judging a half-realistic simulator by how strict it is would be a mistake.

**Naming the mistake.** The rules were first written before the study, and then named the planted mistake in 188 of 300 failed runs
([diagnosis_first_rules.csv](results/diagnosis_first_rules.csv), from commit 5616e57). Both gaps were degrees mistakes, so two rules were changed. The table above uses
the new rules on the runs that prompted the change, so its score is flattering. On new settings and new starts
([diagnosis_check.csv](results/diagnosis_check.csv)) they named 50 of 50, and none of the failed runs without a planted mistake was blamed
on one. In the main study a few were: 3 were told they never faced the right way, and 4 that they forgot to brake. The same person wrote the mistakes and the rules, so real student code will do worse.

### Does it depend on the guesses?

Several parameters are assumed. Changing one at a time:

<!-- settings:begin -->

| Changed at full | Passes | Verdicts that changed |
|---|---:|---:|
| (defaults) | 82 of 540 | |
| lag 0.075 s (half) | 89 | 7 |
| lag 0.3 s (double) | 77 | 5 |
| delay 0.4 s (double) | 73 | 9 |
| half the sensor error | 82 | 0 |
| double the sensor error | 60 | 22 |
| sensor error wanders over 30 s, not 10 s | 79 | 5 |
| no cooling-fan push | 100 | 22 |
| double the cooling-fan push | 73 | 17 |
| half as much thrust again | 87 | 5 |
| bump limit 0.2 m/s (double) | 102 | 20 |

<!-- settings:end -->

Out of 540 verdicts, no change here moves more than 22. The two that matter most are the size of the sensor error and the cooling-fan push. The first
has a source and the second is a guess below a published upper bound. Both shift the same borderline programs. No setting turned a `wrong frame` or degrees
program into a pass, so the main answer does not depend on these guesses.

## The task

The robot starts somewhere near one end of the room. It must fly to two points. At each it has to hold still, within 10 cm,
with its nose within 10 degrees of a given direction, for 5 seconds. The first point faces a side wall and the second faces the floor, so the robot
has to turn, and its own "forwards" stops matching the room's. Hitting a wall at more than 0.1 m/s ends the run.

```java
public class HoldBothPoints extends FlyerProgram {
    @Override
    public void loop(Flyer me) {                       // called 5 times a second
        Vec3 wanted = me.toGoal().times(0.3).minus(me.velocity().times(2.4));
        me.push(me.toRobotFrame(wanted));              // the fans are bolted to the robot
        me.turn(me.aimError().times(0.04).minus(me.spin().times(0.12)));
    }
}
```

## What a student sees

Every message says what happened, shows the line, and suggests one thing to try. These are real outputs, collected in
[results/messages.txt](results/messages.txt) by `make demo`.

<!-- messages:begin -->

```
$ driftroom run WaitsForever.java
NOT FLOWN: there is a problem in the program.

  Line 5 of WaitsForever.java:
    while (me.toGoal().length() > 0.1) {
  What happened: loop() started but never finished. It was still running this line
                 when we stopped it.
  Try this:      The robot cannot move while loop() is running, so waiting inside it
                 waits forever. Use if instead of while: loop() is called again 5
                 times a second.

$ driftroom run Misspelled.java
NOT FLOWN: there is a problem in the program.

  Line 5 of Misspelled.java:
    Vec3 v = me.velosity();
  What happened: Java does not know what "velosity" is.
  Try this:      Did you mean "velocity"? Capital letters matter.

$ driftroom run ZeroDirection.java
NOT FLOWN: there is a problem in the program.

  Line 7 of ZeroDirection.java:
    me.push(moved.direction().times(0.2));
  What happened: The x part of your push is not a number (Java calls it NaN), so the
                 robot cannot use it.
  Try this:      This usually comes from dividing by zero, or the square root of a
                 negative number. Check the value before you use it.

$ driftroom run WrongFrame.java
NOT YET: held 0 of 2 points in 15.4 seconds.

  What happened: Your push was aimed using the room's directions, but the fans turn
                 with the robot. Once the robot had turned, it pushed the wrong way.
  Try this:      Wrap your push like this: me.push(me.toRobotFrame(yourPush));

  What happened: The robot hit a wall at 0.38 metres per second. Anything over 0.10
                 ends the run.
  Try this:      Fly more slowly, or start braking sooner. If the robot was swinging
                 back and forth, use smaller numbers: the readings are slightly old,
                 so strong corrections overshoot.
```

<!-- messages:end -->

A crash, an endless loop or a NaN is certain, so those messages are definite. (For an endless loop, the line shown is whichever one
was running when it was stopped, so it can differ between runs.) Flight mistakes are inferred from the
commands. For example, `wrong_frame` is found by fitting the push commands twice, once
against the distance and speed in the room's directions and once in the robot's, and seeing which fits.

## What a teacher sees

Runs go into an SQLite file under a seat number chosen by the teacher. There is nowhere to put a name.
Mistakes are counted by seat, so one student retrying thirty times counts once.

<!-- class:begin -->

```
(An invented class: these runs were scripted for the demonstration.)
Class demo

  seats  runs  seats_passed
  12     37    8

Most common mistakes (by seat)
  title                                   seats  of_class  runs  later_passed  runs_to_pass
  Forgot to brake                         5      42.0%     6     3             1.3
  Mixed up room and robot directions      4      33.0%     6     3             1.0
  Did not compile                         4      33.0%     5     3             2.0
  Loop never finished                     2      17.0%     3     1             3.0
  Never reached the point                 1      8.0%      3     0             -
  Turn command far too strong (degrees?)  1      8.0%      2     1             2.0
  Sent a number that is not a number      1      8.0%      1     0             -
  Crashed                                 1      8.0%      1     1             2.0
  Used something not allowed              1      8.0%      1     0             -

Visit first (same problem three runs in a row)
  seat  title
  03    Mixed up room and robot directions
  11    Never reached the point
```

<!-- class:end -->

The views behind it (`common_mistakes`, `recovery`, `stuck`) are in [host/schema.sql](host/schema.sql) and work from any SQLite tool.

## How it works

```
 student's process (Java)                  referee's process (C)
 ------------------------                  ---------------------
 gate: which classes may it use?           compile, start, limit, kill
 loop(me) -> push, turn      <- readings - sensors: delay, noise
 watchdog: which line is it stuck on?      nozzles -> lag -> rigid body, air, walls (RK4, 4 ms)
                             - commands -> judge, diagnose, log, SQLite
```

- **Physics** (`core/`). Quaternion attitude with Euler's equations. The wanted push and turn are shared among twelve one-way nozzles by solving
  a small convex problem (minimum sum of squares, no negative thrust). Two fans feed six nozzles each, and when one runs out the whole
  command is scaled down. Then come a first-order lag, quadratic drag against moving cabin air, and spring-and-damper contact at the cube's corners.
- **Separate process** (`host/child.c`, `runner/`). The referee does not rely on the Java side behaving. It has its own
  deadline for every line, a processor-time limit set in the kernel, a memory check, no file growth, an empty environment, and it checks every number again.
- **Replay** (`host/record.c`). A log holds the parameters, the seed and every command as raw bits, with a hash of the state after each step.
  Replaying needs no student code, so it works even for programs that use random numbers or crash. The core uses only `+ - * /` and
  `sqrt`, which IEEE 754 rounds exactly, and forbids fused multiply-adds. `sin` and `exp` would differ between C libraries.
  Every study run was re-simulated from its own commands and had to match. The whole study was also run twice and all 17,820 final
  states agreed; [results/study_digest.txt](results/study_digest.txt) is their combined hash.
- **Programs that differ each time.** `--twice` feeds the same readings to a second process and compares the commands.

A log recorded on arm64 replays bit for bit in an x86-64 build (run under Rosetta on the same Mac). Built with fused multiply-adds
allowed, the same log fails on its first step. `make replay-committed` repeats the check on your machine with [results/example.drlog](results/example.drlog).
In CI the tests pass and the same log replays on Linux (x86-64, gcc) and macOS (arm64, clang).

## Checking the physics

Compared with exact solutions by `make validate`. The order is measured by halving the step; RK4 should give 4 and Euler 1.

<!-- validation:begin -->

| Case | Method | Finest step | Error | Measured order |
|---|---|---:|---:|---:|
| symmetric top precession | euler | 0.005 s | 7.6e-04 | 0.953 |
| symmetric top precession | rk4 | 0.005 s | 3.0e-12 | 3.999 |
| asymmetric top (Jacobi elliptic) | euler | 0.02 s | 1.1e-03 | 1.002 |
| asymmetric top (Jacobi elliptic) | rk4 | 0.02 s | 1.0e-13 | 3.986 |
| approach to terminal velocity | euler | 0.25 s | 1.6e-01 | 1.002 |
| approach to terminal velocity | rk4 | 0.25 s | 5.2e-11 | 3.984 |
| thrust lag | euler | 0.00375 s | 4.3e-06 | 0.987 |
| thrust lag | rk4 | 0.00375 s | 1.1e-12 | 4.030 |
| angular momentum drift over 150 s (relative) | rk4 | 0.004 s | 5.4e-14 |  |
| rotational energy drift over 150 s (relative) | rk4 | 0.004 s | 1.1e-14 |  |
| linear momentum drift over 150 s (relative) | rk4 | 0.004 s | 0.0e+00 |  |
| angular momentum drift over 150 s (relative) | euler | 0.02 s | 1.3e-03 |  |
| rotational energy drift over 150 s (relative) | euler | 0.02 s | 2.3e-03 |  |
| linear momentum drift over 150 s (relative) | euler | 0.02 s | 0.0e+00 |  |
| wall rebound ratio (damping 0; exact 1.0000) | rk4 | 0.004 s | 7.6e-06 |  |
| wall rebound ratio (damping 0.2155; exact 0.5502) | rk4 | 0.004 s | 2.5e-03 |  |

<!-- validation:end -->

The largest push and turn, against published figures:

<!-- limits:begin -->

| Largest | Model | Model, mass centred | Published |
|---|---:|---:|---:|
| force x (N) | 0.7979 | 0.8490 | 0.849 |
| force y (N) | 0.4181 | 0.4245 | 0.406 |
| force z (N) | 0.7619 | 0.8490 | not given |
| torque x (N m) | 0.0759 | 0.0759 | 0.126 |
| torque y (N m) | 0.0385 | 0.0385 | 0.126 |
| torque z (N m) | 0.0759 | 0.0759 | 0.126 |

<!-- limits:end -->

Forwards matches because it was used to set the fan model. Sideways was not used, so it is a real
check. **Torque is too low**: the model gives 0.04 to 0.08 N m where the source says 0.126 N m, without naming an axis.
A real fan delivers more in total when more nozzles are open, and this model does not include that.

## Running it

Needs a C compiler, JDK 21, `make`, SQLite with its headers, and the `sqlite3` tool. Built and run on macOS (arm64) and, in CI, on Linux (x86-64).

```sh
make test        # everything, about two minutes
build/driftroom run examples/HoldBothPoints.java --class 8B --seat 07 --db class.db --log flight.drlog
build/driftroom replay flight.drlog
build/driftroom class class.db 8B
build/driftroom run MyProgram.java --level full-noise     # one feature off
make study       # the whole study, about half an hour
tests/mutants.sh # break the code 17 ways and check that a test notices each
```

## Where it falls short

- **"Full" is not the robot.** It is the most detailed level here. A false pass means "would fail in a better simulator".
  How far that carries to hardware is untested.
- The programs were written by one person to look like common mistakes. They are not a sample of what students write, so the percentages
  describe this set of programs and nothing wider. The order of the simplifications matters more than the numbers.
- The separate process contains accidents. It is **not a security sandbox**: the gate reads each class file's list of references, and there is no
  operating-system isolation of files or the network behind it. Do not run programs from strangers on it.
- The memory limit is the Java heap limit plus a check every 50 ms while waiting, so a short spike can get past it.
- Not modelled: losing track of position entirely, air pushing back off nearby walls, uneven nozzles, a robot carrying a payload, the flight
  software's own controller, speed limits or keep-out zones, or people.
- The student classes compile for Java 8, with Android in mind, but no Android build exists. The C core would need to be called through the NDK.
- The messages have not been read by a 13-year-old.
