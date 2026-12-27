#ifndef BLOCK_LIBRARIES_BASIC_BLOCKS_ACCUMULATOR
#define BLOCK_LIBRARIES_BASIC_BLOCKS_ACCUMULATOR

#include "../Common/Block.h"

namespace BlockLibraries::BasicBlocksBasicCpp
{
    // Sum of the inputs in the previous samples
    template <typename T>
    class Accumulator : public BlockTypeSupports::BasicCppSupport::SimulationBlockCpp<T>
    {
        private:
            T value;

        public:
            Accumulator(const ConfigurationValues& configuration, EventsHandler eventsHandler, int inputPortNumber, int outputPortNumber)
                : BlockTypeSupports::BasicCppSupport::SimulationBlockCpp<T>(configuration, eventsHandler, inputPortNumber, outputPortNumber, false),
                  value(GetValue<T>(configuration, "InitialValue", T{}))
            {
                this->sampleTime = DiscreteSampleTime(configuration);
            }

            std::vector<T> ComputeOutputsOfCppBlock(const std::vector<T>, const SampleTimePointer, double, bool = false) override
            {
                return {value};
            }

            void UpdateStatesOfCppBlock(const std::vector<T> inputs, const SampleTimePointer, double) override
            {
                value = Add<T>(value, inputs[0]);
            }
    };
} // namespace BlockLibraries::BasicBlocksBasicCpp

#endif /* BLOCK_LIBRARIES_BASIC_BLOCKS_ACCUMULATOR */
