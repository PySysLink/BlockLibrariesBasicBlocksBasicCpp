#ifndef BLOCK_LIBRARIES_BASIC_BLOCKS_CONCATENATE
#define BLOCK_LIBRARIES_BASIC_BLOCKS_CONCATENATE

#include "../Common/Block.h"

namespace BlockLibraries::BasicBlocksBasicCpp
{
    // Joins matrices, one next to the other (horizontal) or one below the other (vertical)
    template <typename T>
    class Concatenate : public BlockTypeSupports::BasicCppSupport::SimulationBlockCpp<T>
    {
        private:
            enum class Direction { Vertical, Horizontal };

            Direction direction;

        public:
            Concatenate(const ConfigurationValues& configuration, EventsHandler eventsHandler, int inputPortNumber, int outputPortNumber)
                : BlockTypeSupports::BasicCppSupport::SimulationBlockCpp<T>(configuration, eventsHandler, inputPortNumber, outputPortNumber, true),
                  direction(GetOption<Direction>(configuration, "Direction", {"vertical", "horizontal"}))
            {
                if (inputPortNumber < 1)
                {
                    throw std::invalid_argument("At least one input is needed.");
                }
                this->sampleTime = InheritedSampleTime();
            }

            std::vector<T> ComputeOutputsOfCppBlock(const std::vector<T> inputs, const SampleTimePointer, double, bool = false) override
            {
                const bool isVertical = direction == Direction::Vertical;
                Eigen::Index length = 0;
                for (const T& input : inputs)
                {
                    if (isVertical ? input.cols() != inputs[0].cols() : input.rows() != inputs[0].rows())
                    {
                        throw std::invalid_argument("Block " + this->GetName() + " can not join matrices of " + SizeText(inputs[0]) + " and " + SizeText(input) + ".");
                    }
                    length += isVertical ? input.rows() : input.cols();
                }

                T result(isVertical ? length : inputs[0].rows(), isVertical ? inputs[0].cols() : length);
                Eigen::Index start = 0;
                for (const T& input : inputs)
                {
                    result.block(isVertical ? start : 0, isVertical ? 0 : start, input.rows(), input.cols()) = input;
                    start += isVertical ? input.rows() : input.cols();
                }
                return {result};
            }
    };
} // namespace BlockLibraries::BasicBlocksBasicCpp

#endif /* BLOCK_LIBRARIES_BASIC_BLOCKS_CONCATENATE */
