#pragma once

#include <set>

namespace CheckMkv {
struct Peak {
    long long value = -1;
    void observe(long long sample) {
        if (sample > value) value = sample;
    }
};

struct Measurements {
    Peak elements, children, depth, idBytes, sizeBytes, seekHeads, scanWindow;
    std::set<long long> floatSizes;
};

// Set only during a --details parse, including a separate scope for a retry.
inline thread_local Measurements *current = nullptr;
}
