#include <sstream>
#include <filesystem>
#include "cli.h"
#include "../logging/logging.h"
#include "../server/server.h"
#include "../server/streamServer.h"

#define MODULE "CLI"

void cli::printHelp() {
    std::cout << "Available commands:\n";
    std::cout << "  " << CLIConstants::ASSEMBLE_CMD << " " << CLIConstants::INPUT_FLAG << " <file>   Parse <file> and write " << CLIConstants::DEFAULT_OUTPUT << "\n";
    std::cout << "  help                   Show this help text\n";
    std::cout << "  log-level [level]      Show or set log level (error,warn,info,debug)\n";
    std::cout << "  run-tests | tests      Build and run the test suite (requires make)\n";
    std::cout << "  start-server | server  Start the socket server (if not already running)\n";
    std::cout << "  stop-server | stop     Stop the socket server (if running)\n";
    std::cout << "  exit | quit            Exit the program\n";
}

bool cli::handleAssemble(const int &argc, char* argv[], FileEventHandler &handler) {
    // If arguments were passed, support the original CLI mode
    // Usage: assemble --in <file> [--out <file>]
    if (argc >= CLIConstants::MIN_ASSEMBLE_ARGS && 
        std::string(argv[CLIConstants::CMD_INDEX]) == CLIConstants::ASSEMBLE_CMD && 
        std::string(argv[CLIConstants::FLAG_INDEX]) == CLIConstants::INPUT_FLAG) {
        
        std::string infile = argv[CLIConstants::INPUT_FILE_INDEX];
        std::string outfile = CLIConstants::DEFAULT_OUTPUT;

        // scan for optional flags
        for (int i = CLIConstants::ADDITIONAL_ARGS_START; i < argc; ++i) {
            std::string a = argv[i];
            if (a == CLIConstants::OUTPUT_FLAG && i + 1 < argc) {
                outfile = argv[i + 1];
                ++i;
            }
        }

        logMsg(MODULE, LogLevel::LOG_INFO, "Reading from: " + infile);
        handler.readEventsFromFile(infile);

        handler.writeEventsToFile(outfile);
        logMsg(MODULE, LogLevel::LOG_INFO, "Wrote " + outfile);
        
        return true;
    }

    return false;
}

// New overload to handle "assemble" command from interactive CLI
bool cli::handleAssemble(std::istringstream &iss) {
    std::string flag;
    if (!(iss >> flag) || flag != CLIConstants::INPUT_FLAG) {
        logMsg(MODULE, LogLevel::LOG_ERROR, "Usage: assemble " + CLIConstants::INPUT_FLAG + " <file>");
        return false;
    }
    std::string infile;
    if (!(iss >> infile)) {
        logMsg(MODULE, LogLevel::LOG_ERROR, "Usage: assemble " + CLIConstants::INPUT_FLAG + " <file>");
        return false;
    }

    try {
        logMsg(MODULE, LogLevel::LOG_INFO, "Reading from: " + infile);
        FileEventHandler handler = getHandler();
        handler.readEventsFromFile(infile);
        handler.writeEventsToFile(CLIConstants::DEFAULT_OUTPUT);
    } catch (const std::exception &ex) {
        logMsg(MODULE, LogLevel::LOG_ERROR, ex.what());
    }
    return true;
}

void cli::setLog(std::istringstream &iss) {
    std::string lvl;
    if (!(iss >> lvl)) {
        // show current
        std::string current = (g_log_level == LogLevel::LOG_ERROR) ? "error" :
                              (g_log_level == LogLevel::LOG_WARN) ? "warn" :
                              (g_log_level == LogLevel::LOG_INFO) ? "info" : "debug";
        logMsg(MODULE, LogLevel::LOG_INFO, std::string("Current log level: ") + current);
    } else {
        // set new
        g_log_level = parseLogLevel(lvl);
        logMsg(MODULE, LogLevel::LOG_INFO, std::string("Set log level to: ") + lvl);
    }
}

void cli::runTests() {
    // Build & run the single test file without using make.
    logMsg(MODULE, LogLevel::LOG_INFO, "Building and running tests...");
    std::filesystem::path p = std::filesystem::current_path();
    bool found = false;
    for (int i = 0; i < CLIConstants::MAX_PARENT_DIR_SEARCHES; ++i) {
        if (std::filesystem::exists(p / "tests" / "eventHandlerTest.cpp") &&
            std::filesystem::exists(p / "src" / "eventHandler" / "eventHandler.cpp")) {
            found = true;
            break;
        }
        if (!p.has_parent_path()) break;
        p = p.parent_path();
    }
    if (!found) {
        logMsg(MODULE, LogLevel::LOG_ERROR, "Could not locate project root (tests/ and src/ not found from current directory)");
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
            logMsg(MODULE, LogLevel::LOG_ERROR, "Build failed (see compiler output)");
        } else {
            // Run the test binary with project root as working directory so tests' relative paths resolve.
            std::string runCmd = std::string("cd /d \"") + p.string() + "\" && \"" + out_bin + "\"";
            int r = system(runCmd.c_str());
            if (r == 0) logMsg(MODULE, LogLevel::LOG_INFO, "Tests (no make) completed successfully");
            else logMsg(MODULE, LogLevel::LOG_ERROR, std::string("Tests failed (exit code: ") + std::to_string(r) + ")");
        }
    }
}

void cli::runCli() {
    handleAssemble(getArgc(), getArgv(), getHandler());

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
            setLog(iss);
        } else if (cmd == CLIConstants::ASSEMBLE_CMD) {
            if (!handleAssemble(iss)) {
                logMsg(MODULE, LogLevel::LOG_ERROR, "Failed to handle assemble command");
            }
        } else if (cmd == "run-tests" || cmd == "tests") {
            runTests();
        } else if (cmd == "start-server" || cmd == "server") {
            runSocketServer();
        } else if (cmd == "stop-server" || cmd == "stop") {
            stopSocketServer();
        } else {
            logMsg(MODULE, LogLevel::LOG_ERROR, "Unknown command: '" + cmd + "' (type 'help')");
        }
    }

    logMsg(MODULE, LogLevel::LOG_INFO, "Goodbye");
}

void cli::runSocketServer() {
    if (serverRunning.load()) {
        logMsg(MODULE, LogLevel::LOG_WARN, "Server already running");
        return;
    }
    
    // Create the StreamServer instance
    streamServer = std::make_unique<StreamServer>();
    
    serverThread = std::thread([this]() {
        streamServer->start(); // This should check atomic flags for shutdown
    });
    
    serverRunning.store(true);
    logMsg(MODULE, LogLevel::LOG_INFO, "Stream server started in background");
}

void cli::stopSocketServer() {
    if (!serverRunning.load()) {
        logMsg(MODULE, LogLevel::LOG_WARN, "Server not running");
        return;
    }
    
    // Signal server to shutdown
    if (streamServer) {
        streamServer->stop();
    }
    
    // Wait for thread to finish
    if (serverThread.joinable()) {
        serverThread.join();
    }
    
    // Clean up the server instance
    streamServer.reset();
    
    serverRunning.store(false);
    logMsg(MODULE, LogLevel::LOG_INFO, "Stream server stopped");
}
