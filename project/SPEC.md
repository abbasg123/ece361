# Project 16: Automatic Door

Device type C; temperature key K2; sorted dynamic array S5; time-window report Q1.

Unchanged iom361 r4 supplies two level switches: bit 0 MOTION and bit 1
SAFETY_BEAM. LED bits 0, 1, and 2 are MOTOR_OPEN, MOTOR_CLOSE, and FIRE_MODE.

Tick 0 uses the scenario start time; each later tick adds one simulated
second. Readings use `time_t t = start + tick`. Replay includes the last tick,
holds inputs between rows, and records the state after processing each tick.
Times print in UTC through `gmtime()` and `strftime()`. Measurements are
rounded to 0.1 before comparisons.

## 1. Events and transition table

`fsm.c` generates events so that timers, switch interpretation, and fire
hysteresis can be tested together without scenario-file parsing.

| Event | Generated when |
|---|---|
| `E_NONE` | No applicable condition requires a transition. |
| `E_OPEN` | Motion is present while CLOSED, or while CLOSING with the beam clear. |
| `E_CLOSE` | HELD_OPEN has completed five uninterrupted clear, safe seconds. |
| `E_FINISHED` | Opening/closing reaches three seconds, or SAFETY_STOP reaches two seconds with normal environmental conditions, subject to priority. |
| `E_BEAM` | The beam is blocked during CLOSING. |
| `E_FIRE` | Fire mode is active, except that completed opening generates E_FINISHED. |
| `E_UNSAFE` | Normal environmental limits are exceeded while fire mode is inactive. |

Actions set the motor command and, except for `A_NONE`, save the current
entry timestamp:

- `A_OPEN`: opening motor on, closing motor off; start opening timing.
- `A_CLOSE`: closing motor on, opening motor off; start closing timing.
- `A_HOLD`: both motors off; begin clear-time tracking if conditions allow.
- `A_STOP`: both motors off; enter safety-stop timing.
- `A_SHUT`: both motors off; mark the completed closing action.
- `A_NONE`: retain the motor command without a transition action.

The FIRE_MODE LED is updated from the fire flag every tick.

### Complete transition table

All 35 pairs are defined below; event generation restricts which occur.

| State | Event | Next state | Action |
|---|---|---|---|
| `CLOSED` | `E_NONE` | `CLOSED` | `A_NONE` |
| `CLOSED` | `E_OPEN` | `OPENING` | `A_OPEN` |
| `CLOSED` | `E_CLOSE` | `CLOSED` | `A_NONE` |
| `CLOSED` | `E_FINISHED` | `CLOSED` | `A_NONE` |
| `CLOSED` | `E_BEAM` | `CLOSED` | `A_NONE` |
| `CLOSED` | `E_FIRE` | `OPENING` | `A_OPEN` |
| `CLOSED` | `E_UNSAFE` | `CLOSED` | `A_NONE` |
| `OPENING` | `E_NONE` | `OPENING` | `A_NONE` |
| `OPENING` | `E_OPEN` | `OPENING` | `A_NONE` |
| `OPENING` | `E_CLOSE` | `OPENING` | `A_NONE` |
| `OPENING` | `E_FINISHED` | `HELD_OPEN` | `A_HOLD` |
| `OPENING` | `E_BEAM` | `OPENING` | `A_NONE` |
| `OPENING` | `E_FIRE` | `OPENING` | `A_NONE` |
| `OPENING` | `E_UNSAFE` | `SAFETY_STOP` | `A_STOP` |
| `HELD_OPEN` | `E_NONE` | `HELD_OPEN` | `A_NONE` |
| `HELD_OPEN` | `E_OPEN` | `HELD_OPEN` | `A_NONE` |
| `HELD_OPEN` | `E_CLOSE` | `CLOSING` | `A_CLOSE` |
| `HELD_OPEN` | `E_FINISHED` | `HELD_OPEN` | `A_NONE` |
| `HELD_OPEN` | `E_BEAM` | `HELD_OPEN` | `A_NONE` |
| `HELD_OPEN` | `E_FIRE` | `HELD_OPEN` | `A_NONE` |
| `HELD_OPEN` | `E_UNSAFE` | `HELD_OPEN` | `A_NONE` |
| `CLOSING` | `E_NONE` | `CLOSING` | `A_NONE` |
| `CLOSING` | `E_OPEN` | `OPENING` | `A_OPEN` |
| `CLOSING` | `E_CLOSE` | `CLOSING` | `A_NONE` |
| `CLOSING` | `E_FINISHED` | `CLOSED` | `A_SHUT` |
| `CLOSING` | `E_BEAM` | `SAFETY_STOP` | `A_STOP` |
| `CLOSING` | `E_FIRE` | `OPENING` | `A_OPEN` |
| `CLOSING` | `E_UNSAFE` | `SAFETY_STOP` | `A_STOP` |
| `SAFETY_STOP` | `E_NONE` | `SAFETY_STOP` | `A_NONE` |
| `SAFETY_STOP` | `E_OPEN` | `SAFETY_STOP` | `A_NONE` |
| `SAFETY_STOP` | `E_CLOSE` | `SAFETY_STOP` | `A_NONE` |
| `SAFETY_STOP` | `E_FINISHED` | `OPENING` | `A_OPEN` |
| `SAFETY_STOP` | `E_BEAM` | `SAFETY_STOP` | `A_NONE` |
| `SAFETY_STOP` | `E_FIRE` | `OPENING` | `A_OPEN` |
| `SAFETY_STOP` | `E_UNSAFE` | `SAFETY_STOP` | `A_NONE` |

## 2. State-machine diagram

![Automatic-door state transitions](state_diagram.png)

CLOSED is initial. The diagram shows state changes; the table also includes
self-transitions.

## 3. Decisions where the rules were silent

- **Normal environmental limits:** 0.0 through 50.0 degrees C and 20.0
  through 80.0 %RH, inclusive. These are chosen limits, separate from the
  assigned fire thresholds. Comparisons use rounded measurements.
- **Unsafe conditions:** CLOSED refuses to open; HELD_OPEN remains open;
  a moving door enters SAFETY_STOP. The stop cannot expire while conditions
  remain unsafe. On recovery, its two-second wait restarts, then it opens.
- **Priority:** fire first, then unsafe conditions, then state-specific
  conditions. While closing, beam interruption wins over motion, and motion
  wins over travel completion. Only one table transition is applied per tick.
- **Fire behavior:** latch fire mode at or above 57.0 degrees C; clear it
  only below 45.0. Fire immediately starts opening from CLOSED, CLOSING,
  or SAFETY_STOP. An already-opening door keeps its original travel timer;
  an open door stays open. Fire overrides normal environmental restrictions.
- **Motion during closing:** reverse to OPENING and start a full three-second
  opening interval. The model does not track partial door position.
- **Beam behavior:** a blocked beam alone does not open a closed door and
  does not interrupt opening. During closing it causes a two-second stop,
  followed by reopening even if the beam remains blocked. While HELD_OPEN,
  it prevents closing and resets clear-time tracking.
- **Hold timing:** the five-second interval starts when HELD_OPEN is entered
  with motion absent, beam clear, and safe conditions, or at the first later
  tick satisfying those conditions. Earlier absence during opening does not
  count. Motion, a blocked beam, or unsafe conditions cancels that interval.
  Clearing fire mode starts a fresh interval if conditions permit.
- **Scenario boundaries:** the first data tick must be zero; later ticks
  strictly increase. At most 1,000 data rows are accepted. Blank lines and
  `#` comments are allowed; fields must be complete and measurements finite.
  iom361 masks switch bits above the two configured switches.
- **Failures:** invalid input, failed register access, allocation failure,
  or output failure ends the run with an error and nonzero exit status;
  allocated storage is freed. A failed sensor read leaves its output unchanged.

## 4. Records, quantization, and duplicate keys

`reading_t` contains `time_t t`, `float temp_c`, and `float rh_pct`.
The stored record is:

```c
typedef struct
{
    reading_t reading;
    state_t state;
    uint32_t status;
} record_t;
```

`store_t` is opaque. Each BST node owns a copy of one complete record.
`record_compare()` compares `floorf(temp_c * 2.0f)`, creating half-degree
bins: bin k covers `[k / 2, (k + 1) / 2)`. Thus 21.2 and 21.4 share key 42;
21.5 has key 43. Negative temperatures use the same floor rule. The original
rounded measurement is retained, rather than replaced with its bin value.

Equal keys go right and remain separate nodes. This preserves every reading
and timestamp for reporting. Key lookup visits every matching record;
in-order traversal visits records in nondecreasing quantized-key order.
The count includes duplicate records, and height counts nodes along the
longest root-to-leaf path. The tree is not balanced.

## 5. Sorted array and percentile

The opaque array stores every recorded temperature, including duplicates.
It starts with capacity four and doubles when full. Each insertion shifts
larger values right, keeping values sorted immediately. A temporary pointer
receives `realloc()` so allocation failure preserves the original allocation.

Keeping the array sorted maintains one ordering rule throughout the run and
makes binary search available after any insertion. It is populated once per
tick; its final contents form the end-of-run snapshot, without another copy.

The 90th percentile uses nearest rank: rank = `ceil(0.9 * n)`, implemented
as `n - n / 10` using integer division. The value is at index `rank - 1`.
An empty array has no percentile. Binary search then locates the selected
value's first occurrence; it does not calculate the percentile rank.
Normal output ends with `p90=<value> index=<first zero-based match> count=<n>`.

## 6. Exact report definition

`./door scenario.txt --report t0 t1` interprets both endpoints as Unix
seconds. It replays the entire scenario, then prints every record satisfying
`t0 <= reading.t && reading.t <= t1`, in increasing timestamp order.
Both endpoints are included. Each line has this format:

```text
2026-10-06 08:00:03 state=CLOSED temp=30.0 rh=45.0
```

Temperature and humidity have one decimal place. An empty store, reversed
window, or window with no matches prints exactly `no readings` and a newline;
these are successful reports. Report mode prints no normal trace or
percentile footer. The iom361 display is disabled in both modes.

`report.c` accesses records only through `store.h`: it traverses the tree,
collects matching copies, sorts them by timestamp, prints them, and frees
the copies. Sorting is necessary because the BST is ordered by temperature.

## 7. Status-word layout

The status is a `uint32_t`, packed with `set_field()` and unpacked with
`get_field()`.

| Bits | Field | Encoding |
|---|---|---|
| 0-2 | State | CLOSED=0, OPENING=1, HELD_OPEN=2, CLOSING=3, SAFETY_STOP=4 |
| 3 | MOTOR_OPEN LED | 1 means the opening motor command is on. |
| 4 | MOTOR_CLOSE LED | 1 means the closing motor command is on. |
| 5 | FIRE_MODE LED | 1 means the fire indicator is on. |
| 6 | Internal fire-mode flag | 1 means fire mode is latched. |
| 7-31 | Unused | Always zero. |

The fire LED and internal flag are separate fields even though this
implementation sets the LED from the flag. A normal OPENING record has
status `0x00000009`; OPENING in fire mode has `0x00000069`.

## 8. RGB state colors

RGB enable is always one. Fire mode does not replace the state color;
its separate LED indicates the fire condition.

| State | Color | Red | Green | Blue |
|---|---|---|---|---|
| CLOSED | Blue | 0 | 0 | 255 |
| OPENING | Green | 0 | 255 | 0 |
| HELD_OPEN | Cyan | 0 | 255 | 255 |
| CLOSING | Yellow | 255 | 255 | 0 |
| SAFETY_STOP | Red | 255 | 0 | 0 |

## 9. The 2038 question

A signed 32-bit `time_t` reaches its limit at 2038-01-19 03:14:07 UTC.
The next second is unrepresentable; unchecked overflow would make dates,
timers, and report windows unreliable. This program checks parsed timestamps
and the final replay timestamp, so it refuses runs extending beyond that
limit on such a system. A 64-bit `time_t` avoids the 2038 limit.

## 10. Assessment of the assigned states

The five states clearly separate completed positions, motor travel, and the
timed safety stop, allowing each state to have a definite motor command.
Keeping fire mode as a separate flag avoids duplicating the travel states
for fire operation. One weakness is that SAFETY_STOP serves both beam
interruption and unsafe environmental conditions; the additional `unsafe`
flag is needed to distinguish when its two-second timer may expire.

## 11. Comparison with a sorted linked list

Compared with a sorted linked list, the sorted array supports binary search
in O(log n) and percentile selection by index in O(1), while both operations
require O(n) traversal in a linked list. Sorted insertion is O(n) for either:
the array shifts elements, while the list searches for its insertion point.
An array expansion also costs O(n), but doubling avoids reallocating on every
insertion. Both can create an empty structure and return a maintained count
in O(1), and both require O(n) destruction and O(n) storage. The array is
chosen for direct indexing and compact contiguous storage; the linked list
would avoid shifting but add a pointer and allocation for each element.