#!/bin/bash
# Logs, replay, levels, the class database and concurrent writers, through the real binary.
set -u
cd "$(dirname "$0")/.."
work=build/cli; rm -rf $work; mkdir -p $work
failed=0 checks=0
check() { checks=$((checks + 1)); if ! eval "$2"; then failed=$((failed + 1)); echo "  FAIL $1"; fi; }
D=build/driftroom; E=examples/HoldBothPoints.java; db=$work/class.db

$D run $E --log $work/a.log --db $db --class c --seat 1 --twice >$work/a.txt
check "the example passes at full" "[ $? -eq 0 ]"
check "and says so" "grep -q '^PASSED' $work/a.txt"
check "and repeats" "! grep -q 'twice' $work/a.txt"
check "its log replays" "$D replay $work/a.log | grep -q IDENTICAL"

$D run $E --log $work/b.log --class c --seat 1 >/dev/null
check "a second process writes the same log, byte for byte" "cmp -s $work/a.log $work/b.log"

# Change the lowest bit of one command half way through.
awk '$1 == 100 && NF == 8 { c = substr($2, 16); sub(/.$/, c == "0" ? "1" : "0", $2) } { print }' $work/a.log >$work/c.log
check "the edit changed something" "! cmp -s $work/a.log $work/c.log"
check "one changed bit is caught at its own tick" "$D replay $work/c.log | grep -q 'DIFFERENT: tick 100 '"
head -50 $work/a.log >$work/d.log
check "a cut-off log is refused" "! $D replay $work/d.log 2>/dev/null"
check "the trace has a row per tick" "[ \$($D trace $work/a.log | wc -l) -eq \$((\$(sed -n 's/^ticks //p' $work/a.log) + 1)) ]"

check "unknown levels are refused" "! $D run $E --level full+magic 2>/dev/null"
check "unknown settings are refused" "! $D run $E --set warp=9 2>/dev/null"
$D run $E --level ideal --log $work/e.log >/dev/null
check "levels change the flight" "! cmp -s $work/a.log $work/e.log"

# The referee must not trust the student's process. A stand-in for java misbehaves on purpose.
mkdir -p $work/bin
cat >$work/bin/java <<'FAKE'
#!/bin/sh
case "$*" in *runner.Compile*) exit 0 ;; esac
z=0000000000000000
echo R
read line
case "$(cat "$(dirname "$0")/mode")" in
    nan) echo "C $z 7ff8000000000000 $z $z $z $z" ;;
    huge) echo "C $z 7e37e43c8800759c $z $z $z $z" ;;
    short) echo "C $z $z" ;;
    letters) echo "C $z $z $z $z $z zzzzzzzzzzzzzzzz" ;;
    chat) echo "hello" ;;
    quit) exit 0 ;;
esac
read line
FAKE
chmod +x $work/bin/java
for case in nan:bad_number huge:bad_number short:broke_protocol letters:broke_protocol chat:broke_protocol quit:stopped_early; do
    echo "${case%:*}" >$work/bin/mode
    PATH="$PWD/$work/bin:$PATH" $D run $E --class fake --seat "${case%:*}" --db $work/fake.db >/dev/null
    check "referee on its own catches ${case%:*}" \
        "[ \"\$(sqlite3 $work/fake.db \"SELECT verdict || ' ' || reason FROM run WHERE seat = '${case%:*}'\")\" = 'error ${case#*:}' ]"
done

# Twelve referees open the same new file at once.
for i in $(seq 12); do $D run tests/programs/Misspelled.java --class many --seat $i --db $work/many.db >/dev/null 2>$work/err.$i & done; wait
check "simultaneous runs are all stored" "[ \"\$(sqlite3 $work/many.db 'SELECT COUNT(*) FROM run')\" = 12 ]"

# Seat 1 fails twice then passes, seat 2 fails three times the same way, seat 3 passes.
cls=$work/views.db
for p in Misspelled Misspelled; do $D run tests/programs/$p.java --class v --seat 1 --db $cls >/dev/null; done
$D run $E --class v --seat 1 --db $cls >/dev/null
for i in 1 2 3; do $D run tests/programs/Misspelled.java --class v --seat 2 --db $cls >/dev/null; done
$D run $E --class v --seat 3 --db $cls >/dev/null
$D run tests/programs/Exits.java --class other --seat 9 --db $cls >/dev/null
check "a mistake is counted once per seat" "[ \"\$(sqlite3 $cls \"SELECT seats, runs, percent_of_class FROM common_mistakes WHERE class = 'v'\")\" = '2|5|67.0' ]"
check "recovery" "[ \"\$(sqlite3 $cls \"SELECT seats, later_passed, mean_runs_to_pass FROM recovery WHERE class = 'v'\")\" = '2|1|2.0' ]"
check "stuck seats" "[ \"\$(sqlite3 $cls 'SELECT seat, code FROM stuck')\" = '2|compile' ]"
$D class $cls v >$work/v.txt
check "the teacher's report names the mistake" "grep -q 'Did not compile' $work/v.txt"
check "and leaves out other classes" "! grep -q 'not allowed' $work/v.txt"

echo "cli: $checks checks, $failed failed"
[ $failed -eq 0 ]
