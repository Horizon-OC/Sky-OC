#pragma once

#include <hocclk.h>
#include <switch.h>

namespace board {
    u32 HardcodedRangeFreqList(HocClkModule module, u32 reportedMaxHz, u32 *outList, u32 maxCount);
}  // namespace board
