#include "../Common/Categories.h"
#include "LogicalOperator.h"
#include "RelationalOperator.h"

namespace BlockLibraries::BasicBlocksBasicCpp
{
    namespace
    {
        template <typename... Types>
        void RegisterRelationalOperator(BlockRegistry& registry)
        {
            (registry.AddTyped<RelationalOperator<Types>, Types, WithElement<Types, bool>>("BasicBlocks/RelationalOperator"), ...);
        }
    }

    void RegisterLogic(BlockRegistry& registry)
    {
        registry.Add<LogicalOperator, bool, BoolMatrix>("BasicBlocks/LogicalOperator");
        RegisterRelationalOperator<int, double, bool, IntMatrix, DoubleMatrix, BoolMatrix>(registry);
    }
} // namespace BlockLibraries::BasicBlocksBasicCpp
