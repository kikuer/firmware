CXX = aarch64-linux-gnu-g++
CXXFLAGS ?= -O2 -std=c++17 -Wall -Wextra -Wpedantic
LDFLAGS ?= -static
TARGET = build/can_link_check
WATCH = build/can_watch

all: $(TARGET) $(WATCH)

$(TARGET): src/can_link_check.cpp
	@mkdir -p build
	$(CXX) $(CXXFLAGS) $< $(LDFLAGS) -o $@

$(WATCH): src/can_watch.cpp
	@mkdir -p build
	$(CXX) $(CXXFLAGS) $< $(LDFLAGS) -o $@

.PHONY: clean
clean:
	rm -f $(TARGET) $(WATCH)
