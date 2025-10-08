## Project build & usage
======================

This project is a Real-Time Caption Feed system built in C++17 that processes JSONL event streams with monotonic sequence validation and final-lock semantics. It supports both file-based batch processing and real-time socket-based streaming. The repository includes a Makefile, comprehensive test suite, and both CLI and server components.

Supported toolchains / platforms
--------------------------------
- Windows (MSYS2 / Mingw-w64): g++ from MSYS2/mingw64 (recommended)
- Linux / macOS: any recent g++ / clang++ with C++17 support

## Dependencies
------------
- JSON for Modern C++ (nlohmann::json) — vendored single-header under 'src/third_party/json.hpp' (version used: 3.11.2)
- Catch2 single-header (vendored) for unit tests under 'src/third_party/catch.hpp'
- Winsock2 (Windows) for socket server functionality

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

### File Processing Mode:
	# parse file and write output.txt
	./output/captions.exe assemble --in tests/json/input_a.jsonl
    or
    ./output/captions assemble --in tests/json/input_a.jsonl

### Interactive CLI Mode:
	# start interactive CLI
	./output/captions.exe
	
	# Available commands in CLI:
	> help                    # Show available commands
	> assemble --in <file>    # Process a file
	> start-server           # Start socket server on port 8081
	> stop-server            # Stop the socket server
	> log-level debug        # Set logging level
	> tests                  # Run test suite
	> exit                   # Exit program

### Socket Server Mode:
	# In CLI, start the server
	> start-server
	
	# Server listens on port 8081 for JSON caption events
	# Clients can send events like:
	# {"utterance_id":"u1","seq":1,"type":"partial","text":"hello"}
	# Server processes and outputs: UPDATE u1 hello

On Windows (MSYS2) the binary is 'output\captions.exe' and the commands can be run in the MinGW64 shell.

## How the tests work
------------------
- Unit tests are implemented using Catch2 (single-header) and are located under 'tests/'.
- The 'make tests' target builds 'output/tests.exe' and runs it. All 8 test cases validate core functionality including streaming, file processing, Unicode handling, and edge cases.
- Integration tests compare produced outputs against expected results files in 'tests/expectedOutputs/'.
- Tests can also be run from the CLI using the 'tests' command.

## Design notes & key invariants
-----------------------------
This section gives a concise reference for maintainers and reviewers. It documents the data model, the invariants the implementation relies on, and trade-offs to consider.

### Architecture Overview
- **FileEventHandler**: Batch processing of JSONL files with persistent state management
- **StreamEventHandler**: Real-time processing of individual JSON events with time-based final-lock semantics
- **StreamServer**: Socket server for real-time caption event processing (inherits from base Server class)
- **CLI**: Interactive command-line interface supporting file processing, server management, and testing

### Event Data
- event: a plain struct with fields: 'utterance_id' (string), 'seq' (integer), 'type' ("partial" | "final"), and 'text' (string).

### Core invariants
- **Monotonic sequence per utterance**: for a given 'utterance_id', only events with strictly increasing 'seq' are considered to update state (seq > lastSeq).
- **Final-lock semantics**: once an event with 'type == FINAL' is accepted for an 'utterance_id', further events with that same id are ignored for 1 minute (configurable timeout).
- **Deterministic reduction**: cleaning/reduction is deterministic and preserves the order of the accepted events as originally encountered.
- **Thread safety**: Server runs in background thread while CLI remains responsive for user commands.

### Error handling
- JSONL is parsed line-by-line. A parse error for a single line is logged and skipped (processing continues for the rest of the file).
- Events missing required fields (for example, 'utterance_id' or 'seq') are treated as invalid and ignored. Consider stricter validation if your input sources are untrusted.

### Performance & memory model
- **File processing**: Reads file into vector of events, then runs cleaning pass. Simple and fast for small-to-medium files.
- **Stream processing**: Processes events individually without buffering entire input. Suitable for real-time, unbounded streams.
- **Socket server**: Handles line-buffering for partial TCP packets, supports both newline-terminated and complete JSON objects.
- **Multithreading**: Server runs in background thread, CLI remains responsive. Uses atomic flags for safe shutdown coordination.
- **Memory efficiency**: StreamEventHandler maintains minimal state (only latest event per utterance_id plus timestamp).

### Public API contract
- **FileEventHandler**:
  - 'readEventsFromFile(path)': Throws only on file open failures. Skips malformed lines.
  - 'writeEventsToFile(path)': Calls 'processEvents' internally to ensure deterministic output.
  - 'reset()': Clears all internal state for reuse.
- **StreamEventHandler**:
  - 'processJsonLine(jsonLine) -> string': Returns formatted output or empty string for filtered events.
  - 'reset()': Clears event map and timestamps.
- **StreamServer**:
  - Inherits from base Server class with socket management.
  - Processes both newline-terminated and complete JSON objects.
  - Outputs to console and optionally sends responses to clients.

### Notes
- **Final-lock timeout**: After a FINAL event, the same utterance_id can be reused after 1 minute (configurable in StreamEventHandler).
- **Socket protocol**: Server accepts JSON events with or without newlines. Complete JSON objects (ending with '}') are processed immediately.
- **Bidirectional communication**: Server can optionally send processed results back to clients via sendResponseToClient().
- **Graceful shutdown**: Server responds to stop commands and safely shuts down background threads.
- **Cross-platform**: Builds on Windows (MSYS2/MinGW), Linux, and macOS with appropriate socket libraries.

### Recommended tests to add
- Stream processing with rapid event sequences and proper buffering.
- Socket server stress testing with multiple concurrent clients.
- Final-lock timeout behavior and utterance_id reuse scenarios.
- CLI command interaction while server is running.
- Network error handling and graceful connection cleanup.
- Cross-platform socket behavior differences.

The goal of these invariants is clarity: the code intentionally favors deterministic, easy-to-test behavior over more complex heuristics. If you want a different policy (for example, allow late corrections after FINAL), add that as an explicit feature with tests.

## Known limitations
-----------------
- **Windows-specific**: Socket server currently uses Winsock2 (Windows-only). Linux/macOS would need POSIX socket adaptation.
- **Single client**: Server handles one client connection at a time. Multiple clients require connection queuing.
- **Memory growth**: Long-running servers may accumulate utterance state. Consider implementing cleanup policies for old utterances.
- **Error recovery**: Network errors require server restart. More robust reconnection handling could be added.
- **Configuration**: Server port (8081) and timeouts are hardcoded. Configuration file support would improve flexibility.
- **Logging**: Log levels work per-module but could benefit from more granular control.

