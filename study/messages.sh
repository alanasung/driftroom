#!/bin/bash
# Collect what a student sees for a range of mistakes.
set -u
cd "$(dirname "$0")/.."
{
    for p in tests/programs/{Misspelled,PlusOnVectors,MissingBracket,WaitsForever,NoValueYet,OneTooMany,ZeroDirection,NeverForgets,Sleeps} \
             study/programs/{WrongFrame,DegreesGain,NoBrakes} examples/HoldBothPoints; do
        echo "\$ driftroom run $(basename $p).java"
        build/driftroom run $p.java
        echo
    done
    echo "\$ driftroom run NewRandom.java --twice"
    build/driftroom run tests/programs/NewRandom.java --twice
} | sed -e 's/ *$//' -e 's, *// \(OR \)*HERE,,' > results/messages.txt
