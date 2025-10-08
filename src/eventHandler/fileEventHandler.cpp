#include <iostream>
#include <fstream>
#include "fileEventHandler.h"
#include "eventHelpers.h"
#include "../logging/logging.h"

#define MODULE "FILE_EVENT_HANDLER"

void FileEventHandler::processEvents() {

    for (const auto &ev : rawEvents)
    {
        auto lastEv = eventIdMap.find(ev.utterance_id);

        if (lastEv != eventIdMap.end() && lastEv->second.type == FINAL)
        {
            continue;
        }

        if ((lastEv == eventIdMap.end() || ev.seq > lastEv->second.seq) && isValidEvent(ev))
        {
            cleanEvents.push_back(ev);
            eventIdMap[ev.utterance_id] = ev;
        }
    }
}

void FileEventHandler::readEventsFromFile(const std::string &path) {
    std::ifstream in(path);
    if (!in) throw std::runtime_error("Cannot open file: " + path);

    std::string line;
    while (std::getline(in, line)) {
        if (line.find_first_not_of(" \t\r\n") == std::string::npos) continue; // skip blank lines

        try {
            nlohmann::json j = nlohmann::json::parse(line);
            event ev = createEvent(j);
            // Addresses Json
            if (isValidEvent(ev)) {
                addRawEvent(ev);
                logMsg(MODULE, LogLevel::LOG_DEBUG, "Valid event, adding to list.");
            }
        } catch (const std::exception &ex) {
            logMsg(MODULE, LogLevel::LOG_ERROR, std::string("Failed to parse line as JSON: ") + line);
        }
    }
    in.close();
}

void FileEventHandler::writeEventsToFile(const std::string &path) {
    // Delegate to the stream-based writer
    std::ofstream out(path);
    if (!out) {
        logMsg(MODULE, LogLevel::LOG_ERROR, "Cannot open file for writing: " + path);
        return;
    }

    processEvents();

    for (const auto &ev : cleanEvents) {
        std::string normLine = createOutputLine(ev);
        // Write to provided stream (caller may pass std::cout)
        out << normLine << "\n";
        // Also log at debug level (avoid INFO which can be noisy)
        logMsg(MODULE, LogLevel::LOG_DEBUG, std::string("EMIT: ") + normLine);
    }

    out.close();
}

void FileEventHandler::reset() {
    rawEvents.clear();
    cleanEvents.clear();
    eventIdMap.clear();
}
