SRCDIR := src
BINDIR := output
# Build the main program as 'captions.exe' per user request
TARGET := $(BINDIR)/captions.exe

# Portable source discovery: look in src, src/*, src/*/* (covers project layout)
SOURCES := $(wildcard $(SRCDIR)/*.cpp $(SRCDIR)/*/*.cpp $(SRCDIR)/*/*/*.cpp)

CXX := g++
CXXFLAGS := -g -std=c++17 -Wall -Wextra
INCLUDES := -I$(SRCDIR) -I$(SRCDIR)/third_party -I$(SRCDIR)/eventHandler

# append includes to CXXFLAGS for convenience
CXXFLAGS += $(INCLUDES)

all: vendor-json $(TARGET) tests_run

$(TARGET): $(SOURCES)
	@mkdir -p $(BINDIR) || powershell -Command "New-Item -ItemType Directory -Force -Path '$(BINDIR)' | Out-Null"
	$(CXX) $(CXXFLAGS) $(SOURCES) -o $(TARGET)

vendor-json:
	@echo "Preparing nlohmann/json single-header..."
	@mkdir -p $(SRCDIR)/third_party/nlohmann
	@if [ -f $(SRCDIR)/third_party/nlohmann/json.hpp ]; then \
	  echo "nlohmann/json.hpp already present"; \
	else \
	  echo "Attempting to download nlohmann/json single-header..."; \
	  if command -v curl >/dev/null 2>&1; then \
	    curl -L -f -o $(SRCDIR)/third_party/nlohmann/json.hpp https://raw.githubusercontent.com/nlohmann/json/v3.11.2/single_include/nlohmann/json.hpp || true; \
	  elif command -v wget >/dev/null 2>&1; then \
	    wget -O $(SRCDIR)/third_party/nlohmann/json.hpp https://raw.githubusercontent.com/nlohmann/json/v3.11.2/single_include/nlohmann/json.hpp || true; \
	  else \
	    echo "curl/wget not found; attempting PowerShell (Windows)..."; \
	    powershell -Command "Try { (New-Item -ItemType Directory -Force -Path '$(SRCDIR)/third_party/nlohmann') | Out-Null; Invoke-WebRequest -Uri 'https://raw.githubusercontent.com/nlohmann/json/v3.11.2/single_include/nlohmann/json.hpp' -OutFile '$(SRCDIR)/third_party/nlohmann/json.hpp' -UseBasicParsing } Catch { Write-Host 'PowerShell download failed' }" || true; \
	  fi; \
	  if [ -f $(SRCDIR)/third_party/nlohmann/json.hpp ]; then \
	    echo "nlohmann/json.hpp downloaded"; \
	  else \
	    echo "Warning: nlohmann/json.hpp not found. Please download the single-header and place it at $(SRCDIR)/third_party/nlohmann/json.hpp"; \
	  fi; \
	fi

clean:
	rm -f $(TARGET) $(TEST_BIN)

TEST_SRCS := tests/eventHandlerTest.cpp tests/streamingTest.cpp
TEST_BIN := $(BINDIR)/tests.exe

$(TEST_BIN): $(TEST_SRCS)
	@mkdir -p $(BINDIR) || powershell -Command "New-Item -ItemType Directory -Force -Path '$(BINDIR)' | Out-Null"
	$(CXX) $(CXXFLAGS) $(TEST_SRCS) $(SRCDIR)/eventHandler/eventHandler.cpp -o $(TEST_BIN)

.PHONY: all clean test

test: all

.PHONY: tests tests_run
tests: $(TEST_BIN)
	@echo "Running C++ unit tests..."
	@$(TEST_BIN)

# Run unit tests during build and fail the build if tests fail
tests_run: $(TEST_BIN)
	@echo "Running unit tests as part of build..."
	@$(TEST_BIN)
