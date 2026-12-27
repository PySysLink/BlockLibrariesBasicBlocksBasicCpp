#include "../Common/Categories.h"
#include "Adder.h"
#include "ElementFunction.h"
#include "Gain.h"
#include "MatrixFunction.h"
#include "MinMax.h"
#include "Product.h"

namespace BlockLibraries::BasicBlocksBasicCpp
{
    namespace
    {
        template <typename T>
        void RegisterMatrixFunction(BlockRegistry& registry)
        {
            registry.AddTyped<MatrixFunction<T, Matrix<T>>, Matrix<T>>("BasicBlocks/MatrixFunction");
            registry.AddTyped<MatrixFunction<T, T>, Matrix<T>, T>("BasicBlocks/MatrixFunction");
        }
    }

    void RegisterMath(BlockRegistry& registry)
    {
        registry.Add<Adder, int, double, ComplexDouble, IntMatrix, DoubleMatrix, ComplexMatrix>("BasicBlocks/Adder");
        registry.Add<Gain, int, double, ComplexDouble, IntMatrix, DoubleMatrix, ComplexMatrix>("BasicBlocks/Gain");
        registry.Add<Product, int, double, ComplexDouble, IntMatrix, DoubleMatrix, ComplexMatrix>("BasicBlocks/Product");
        registry.Add<MinMax, int, double, IntMatrix, DoubleMatrix>("BasicBlocks/MinMax");
        registry.Add<ElementFunction, int, double, ComplexDouble, IntMatrix, DoubleMatrix, ComplexMatrix>("BasicBlocks/ElementFunction");
        RegisterMatrixFunction<int>(registry);
        RegisterMatrixFunction<double>(registry);
        RegisterMatrixFunction<ComplexDouble>(registry);
    }
} // namespace BlockLibraries::BasicBlocksBasicCpp
