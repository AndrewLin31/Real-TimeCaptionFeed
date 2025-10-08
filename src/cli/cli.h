#ifndef CLI_H
#define CLI_H

#include <atomic>
#include <iostream>
#include <string>
#include <thread>
#include <memory>
#include <nlohmann/json.hpp>
#include "../eventHandler/eventTypes.h"
#include "../eventHandler/fileEventHandler.h"
#include "../server/streamServer.h"

class cli {
public:
    cli(const int &argc, char* argv[]) : myArgc(argc), myArgv(argv) {}
    ~cli() = default;

    void runCli();

private:
    std::atomic<bool> serverRunning{false};
    std::thread serverThread;
    std::unique_ptr<StreamServer> streamServer;

    int myArgc;
    char** myArgv;
    FileEventHandler myHandler;

    int getArgc() const { return myArgc; }
    char** getArgv() const { return myArgv; }
    FileEventHandler& getHandler() { return myHandler; }
    static void printHelp();
    bool handleAssemble(const int &argc, char* argv[], FileEventHandler &handler);
    bool handleAssemble(std::istringstream &iss);
    void setLog(std::istringstream &iss);
    void runTests();
    void runSocketServer();
    void stopSocketServer();
};

#endif // CLI_H
