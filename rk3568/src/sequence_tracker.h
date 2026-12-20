#ifndef INDUSTRIAL_SEQUENCE_TRACKER_H
#define INDUSTRIAL_SEQUENCE_TRACKER_H
#include <cstdint>
struct SequenceTracker {
    std::uint64_t gaps = 0, duplicates = 0, reordered = 0;
    std::uint8_t previous = 0;
    bool have_previous = false;
    void reset_baseline() { have_previous = false; }
    void observe(std::uint8_t value) {
        if (!have_previous) { previous = value; have_previous = true; return; }
        const auto delta = static_cast<std::uint8_t>(value - previous);
        if (delta == 0) ++duplicates;
        else if (delta < 128) { gaps += delta - 1; previous = value; }
        else ++reordered;
    }
};
#endif
