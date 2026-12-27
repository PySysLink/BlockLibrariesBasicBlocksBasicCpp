#ifndef BLOCK_LIBRARIES_BASIC_BLOCKS_RELATIONAL_OPERATOR
#define BLOCK_LIBRARIES_BASIC_BLOCKS_RELATIONAL_OPERATOR

#include "../Common/Block.h"
#include "Comparison.h"

namespace BlockLibraries::BasicBlocksBasicCpp
{
    // Compares its two inputs, element by element
    template <typename T>
    class RelationalOperator : public BlockWithZeroCrossings<T, WithElement<T, bool>>
    {
        private:
            using Element = ElementOf<T>;
            using Output = WithElement<T, bool>;

            Comparison comparison;
            Output output; // At the start of the step

        protected:
            std::vector<double> GetZeroCrossings(const std::vector<T>& inputs) const override
            {
                std::vector<double> zeroCrossings;
                MapElements<bool>(inputs[0], inputs[1], [&](const Element& a, const Element& b, Eigen::Index) {
                    AddZeroCrossings(comparison, a, b, zeroCrossings);
                    return true;
                });
                return zeroCrossings;
            }

        public:
            RelationalOperator(const ConfigurationValues& configuration, EventsHandler eventsHandler, int inputPortNumber, int outputPortNumber)
                : BlockWithZeroCrossings<T, Output>(configuration, eventsHandler, inputPortNumber, outputPortNumber), comparison(GetComparison(configuration))
            {
                if (inputPortNumber != 2)
                {
                    throw std::invalid_argument("Two inputs are needed.");
                }
            }

            std::vector<Output> ComputeOutputsOfCppBlock(const std::vector<T> inputs, const SampleTimePointer sampleTime, double, bool isMinorStep = false) override
            {
                if (this->IsHeld(sampleTime, isMinorStep))
                {
                    return {output};
                }
                const Output result = MapElements<bool>(inputs[0], inputs[1], [this](const Element& a, const Element& b, Eigen::Index) {
                    return Compare(comparison, a, b);
                });
                if (!isMinorStep)
                {
                    output = result;
                }
                return {result};
            }
    };
} // namespace BlockLibraries::BasicBlocksBasicCpp

#endif /* BLOCK_LIBRARIES_BASIC_BLOCKS_RELATIONAL_OPERATOR */
