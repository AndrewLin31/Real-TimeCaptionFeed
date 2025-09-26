#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <filesystem>
#include "eventHandler/eventHandler.h"
#include "logging/logging.h"

static void printHelp(){
    std::cout << "Available commands:\n";
    std::cout << "  assemble --in <file>   Parse <file> and write output.txt\n";
    std::cout << "  help                   Show this help text\n";
    std::cout << "  log-level [level]      Show or set log level (error,warn,info,debug)\n";
    std::cout << "  run-tests | tests       Build and run the test suite (requires make)\n";
    std::cout << "  exit | quit            Exit the program\n";
}

int main(int argc, char* argv[]) {
    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        if (a == "--log-level") {
            if (i + 1 < argc) {
                g_log_level = parseLogLevel(argv[i + 1]);
                ++i; // consume value
            } else {
                logMsg(LogLevel::ERROR, "Missing value for --log-level; expected one of: error,warn,info,debug");
            }
        }
        // add other global flags here (e.g., --quiet, --no-color, --log-file ...)
    }

    EventHandler handler;

    // If arguments were passed, support the original CLI mode
    // Usage: assemble --in <file> [--out <file>] [--stdout]
    if (argc >= 4 && std::string(argv[1]) == "assemble" && std::string(argv[2]) == "--in") {
        std::string infile = argv[3];
        std::string outfile = "output.txt";
        bool toStdout = false;
        // scan for optional flags
        for (int i = 4; i < argc; ++i) {
            std::string a = argv[i];
            if (a == "--out" && i + 1 < argc) {
                outfile = argv[i + 1];
                ++i;
            } else if (a == "--stdout") {
                toStdout = true;
            }
        }

        logMsg(LogLevel::INFO, "Reading from: " + infile);
        auto events = handler.readEventsJson(infile);
        if (toStdout) {
            handler.writeEventsToStream(std::cout, events);
        } else {
            handler.writeEventsToTxt(outfile, events);
            logMsg(LogLevel::INFO, "Wrote " + outfile);
        }
        return 0;
    }

    // CLI
    std::cout << "Real-Time Caption Feed CLI (type 'help' for commands)" << std::endl;
    std::string line;
    while (true) {
        std::cout << "> ";
        if (!std::getline(std::cin, line)) break; // EOF

        std::istringstream iss(line);
        std::string cmd;
        if (!(iss >> cmd)) continue; // empty

        if (cmd == "exit" || cmd == "quit") {
            break;
        } else if (cmd == "help") {
            printHelp();
        } else if (cmd == "log-level") {
            std::string lvl;
            if (!(iss >> lvl)) {
                // show current
                std::string current = (g_log_level == LogLevel::ERROR) ? "error" :
                                      (g_log_level == LogLevel::WARN) ? "warn" :
                                      (g_log_level == LogLevel::INFO) ? "info" : "debug";
                logMsg(LogLevel::INFO, std::string("Current log level: ") + current);
            } else {
                // set new
                g_log_level = parseLogLevel(lvl);
                logMsg(LogLevel::INFO, std::string("Set log level to: ") + lvl);
            }
        } else if (cmd == "assemble") {
            std::string flag;
            if (!(iss >> flag) || flag != "--in") {
                logMsg(LogLevel::ERROR, "Usage: assemble --in <file>");
                continue;
            }
            std::string infile;
            if (!(iss >> infile)) {
                logMsg(LogLevel::ERROR, "Usage: assemble --in <file>");
                continue;
            }

            try {
                logMsg(LogLevel::INFO, "Reading from: " + infile);
                auto events = handler.readEventsJson(infile);
                handler.writeEventsToTxt("output.txt", events);
                logMsg(LogLevel::INFO, "Wrote output.txt with " + std::to_string(events.size()) + " events");
            } catch (const std::exception &ex) {
                logMsg(LogLevel::ERROR, ex.what());
            }
        } else if (cmd == "run-tests" || cmd == "tests") {
            // Build & run the single test file without using make.
            logMsg(LogLevel::INFO, "Building and running tests...");
            std::filesystem::path p = std::filesystem::current_path();
            bool found = false;
            for (int i = 0; i < 6; ++i) {
                if (std::filesystem::exists(p / "tests" / "eventHandlerTest.cpp") &&
                    std::filesystem::exists(p / "src" / "eventHandler" / "eventHandler.cpp")) {
                    found = true;
                    break;
                }
                if (!p.has_parent_path()) break;
                p = p.parent_path();
            }
            if (!found) {
                logMsg(LogLevel::ERROR, "Could not locate project root (tests/ and src/ not found from current directory)");
            } else {
                std::filesystem::create_directories(p / "build");
                std::string tests_cpp = (p / "tests" / "eventHandlerTest.cpp").string();
                std::string handler_cpp = (p / "src" / "eventHandler" / "eventHandler.cpp").string();
                std::string out_bin = (p / "build" / "eventHandlerTest.exe").string();
                std::string include_src = (p / "src").string();
                std::string include_third = (p / "src" / "third_party").string();
                std::string include_eh = (p / "src" / "eventHandler").string();
                std::string cmdline = "g++ -g -std=c++17 -I\"" + include_src + "\" -I\"" + include_third + "\" -I\"" + include_eh + "\" \"" + tests_cpp + "\" \"" + handler_cpp + "\" -o \"" + out_bin + "\"";
                int rc = system(cmdline.c_str());
                if (rc != 0) {
                    logMsg(LogLevel::ERROR, "Build failed (see compiler output)");
                } else {
                    // Run the test binary with project root as working directory so tests' relative paths resolve.
                    std::string runCmd = std::string("cd /d \"") + p.string() + "\" && \"" + out_bin + "\"";
                    int r = system(runCmd.c_str());
                    if (r == 0) logMsg(LogLevel::INFO, "Tests (no make) completed successfully");
                    else logMsg(LogLevel::ERROR, std::string("Tests failed (exit code: ") + std::to_string(r) + ")");
                }
            }
        } else {
            logMsg(LogLevel::ERROR, "Unknown command: '" + cmd + "' (type 'help')");
        }
    }

    logMsg(LogLevel::INFO, "Goodbye");
    return 0;
}
