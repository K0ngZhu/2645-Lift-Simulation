# v3.0 - Twin Lift with Direction-First Dispatch

ELEC2645 Embedded Systems Project - Unit 2 (Individual Project)
Date: 10 December 2026.

V3 adds a second lift to V2's direction-aware single-lift model and
introduces a **direction-first** policy.  The scheduler
first keeps each car travelling one way, then uses distance and queue
length inside that direction class.  This is the final version.

No fault/emergency module and no automated tests are included.  See
`TESTING.md` for the manual test evidence.

## Features

| Feature | V3 |
|---|---|
| Lifts | 2 (both start at 1F) |
| Floors | 13 |
| Hall calls | origin floor + UP/DOWN |
| Cabin calls | destination floor for a chosen lift |
| Dispatch | direction-first: aligned / detour / opposing, then distance + load |
| Motion | five-state FSM, direction-aware stops, LOOK/SCAN |
| Log | `v3_session.log` |
| Fault handling | not modelled |
| Automated tests | not included |

## Direction classes

For a hall call at floor `f` with direction `d`:

| Class | Meaning |
|---|---|
| **Aligned** | the car is idle on the correct side, or moving `d` and not yet past `f` |
| **Detour** | idle on the wrong side, or moving `d` but already past `f` |
| **Opposing** | the car is moving the other way |

The score is `class × 1000 + distance × 10 + queue length`, so a better
direction class always beats a shorter distance.  On an exact tie the
lower car index wins.

## Modules

```
src/lift.h/.c        one car: five-state FSM + request queue
src/scheduler.h/.c   two cars, hall/cabin admission, direction-first class
src/ui.h/.c          menu, validation, status display and log
src/main.c           wiring
```

The lift and scheduler layers contain no console I/O.  The log lives
with the UI layer in this lean build.

## Build and run

```sh
make
./v3_lift
```

On Windows without `make`:

```powershell
gcc -Wall -Wextra -Isrc src/lift.c src/scheduler.c src/ui.c src/main.c -o v3_lift.exe
.\v3_lift.exe
```

## Mixed up/down scenario

`scenarios/mixed_up_down.txt` feeds ten hall calls:

- UP at 1, 3, 5, 7, 9;
- DOWN at 12, 10, 8, 6, 4.

```powershell
Get-Content .\scenarios\mixed_up_down.txt | .\v3_lift.exe
```

PowerShell does not support `<` input redirection; the pipe form above is
required.

Observed over 120 s:

| Metric | V3 direction-first | V2 single lift |
|---|---|---|
| Calls served | 10 / 10 | 10 / 10 |
| Average pickup | **28.0 s** | 38.0 s |
| Worst pickup | **55 s** | 75 s |
| L0 / L1 calls | 5 / 5 | 10 / - |
| L0 / L1 average pickup | 17.0 / 39.0 s | 38.0 / - |

Direction-first sends all five UP calls to L0 and all five DOWN calls to
L1.  L0 sweeps 1 to 9 and stops; L1 must first run empty from 1 to 12,
then sweep down to 4.  The split is a consequence of the call set and
the common 1F start, not a fixed role: either car can serve either
direction when the geometry changes.

Compared with the single car, V3 saves 10 s on average pickup and 20 s at
worst.  L1 pays for its empty upward run, which is why its average is
39 s rather than L0's 17 s.

Only pickup time is recorded, not door-to-door completion.  Once a car
arrives, the remaining ride is a few floors, typically under 20 s, so
waiting dominates the passenger experience.

## Menu

```
1 hall call  2 cabin call  3 advance  4 status  0 exit
```

Cabin calls are entered as a lift number (1-2) followed by a destination
floor; they model a passenger already inside that car.
