# test-sequencer-cpp

A lightweight **test sequencer engine written in C++17** that replicates the core architecture of NI TestStand — the industry-standard test automation framework used in aerospace, defense, and electronics manufacturing.

The project includes a real-world demo: an automated verification sequence for a telemetry packet parser, the kind of module found in satellite ground stations and embedded aerospace systems.

---

## Background: NI TestStand and the problem it solves

In professional test environments, hundreds of devices need to be verified against a defined set of requirements. Each device goes through an ordered sequence of tests — measure a voltage, check a communication link, verify a status flag — and the system must track which tests passed, which failed, and generate a traceable report.

**NI TestStand** is the industry-standard framework that manages this flow. It provides:
- A **sequence file** (`.seq`) that defines the ordered list of test steps, their types, and their pass/fail limits
- A **process model** that controls execution flow (what happens on failure, how to handle errors)
- **Code modules** — the actual test functions written in C, C++, C#, or Python — that TestStand calls for each step
- An automatic **report** generated at the end of each sequence execution

This project implements the same architecture from scratch in C++, making every layer explicit and visible.

```
NI TestStand                              This project
────────────────────────────────────────  ──────────────────────────────────────
Sequence file (.seq)                  →   sequences/telemetry_test.json
Process Model                         →   Sequencer engine (sequencer.cpp)
Step types (Action, NumericLimit,     →   StepType enum + run_step() logic
            PassFail)
Code Modules (DLL / Python)           →   Registered lambdas in main.cpp
Report (HTML/XML)                     →   Report::save_html()
```

---

## Architecture

```
main.cpp
   │
   ├── loads sequence definition
   │       sequences/telemetry_test.json   ← step names, types, limits
   │
   ├── registers code modules (functions)
   │       seq.register_action(...)
   │       seq.register_numeric(...)
   │       seq.register_passfail(...)
   │
   └── Sequencer::run()
           │
           ├── Step: Action       → calls function, no evaluation
           ├── Step: NumericLimit → calls function, compares result to [low, high]
           ├── Step: PassFail     → calls function, expects bool
           │
           └── Report::save_html() → reports/report_<timestamp>.html
```

### Step types

These mirror the three fundamental step types in NI TestStand:

| Type | What it does | TestStand equivalent |
|---|---|---|
| `Action` | Calls a function. No pass/fail evaluation. Always passes unless an exception is thrown. | Action step |
| `NumericLimit` | Calls a function returning `double`. Compares result against `[low, high]`. | Numeric Limit Test |
| `PassFail` | Calls a function returning `bool`. `true` = PASS, `false` = FAIL. | Pass/Fail Test |

### Key design decision: separation of sequence and code

The sequence definition (JSON) and the test functions (C++ lambdas in `main.cpp`) are deliberately separate. This mirrors how TestStand works: the `.seq` file defines *what* to run and *what limits to apply*, while the Code Module DLL contains *how* to measure it. Changing limits or step order does not require recompiling the code.

---

## Project structure

```
test-sequencer-cpp/
├── src/
│   ├── sequencer/
│   │   ├── step.hpp          # Step definition: type, limits, result
│   │   ├── sequencer.hpp     # Sequencer interface
│   │   ├── sequencer.cpp     # Sequencer engine — the process model
│   │   └── report.hpp        # HTML report generator
│   └── module/
│       ├── telemetry.hpp     # Telemetry packet parser (the Code Module)
│       └── telemetry.cpp
├── sequences/
│   └── telemetry_test.json   # Sequence definition (equivalent to .seq file)
├── tests/
│   └── test_sequencer.cpp    # GoogleTest suite — 11 tests
├── reports/                  # HTML reports (auto-generated on run)
├── docs/
│   └── report_sample.png     # Sample report screenshot
├── main.cpp                  # Wires sequencer + code modules together
├── CMakeLists.txt            # CMake build configuration
├── Makefile                  # Convenience wrapper around CMake
└── README.md
```

---

## The demo: telemetry packet verification

The Code Module under test is a **telemetry packet parser** — a module that receives raw binary packets from an embedded system and parses them into structured data.

This models the kind of verification performed on satellite ground station software or avionics data links: given a raw byte buffer received over a serial interface, verify its integrity and confirm all measured values are within safe operating limits.

### Packet format (12 bytes)

| Bytes | Field | Encoding | Scale |
|---|---|---|---|
| 0 | Sync byte | `uint8` | Must be `0xAA` |
| 1 | Packet ID | `uint8` | Must be `0x01` |
| 2–3 | Sequence number | `uint16` big-endian | — |
| 4–5 | Voltage | `uint16` big-endian | ÷ 1000 → Volts |
| 6–7 | Temperature | `int16` big-endian | ÷ 100 → °C |
| 8–9 | RSSI | `int16` big-endian | ÷ 10 → dBm |
| 10 | Status flags | `uint8` bitfield | Bit 0 = nominal |
| 11 | Checksum | `uint8` | XOR of bytes 0–10 |

### Verification sequence

The sequence defined in `telemetry_test.json` runs 7 steps:

```
Step 1  setup               Action        Parse the raw packet into structured data
Step 2  verify_checksum     PassFail      XOR checksum must match
Step 3  measure_voltage     NumericLimit  Must be in [3.0, 3.6] V
Step 4  measure_temperature NumericLimit  Must be in [-10.0, 60.0] °C
Step 5  measure_rssi        NumericLimit  Must be in [-90.0, 0.0] dBm
Step 6  check_status_flags  PassFail      Bit 0 of status flags must be set
Step 7  cleanup             Action        Release resources
```

---

## Setup and usage

### Prerequisites

```bash
make install
```

Installs `cmake`, `g++`, and `libgtest-dev` via apt. Requires sudo on first run.

### Build

```bash
make build
```

Runs CMake and compiles two binaries into `build/`:
- `test_sequencer` — the main sequence executable
- `run_tests` — the GoogleTest suite

> **Why CMake and not a plain Makefile?**
> C++ projects require a compilation step that needs to resolve header paths, linker flags, and external library locations (GoogleTest in this case). CMake handles all of this portably across operating systems. The `Makefile` in the project root is a convenience wrapper — `make build` just calls CMake internally.

### Run the sequence

```bash
make run
```

Executes the full telemetry verification sequence. The HTML report is saved to `reports/report_<timestamp>.html`.

Expected console output:

```
==============================================
  Test Sequencer — Telemetry Verification
==============================================

  Running sequence: Telemetry Packet Verification
  Step                           Type           Value        Result
  ──────────────────────────────────────────────────────────────────
    Parsed packet #42
  setup                          Action         OK           PASS
  verify_checksum                PassFail       true         PASS
  measure_voltage                NumericLimit   3.3100       PASS
  measure_temperature            NumericLimit   24.5000      PASS
  measure_rssi                   NumericLimit   -65.0000     PASS
  check_status_flags             PassFail       true         PASS
    Resources released.
  cleanup                        Action         OK           PASS

==================================================
  SEQUENCE : Telemetry Packet Verification
  TOTAL    : 7  |  PASSED : 7  |  FAILED : 0
  OVERALL  : PASS
==================================================

  HTML report saved: reports/report_20260521_135711.html
```

### Run the tests

```bash
make test
```

Expected output:

```
[==========] Running 11 tests from 2 test suites.
[----------] 5 tests from TelemetryParser
[ OK ] TelemetryParser.ParsesValidPacket
[ OK ] TelemetryParser.ValidChecksumPasses
[ OK ] TelametryParser.CorruptedChecksumFails
[ OK ] TelemetryParser.ShortPacketThrows
[ OK ] TelemetryParser.NegativeTemperatureRoundtrip
[----------] 6 tests from Sequencer
[ OK ] Sequencer.AllStepsPassOnValidPacket
[ OK ] Sequencer.NumericLimitFailsWhenOutOfRange
[ OK ] Sequencer.StopOnFailHaltsSequence
[ OK ] Sequencer.UnregisteredFunctionBecomesError
[ OK ] Sequencer.ExceptionBecomesErrorStep
[ OK ] Sequencer.EmptySequencePasses
[  PASSED  ] 11 tests.
```

### Clean

```bash
make clean
```

---

## Sample report

The sequencer generates an HTML report after every run, saved to `reports/report_<timestamp>.html`.

![Sample report](docs/report_sample.png)

> To generate the report yourself, run `make run` and open the file created in `reports/`.

---

## Test coverage

Tests are organized in the same three levels used in safety-critical software verification (DO-178B/C):

**Unit tests — `TelemetryParser` in isolation**
- Valid packet parses correctly (all fields match expected values)
- Valid checksum passes verification
- Corrupted checksum is detected
- Short packet raises exception
- Negative temperature encodes and decodes correctly (signed arithmetic)

**Integration tests — `Sequencer` with real code modules**
- All steps pass on a valid packet
- NumericLimit step fails when measured value is outside range
- `stop_on_fail` mode halts the sequence after the first failure
- Unregistered function name produces an Error step (not a crash)
- Exception thrown inside a code module produces an Error step

**Edge cases**
- Empty sequence completes with PASS status

---

## Key design decisions

### stop_on_fail mode
The `Sequencer` constructor accepts a `stop_on_fail` flag. When `true`, the sequence halts immediately after the first failed or errored step — matching TestStand's "Stop on Failure" option. When `false`, all steps run regardless of previous failures, which is useful for diagnostic sequences where you want a complete picture of all failures at once.

### Exception handling per step
If a code module throws an exception, the sequencer catches it, marks the step as `Error` (distinct from `Failed`), records the exception message, and continues or stops depending on `stop_on_fail`. This mirrors TestStand's behavior: unhandled exceptions in Code Modules become Error steps in the report, not crashes of the entire test executive.

### JSON parsing without external dependencies
The sequence loader parses the JSON file using only the C++ standard library, with no external JSON parser dependency. This keeps the project self-contained. In a production system you would use a library such as nlohmann/json.

---

## Relation to NI TestStand

When using NI TestStand in a real project, the workflow is:

1. Open TestStand, create a sequence file (`.seq`), add steps with their types and limits
2. For each step, point it to a Code Module — a function in a DLL compiled from C++, or a Python script
3. Run the sequence from TestStand; it calls your functions, evaluates results, and generates the report automatically

This project makes that same architecture explicit in code. The `Sequencer` class is the process model, the JSON file is the sequence file, and the lambdas registered in `main.cpp` are the Code Modules. Understanding how each layer works independently makes it straightforward to integrate this kind of code into a real TestStand environment.

---

## Author

Diego Velázquez · [LinkedIn](https://linkedin.com/in/diegovelazquezortuno) · [GitHub](https://github.com/dvo18)