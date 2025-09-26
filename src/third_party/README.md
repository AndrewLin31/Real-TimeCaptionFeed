This folder is for vendored third-party headers.

To vendor nlohmann/json single-header, run from the repository root:

    make vendor-json

That target will try curl, wget, or PowerShell to download the file to:

    src/third_party/nlohmann/json.hpp

If the download fails, manually download the single-header from the nlohmann/json releases
and place it at the above path.
