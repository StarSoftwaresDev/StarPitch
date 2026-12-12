// Dependency-free unit tests for Source/StarPitchLogic.h (no JUCE needed).
#include "../Source/StarPitchLogic.h"
#include <cstdio>
#include <fstream>
#include <sstream>

static int fails = 0, runs = 0;
#define CHECK(c) do { ++runs; if (!(c)) { ++fails; std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #c); } } while (0)
#define NEAR(a, b) CHECK(std::fabs((a) - (b)) < 1e-9)
using namespace starpitch;

static void testRange()
{
    CHECK(kSemitoneMin == -12.f && kSemitoneMax == 12.f);
    CHECK(kSemitoneStep == 1.f);
    CHECK(kSemitoneDefault >= kSemitoneMin && kSemitoneDefault <= kSemitoneMax);
    CHECK(kSemitoneDefault == 0.f);
}

static void testRatio()
{
    NEAR(semitonesToRatio(0), 1.0);
    NEAR(semitonesToRatio(12), 2.0);
    NEAR(semitonesToRatio(-12), 0.5);
    NEAR(semitonesToRatio(7), std::pow(2.0, 7.0 / 12.0));
    for (int s = (int) kSemitoneMin; s <= (int) kSemitoneMax; ++s)
    {
        NEAR(semitonesToRatio(s) * semitonesToRatio(-s), 1.0);   // inverse
        CHECK(semitonesToRatio(s) > 0.5 - 1e-9 && semitonesToRatio(s) < 2.0 + 1e-9);
        if (s < (int) kSemitoneMax) CHECK(semitonesToRatio(s + 1) > semitonesToRatio(s));
    }
}

static void testFifo()
{
    Fifo f; f.init(5, 2);
    CHECK(f.cap == 8 && f.mask == 7);                 // rounds up to a power of two
    float a[2][6] = {{1, 2, 3, 4, 5, 6}, {-1, -2, -3, -4, -5, -6}};
    const float* in[2] = { a[0], a[1] };
    f.push(in, 6);
    CHECK(f.count == 6);
    float o[2][4]; float* out[2] = { o[0], o[1] };
    CHECK(f.pop(out, 4) == 4);
    CHECK(o[0][0] == 1 && o[0][3] == 4 && o[1][2] == -3);
    f.push(in, 6);                                    // wraps around the ring
    CHECK(f.count == 8);                              // capped at capacity
    float p[2][8]; float* pout[2] = { p[0], p[1] };
    CHECK(f.pop(pout, 8) == 8);
    CHECK(p[0][0] == 5 && p[0][1] == 6 && p[0][2] == 1 && p[1][7] == -6);
    CHECK(f.pop(pout, 1) == 0);                       // underflow returns what is there
    f.pushZeros(3); CHECK(f.count == 3);
    CHECK(f.pop(pout, 3) == 3 && p[0][0] == 0.f && p[1][2] == 0.f);
    f.push(in, 2); f.clear(); CHECK(f.count == 0);
}

// State save/restore needs JUCE's AudioProcessorValueTreeState (macOS build): check wiring in source only.
static void testSourceWiring()
{
    std::ifstream fs("Source/PluginProcessor.cpp");
    std::stringstream ss; ss << fs.rdbuf();
    const std::string s = ss.str();
    CHECK(s.find("starpitch::semitonesToRatio") != std::string::npos);
    CHECK(s.find("starpitch::kSemitoneMin") != std::string::npos);
    CHECK(s.find("\"semitones\"") != std::string::npos);
}

int main()
{
    testRange(); testRatio(); testFifo(); testSourceWiring();
    std::printf("%d checks, %d failed\n", runs, fails);
    return fails ? 1 : 0;
}
