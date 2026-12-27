#include "../Common/Categories.h"
#include "ContinuousToDiscrete.h"
#include "DiscreteToContinuous.h"

namespace BlockLibraries::BasicBlocksBasicCpp
{
    void RegisterRate(BlockRegistry& registry)
    {
        registry.Add<ContinuousToDiscrete, int, double, bool, ComplexDouble, std::string, IntMatrix, DoubleMatrix, BoolMatrix, ComplexMatrix>("BasicBlocks/ContinuousToDiscrete");
        registry.Add<DiscreteToContinuous, int, double, bool, ComplexDouble, std::string, IntMatrix, DoubleMatrix, BoolMatrix, ComplexMatrix>("BasicBlocks/DiscreteToContinuous");
    }
} // namespace BlockLibraries::BasicBlocksBasicCpp
