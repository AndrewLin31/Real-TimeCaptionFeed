// Lightweight wrapper for nlohmann/json.
// Place the single-header release at src/third_party/nlohmann/json.hpp
// (i.e. a small folder named `nlohmann` containing the header), or
// install the library system-wide so <nlohmann/json.hpp> is available.

#pragma once

#if defined(__has_include)
#  if __has_include(<nlohmann/json.hpp>)
#    include <nlohmann/json.hpp>
#  else
#    error "nlohmann/json.hpp not found. Put the single-header at src/third_party/nlohmann/json.hpp or install the package."
#  endif
#else
#  include <nlohmann/json.hpp>
#endif
