# v2.0 - Single Lift with Hall Calls

ELEC2645 Embedded Systems Project - Unit 2 (Individual Project)
Date: 6 December 2026.

This is the intermediate release between V1.5 and the twin-lift project.
It keeps **one car** but adds **hall calls with an origin floor and an UP
or DOWN direction**, so the simulation can represent a dormitory with
both up and down demand.  The earlier twin-lift build is now the future
V3 and lives in `../v3`.

No fault module and no automated tests are included in this build.

## Features

| Feature | V2 |
|---|---|
| Lifts | 1 |
| Floors | 13 |
| Hall calls | origin floor + UP/DOWN |
| Cabin calls | destination floor |
| Motion | five-state FSM, direction-aware stops, LOOK/SCAN |
| Log | `v2_session.log` |
| Fault handling | not modelled |
| Automated tests | not included |

## Modules

```
src/lift.h/.c     five-state FSM + request queue
src/system.h      session type (clock, statistics, served log)
src/ui.h/.c       menu, validation, status and text log
src/main.c        session operations and menu wiring
```

The lift module contains no I/O.  With one car there is no dispatch
decision; every request is queued on that car, and the FSM decides when
to stop based on direction.

## Build and run

```sh
make
./v2_lift
```

On Windows without `make`:

```powershell
gcc -Wall -Wextra -Isrc src/lift.c src/ui.c src/main.c -o v2_lift.exe
.\v2_lift.exe
```

## Mixed up/down scenario

`scenarios/mixed_up_down.txt` feeds ten hall calls:

- UP at 1, 3, 5, 7, 9;
- DOWN at 12, 10, 8, 6, 4.

```powershell
.\v2_lift.exe < scenarios\mixed_up_down.txt
```

Observed over 240 s:

| Metric | V2 single lift |
|---|---|
| Calls served | 10 / 10 |
| Average wait | 38.0 s |
| Worst wait | 75 s |
| Route | 1 up to 9, then 12 down to 4 |

The car serves the five UP calls on one upward sweep, then the five DOWN
calls on the return sweep.  This is correct LOOK behaviour, but the waits
are long because one car cannot be in two places at once.  The twin-lift
V3, using nearest-car dispatch on the same calls, averages 18.0 s.

## Menu

```
1 hall call  2 cabin call  3 advance  4 status  0 exit
```

Cabin calls are single-lift destinations; they model a passenger already
inside the car selecting a floor.
