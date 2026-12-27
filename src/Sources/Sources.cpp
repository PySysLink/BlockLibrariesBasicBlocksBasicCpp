#include "../Common/Categories.h"
#include "Constant.h"
#include "RandomNumber.h"
#include "TableSource.h"

namespace BlockLibraries::BasicBlocksBasicCpp
{
    void RegisterSources(BlockRegistry& registry)
    {
        registry.Add<Constant, int, double, bool, ComplexDouble, std::string, IntMatrix, DoubleMatrix, BoolMatrix, ComplexMatrix>("BasicBlocks/Constant");
        registry.AddTyped<RandomNumber, double>("BasicBlocks/RandomNumber");
        registry.AddTyped<TableSource, double>("BasicBlocks/TableSource");
    }
} // namespace BlockLibraries::BasicBlocksBasicCpp
