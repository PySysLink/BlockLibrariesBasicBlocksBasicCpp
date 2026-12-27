#ifndef BLOCK_LIBRARIES_BASIC_BLOCKS_MIN_MAX
#define BLOCK_LIBRARIES_BASIC_BLOCKS_MIN_MAX

#include "../Common/Block.h"

namespace BlockLibraries::BasicBlocksBasicCpp
{
    // Minimum or maximum of the inputs, element by element
    template <typename T>
    class MinMax : public BlockWithZeroCrossings<T>
    {
        private:
            using Element = ElementOf<T>;
            enum class Function { Min, Max };

            Function function;

            T Compute(const std::vector<T>& inputs) const
            {
                T result = inputs[0];
                for (std::size_t i = 1; i < inputs.size(); i++)
                {
                    result = MapElements<Element>(result, inputs[i], [this](const Element& element1, const Element& element2, Eigen::Index) {
                        return function == Function::Min ? std::min(element1, element2) : std::max(element1, element2);
                    });
                }
                return result;
            }

            std::vector<std::size_t> selectedInputs; // For each element, at the start of the step

        protected:
            // The output has a corner when another input becomes the selected one
            std::vector<double> GetZeroCrossings(const std::vector<T>& inputs) const override
            {
                std::vector<double> zeroCrossings;
                auto element = [&](std::size_t input, std::size_t i) {
                    return static_cast<double>(GetElement(inputs[input], ElementNumber(inputs[input]) == 1 ? 0 : i));
                };
                for (std::size_t i = 0; i < selectedInputs.size(); i++)
                {
                    for (std::size_t input = 0; input < inputs.size(); input++)
                    {
                        const double difference = element(selectedInputs[i], i) - element(input, i);
                        zeroCrossings.push_back(function == Function::Max ? difference : -difference);
                    }
                }
                return zeroCrossings;
            }

        public:
            MinMax(const ConfigurationValues& configuration, EventsHandler eventsHandler, int inputPortNumber, int outputPortNumber)
                : BlockWithZeroCrossings<T>(configuration, eventsHandler, inputPortNumber, outputPortNumber),
                  function(GetOption<Function>(configuration, "Function", {"min", "max"}))
            {
                if (inputPortNumber < 1)
                {
                    throw std::invalid_argument("At least one input is needed.");
                }
            }

            std::vector<T> ComputeOutputsOfCppBlock(const std::vector<T> inputs, const SampleTimePointer, double, bool isMinorStep = false) override
            {
                const T result = Compute(inputs);
                if (!isMinorStep)
                {
                    selectedInputs.assign(ElementNumber(result), 0);
                    for (std::size_t i = 0; i < selectedInputs.size(); i++)
                    {
                        while (GetElement(inputs[selectedInputs[i]], ElementNumber(inputs[selectedInputs[i]]) == 1 ? 0 : i) != GetElement(result, i) &&
                               selectedInputs[i] + 1 < inputs.size())
                        {
                            selectedInputs[i] += 1;
                        }
                    }
                }
                return {result};
            }
    };
} // namespace BlockLibraries::BasicBlocksBasicCpp

#endif /* BLOCK_LIBRARIES_BASIC_BLOCKS_MIN_MAX */
