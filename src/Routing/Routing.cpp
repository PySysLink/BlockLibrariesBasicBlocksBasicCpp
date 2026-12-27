#include "../Common/Categories.h"
#include "Concatenate.h"
#include "PackMatrix.h"
#include "Selector.h"
#include "Switch.h"
#include "TypeConversion.h"
#include "UnpackMatrix.h"

namespace BlockLibraries::BasicBlocksBasicCpp
{
    namespace
    {
        template <typename Input, typename... Outputs>
        void RegisterTypeConversionFrom(BlockRegistry& registry)
        {
            (registry.AddTyped<TypeConversion<Input, Outputs>, Input, Outputs>("BasicBlocks/TypeConversion"), ...);
        }

        // From each of the types to all of them
        template <typename... Types>
        void RegisterTypeConversion(BlockRegistry& registry)
        {
            (RegisterTypeConversionFrom<Types, Types...>(registry), ...);
        }

        template <typename... Types>
        void RegisterPackAndUnpackMatrix(BlockRegistry& registry)
        {
            (registry.AddTyped<PackMatrix<Types>, Types, Matrix<Types>>("BasicBlocks/PackMatrix"), ...);
            (registry.AddTyped<UnpackMatrix<Types>, Matrix<Types>, Types>("BasicBlocks/UnpackMatrix"), ...);
        }
    }

    void RegisterRouting(BlockRegistry& registry)
    {
        registry.Add<Concatenate, IntMatrix, DoubleMatrix, BoolMatrix, ComplexMatrix>("BasicBlocks/Concatenate");
        registry.Add<Selector, IntMatrix, DoubleMatrix, BoolMatrix, ComplexMatrix>("BasicBlocks/Selector");
        registry.AddForAnyType("BasicBlocks/Switch", [](const ConfigurationValues& configuration, EventsHandler eventsHandler, int, int) {
            return std::make_unique<Switch>(configuration, eventsHandler);
        });
        RegisterPackAndUnpackMatrix<int, double, bool, ComplexDouble>(registry);
        RegisterTypeConversion<int, double, bool, ComplexDouble>(registry);
        RegisterTypeConversion<IntMatrix, DoubleMatrix, BoolMatrix, ComplexMatrix>(registry);
    }
} // namespace BlockLibraries::BasicBlocksBasicCpp
