#!/bin/bash
# Run every program in tests/programs and check the cause and line the referee reports.
# Each file says what to expect: "// expect: CODE" on line 1, "// HERE" on the guilty line.
set -u
cd "$(dirname "$0")/.."
mkdir -p build
db=build/test_programs.db
rm -f $db $db-wal $db-shm
failed=0 count=0
for f in tests/programs/*.java; do
    name=$(basename "$f" .java)
    want=$(sed -n '1s|// expect: ||p' "$f")
    twice=; [ "$want" = not_repeatable ] && twice=--twice
    start=$(date +%s)
    out=$(build/driftroom run "$f" $twice --class tests --seat "$name" --db $db --log build/test.drlog 2>&1)
    took=$(( $(date +%s) - start ))
    if [ "$want" = not_repeatable ]; then pick="(SELECT code FROM finding WHERE run_id = run.id AND code = '$want')"; else pick=reason; fi
    got=$(sqlite3 $db "SELECT $pick || ' ' || replays || ' ' || IFNULL((SELECT line FROM finding WHERE run_id = run.id AND rank = 1), 0)
                       FROM run WHERE seat = '$name'")
    read -r code replays line <<<"$got"
    here=" $(grep -n 'HERE' "$f" | cut -d: -f1 | tr '\n' ' ')"
    problem=
    [ "$code" = "$want" ] || problem="cause $code, wanted $want"
    [ "$replays" = 1 ] || problem="$problem; did not replay"
    if [ "$here" != " " ] && [[ "$here" != *" $line "* ]]; then problem="$problem; line $line, wanted$here"; fi
    [ $took -lt 25 ] || problem="$problem; took $took s"
    if [ "$want" != compile ]; then
        build/driftroom replay build/test.drlog >/dev/null || problem="$problem; log does not replay"
    fi
    count=$((count + 1))
    if [ -n "$problem" ]; then failed=$((failed + 1)); echo "  FAIL $name: $problem"; echo "$out" | sed 's/^/      /'; fi
done
left=$(pgrep -f driftroom.runner.Main | wc -l)
[ "$left" -eq 0 ] || { echo "  FAIL $left student processes still running"; failed=$((failed + 1)); }
[ "$count" -ge 30 ] || { echo "  FAIL only $count programs found"; failed=$((failed + 1)); }
echo "programs: $count programs, $failed failed"
[ $failed -eq 0 ]
