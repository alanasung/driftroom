#!/bin/bash
# Break the code on purpose, one change at a time, and confirm that a test notices.
# Works on a copy in build/mutants; the source tree is not touched.
set -u
cd "$(dirname "$0")/.."
root=$PWD
copy=$root/build/mutants
failed=0 count=0
only=${1:-} # an optional word limits the run to mutants whose name contains it
mutant() { # name, file, sed expression, command that must fail
    case "$1" in *"$only"*) ;; *) return ;; esac
    rm -rf "$copy"; mkdir -p "$copy"
    cp -R core host sdk runner tests examples Makefile "$copy"
    cd "$copy" || exit 2
    sed -i.bak "$3" "$2"
    sed -i.bak 's/ -Werror$//' Makefile # a broken version may leave a variable unused
    count=$((count + 1))
    if cmp -s "$2" "$2.bak"; then echo "  FAIL $1: the change did not apply"; failed=$((failed + 1))
    elif ! make -s build/driftroom build/validate build/test_core build/test_child >build.log 2>&1; then
        echo "  FAIL $1: did not build"; tail -3 build.log; failed=$((failed + 1))
    elif (eval "$4") >out.log 2>&1; then echo "  FAIL $1: survived"; failed=$((failed + 1))
    else echo "  caught  $1"; fi
    pkill -KILL -f "$copy/build/test_child bad" # the version that leaks processes leaves one behind
    cd "$root" || exit 2
}
V='build/validate v.csv l.csv' C='build/test_core' P='tests/test_programs.sh' L='tests/test_cli.sh' H='build/test_child'
mutant "no gyroscopic term"                core/dynamics.c 's/sub(torque, cross(s->w, L))/torque/' "$V"
mutant "RK4 with a wrong weight"           core/dynamics.c 's/weight\[4\] = { 1, 2, 2, 1 }/weight[4] = { 1, 2, 1, 2 }/' "$V"
mutant "drag linear in speed"              core/dynamics.c 's/p->drag_area \* norm(rel)/p->drag_area/' "$V"
mutant "wall that can pull"                core/dynamics.c 's/if (n <= 0) continue;//' "$V"
mutant "quaternion product order"          core/dynamics.c 's/qmul(s->q, spin)/qmul(spin, s->q)/' "$V"
mutant "nozzles may suck"                  core/alloc.c 's/u\[i\] = t > 0 ? t : 0/u[i] = t/' "$C"
mutant "no fan budget"                     core/alloc.c 's/if (most > p->module_thrust)/if (0)/' "$C"
mutant "readings are fresh"                core/world.c 's/at = w->tick - lag/at = w->tick/' "$C"
mutant "hold time one tick short"          core/world.c 's/w->held >= w->hold_ticks/w->held >= w->hold_ticks - 1/' "$C"
mutant "replay compares nothing"           host/record.c 's/if (end->hash != r->hashes\[i\])/if (0)/' "$L"
mutant "referee trusts NaN"                host/main.c 's/if (!(command\[i\] >= -1e6 \&\& command\[i\] <= 1e6)) return -2;//' "$L"
mutant "grandchildren survive"             host/child.c 's/kill(-c->pid, SIGKILL)/kill(c->pid, SIGKILL)/' "$H"
mutant "no memory check"                   host/child.c 's/return TOO_BIG/continue/' "$H"
mutant "environment passed on"             host/child.c 's/environ = env;//' "$H"
mutant "gate lets threads through"         runner/driftroom/runner/Gate.java 's/throw new Refused(name.replace/if (!name.equals("java\/lang\/Thread")) throw new Refused(name.replace/' "$P"
mutant "swallowed NaN goes unnoticed"      runner/driftroom/runner/Main.java 's/if (link.firstBadCommand() != null).*//' "$P"
mutant "no watchdog"                       runner/driftroom/runner/Main.java 's/        watchdog.start();//' "$P"
rm -rf "$copy"
echo "mutants: $count broken versions, $failed not caught"
[ $failed -eq 0 ]
