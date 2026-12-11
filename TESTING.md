# V3.0 Manual Test Evidence

No automated test suite is included.  The cases below were run against
the final V3 source, built with:

```powershell
gcc -std=c99 -Wall -Wextra -Wpedantic -Wconversion -Wshadow -Werror -Isrc src/lift.c src/scheduler.c src/ui.c src/main.c -o v3_lift.exe
```

| # | Test | Input / command | Expected | Observed | Result |
|---|---|---|---|---|---|
| 1 | Strict build | `gcc ... -Werror ...` | no warnings or errors | build completed | Pass |
| 2 | Mixed scenario | `Get-Content .\scenarios\mixed_up_down.txt | .\v3_lift.exe` | 10/10 served; avg pickup 28.0 s; worst 55 s; L0 5 UP, L1 5 DOWN | matched | Pass |
| 3 | Invalid floor | menu `1`, floor `14` | reject and re-prompt 1..13 | `Enter 1..13.` then re-prompt | Pass |
| 4 | Floor boundaries | `13 UP`, `1 DOWN` | both rejected | `Error: invalid direction or floor` for both | Pass |
| 5 | Duplicate hall | `5 UP` twice | second rejected | `Error: duplicate call` | Pass |
| 6 | Cabin call | menu `2`, lift `2`, floor `4`, advance `20` | L1 reaches 4; cabin served | `#1 L1 4 CABIN 7 s`; L1 at 4F | Pass |
| 7 | Status | menu `4` | time, state, floor, queue | displayed for both cars | Pass |
| 8 | Log | `Get-Content .\v3_session.log` | served lines and summary | `created=10 served=10 rejected=0 avg=28.0 worst=55` | Pass |
| 9 | Exit | menu `0` | clean exit, log closed | returned to prompt | Pass |

## Evidence for the mixed scenario

```text
#1   L0   1     UP     1 s
#3   L0   3     UP     9 s
#5   L0   5     UP     17 s
#2   L1   12    DOWN   23 s
#7   L0   7     UP     25 s
#4   L1   10    DOWN   31 s
#9   L0   9     UP     33 s
#6   L1   8     DOWN   39 s
#8   L1   6     DOWN   47 s
#10  L1   4     DOWN   55 s
```

```text
[000120] end: created=10 served=10 rejected=0 avg=28.0 worst=55
```

The metric is pickup wait, not door-to-door journey time.  Once a car
arrives, the remaining ride is a few floors, typically under 20 s.
