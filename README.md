## Project build & usage
======================

This project is a small C++17 utility that parses JSONL event streams, applies simple reduction rules, and writes a normalized text representation. The repository includes a Makefile and a Catch2-based test suite.

Supported toolchains / platforms
--------------------------------
- Windows (MSYS2 / Mingw-w64): g++ from MSYS2/mingw64 (recommended)
- Linux / macOS: any recent g++ / clang++ with C++17 support

## Dependencies
------------
- JSON for Modern C++ (nlohmann::json) — vendored single-header under 'src/third_party/json.hpp' (version used: 3.11.2)
- Catch2 single-header (vendored) for unit tests under 'src/third_party/catch.hpp'

## Build system
------------
The project uses a simple Makefile. The Makefile builds the main program and the test binary. The provided VS Code tasks call 'make' by default.

Recommended toolchain (Windows/MSYS2)
------------------------------------
1. Install MSYS2: https://www.msys2.org/
2. In an MSYS2 MinGW64 shell run:

	pacman -Syu
	 pacman -S mingw-w64-x86_64-toolchain

3. Use the MinGW64 shell (so that g++ from 'mingw64/bin' is on the PATH). The tasks/Makefile in this repo are written with MinGW/g++ in mind.

## Quick build and run (posix / msys)
---------------------------------
In the repository root:

	make

This builds the test runner (output/tests.exe on Windows) and the primary program (if configured in the Makefile). To only run the tests (after build):

	make tests

## Run the CLI program (example):

	# parse file and write output.txt
	./output/captions.exe assemble --in tests/json/input_a.jsonl
    or
    ./output/captions assemble --in tests/json/input_a.jsonl

On Windows (MSYS2) the binary is 'output\captions.exe' and the commands can be run in the MinGW64 shell.

## How the tests work
------------------
- Unit tests are implemented using Catch2 (single-header) and are located under 'tests/'.
- The 'make tests' target builds 'output/tests.exe' and runs it. The integration test compares produced outputs against the expected results files in 'tests/expectedOutputs/'.

## Design notes & key invariants
-----------------------------
This section gives a concise reference for maintainers and reviewers. It documents the data model, the invariants the implementation relies on, and trade-offs to consider.

### Event Data
- event: a plain struct with fields: 'utterance_id' (string), 'seq' (integer), 'type' ("partial" | "final"), and 'text' (string).

### Core invariants
- Monotonic sequence per utterance: for a given 'utterance_id', only events with strictly increasing 'seq' are considered to update state.
- Final-lock: once an event with 'type == FINAL' is accepted for an 'utterance_id', further events with that same id are ignored.
- Deterministic reduction: cleaning/reduction is deterministic and preserves the order of the accepted events as originally encountered.

### Error handling
- JSONL is parsed line-by-line. A parse error for a single line is logged and skipped (processing continues for the rest of the file).
- Events missing required fields (for example, 'utterance_id' or 'seq') are treated as invalid and ignored. Consider stricter validation if your input sources are untrusted.

### Performance & memory model
- The current implementation reads the file into a vector of 'event' and then runs a cleaning pass. This is simple and fast for small-to-medium files.
- For very large or unbounded streams, use a streaming/visitor API to avoid buffering the entire input in memory.

### Public API contract
- 'readEventsJson(path) -> vector<event>'
	- Throws only on file open failures. Skips malformed lines.
- 'writeEventsToTxt(path, events)'
	- Calls 'cleanEvents' internally to ensure deterministic output. Writes 'UPDATE'/'COMMIT' lines as described.

### Notes
- If you need to reuse 'utterance_id' values or implement alternate FINAL semantics (grace periods, later overrides), add an explicit policy (and tests) rather than changing the current silent behavior.
- For interactive/repl usage, consider adding a 'load(path)' + 'getClean()' cache API instead of implicit mutable members.

### Recommended tests to add
- Out-of-order arrival (higher seq first, lower seq later) and expected acceptance/drop behavior.
- Duplicate seq numbers for the same utterance.
- Multiple FINAL events and whether later FINALs override earlier ones (if you change policy).
- Missing fields and malformed JSON lines.

The goal of these invariants is clarity: the code intentionally favors deterministic, easy-to-test behavior over more complex heuristics. If you want a different policy (for example, allow late corrections after FINAL), add that as an explicit feature with tests.

## Known limitations
-----------------
- Utterance IDs cannot be reused after a 'FINAL'; reusing IDs requires an explicit policy (not implemented).
- The 'EventHandler' class is intentionally stateless right now (parsing returns a vector). If you want cached 'rawEvents' and 'cleanEvents' members, see the suggestions in the code comments / issue tracker.
- Tests are intentionally concise; there is room to add more unit tests for edge cases.
- I did not have enough time to investigate why Unit test numbers are different between make tests and the "tests" command have different number of tests.

