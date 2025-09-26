#include <iostream>
#include <fstream>
#include <unordered_map>
#include <algorithm>
#include <cctype>
#include "eventHandler.h"
#include "../logging/logging.h"

bool EventHandler::isValidEvent(const event &event) {
    // Require at minimum an utterance_id and a non-negative sequence number and a known type
    if (event.utterance_id.empty()) return false;
    if (event.seq < 0) return false;
    if (!(event.type == PARTIAL || event.type == FINAL)) return false;
    // text may be empty (empty hypothesis)
    return true;
}

void EventHandler::cleanEvents(std::vector<event> &events) {
    std::vector<event> uniqueEvents;
    std::unordered_map<std::string, event> eventIdMap; // Maps utterance_id to last event

    for (const auto &ev : events) 
    {
        auto lastEv = eventIdMap.find(ev.utterance_id);

        if (lastEv != eventIdMap.end() && lastEv->second.type == FINAL)
        {
            continue;
        }

        if ((lastEv == eventIdMap.end() || ev.seq > lastEv->second.seq) && isValidEvent(ev))
        {
            uniqueEvents.push_back(ev);
            eventIdMap[ev.utterance_id] = ev;
        }
    }

    events = uniqueEvents;
}

// Turns a parsed JSON struct into an event struct
event EventHandler::createEvent(const nlohmann::json &j) {
    event ev;
    ev.utterance_id = "";
    ev.seq = -1;
    ev.type = NULLTYPE;
    ev.text.clear();

    if (j.contains("utterance_id") && j["utterance_id"].is_string()) ev.utterance_id = j.at("utterance_id").get<std::string>();
    if (j.contains("seq") && j["seq"].is_number_integer()) ev.seq = j.at("seq").get<int>();
    if (j.contains("type") && j["type"].is_string()) {
        std::string t = j.at("type").get<std::string>();
        std::transform(t.begin(), t.end(), t.begin(), [](unsigned char c){ return std::tolower(c); });
        if (t == "partial") ev.type = PARTIAL;
        else if (t == "final") ev.type = FINAL;
    }
    if (j.contains("text") && j["text"].is_string()) ev.text = j.at("text").get<std::string>();

    return ev;
}

std::vector<event> EventHandler::readEventsJson(const std::string &path) const {
    std::vector<event> out;
    std::ifstream in(path);
    if (!in) throw std::runtime_error("Cannot open file: " + path);

    std::string line;
    while (std::getline(in, line)) {
        if (line.find_first_not_of(" \t\r\n") == std::string::npos) continue; // skip blank lines

        try {
            nlohmann::json j = nlohmann::json::parse(line);
            logMsg(LogLevel::DEBUG, "Parsed JSON: " + j.dump());

            event ev = createEvent(j);
            logMsg(LogLevel::DEBUG, "Created event: \nUtterance ID: " + ev.utterance_id + 
                                    "\nSeq: " + std::to_string(ev.seq) + 
                                    "\nType: " + (ev.type == PARTIAL ? "PARTIAL" : ev.type == FINAL ? "FINAL" : "NULLTYPE") + 
                                    "\nText: " + ev.text);
            if (!isValidEvent(ev)) continue;
            
            out.push_back(ev);
            logMsg(LogLevel::DEBUG, "Valid event, adding to list.");

        } catch (const std::exception &ex) {
            logMsg(LogLevel::ERROR, std::string("Failed to parse line as JSON: ") + line);
        }
    }

    return out;
}

void EventHandler::writeEventsToTxt(const std::string &path, const std::vector<event> &events) const {
    // Delegate to the stream-based writer
    std::ofstream out(path);
    if (!out) {
        logMsg(LogLevel::ERROR, "Cannot open file for writing: " + path);
        return;
    }
    writeEventsToStream(out, events);
    out.close();
}

void EventHandler::writeEventsToStream(std::ostream &os, const std::vector<event> &events) const {
    std::vector<event> copy = events;
    cleanEvents(copy);

    for (const auto &ev : copy) {
        std::string normLine;
        if (ev.type == PARTIAL) normLine += "UPDATE";
        else if (ev.type == FINAL) normLine += "COMMIT";
        normLine += " " + ev.utterance_id;
        normLine += " " + ev.text;
        // Write to provided stream (caller may pass std::cout)
        os << normLine << "\n";
        // Also log at debug level (avoid INFO which can be noisy)
        logMsg(LogLevel::DEBUG, std::string("EMIT: ") + normLine);
    }
}

void EventHandler::processStream(std::istream &in, std::ostream &out) const {
    // Maintain per-utterance last seq and final-lock state
    struct state { int lastSeq = -1; bool finalSeen = false; };
    std::unordered_map<std::string, state> states;

    std::string line;
    while (std::getline(in, line)) {
        if (line.find_first_not_of(" \t\r\n") == std::string::npos) continue;
        try {
            nlohmann::json j = nlohmann::json::parse(line);
            event ev = createEvent(j);
            if (!isValidEvent(ev)) continue;

            auto &st = states[ev.utterance_id];
            // final-lock: ignore events after a FINAL
            if (st.finalSeen) continue;
            if (ev.seq > st.lastSeq) {
                // accept
                st.lastSeq = ev.seq;
                if (ev.type == FINAL) st.finalSeen = true;
                // emit immediately
                if (ev.type == PARTIAL) out << "UPDATE " << ev.utterance_id << " " << ev.text << "\n";
                else if (ev.type == FINAL) out << "COMMIT " << ev.utterance_id << " " << ev.text << "\n";
                out.flush();
            } else {
                // ignore out-of-order (lower/equal seq) as per policy
                continue;
            }
        } catch (const std::exception &ex) {
            // skip malformed lines
            logMsg(LogLevel::DEBUG, std::string("Skipping malformed line: ") + ex.what());
        }
    }
}
