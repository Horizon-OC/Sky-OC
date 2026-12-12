#pragma once

#include <skyclk.h>
#include <switch.h>

namespace board {
    u32 HardcodedRangeFreqList(SkyClkModule module, u32 reportedMaxHz, u32 *outList, u32 maxCount);
}  // namespace board
