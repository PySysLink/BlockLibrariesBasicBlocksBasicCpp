#include "../Common/Categories.h"
#include "Accumulator.h"
#include "Delay.h"
#include "Integrator.h"
#include "StateSpace.h"
#include "TransportDelay.h"

namespace BlockLibraries::BasicBlocksBasicCpp
{
    void RegisterDynamic(BlockRegistry& registry)
    {
        registry.Add<Accumulator, int, double, ComplexDouble, IntMatrix, DoubleMatrix, ComplexMatrix>("BasicBlocks/Accumulator");
        registry.Add<Delay, int, double, bool, ComplexDouble, std::string, IntMatrix, DoubleMatrix, BoolMatrix, ComplexMatrix>("BasicBlocks/Delay");
        registry.Add<Integrator, double, DoubleMatrix>("BasicBlocks/Integrator");
        registry.Add<StateSpace, double, DoubleMatrix>("BasicBlocks/StateSpace");
        registry.Add<TransportDelay, double, DoubleMatrix>("BasicBlocks/TransportDelay");
    }
} // namespace BlockLibraries::BasicBlocksBasicCpp
