#include "sequence_tracker.h"
#include <cassert>
#include <iostream>
int main() {
    SequenceTracker s;
    s.observe(254); s.observe(255); s.observe(0); s.observe(2);
    assert(s.gaps == 1 && s.duplicates == 0 && s.reordered == 0);
    s.observe(2); s.observe(1); s.observe(3);
    assert(s.gaps == 1 && s.duplicates == 1 && s.reordered == 1);
    s.reset_baseline(); s.observe(100); s.observe(101);
    assert(s.gaps == 1 && s.duplicates == 1 && s.reordered == 1);
    std::cout << "sequence tracker tests passed\n";
}
