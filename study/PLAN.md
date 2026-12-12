# Study plan

Written and committed before any study run.

**Question.** Which simplifications in a simulator change whether a student's program passes?

**Programs.** `grid.csv`: nine kinds of controller with six settings each. Two kinds are sound designs
(`balanced`, `own speed`), two are crude but reasonable (`on-off`, `by the clock`), five contain a
mistake. The linear controllers span natural frequencies from 0.1 to 1.2 rad/s at a damping ratio
of 0.7, so they run from slow to faster than the loop can support. No study program was run before this was committed. The two `degrees` kinds borrow
their position gains from `examples/HoldBothPoints.java`, which had been flown at `full` from seeds 1 to 8.

**Starts.** Seeds 101 to 110, none used before. A seed fixes the start position, the airflow and the sensor errors. The
same ten are used at every level, so verdicts are compared in pairs.

**Levels.** Eight features can each be on or off.
- *Ladder*: features added one at a time, from `ideal` to `full`.
- *Full minus one*: what a simulator with only that simplification gets wrong. This is the main result.
- *Ideal plus one*: what adding only that feature to the simplest simulator puts right.

**Measures.** A pair is one program from one start.
- *False pass*: passes at the simpler level, fails at `full`. This is a program that works in class and
  not on the robot, as far as `full` stands in for the robot.
- *False fail*: the reverse.
- Rates are given with 95 % intervals from resampling whole programs, because ten starts of one
  program are not ten independent programs.

**Robustness.** Assumed parameters (docs/parameters.md) are changed one at a time at `full`, and the
verdicts are compared with the defaults.

**Diagnosis.** On failed `full` runs, the first cause reported is compared with the mistake that was
planted. The rules were written before the study and are not adjusted afterwards.

---

## Added after the study

**Diagnosis rules.** As first written they named the planted mistake in 188 of 300 failed runs
(`results/diagnosis_first_rules.csv`, commit 5616e57). Both misses were degrees mistakes. Two rules
were changed: `turn_too_strong` now also counts a turn command above twice the fans' limit for half
the flight, and `never_faced` is new. Scoring them on the runs that prompted the change would prove
nothing, so `check_grid.csv` has two new settings of each kind, flown from starts 201 to 205. That grid was
committed before it was run.

**Runaways.** Without fan limits some unstable programs run away until they ask for more than a million
newtons, which the referee refuses. These 234 runs count as not passing. The plan had not foreseen them.
