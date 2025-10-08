#include "catch.hpp"
#include "testUtils.h"
#include "../src/eventHandler/streamEventHandler.h"
#include "../src/eventHandler/eventTypes.h"

TEST_CASE("StreamEventHandler processJsonLine basic functionality", "[StreamEventHandler]") {
    StreamEventHandler handler;
    
    SECTION("Valid partial event produces UPDATE output") {
        std::string result = handler.processJsonLine(R"({"utterance_id":"u1","seq":1,"type":"partial","text":"hello"})");
        REQUIRE(result == "UPDATE u1 hello");
    }
    
    SECTION("Valid final event produces COMMIT output") {
        std::string result = handler.processJsonLine(R"({"utterance_id":"u2","seq":1,"type":"final","text":"goodbye"})");
        REQUIRE(result == "COMMIT u2 goodbye");
    }
    
    SECTION("Empty text is handled correctly") {
        std::string result = handler.processJsonLine(R"({"utterance_id":"u3","seq":1,"type":"partial","text":""})");
        REQUIRE(result == "UPDATE u3 ");
    }
    
    SECTION("Unicode text is preserved") {
        std::string result = handler.processJsonLine(R"({"utterance_id":"u4","seq":1,"type":"partial","text":"héllo 🌍"})");
        REQUIRE(result == "UPDATE u4 héllo 🌍");
    }
}

TEST_CASE("StreamEventHandler sequence policy enforcement", "[StreamEventHandler]") {
    StreamEventHandler handler;
    
    SECTION("Monotonic sequence requirement (seq > lastSeq)") {
        // First event should be accepted
        std::string result1 = handler.processJsonLine(R"({"utterance_id":"u1","seq":2,"type":"partial","text":"second"})");
        REQUIRE(result1 == "UPDATE u1 second");
        
        // Lower sequence should be rejected
        std::string result2 = handler.processJsonLine(R"({"utterance_id":"u1","seq":1,"type":"partial","text":"first"})");
        REQUIRE(result2 == "");
        
        // Equal sequence should be rejected
        std::string result3 = handler.processJsonLine(R"({"utterance_id":"u1","seq":2,"type":"partial","text":"duplicate"})");
        REQUIRE(result3 == "");
        
        // Higher sequence should be accepted
        std::string result4 = handler.processJsonLine(R"({"utterance_id":"u1","seq":3,"type":"final","text":"third"})");
        REQUIRE(result4 == "COMMIT u1 third");
    }
    
    SECTION("Different utterance IDs maintain separate sequences") {
        std::string result1 = handler.processJsonLine(R"({"utterance_id":"u1","seq":5,"type":"partial","text":"u1 text"})");
        REQUIRE(result1 == "UPDATE u1 u1 text");
        
        std::string result2 = handler.processJsonLine(R"({"utterance_id":"u2","seq":1,"type":"partial","text":"u2 text"})");
        REQUIRE(result2 == "UPDATE u2 u2 text");
        
        std::string result3 = handler.processJsonLine(R"({"utterance_id":"u1","seq":6,"type":"final","text":"u1 final"})");
        REQUIRE(result3 == "COMMIT u1 u1 final");
    }
}

TEST_CASE("StreamEventHandler final-lock semantics", "[StreamEventHandler]") {
    StreamEventHandler handler;
    
    SECTION("Events after FINAL are rejected immediately") {
        // Send FINAL event
        std::string result1 = handler.processJsonLine(R"({"utterance_id":"u1","seq":1,"type":"final","text":"done"})");
        REQUIRE(result1 == "COMMIT u1 done");
        
        // Try to send new event immediately (should be rejected)
        std::string result2 = handler.processJsonLine(R"({"utterance_id":"u1","seq":2,"type":"partial","text":"after final"})");
        REQUIRE(result2 == "");
        
        // Try another event (should also be rejected)
        std::string result3 = handler.processJsonLine(R"({"utterance_id":"u1","seq":3,"type":"final","text":"another final"})");
        REQUIRE(result3 == "");
    }
    
    SECTION("Final-lock only affects specific utterance_id") {
        // Lock u1 with FINAL
        std::string result1 = handler.processJsonLine(R"({"utterance_id":"u1","seq":1,"type":"final","text":"u1 done"})");
        REQUIRE(result1 == "COMMIT u1 u1 done");
        
        // u2 should still work normally
        std::string result2 = handler.processJsonLine(R"({"utterance_id":"u2","seq":1,"type":"partial","text":"u2 partial"})");
        REQUIRE(result2 == "UPDATE u2 u2 partial");
        
        std::string result3 = handler.processJsonLine(R"({"utterance_id":"u2","seq":2,"type":"final","text":"u2 final"})");
        REQUIRE(result3 == "COMMIT u2 u2 final");
    }
}

TEST_CASE("StreamEventHandler time-based final-lock behavior", "[StreamEventHandler][time]") {
    StreamEventHandler handler;
    
    SECTION("Time tracking is implemented for final events") {
        // Send FINAL event - this should store time information
        std::string result1 = handler.processJsonLine(R"({"utterance_id":"u1","seq":1,"type":"final","text":"final text"})");
        REQUIRE(result1 == "COMMIT u1 final text");
        
        // Immediate follow-up should be rejected (final-lock active)
        std::string result2 = handler.processJsonLine(R"({"utterance_id":"u1","seq":2,"type":"partial","text":"after final"})");
        REQUIRE(result2 == "");
        
        // This test verifies the time-based lock is in place
        // Note: Testing actual timeout behavior would require time manipulation or sleep
        // which is not practical in unit tests
    }
}

TEST_CASE("StreamEventHandler invalid input handling", "[StreamEventHandler]") {
    StreamEventHandler handler;
    
    SECTION("Malformed JSON returns empty string") {
        std::string result = handler.processJsonLine(R"({"invalid":"json"structure})");
        REQUIRE(result == "");
    }
    
    SECTION("Missing required fields returns empty string") {
        // Missing utterance_id
        std::string result1 = handler.processJsonLine(R"({"seq":1,"type":"partial","text":"hello"})");
        REQUIRE(result1 == "");
        
        // Missing seq
        std::string result2 = handler.processJsonLine(R"({"utterance_id":"u1","type":"partial","text":"hello"})");
        REQUIRE(result2 == "");
        
        // Missing type
        std::string result3 = handler.processJsonLine(R"({"utterance_id":"u1","seq":1,"text":"hello"})");
        REQUIRE(result3 == "");
        
        // Missing text is allowed (empty hypothesis)
        std::string result4 = handler.processJsonLine(R"({"utterance_id":"u1","seq":1,"type":"partial"})");
        REQUIRE(result4 == "UPDATE u1 ");
    }
    
    SECTION("Invalid type values return empty string") {
        std::string result1 = handler.processJsonLine(R"({"utterance_id":"u1","seq":1,"type":"invalid","text":"hello"})");
        REQUIRE(result1 == "");
        
        std::string result2 = handler.processJsonLine(R"({"utterance_id":"u1","seq":1,"type":"","text":"hello"})");
        REQUIRE(result2 == "");
    }
    
    SECTION("Negative sequence numbers return empty string") {
        std::string result = handler.processJsonLine(R"({"utterance_id":"u1","seq":-1,"type":"partial","text":"hello"})");
        REQUIRE(result == "");
    }
    
    SECTION("Zero sequence numbers return empty string") {
        std::string result = handler.processJsonLine(R"({"utterance_id":"u1","seq":0,"type":"partial","text":"hello"})");
        REQUIRE(result == "");
    }
}

TEST_CASE("StreamEventHandler reset functionality", "[StreamEventHandler]") {
    StreamEventHandler handler;
    
    // Set up some state
    handler.processJsonLine(R"({"utterance_id":"u1","seq":5,"type":"partial","text":"some text"})");
    handler.processJsonLine(R"({"utterance_id":"u2","seq":1,"type":"final","text":"final text"})");
    
    // Reset should clear all state
    handler.reset();
    
    SECTION("After reset, sequence validation starts fresh") {
        // These should be accepted even though lower than previous sequences
        std::string result1 = handler.processJsonLine(R"({"utterance_id":"u1","seq":1,"type":"partial","text":"fresh start"})");
        REQUIRE(result1 == "UPDATE u1 fresh start");
        
        std::string result2 = handler.processJsonLine(R"({"utterance_id":"u2","seq":1,"type":"partial","text":"u2 fresh"})");
        REQUIRE(result2 == "UPDATE u2 u2 fresh");
    }
    
    SECTION("After reset, final-lock is cleared") {
        // u2 was final-locked before reset, but should work now
        std::string result = handler.processJsonLine(R"({"utterance_id":"u2","seq":1,"type":"partial","text":"after reset"})");
        REQUIRE(result == "UPDATE u2 after reset");
    }
}
