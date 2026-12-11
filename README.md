# Zone Check

[![tests](https://github.com/IIINouRIII/zone-check/actions/workflows/tests.yml/badge.svg)](https://github.com/IIINouRIII/zone-check/actions/workflows/tests.yml)
[![license: MIT](https://img.shields.io/badge/license-MIT-blue.svg)](LICENSE)

**The hour that works for every city.** Pick the cities and the hours people
work. The page shows every hour of the chosen day in local time and marks the
hour that fits the most people.

Dates, time zone offsets and daylight saving are computed in freestanding C++
compiled to WebAssembly. No library, no network call, no account, no upload.

**[Open the app →](https://iiinouriii.github.io/zone-check/)** · twelve cities,
three daylight rules, one grid.

## Why

A meeting across three continents is a small arithmetic problem with a large
failure mode: the hour that looks fine in one calendar is a Sunday at 03:00 in
another, and the daylight switch hides in the last Sunday of March or the second
Sunday of November. Most meeting pages ask the browser, and the browser answers
for the machine, not for the cities.

Zone Check keeps the date and zone maths in one C++ file: day numbers from civil
dates, offsets in seconds, three daylight rules, and a search over the 24 hours
of the day.

## What it reports

| Value | Meaning |
| --- | --- |
| Best hour | The UTC hour with the most cities inside the working window |
| Count | How many of the chosen cities are at work at the chosen hour |
| Local time | The wall clock of every city at that hour, with a +1 or −1 day badge |
| Offset | UTC+1:00, UTC−5:00, UTC+5:30 and so on |
| Grid | Every UTC hour of the day, one row per city, working hours highlighted |

The window is a local start and end hour (09:00–18:00 by default). The grid is
for the chosen date, so the summer and winter switches change the answer. The
plan can be copied as text.

## How the maths works

- **Dates.** A civil date becomes a day number with Howard Hinnant's
  `days_from_civil`, and back with `civil_from_days`. Month lengths, leap years
  and weekdays come from integer arithmetic.
- **Zones.** A zone is a standard offset in seconds plus one rule. The European
  Union changes on the last Sunday of March and October at 01:00 UTC; the United
  States on the second Sunday of March at 07:00 UTC and the first Sunday of
  November at 06:00 UTC; Australia starts on the first Sunday of October and
  ends on the first Sunday of April, both at 16:00 UTC the day before.
- **Local time.** An instant plus the offset is a local instant; the fields of
  that instant are the wall clock. A local wall time goes back through the
  offset and is corrected once, so the hour that daylight saving skips or
  repeats still lands on a valid instant.
- **The hour.** For each of the 24 UTC hours the core counts the cities whose
  local hour is inside the window. It picks the highest count and, on a tie, the
  hour whose local times sit closest to 13:00.

## How it is built

| File | Role |
| --- | --- |
| `core/zone.cpp` | The engine. Freestanding C++17: calendar, zone table, three daylight rules, next change, best hour, ten self checks. |
| `docs/zone.wasm` | The same file compiled for wasm32 |
| `docs/wasm.js` | Loads the module, keeps the small integer buffers, reads the tables |
| `docs/ui.js` | City picker, local cards, 24 hour grid, copy, date and window controls |
| `cli/main.cpp` | `zone --zones berlin,new-york,tokyo --date 2026-12-11`, text or JSON |
| `tests/test_core.cpp` | 56 native checks |
| `tests/wasm.test.mjs` | 15 checks in Node against the wasm build |
| `docs/tests.html` | 33 checks in the browser |

The wasm build has its own 256 KB bump allocator, so the page asks for a few
small blocks once and reuses them.

## Build it

Windows, with the C++ workload of Visual Studio (Clang and wasm-ld are in the
same install):

```bat
build.bat        :: build\zone.exe and build\test_core.exe
build-wasm.bat   :: docs\zone.wasm
```

Linux or macOS:

```bash
clang++ -std=c++17 -O2 -o zone cli/main.cpp core/zone.cpp
clang++ -std=c++17 -O2 -o test_core tests/test_core.cpp core/zone.cpp && ./test_core
clang++ --target=wasm32 -std=c++17 -O2 -ffreestanding -fno-exceptions -fno-rtti -nostdlib \
  -Wl,--no-entry -Wl,--export-all -Wl,--export-memory \
  -o docs/zone.wasm core/zone.cpp
```

Then serve the folder: `python -m http.server 8780 --bind 127.0.0.1` and open
`http://127.0.0.1:8780/`.

```bash
./zone --selftest
./zone --zones berlin,new-york,tokyo --date 2026-12-11
./zone --zones berlin,new-york,tokyo --date 2026-12-11 --json
```

The social card is drawn by `tools/make_og.py`.

## Tests

- `tests/test_core.cpp` — 56 checks: day numbers, weekdays, leap days, offsets
  in winter and summer, the exact minute of every switch, the southern summer,
  local time both ways, the best hour, the counts and the empty cases.
- `tests/wasm.test.mjs` — 15 checks against the wasm build in Node.
- `docs/tests.html` — 33 checks in the browser.

GitHub Actions builds the native core, the command line tool and the wasm
module on every push, runs both suites, the core self test and the CLI.

## Limits

- Twelve cities, one per zone. The table is in the core and in the page; a city
  that is not there has no row.
- Three daylight rules cover the twelve cities. A zone with a different rule
  (Iran, Chile, Morocco) is not modelled.
- No historical dates before 1970 in the CLI, and the daylight rules are the
  current ones: a meeting placed in 1995 would use today's rules.
- The grid works in whole hours. A window can start and end only on the hour.
- No calendar account, no invitations, no time zones beyond the table.

## License

MIT.
