#pragma once

#include <cstddef>
#include <cstdint>

namespace contracts {

// HitmanContracts.exe 1.0.0.175, Steam build 172034. See docs/FUNCTION_REGISTRY.md.
constexpr size_t kTimerOperandOffset = 15;
constexpr size_t kTimerClockOffset = 0x28;
constexpr size_t kTimerDeltaOffset = 0x2c;
constexpr size_t kTimerScaleOffset = 0x1951;
constexpr uint8_t kTimerContext[] = {
    0xd8, 0x8e, 0x51, 0x19, 0x00, 0x00,  // fmul dword ptr [esi+1951h]
    0xd9, 0x05, 0x08, 0xe8, 0x70, 0x00,  // fld dword ptr [70e808h]
    0xd8, 0xc9,                          // fmul st, st(1)
    0xe8, 0x7c, 0xe5, 0x1d, 0x00,        // call 5fc8e0h (_ftol)
    0x8b, 0x4e, 0x28,                    // mov ecx, [esi+28h]
    0x03, 0xc8,                          // add ecx, eax
    0x89, 0x4e, 0x28,                    // mov [esi+28h], ecx
    0xd9, 0x5e, 0x2c,                    // fstp dword ptr [esi+2ch]
};
constexpr uint8_t kTimerFtolCode[] = {
    0x55, 0x8b, 0xec, 0x83, 0xc4, 0xf4, 0x9b, 0xd9, 0x7d, 0xfe, 0x9b, 0x66, 0x8b,
    0x45, 0xfe, 0x80, 0xcc, 0x0c, 0x66, 0x89, 0x45, 0xfc, 0xd9, 0x6d, 0xfc, 0xdf,
    0x7d, 0xf4, 0xd9, 0x6d, 0xfe, 0x8b, 0x45, 0xf4, 0x8b, 0x55, 0xf8, 0xc9, 0xc3,
};

// Keep sub-tick time while the same instance's integer clock advances as expected.
class TickAccumulator {
public:
    static constexpr int32_t kUseOriginal = -1;
    static constexpr double kMaxNormalTicks = 1048576.0;

    int32_t Next(const void* instance, uint32_t clock, double ticks);

private:
    const void* instance_ = nullptr;
    uint32_t expectedClock_ = 0;
    double fraction_ = 0.0;
};

}  // namespace contracts
