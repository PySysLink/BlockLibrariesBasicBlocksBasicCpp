#ifndef BLOCK_LIBRARIES_BASIC_BLOCKS_STATE_SPACE
#define BLOCK_LIBRARIES_BASIC_BLOCKS_STATE_SPACE

#include <BlockTypeSupports/BasicCppSupport/SimulationBlockCppWithContinuousStates.h>
#include "../Common/Block.h"

namespace BlockLibraries::BasicBlocksBasicCpp
{
    // Linear system: x' = A x + B u, or x[k+1] = A x[k] + B u[k] when it is discrete, and y = C x + D u.
    // The input and output are scalars, or matrices with one column.
    template <typename T>
    class StateSpace : public BlockTypeSupports::BasicCppSupport::SimulationBlockCppWithContinuousStates<T>
    {
        private:
            using Vector = Eigen::VectorXd;

            Matrix<double> A;
            Matrix<double> B;
            Matrix<double> C;
            Matrix<double> D;
            Vector state;
            bool isDiscrete;
            bool hasDirectFeedthrough;

            static bool IsDirectFeedthrough(const ConfigurationValues& configuration)
            {
                return !GetValue<Matrix<double>>(configuration, "D").isZero(0);
            }

            // matrix * input
            Vector MultiplyInput(const Matrix<double>& matrix, const T& input) const
            {
                if constexpr (isMatrix<T>)
                {
                    if (input.rows() != B.cols() || input.cols() != 1)
                    {
                        throw std::invalid_argument("The input of state space " + this->GetName() + " must be " + std::to_string(B.cols()) + "x1, not " + SizeText(input) + ".");
                    }
                    return matrix * input.col(0);
                }
                else
                {
                    return matrix.col(0) * input;
                }
            }

        public:
            StateSpace(const ConfigurationValues& configuration, EventsHandler eventsHandler, int inputPortNumber, int outputPortNumber)
                : BlockTypeSupports::BasicCppSupport::SimulationBlockCppWithContinuousStates<T>(configuration, eventsHandler, inputPortNumber, outputPortNumber, IsDirectFeedthrough(configuration)),
                  A(GetValue<Matrix<double>>(configuration, "A")),
                  B(GetValue<Matrix<double>>(configuration, "B")),
                  C(GetValue<Matrix<double>>(configuration, "C")),
                  D(GetValue<Matrix<double>>(configuration, "D")),
                  hasDirectFeedthrough(IsDirectFeedthrough(configuration))
            {
                if (A.size() == 0 || A.rows() != A.cols() || B.rows() != A.rows() || C.cols() != A.cols() || D.rows() != C.rows() || D.cols() != B.cols())
                {
                    throw std::invalid_argument("The sizes of the matrices are not consistent: A is " + SizeText(A) + ", B is " + SizeText(B) +
                                                ", C is " + SizeText(C) + " and D is " + SizeText(D) + ".");
                }
                if (!isMatrix<T> && (B.cols() != 1 || C.rows() != 1))
                {
                    throw std::invalid_argument("A system with several inputs or outputs needs the matrix<double> data type.");
                }

                const auto initialState = GetValue<std::vector<double>>(configuration, "InitialState", {});
                if (!initialState.empty() && static_cast<Eigen::Index>(initialState.size()) != A.rows())
                {
                    throw std::invalid_argument("InitialState has " + std::to_string(initialState.size()) + " values, but there are " + std::to_string(A.rows()) + " states.");
                }
                state = initialState.empty() ? Vector(Vector::Zero(A.rows())) : Vector(Eigen::Map<const Vector>(initialState.data(), initialState.size()));

                const TimeDomain timeDomain = GetTimeDomain(configuration);
                if (timeDomain == TimeDomain::Inherited)
                {
                    throw std::invalid_argument("TimeDomain must be continuous or discrete.");
                }
                isDiscrete = timeDomain == TimeDomain::Discrete;
                this->sampleTime = SampleTimeFromTimeDomain(configuration);
            }

            std::vector<T> ComputeOutputsOfCppBlock(const std::vector<T> inputs, const SampleTimePointer, double, bool = false) override
            {
                Vector output = C * state;
                if (hasDirectFeedthrough)
                {
                    output += MultiplyInput(D, inputs[0]);
                }
                if constexpr (isMatrix<T>)
                {
                    return {T(output)};
                }
                else
                {
                    return {output(0)};
                }
            }

            void UpdateStatesOfCppBlock(const std::vector<T> inputs, const SampleTimePointer, double) override
            {
                if (isDiscrete)
                {
                    state = (A * state + MultiplyInput(B, inputs[0])).eval();
                }
            }

            const std::vector<double> GetContinuousStates() const override
            {
                return isDiscrete ? std::vector<double>{} : std::vector<double>(state.data(), state.data() + state.size());
            }

            void SetContinuousStates(std::vector<double> newStates) override
            {
                if (!isDiscrete)
                {
                    state = Eigen::Map<const Vector>(newStates.data(), newStates.size());
                }
            }

            const std::vector<double> GetContinuousStateDerivativesOfCppBlock(const std::vector<T> inputs, const SampleTimePointer, double) const override
            {
                if (isDiscrete)
                {
                    return {};
                }
                const Vector derivatives = A * state + MultiplyInput(B, inputs[0]);
                return {derivatives.data(), derivatives.data() + derivatives.size()};
            }
    };
} // namespace BlockLibraries::BasicBlocksBasicCpp

#endif /* BLOCK_LIBRARIES_BASIC_BLOCKS_STATE_SPACE */
