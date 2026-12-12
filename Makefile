# make            build everything
# make test       build and run every test
# make study      rerun the whole study (about 30 minutes on two processes), then the report
# make report     rebuild tables, figures and README numbers from results/study_runs.csv

CC      ?= cc
CFLAGS  ?= -O2
# -ffp-contract=off: a fused multiply-add rounds once instead of twice and would change the bits.
WERROR  ?= -Werror
STRICT  := -std=gnu11 -ffp-contract=off -fno-fast-math -Wall -Wextra $(WERROR)
CORE    := $(wildcard core/*.c)
HOST    := $(wildcard host/*.c)
HDRS    := $(wildcard core/*.h host/*.h)
JAVA    := $(wildcard sdk/driftroom/*.java runner/driftroom/runner/*.java)
SEEDS   := 10

.PHONY: all test study study-quick diagnosis-check report demo validate sanitize replay-committed clean

all: build/driftroom

build/java/.done: $(JAVA)
	@mkdir -p build/java
	javac -Xlint:all -Werror --release 21 -d build/java $(JAVA)
	@touch $@

build/schema.inc: host/schema.sql
	@mkdir -p build
	sed -e 's/\\/\\\\/g' -e 's/"/\\"/g' -e 's/^/"/' -e 's/$$/\\n"/' $< > $@

build/driftroom: $(HOST) $(CORE) $(HDRS) build/schema.inc build/java/.done
	$(CC) $(STRICT) $(CFLAGS) $(HOST) $(CORE) -lsqlite3 -lm -o $@

build/validate build/test_core: build/%: tests/%.c tests/check.h $(CORE) $(HDRS)
	@mkdir -p build
	$(CC) $(STRICT) $(CFLAGS) $< $(CORE) -lm -o $@

build/test_child: tests/test_child.c tests/check.h host/child.c host/child.h
	@mkdir -p build
	$(CC) $(STRICT) $(CFLAGS) tests/test_child.c host/child.c -o $@

# The core again, with the compiler's checks for undefined behaviour and bad memory access.
build/test_core_san: tests/test_core.c tests/check.h $(CORE) $(HDRS)
	@mkdir -p build
	$(CC) $(STRICT) -g -O1 -fsanitize=address,undefined -fno-sanitize-recover tests/test_core.c $(CORE) -lm -o $@

test: build/driftroom build/validate build/test_core build/test_core_san build/test_child
	build/test_core
	build/test_core_san
	build/validate build/validation.csv build/limits.csv
	build/test_child
	tests/test_programs.sh
	tests/test_cli.sh

validate: build/validate
	build/validate results/validation.csv results/limits.csv

# Two processes share the job list and the database. An interrupted study picks up where it
# stopped; `make clean` first if the physics has changed.
RUN2 = (build/driftroom batch $(1) --db $(2) --part 0/2 & p=$$!; \
        build/driftroom batch $(1) --db $(2) --part 1/2; b=$$?; wait $$p && exit $$b)
EXPORT = SELECT seat AS program, level, replace(settings, ',', ';') AS settings, seed, verdict, reason, \
         printf('%.1f', seconds) AS seconds FROM run WHERE class = 'study' ORDER BY seat, level, settings, seed

study: build/driftroom validate
	java -cp build/java study/Jobs.java build/study $(SEEDS) build/java study/grid.csv 101
	$(call RUN2,build/study/jobs.tsv,build/study.db)
	sqlite3 -header -csv build/study.db "$(EXPORT)" | tr -d '\r"' > results/study_runs.csv
	@# One hash over every run's final state, to compare whole studies between machines.
	sqlite3 build/study.db "SELECT seat, level, settings, seed, state_hash FROM run WHERE class = 'study' \
	    ORDER BY 1, 2, 3, 4" | shasum -a 256 | cut -d' ' -f1 > results/study_digest.txt
	$(MAKE) diagnosis-check demo
	$(MAKE) report

# One start per program, and only the levels: checks the machinery, not the conclusions.
study-quick: build/driftroom
	java -cp build/java study/Jobs.java build/quick 1 build/java study/grid.csv 101
	awk -F'\t' '$$5 == "" && ($$4 == "full" || $$4 == "ideal")' build/quick/jobs.tsv > build/quick/short.tsv
	rm -f build/quick.db
	$(call RUN2,build/quick/short.tsv,build/quick.db)
	sqlite3 -column build/quick.db "SELECT level, verdict, COUNT(*) FROM run GROUP BY 1, 2"
	test "$$(sqlite3 build/quick.db 'SELECT COUNT(*) FROM run WHERE replays = 1')" = 108

# Score the diagnosis rules on programs and starts that were not used to write them.
diagnosis-check: build/driftroom
	java -cp build/java study/Jobs.java build/check 5 build/java study/check_grid.csv 201
	awk -F'\t' '$$5 == "" && $$4 == "full"' build/check/jobs.tsv > build/check/short.tsv
	rm -f build/check.db
	$(call RUN2,build/check/short.tsv,build/check.db)
	sqlite3 -header -csv build/check.db "SELECT seat AS program, verdict, reason, COUNT(*) AS runs FROM run \
	    GROUP BY 1, 2, 3 ORDER BY 1, 4 DESC" | tr -d '\r"' > results/diagnosis_check.csv

report:
	java study/Report.java

demo: build/driftroom
	build/driftroom run examples/HoldBothPoints.java --log results/example.drlog
	study/class_demo.sh
	study/messages.sh

replay-committed: build/driftroom
	build/driftroom replay results/example.drlog

clean:
	rm -rf build
