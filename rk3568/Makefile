CXX = aarch64-linux-gnu-g++
CXXFLAGS ?= -O2 -std=c++17 -Wall -Wextra -Wpedantic
LDFLAGS ?= -static
TARGET = build/can_link_check
WATCH = build/can_watch
UPDATER = build/can_firmware_update
CONFIG = build/can_config
STRESS = build/can_stress

all: $(TARGET) $(WATCH) $(UPDATER) $(CONFIG) $(STRESS)

$(TARGET): src/can_link_check.cpp
	@mkdir -p build
	$(CXX) $(CXXFLAGS) $< $(LDFLAGS) -o $@

$(WATCH): src/can_watch.cpp src/sequence_tracker.h
	@mkdir -p build
	$(CXX) $(CXXFLAGS) $< $(LDFLAGS) -o $@

$(UPDATER): src/can_firmware_update.cpp
	@mkdir -p build
	$(CXX) $(CXXFLAGS) $< $(LDFLAGS) -o $@

$(CONFIG): src/can_config.cpp
	@mkdir -p build
	$(CXX) $(CXXFLAGS) $< $(LDFLAGS) -o $@

$(STRESS): src/can_stress.cpp
	@mkdir -p build
	$(CXX) $(CXXFLAGS) $< $(LDFLAGS) -o $@

.PHONY: clean
clean:
	rm -f $(TARGET) $(WATCH) $(UPDATER) $(CONFIG) $(STRESS)
