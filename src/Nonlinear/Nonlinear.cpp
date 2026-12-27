#include "../Common/Categories.h"
#include "LookupTable.h"
#include "Relay.h"
#include "Saturation.h"

namespace BlockLibraries::BasicBlocksBasicCpp
{
    void RegisterNonlinear(BlockRegistry& registry)
    {
        registry.Add<LookupTable, double, DoubleMatrix>("BasicBlocks/LookupTable");
        registry.Add<Relay, double, DoubleMatrix>("BasicBlocks/Relay");
        registry.Add<Saturation, int, double, IntMatrix, DoubleMatrix>("BasicBlocks/Saturation");
    }
} // namespace BlockLibraries::BasicBlocksBasicCpp
