CXX ?= g++
CXXFLAGS ?= -O2 -g
WARNINGS = -Wall -Wextra -Wpedantic
TARGET = bin/sbc-netloader
SOURCES = src/main.cpp

.PHONY: all test clean
all: $(TARGET)
$(TARGET): $(SOURCES)
	mkdir -p bin
	$(CXX) $(CXXFLAGS) $(WARNINGS) -std=c++17 $(SOURCES) -o $@
test: $(TARGET)
	python3 tests/test_uploader.py --binary ./$(TARGET)
clean:
	rm -f $(TARGET)
