#ifndef BLOCK_LIBRARIES_BASIC_BLOCKS_DISCRETE_TO_CONTINUOUS
#define BLOCK_LIBRARIES_BASIC_BLOCKS_DISCRETE_TO_CONTINUOUS

#include <limits>
#include "../Common/Block.h"

namespace BlockLibraries::BasicBlocksBasicCpp
{
    // Continuous signal from a discrete one. Between samples it keeps the last value (zero order hold), or goes on with
    // the slope of the last two values (first order hold).
    template <typename T>
    class DiscreteToContinuous : public BlockTypeSupports::BasicCppSupport::SimulationBlockCpp<T>
    {
        private:
            enum class Hold { ZeroOrder, FirstOrder };
            static constexpr bool isFirstOrderAvailable = std::is_same_v<ElementOf<T>, double>;

            Hold hold;
            T previousValue{};
            T value{};
            double valueTime = std::numeric_limits<double>::quiet_NaN();
            double period = 0;

        public:
            DiscreteToContinuous(const ConfigurationValues& configuration, EventsHandler eventsHandler, int inputPortNumber, int outputPortNumber)
                : BlockTypeSupports::BasicCppSupport::SimulationBlockCpp<T>(configuration, eventsHandler, inputPortNumber, outputPortNumber, true),
                  hold(GetOption<Hold>(configuration, "Hold", {"zero order", "first order"}))
            {
                if (hold == Hold::FirstOrder && !isFirstOrderAvailable)
                {
                    throw std::invalid_argument("The first order hold is only for double and matrix<double>.");
                }
                this->sampleTime = std::make_shared<PySysLinkBase::SampleTime>(PySysLinkBase::SampleTimeType::multirate,
                    std::vector<SampleTimePointer>{DiscreteSampleTime(configuration, "DiscreteSampleTime"), ContinuousSampleTime(configuration)}, 0, 1);
            }

            std::vector<T> ComputeOutputsOfCppBlock(const std::vector<T> inputs, const SampleTimePointer sampleTime, double currentTime, bool = false) override
            {
                if (sampleTime->GetSampleTimeType() == PySysLinkBase::SampleTimeType::discrete)
                {
                    if (currentTime != valueTime)
                    {
                        previousValue = std::isnan(valueTime) ? T(inputs[0]) : value;
                    }
                    value = inputs[0];
                    valueTime = currentTime;
                    period = sampleTime->GetDiscreteSampleTime();
                }
                if constexpr (isFirstOrderAvailable)
                {
                    if (hold == Hold::FirstOrder && period > 0)
                    {
                        const double periods = (currentTime - valueTime) / period;
                        return {MapElements<double>(value, previousValue, [periods](double value, double previousValue, Eigen::Index) {
                            return value + (value - previousValue) * periods;
                        })};
                    }
                }
                return {value};
            }
    };
} // namespace BlockLibraries::BasicBlocksBasicCpp

#endif /* BLOCK_LIBRARIES_BASIC_BLOCKS_DISCRETE_TO_CONTINUOUS */
