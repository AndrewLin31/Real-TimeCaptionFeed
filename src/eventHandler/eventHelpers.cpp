#include "eventHelpers.h"
#include "../logging/logging.h"

#define MODULE "EVENT_HELPERS"

event createEvent(const nlohmann::json &j) {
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

    logMsg(MODULE, LogLevel::LOG_DEBUG, "Created event: \nUtterance ID: " + ev.utterance_id + 
                            "\nSeq: " + std::to_string(ev.seq) + 
                            "\nType: " + (ev.type == PARTIAL ? "PARTIAL" : ev.type == FINAL ? "FINAL" : "NULLTYPE") + 
                            "\nText: " + ev.text);

    return ev;
}

std::string createOutputLine(const event &event) {
    std::string normLine;

    if (event.type == PARTIAL) normLine += "UPDATE";
    else if (event.type == FINAL) normLine += "COMMIT";
    normLine += " " + event.utterance_id;
    normLine += " " + event.text;

    logMsg(MODULE, LogLevel::LOG_DEBUG, std::string("EMIT: ") + normLine);
    return normLine;
}

bool isValidEvent(const event &event) {
    // Require at minimum an utterance_id and a positive sequence number and a known type
    if (event.utterance_id.empty()) return false;
    if (event.seq <= 0) return false;  // Sequence numbers must be positive (start from 1)
    if (!(event.type == PARTIAL || event.type == FINAL)) return false;
    // text may be empty (empty hypothesis)
    return true;
}
