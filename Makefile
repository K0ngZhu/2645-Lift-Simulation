CC      ?= cc
CFLAGS  ?= -std=c99 -Wall -Wextra -Wpedantic -O2
CPPFLAGS = -Isrc

BIN = v3_lift
SRC = src/lift.c src/scheduler.c src/ui.c src/main.c

all: $(BIN)

$(BIN): $(SRC) src/lift.h src/scheduler.h src/ui.h
	$(CC) $(CFLAGS) $(CPPFLAGS) $(SRC) -o $(BIN)

clean:
	rm -f $(BIN) v3_session.log

.PHONY: all clean
