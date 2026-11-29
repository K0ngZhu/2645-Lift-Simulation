CC      ?= cc
CFLAGS  ?= -std=c99 -Wall -Wextra -Wpedantic -O2
CPPFLAGS = -Isrc

BIN     = v1_lift
TESTBIN = tests/test_lift

all: $(BIN)

$(BIN): src/lift.c src/main.c src/lift.h
	$(CC) $(CFLAGS) $(CPPFLAGS) src/lift.c src/main.c -o $(BIN)

$(TESTBIN): tests/test_lift.c src/lift.c src/lift.h
	$(CC) $(CFLAGS) $(CPPFLAGS) tests/test_lift.c src/lift.c -o $(TESTBIN)

test: $(TESTBIN)
	./$(TESTBIN)

clean:
	rm -f $(BIN) $(TESTBIN) v1_session.log

.PHONY: all test clean
