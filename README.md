# v1.0 - Single-Lift Baseline

ELEC2645 Embedded Systems Project - Unit 2 (Individual Project)
Development Diary 1 snapshot, 23 November 2026.

This is the first working version of the lift system: **one lift**, thirteen
floors, destination buttons only.  It exists to prove the motion model, the
door timing and the six-state FSM before hall calls and a second lift are
introduced in v2.0.

## Build and run

```sh
make            # builds ./v1_lift
./v1_lift       # interactive menu; writes v1_session.log
make test       # builds and runs the FSM unit tests
```

The code is C99 with no dynamic allocation and no platform-specific calls.

## What is implemented

| Feature | v1.0 status |
|---|---|
| 13 floors, 2 s per floor | yes |
| Doors 3 s open / 1 s close | yes |
| Six-state FSM (incl. emergency) | yes |
| Destination queue, capacity 16 | yes |
| LOOK/SCAN direction keeping | yes |
| Menu with validated integer input | yes |
| Plain-text session trace | yes, `v1_session.log` |
| Hall calls, direction buttons | deferred to v2.0 |
| Two lifts and cooperative dispatch | deferred to v2.0 |

## File layout

```
src/lift.h        constants, enums, Lift struct, public API
src/lift.c        FSM and fixed-size request queue (no I/O)
src/main.c        menu, input validation, event printing, text log
tests/test_lift.c seven test groups, console-free
Makefile          build / test / clean
```

The split matters: `lift.c` never calls `printf` or `scanf`, so the tests
link it directly and drive it with explicit ticks.

## Time model

| Parameter | Value |
|---|---|
| Tick | 1 simulated second |
| Travel | 2 ticks per floor |
| Door open | 3 ticks |
| Door close | 1 tick |
| Queue | 16 destinations |
| Floors | 1-13 |

A request created at tick `t` and served when the doors open at tick `T`
records a wait of `T - t` seconds.

## Next version (v2.0)

- split the console and logging into `ui.c` / `file_io.c`;
- add hall calls with UP/DOWN direction;
- run two lifts with a nearest-car scheduler;
- compare single-lift and twin-lift waiting times.
