CC      ?= cc
CFLAGS  ?= -std=c99 -Wall -Wextra -Wpedantic -O2
CPPFLAGS = -Isrc

BIN = v1_5_lift

all: $(BIN)

$(BIN): src/lift.c src/main.c src/lift.h
	$(CC) $(CFLAGS) $(CPPFLAGS) src/lift.c src/main.c -o $(BIN)

clean:
	rm -f $(BIN) v1_5_session.log

.PHONY: all clean
