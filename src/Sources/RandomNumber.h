#ifndef BLOCK_LIBRARIES_BASIC_BLOCKS_RANDOM_NUMBER
#define BLOCK_LIBRARIES_BASIC_BLOCKS_RANDOM_NUMBER

#include <cmath>
#include <random>
#include "../Common/Block.h"

namespace BlockLibraries::BasicBlocksBasicCpp
{
    // A new random number in each sample. The same seed always gives the same sequence.
    class RandomNumber : public BlockTypeSupports::BasicCppSupport::SimulationBlockCpp<double>
    {
        private:
            enum class Distribution { Uniform, Normal };

            Distribution distribution;
            double minimum;
            double maximum;
            double mean;
            double standardDeviation;
            std::mt19937_64 generator;
            double value;

            // The distributions of the standard library give different sequences in each compiler
            double Uniform()
            {
                return static_cast<double>(generator() >> 11) * 0x1.0p-53; // [0, 1)
            }

            double Next()
            {
                if (distribution == Distribution::Uniform)
                {
                    return minimum + (maximum - minimum) * Uniform();
                }
                const double radius = std::sqrt(-2 * std::log(1 - Uniform())); // Box-Muller
                return mean + standardDeviation * radius * std::cos(2 * M_PI * Uniform());
            }

        public:
            RandomNumber(const ConfigurationValues& configuration, EventsHandler eventsHandler, int inputPortNumber, int outputPortNumber)
                : SimulationBlockCpp(configuration, eventsHandler, inputPortNumber, outputPortNumber, false),
                  distribution(GetOption<Distribution>(configuration, "Distribution", {"uniform", "normal"})),
                  minimum(GetValue<double>(configuration, "Minimum", 0.0)),
                  maximum(GetValue<double>(configuration, "Maximum", 1.0)),
                  mean(GetValue<double>(configuration, "Mean", 0.0)),
                  standardDeviation(GetValue<double>(configuration, "StandardDeviation", 1.0)),
                  generator(static_cast<std::uint64_t>(GetValue<int>(configuration, "Seed", 0)))
            {
                if (minimum > maximum)
                {
                    throw std::invalid_argument("Minimum must be <= Maximum.");
                }
                if (standardDeviation < 0)
                {
                    throw std::invalid_argument("StandardDeviation can not be negative.");
                }
                this->sampleTime = DiscreteSampleTime(configuration);
                value = Next();
            }

            std::vector<double> ComputeOutputsOfCppBlock(const std::vector<double>, const SampleTimePointer, double, bool = false) override
            {
                return {value};
            }

            void UpdateStatesOfCppBlock(const std::vector<double>, const SampleTimePointer, double) override
            {
                value = Next();
            }
    };
} // namespace BlockLibraries::BasicBlocksBasicCpp

#endif /* BLOCK_LIBRARIES_BASIC_BLOCKS_RANDOM_NUMBER */
