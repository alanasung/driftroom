CC      ?= clang
CFLAGS  ?= -O2
STRICT  := -std=gnu11 -ffp-contract=off -fno-fast-math -Wall -Wextra -Werror
CORE    := $(wildcard core/*.c)
HDRS    := $(wildcard core/*.h host/*.h)

build/validate: tests/validate.c $(CORE) $(HDRS)
	@mkdir -p build
	$(CC) $(STRICT) $(CFLAGS) tests/validate.c $(CORE) -lm -o $@

build/test_core: tests/test_core.c tests/check.h $(CORE) $(HDRS)
	@mkdir -p build
	$(CC) $(STRICT) $(CFLAGS) tests/test_core.c $(CORE) -lm -o $@

JAVA_SRC := $(wildcard sdk/driftroom/*.java runner/driftroom/runner/*.java)
build/java/.done: $(JAVA_SRC)
	@mkdir -p build/java
	javac -Xlint:all -Werror --release 21 -d build/java $(JAVA_SRC)
	@touch $@

build/schema.inc: host/schema.sql
	@mkdir -p build
	sed -e 's/\\/\\\\/g' -e 's/"/\\"/g' -e 's/^/"/' -e 's/$$/\\n"/' $< > $@

HOST := $(wildcard host/*.c)
build/driftroom: $(HOST) $(CORE) $(HDRS) build/schema.inc build/java/.done
	$(CC) $(STRICT) $(CFLAGS) $(HOST) $(CORE) -lsqlite3 -lm -o $@

build/test_child: tests/test_child.c tests/check.h host/child.c host/child.h
	@mkdir -p build
	$(CC) $(STRICT) $(CFLAGS) tests/test_child.c host/child.c -o $@
