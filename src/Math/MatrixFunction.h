#ifndef BLOCK_LIBRARIES_BASIC_BLOCKS_MATRIX_FUNCTION
#define BLOCK_LIBRARIES_BASIC_BLOCKS_MATRIX_FUNCTION

#include "../Common/Block.h"

namespace BlockLibraries::BasicBlocksBasicCpp
{
    // Functions of a matrix. The output is another matrix (Matrix<T>) or one value (T).
    //
    // sum, product, mean, min and max give one value for each column when Dimension is columns, one for each row when it
    // is rows, and only one when it is all.
    template <typename T, typename O>
    class MatrixFunction : public BlockTypeSupports::BasicCppSupport::SimulationBlockCpp<Matrix<T>, O>
    {
        private:
            enum class Function { Transpose, ConjugateTranspose, Inverse, PseudoInverse, Determinant, Trace, Norm, Sum, Product, Mean, Min, Max };
            enum class Dimension { All, Columns, Rows };

            static constexpr bool isInteger = std::is_integral_v<T>;
            static constexpr bool isReal = std::is_same_v<T, double>;

            Function function;
            Dimension dimension;

            [[noreturn]] static void ThrowNotAvailable()
            {
                throw std::invalid_argument("The function is not available for this combination of input and output types.");
            }

            static void CheckSquare(const Matrix<T>& input)
            {
                if (input.rows() != input.cols() || input.size() == 0)
                {
                    throw std::invalid_argument("A square matrix is needed, not " + SizeText(input) + ".");
                }
            }

            template <typename Values>
            T Reduce(const Values& values) const
            {
                switch (function)
                {
                    case Function::Sum: return values.sum();
                    case Function::Product: return values.prod();
                    case Function::Mean: return values.sum() / static_cast<T>(values.size());
                    case Function::Min: if constexpr (isReal || isInteger) return values.minCoeff(); else ThrowNotAvailable();
                    case Function::Max: if constexpr (isReal || isInteger) return values.maxCoeff(); else ThrowNotAvailable();
                    default: ThrowNotAvailable();
                }
            }

            Matrix<T> ComputeMatrix(const Matrix<T>& input) const
            {
                switch (function)
                {
                    case Function::Transpose: return input.transpose();
                    case Function::ConjugateTranspose: return input.adjoint();
                    case Function::Inverse:
                    case Function::PseudoInverse:
                        if constexpr (!isInteger)
                        {
                            if (function == Function::PseudoInverse)
                            {
                                return input.completeOrthogonalDecomposition().pseudoInverse();
                            }
                            CheckSquare(input);
                            return input.partialPivLu().inverse();
                        }
                        ThrowNotAvailable();
                    default: break;
                }

                if (input.size() == 0)
                {
                    throw std::invalid_argument("The matrix is empty.");
                }
                if (dimension == Dimension::Columns)
                {
                    Matrix<T> result(1, input.cols());
                    for (Eigen::Index i = 0; i < input.cols(); i++) result(i) = Reduce(input.col(i));
                    return result;
                }
                if (dimension == Dimension::Rows)
                {
                    Matrix<T> result(input.rows(), 1);
                    for (Eigen::Index i = 0; i < input.rows(); i++) result(i) = Reduce(input.row(i));
                    return result;
                }
                return Matrix<T>::Constant(1, 1, Reduce(input));
            }

            T ComputeValue(const Matrix<T>& input) const
            {
                switch (function)
                {
                    case Function::Trace:
                        CheckSquare(input);
                        return input.trace();
                    case Function::Determinant:
                    case Function::Norm:
                        if constexpr (!isInteger)
                        {
                            if (function == Function::Norm)
                            {
                                return input.norm();
                            }
                            CheckSquare(input);
                            return input.determinant();
                        }
                        ThrowNotAvailable();
                    default: break;
                }
                if (input.size() == 0)
                {
                    throw std::invalid_argument("The matrix is empty.");
                }
                return Reduce(input);
            }

        public:
            MatrixFunction(const ConfigurationValues& configuration, EventsHandler eventsHandler, int inputPortNumber, int outputPortNumber)
                : BlockTypeSupports::BasicCppSupport::SimulationBlockCpp<Matrix<T>, O>(configuration, eventsHandler, inputPortNumber, outputPortNumber, true),
                  function(GetOption<Function>(configuration, "Function", {"transpose", "conjugate transpose", "inverse", "pseudo inverse", "determinant",
                                                                           "trace", "norm", "sum", "product", "mean", "min", "max"})),
                  dimension(GetOption<Dimension>(configuration, "Dimension", {"all", "columns", "rows"}))
            {
                const bool isAnyType = function == Function::Transpose || function == Function::ConjugateTranspose || function == Function::Trace ||
                                       function == Function::Sum || function == Function::Product;
                const bool isOrder = function == Function::Min || function == Function::Max;
                const bool isMatrixResult = function <= Function::PseudoInverse;
                const bool isValueResult = !isMatrixResult && function <= Function::Norm;
                if ((isInteger && !isAnyType && !isOrder) || (!isInteger && !isReal && isOrder) ||
                    (isMatrix<O> ? isValueResult : isMatrixResult || dimension != Dimension::All))
                {
                    ThrowNotAvailable();
                }
                this->sampleTime = InheritedSampleTime();
            }

            std::vector<O> ComputeOutputsOfCppBlock(const std::vector<Matrix<T>> inputs, const SampleTimePointer, double, bool = false) override
            {
                if constexpr (isMatrix<O>)
                {
                    return {ComputeMatrix(inputs[0])};
                }
                else
                {
                    return {ComputeValue(inputs[0])};
                }
            }
    };
} // namespace BlockLibraries::BasicBlocksBasicCpp

#endif /* BLOCK_LIBRARIES_BASIC_BLOCKS_MATRIX_FUNCTION */
