#ifndef TEST_UTILS_H
#define TEST_UTILS_H

#include <iostream>
#include <fstream>
#include <streambuf>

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

#endif // TEST_UTILS_H