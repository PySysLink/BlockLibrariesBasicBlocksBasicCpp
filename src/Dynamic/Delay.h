#ifndef BLOCK_LIBRARIES_BASIC_BLOCKS_DELAY
#define BLOCK_LIBRARIES_BASIC_BLOCKS_DELAY

#include "../Common/Block.h"

namespace BlockLibraries::BasicBlocksBasicCpp
{
    // The input of some samples before
    template <typename T>
    class Delay : public BlockTypeSupports::BasicCppSupport::SimulationBlockCpp<T>
    {
        private:
            std::vector<T> memory;
            std::size_t oldest = 0;

            static std::size_t GetSamples(const ConfigurationValues& configuration)
            {
                const int samples = GetValue<int>(configuration, "Samples", 1);
                if (samples < 1)
                {
                    throw std::invalid_argument("Samples must be at least 1.");
                }
                return samples;
            }

        public:
            Delay(const ConfigurationValues& configuration, EventsHandler eventsHandler, int inputPortNumber, int outputPortNumber)
                : BlockTypeSupports::BasicCppSupport::SimulationBlockCpp<T>(configuration, eventsHandler, inputPortNumber, outputPortNumber, false),
                  memory(GetSamples(configuration), GetValue<T>(configuration, "InitialValue"))
            {
                this->sampleTime = DiscreteSampleTime(configuration);
            }

            std::vector<T> ComputeOutputsOfCppBlock(const std::vector<T>, const SampleTimePointer, double, bool = false) override
            {
                return {memory[oldest]};
            }

            void UpdateStatesOfCppBlock(const std::vector<T> inputs, const SampleTimePointer, double) override
            {
                memory[oldest] = inputs[0];
                oldest = (oldest + 1) % memory.size();
            }
    };
} // namespace BlockLibraries::BasicBlocksBasicCpp

#endif /* BLOCK_LIBRARIES_BASIC_BLOCKS_DELAY */
