#!/bin/bash
# An INVENTED class of 12 seats, to show what the teacher's report looks like. No student wrote these.
set -eu
cd "$(dirname "$0")/.."
db=build/class_demo.db
rm -f $db $db-wal $db-shm
T=tests/programs S=study/programs G=examples/HoldBothPoints
while read -r seat programs; do
    for p in $programs; do
        p=${p/#T/$T}; p=${p/#S/$S}; p=${p/#G/$G}
        build/driftroom run "$p.java" --class demo --seat "$seat" --seed "$((10#$seat))" --db $db >/dev/null || true
    done
done <<'SEATS'
01 T/Misspelled S/NoBrakes S/SpringOnly G
02 T/WaitsForever T/WaitsForever S/NoBrakes G
03 S/WrongFrame S/WrongFrame S/WrongFrame
04 T/MissingSemicolon G
05 S/NoBrakes S/Balanced G
06 T/NoValueYet S/WrongFrame G
07 S/DegreesGain S/DegreesGain G
08 T/WaitsForever T/Sleeps S/SpringOnly
09 T/MissingBracket T/PlusOnVectors S/NoBrakes
10 S/WrongFrame G
11 T/ZeroDirection S/ByTheClock S/ByTheClock S/ByTheClock
12 T/IntoInt S/WrongFrame G
SEATS
{
    echo "(An invented class: these runs were scripted for the demonstration.)"
    build/driftroom class $db demo
} | sed 's/ *$//' > results/class_demo.txt
