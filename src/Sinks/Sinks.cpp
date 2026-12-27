#include "../Common/Categories.h"
#include "Display.h"
#include "StopSimulation.h"

namespace BlockLibraries::BasicBlocksBasicCpp
{
    void RegisterSinks(BlockRegistry& registry)
    {
        registry.Add<Display, int, double, bool, ComplexDouble, std::string, IntMatrix, DoubleMatrix, BoolMatrix, ComplexMatrix>("BasicBlocks/Display");
        registry.AddTyped<StopSimulation, bool>("BasicBlocks/StopSimulation");
    }
} // namespace BlockLibraries::BasicBlocksBasicCpp
