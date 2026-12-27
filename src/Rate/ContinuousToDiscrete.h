#ifndef BLOCK_LIBRARIES_BASIC_BLOCKS_CONTINUOUS_TO_DISCRETE
#define BLOCK_LIBRARIES_BASIC_BLOCKS_CONTINUOUS_TO_DISCRETE

#include "../Common/Block.h"

namespace BlockLibraries::BasicBlocksBasicCpp
{
    // Samples a continuous signal
    template <typename T>
    class ContinuousToDiscrete : public BlockTypeSupports::BasicCppSupport::SimulationBlockCpp<T>
    {
        private:
            T value{};

        public:
            ContinuousToDiscrete(const ConfigurationValues& configuration, EventsHandler eventsHandler, int inputPortNumber, int outputPortNumber)
                : BlockTypeSupports::BasicCppSupport::SimulationBlockCpp<T>(configuration, eventsHandler, inputPortNumber, outputPortNumber, true)
            {
                const SampleTimePointer inputSampleTime = configuration.count("ContinuousSampleTimeGroup") ? ContinuousSampleTime(configuration)
                                                                                                          : InheritedSampleTime({PySysLinkBase::SampleTimeType::continuous});
                this->sampleTime = std::make_shared<PySysLinkBase::SampleTime>(PySysLinkBase::SampleTimeType::multirate,
                    std::vector<SampleTimePointer>{inputSampleTime, DiscreteSampleTime(configuration, "DiscreteSampleTime")}, 0, 1);
            }

            std::vector<T> ComputeOutputsOfCppBlock(const std::vector<T> inputs, const SampleTimePointer sampleTime, double, bool = false) override
            {
                if (sampleTime->GetSampleTimeType() == PySysLinkBase::SampleTimeType::discrete)
                {
                    value = inputs[0];
                }
                return {value};
            }
    };
} // namespace BlockLibraries::BasicBlocksBasicCpp

#endif /* BLOCK_LIBRARIES_BASIC_BLOCKS_CONTINUOUS_TO_DISCRETE */
