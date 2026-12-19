#pragma once

#include <set>

namespace CheckMkv {
struct Peak {
    long long value = -1;
    void observe(long long sample) {
        if (sample > value) value = sample;
    }
};

struct SectionCount {
    const char *name = nullptr;
    long long elements = 0;
    long long cuePoints = 0;
    bool complete = false;
};

struct Measurements {
    SectionCount overLimit;
    long long elementLimit = -1;
    Peak elements, children, depth, idBytes, sizeBytes, seekHeads, scanWindow;
    std::set<long long> floatSizes;
};

// Set only during a --details parse, including a separate scope for a retry.
inline thread_local Measurements *current = nullptr;
}
