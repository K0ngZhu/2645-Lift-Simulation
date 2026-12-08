CC      ?= cc
CFLAGS  ?= -std=c99 -Wall -Wextra -Wpedantic -O2
CPPFLAGS = -Isrc

BIN = v2_lift
SRC = src/lift.c src/ui.c src/main.c

all: $(BIN)

$(BIN): $(SRC) src/lift.h src/system.h src/ui.h
	$(CC) $(CFLAGS) $(CPPFLAGS) $(SRC) -o $(BIN)

clean:
	rm -f $(BIN) v2_session.log

.PHONY: all clean
