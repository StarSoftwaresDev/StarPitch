// Pure, JUCE-free StarPitch logic so it can be unit-tested on Linux.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <vector>

namespace starpitch
{
constexpr float kSemitoneMin = -12.f;
constexpr float kSemitoneMax = 12.f;
constexpr float kSemitoneStep = 1.f;
constexpr float kSemitoneDefault = 0.f;

inline double semitonesToRatio(double semitones) { return std::pow(2.0, semitones / 12.0); }

struct Fifo
{
    std::vector<float> d[2];
    size_t cap = 0, mask = 0, r = 0, count = 0;
    int nch = 2;

    void init(size_t minCap, int channels)
    {
        nch = channels;
        cap = 1;
        while (cap < minCap) cap <<= 1;
        mask = cap - 1;
        d[0].assign(cap, 0.f);
        d[1].assign(cap, 0.f);
        r = 0;
        count = 0;
    }
    void clear() { r = 0; count = 0; }
    void pushZeros(size_t n)
    {
        n = std::min(n, cap - count);
        for (int c = 0; c < nch; ++c)
            for (size_t i = 0; i < n; ++i) d[c][(r + count + i) & mask] = 0.f;
        count += n;
    }
    void push(const float* const* in, size_t n)
    {
        n = std::min(n, cap - count);
        for (int c = 0; c < nch; ++c)
            for (size_t i = 0; i < n; ++i) d[c][(r + count + i) & mask] = in[c][i];
        count += n;
    }
    size_t pop(float* const* out, size_t n)
    {
        n = std::min(n, count);
        for (int c = 0; c < nch; ++c)
            for (size_t i = 0; i < n; ++i) out[c][i] = d[c][(r + i) & mask];
        r = (r + n) & mask;
        count -= n;
        return n;
    }
};
}
