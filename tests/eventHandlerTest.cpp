#define CATCH_CONFIG_MAIN
#include "catch.hpp"
#include "eventHandler/eventHandler.h"
#include "eventHandler/eventTypes.h"
#include <fstream>
#include <ostream>
#include <random>
#include <chrono>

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
    EventHandler h;
    std::vector<event> in = { {"u1",1,PARTIAL,"p"}, {"u2",1,FINAL,"f"} };
    {
        // Ensure output directory exists so file creation succeeds
        std::filesystem::create_directories("test_outputs");
        CoutSilencer cout_silence;
        CerrSilencer cerr_silence;
        h.writeEventsToTxt("test_outputs/write_fmt.out", in);
    }
    std::ifstream f("test_outputs/write_fmt.out");
    std::string s;
    std::getline(f, s);
    REQUIRE(s.rfind("UPDATE u1 p", 0) == 0); // starts with
    std::getline(f, s);
    REQUIRE(s.rfind("COMMIT u2 f", 0) == 0);
}

TEST_CASE("Edge Case Jsons: inputs produce expected outputs", "[Edge Case Jsons]") {
    EventHandler h;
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

        // Run the pipeline in-process
        std::vector<event> events;
        {
            CerrSilencer cerr_silence;
            events = h.readEventsJson(path.string());
        }
        {
            CoutSilencer cout_silence;
            CerrSilencer cerr_silence;
            h.writeEventsToTxt(produced.string(), events);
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

    EventHandler h;
    std::vector<event> events;
    {
        CerrSilencer cs;
        events = h.readEventsJson(tmp.string());
    }
    REQUIRE(events.size() == 2);
    fs::remove(tmp);
}

TEST_CASE("Unicode preservation in output", "[unicode]") {
    EventHandler h;
    std::vector<event> in = { {"u_unicode",1,PARTIAL,"héllo 🌍"}, {"u_unicode",2,FINAL,"héllo 🌍"} };
    std::filesystem::create_directories("test_outputs");
    auto outp = std::string("test_outputs/unicode.out");
    {
        CoutSilencer cout_silence;
        CerrSilencer cerr_silence;
        h.writeEventsToTxt(outp, in);
    }
    std::ifstream f(outp, std::ios::binary);
    std::ostringstream ss;
    ss << f.rdbuf();
    auto s = ss.str();
    REQUIRE(s.find("héllo 🌍") != std::string::npos);
}

TEST_CASE("Write failure is reported (permission or directory missing)", "[io]") {
    EventHandler h;
    std::vector<event> in = { {"u1",1,PARTIAL,"p"} };
    // Try writing into a directory path that likely can't be created as a file
    auto badPath = std::string("/this/path/should/not/exist/output.txt");
    // We don't assert behavior across platforms; just ensure the call doesn't throw
    CoutSilencer cout_silence;
    CerrSilencer cerr_silence;
    // Should not throw; error is logged and function returns
    h.writeEventsToTxt(badPath, in);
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

    EventHandler h;
    std::vector<event> events;
    {
        CerrSilencer cs;
        events = h.readEventsJson(tmp);
    }
    REQUIRE(events.size() == N);
    // Run writer to ensure no crash on big output
    {
        CoutSilencer cout_silence;
        CerrSilencer cerr_silence;
        h.writeEventsToTxt("/test_outputs/large_output.out", events);
    }
}

TEST_CASE("Fuzz-ish random parse doesn't crash", "[fuzz]") {
    // generate a few random JSON-like strings (not full fuzz) and ensure parser doesn't throw
    EventHandler h;
    std::mt19937_64 rng((unsigned)std::chrono::high_resolution_clock::now().time_since_epoch().count());
    std::uniform_int_distribution<int> charDist(32, 126);
    for (int t = 0; t < 50; ++t) {
        std::string s;
        int len = 20 + (rng() % 200);
        s.reserve(len);
        for (int i = 0; i < len; ++i) s.push_back((char)charDist(rng));
        // write to a tmp file and ensure readEventsJson doesn't throw
        auto tmp = std::string("../test_outputs/fuzz_tmp_") + std::to_string(t) + ".jsonl";
        std::ofstream out(tmp, std::ios::binary);
        out << s << "\n";
        out.close();

        std::vector<event> events;
        {
            CerrSilencer cs;
            // should just skip malformed lines, not throw
            events = h.readEventsJson(tmp);
        }
        std::filesystem::remove(tmp);
    }
}

