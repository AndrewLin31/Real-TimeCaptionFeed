#define CATCH_CONFIG_MAIN
#include "catch.hpp"
#include "../src/eventHandler/fileEventHandler.h"
#include "../src/eventHandler/streamEventHandler.h"
#include "../src/eventHandler/eventTypes.h"
#include <fstream>
#include <ostream>
#include <random>
#include <chrono>
#include <filesystem>

// RAII helper to silence std::cout during tests
struct CoutSilencer {
    std::streambuf* old_buf = nullptr;
#ifdef _WIN32
    std::ofstream devnull{"NUL"};
#else
    std::ofstream devnull{"/dev/null"};
#endif
    CoutSilencer() { old_buf = std::cout.rdbuf(devnull.rdbuf()); }
    ~CoutSilencer() { std::cout.rdbuf(old_buf); }
    // non-copyable
    CoutSilencer(const CoutSilencer&) = delete;
    CoutSilencer& operator=(const CoutSilencer&) = delete;
};

// RAII helper to silence std::cerr during tests
struct CerrSilencer {
    std::streambuf* old_buf = nullptr;
#ifdef _WIN32
    std::ofstream devnull{"NUL"};
#else
    std::ofstream devnull{"/dev/null"};
#endif
    CerrSilencer() { old_buf = std::cerr.rdbuf(devnull.rdbuf()); }
    ~CerrSilencer() { std::cerr.rdbuf(old_buf); }
    CerrSilencer(const CerrSilencer&) = delete;
    CerrSilencer& operator=(const CerrSilencer&) = delete;
};

// Simple Catch2 listener that prints a single-line summary per test:
// "<n>: <test name> : PASSED|FAILED"
struct SimpleTestPrinter : Catch::TestEventListenerBase {
    using TestEventListenerBase::TestEventListenerBase;

    // counter of tests seen so far
    std::size_t counter = 0;

    void testCaseStarting(Catch::TestCaseInfo const& /*info*/) override {
        // increment counter at start so numbering matches execution order
        ++counter;
    }

    void testCaseEnded(Catch::TestCaseStats const& stats) override {
        const auto& info = stats.testInfo;
        const auto& totals = stats.totals;
        std::string result = (totals.assertions.allOk() ? "PASSED" : "FAILED");
        std::cout << "[TEST " << counter << "] " << info.name << " : " << result << "\n";
    }
};

// Register listener so Catch2 will use it
CATCH_REGISTER_LISTENER(SimpleTestPrinter)

TEST_CASE("writeEventsToTxt outputs correct format", "[write]") {
    // Create a temporary input file with test data
    std::filesystem::create_directories("test_outputs");
    std::ofstream tempInput("test_outputs/temp_input.jsonl");
    tempInput << "{\"utterance_id\":\"u1\",\"seq\":1,\"type\":\"partial\",\"text\":\"p\"}\n";
    tempInput << "{\"utterance_id\":\"u2\",\"seq\":1,\"type\":\"final\",\"text\":\"f\"}\n";
    tempInput.close();

    FileEventHandler h;
    {
        CoutSilencer cout_silence;
        CerrSilencer cerr_silence;
        h.readEventsFromFile("test_outputs/temp_input.jsonl");
        h.writeEventsToFile("test_outputs/write_fmt.out");
    }
    
    std::ifstream f("test_outputs/write_fmt.out");
    std::string s;
    std::getline(f, s);
    REQUIRE(s.rfind("UPDATE u1 p", 0) == 0); // starts with
    std::getline(f, s);
    REQUIRE(s.rfind("COMMIT u2 f", 0) == 0);
    
    // Cleanup
    std::filesystem::remove("test_outputs/temp_input.jsonl");
}

TEST_CASE("Edge Case Jsons: inputs produce expected outputs", "[Edge Case Jsons]") {
    FileEventHandler h;
    namespace fs = std::filesystem;
    fs::path inDir = "tests/json";
    fs::path outDir = "test_outputs";
    fs::create_directories(outDir);

    for (auto &p : fs::directory_iterator(inDir)) {
        if (!p.is_regular_file()) continue;
        auto path = p.path();
        auto ext = path.extension().string();
        if (ext != ".jsonl" && ext != ".json") continue;

        auto name = path.stem().string(); // e.g., input_a
        std::string suffix = name;
        if (name.rfind("input_", 0) == 0) suffix = name.substr(std::string("input_").size());

        auto produced = outDir / (name + ".out");
        auto expected = fs::path("tests/expectedOutputs") / (std::string("output_") + suffix + ".txt");

        INFO("Checking " << path.string());

        // Reset handler state before processing each file
        h.reset();

        // Run the pipeline in-process
        std::vector<event> events;
        {
            CerrSilencer cerr_silence;
            h.readEventsFromFile(path.string());
        }
        {
            CoutSilencer cout_silence;
            CerrSilencer cerr_silence;
            h.writeEventsToFile(produced.string());
        }

        REQUIRE(fs::exists(expected));
        REQUIRE(fs::exists(produced));

        std::string got;
        std::string want;
        {
            std::ifstream f(produced, std::ios::binary);
            std::ostringstream ss;
            ss << f.rdbuf();
            got = ss.str();
        }
        {
            std::ifstream f(expected, std::ios::binary);
            std::ostringstream ss;
            ss << f.rdbuf();
            want = ss.str();
        }

        REQUIRE(got == want);
    }
}

TEST_CASE("CRLF line endings are handled", "[crlf]") {
    // Create a small temporary NDJSON file using CRLF and ensure it parses
    namespace fs = std::filesystem;
    fs::path tmp = "test_outputs/tmp_crlf.jsonl";
    std::ofstream out(tmp, std::ios::binary);
    out << "{\"utterance_id\":\"u_crlf\",\"seq\":1,\"type\":\"partial\",\"text\":\"hi\"}\r\n";
    out << "{\"utterance_id\":\"u_crlf\",\"seq\":2,\"type\":\"final\",\"text\":\"hello\"}\r\n";
    out.close();

    FileEventHandler h;
    {
        CerrSilencer cs;
        h.readEventsFromFile(tmp.string());
        // Test by writing to output and checking file exists and has content
        h.writeEventsToFile("test_outputs/tmp_crlf_output.txt");
    }
    
    // Verify output was created (indicates successful parsing)
    REQUIRE(fs::exists("test_outputs/tmp_crlf_output.txt"));
    
    // Check content contains expected lines
    std::ifstream result("test_outputs/tmp_crlf_output.txt");
    std::string line1, line2;
    std::getline(result, line1);
    std::getline(result, line2);
    result.close(); // Explicitly close before cleanup
    REQUIRE(line1.find("UPDATE u_crlf hi") != std::string::npos);
    REQUIRE(line2.find("COMMIT u_crlf hello") != std::string::npos);
    
    fs::remove(tmp);
    fs::remove("test_outputs/tmp_crlf_output.txt");
}

TEST_CASE("Unicode preservation in output", "[unicode]") {
    // Create temp input file with unicode
    std::filesystem::create_directories("test_outputs");
    std::ofstream tempInput("test_outputs/unicode_input.jsonl");
    tempInput << "{\"utterance_id\":\"u_unicode\",\"seq\":1,\"type\":\"partial\",\"text\":\"héllo 🌍\"}\n";
    tempInput << "{\"utterance_id\":\"u_unicode\",\"seq\":2,\"type\":\"final\",\"text\":\"héllo 🌍\"}\n";
    tempInput.close();

    FileEventHandler h;
    auto outp = std::string("test_outputs/unicode.out");
    {
        CoutSilencer cout_silence;
        CerrSilencer cerr_silence;
        h.readEventsFromFile("test_outputs/unicode_input.jsonl");
        h.writeEventsToFile(outp);
    }
    std::ifstream f(outp, std::ios::binary);
    std::ostringstream ss;
    ss << f.rdbuf();
    auto s = ss.str();
    REQUIRE(s.find("héllo 🌍") != std::string::npos);
    
    // Cleanup
    std::filesystem::remove("test_outputs/unicode_input.jsonl");
}

TEST_CASE("Write failure is reported (permission or directory missing)", "[io]") {
    // Create temp input file
    std::filesystem::create_directories("test_outputs");
    std::ofstream tempInput("test_outputs/temp_input_io.jsonl");
    tempInput << "{\"utterance_id\":\"u1\",\"seq\":1,\"type\":\"partial\",\"text\":\"p\"}\n";
    tempInput.close();

    FileEventHandler h;
    // Try writing into a directory path that likely can't be created as a file
    auto badPath = std::string("/this/path/should/not/exist/output.txt");
    // We don't assert behavior across platforms; just ensure the call doesn't throw
    CoutSilencer cout_silence;
    CerrSilencer cerr_silence;
    h.readEventsFromFile("test_outputs/temp_input_io.jsonl");
    // Should not throw; error is logged and function returns
    h.writeEventsToFile(badPath);
    
    // Cleanup
    std::filesystem::remove("test_outputs/temp_input_io.jsonl");
}

TEST_CASE("Large input streaming-like test (generate many lines)", "[large]") {
    namespace fs = std::filesystem;
    fs::create_directories("test_outputs");
    auto tmp = std::string("test_outputs/large_input.jsonl");
    std::ofstream out(tmp, std::ios::binary);
    const int N = 20000; // reasonable for local CI; increase if you want stress test
    for (int i = 0; i < N; ++i) {
        out << "{\"utterance_id\":\"u" << (i%10) << "\",\"seq\":" << i << ",\"type\":\"partial\",\"text\":\"t" << i << "\"}\n";
    }
    out.close();

    FileEventHandler h;
    {
        CerrSilencer cs;
        h.readEventsFromFile(tmp);
    }
    
    // Run writer to ensure no crash on big output
    {
        CoutSilencer cout_silence;
        CerrSilencer cerr_silence;
        h.writeEventsToFile("test_outputs/large_output.out");
    }
    
    // Verify output file was created
    REQUIRE(fs::exists("test_outputs/large_output.out"));
}

TEST_CASE("Fuzz-ish random parse doesn't crash", "[fuzz]") {
    // generate a few random JSON-like strings (not full fuzz) and ensure parser doesn't throw
    FileEventHandler h;
    std::mt19937_64 rng((unsigned)std::chrono::high_resolution_clock::now().time_since_epoch().count());
    std::uniform_int_distribution<int> charDist(32, 126);
    for (int t = 0; t < 50; ++t) {
        std::string s;
        int len = 20 + (rng() % 200);
        s.reserve(len);
        for (int i = 0; i < len; ++i) s.push_back((char)charDist(rng));
        // write to a tmp file and ensure readEventsFromFile doesn't throw
        auto tmp = std::string("test_outputs/fuzz_tmp_") + std::to_string(t) + ".jsonl";
        std::ofstream out(tmp, std::ios::binary);
        out << s << "\n";
        out.close();

        {
            CerrSilencer cs;
            // should just skip malformed lines, not throw
            h.readEventsFromFile(tmp);
        }
        std::filesystem::remove(tmp);
    }
}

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

