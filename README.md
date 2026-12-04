# v1.5 - Single Lift without Fault Handling

ELEC2645 Embedded Systems Project - Unit 2 (Individual Project)
Experiment Log date: 4 December 2026.

V1.5 is the slim v1.0 with two deliberate scope reductions:

- the **EMERGENCY state and its two commands** are removed;
- the **automated test harness** is removed for this experimental build.

The reason for the first cut is in the log: a dormitory lift rarely enters
a fault state during normal traffic, and the extra state/menu branches did
not improve the normal-traffic experiment.  The second is a temporary
measure for this build only; V3 restores automated tests.

## What remains

| Feature | V1.5 |
|---|---|
| Floors | 13 |
| Travel | 2 s/floor |
| Doors | 3 s open, 1 s close |
| Destination queue | 16 entries |
| Five-state FSM | IDLE, MOVING UP/DOWN, DOOR OPEN/CLOSING |
| LOOK/SCAN direction keeping | yes |
| Menu with validated input | yes |
| Text trace | `v1_5_session.log` |
| Fault handling | no |
| Automated tests | no (manual scripted runs) |

## Source size

| File | Lines |
|---|---:|
| `src/lift.h` | 71 |
| `src/lift.c` | 299 |
| `src/main.c` | 227 |
| **Total** | **597** |

## Build and run

```sh
make
./v1_5_lift
```

On Windows without `make`:

```powershell
gcc -Wall -Wextra -Isrc src/lift.c src/main.c -o v1_5_lift.exe
.\v1_5_lift.exe
```

Menu:

```
1 request  2 advance  3 status  0 exit
```

The session trace is written to `v1_5_session.log` in the current folder.

## Next

Fault handling returns in V3 as a **transfer** operation (failed lift hands
its calls to the healthy one), not as a manual emergency stop.  Automated
tests also return in V3; V1.5 is only an experimental normal-traffic build.
