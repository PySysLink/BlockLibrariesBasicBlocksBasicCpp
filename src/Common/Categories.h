#ifndef BLOCK_LIBRARIES_BASIC_BLOCKS_CATEGORIES
#define BLOCK_LIBRARIES_BASIC_BLOCKS_CATEGORIES

#include "BlockRegistry.h"

namespace BlockLibraries::BasicBlocksBasicCpp
{
    // Each one is in the .cpp file of its folder
    void RegisterSources(BlockRegistry& registry);
    void RegisterMath(BlockRegistry& registry);
    void RegisterNonlinear(BlockRegistry& registry);
    void RegisterLogic(BlockRegistry& registry);
    void RegisterDynamic(BlockRegistry& registry);
    void RegisterRate(BlockRegistry& registry);
    void RegisterRouting(BlockRegistry& registry);
    void RegisterSinks(BlockRegistry& registry);
} // namespace BlockLibraries::BasicBlocksBasicCpp

#endif /* BLOCK_LIBRARIES_BASIC_BLOCKS_CATEGORIES */
