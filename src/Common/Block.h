#ifndef BLOCK_LIBRARIES_BASIC_BLOCKS_BLOCK
#define BLOCK_LIBRARIES_BASIC_BLOCKS_BLOCK

#include <limits>
#include <utility>
#include <vector>
#include <BlockTypeSupports/BasicCppSupport/SimulationBlockCpp.h>
#include "Configuration.h"
#include "Elements.h"

namespace BlockLibraries::BasicBlocksBasicCpp
{
    inline std::vector<std::pair<double, double>> ToEvents(const std::vector<double>& zeroCrossings)
    {
        std::vector<std::pair<double, double>> events;
        for (const double value : zeroCrossings)
        {
            events.push_back({value, std::numeric_limits<double>::quiet_NaN()});
        }
        return events;
    }

    // Base of the blocks whose output can have corners or jumps.
    //
    // GetZeroCrossings returns values that change between negative and not negative when the block goes from one part of
    // its function to another. The solver makes a time hit just after each change.
    //
    // While the solver evaluates a step, a block with jumps has to stay in the part of the function where it was at the
    // start of the step (IsHeld is true), or the solver would try to integrate through the jump.
    template <typename I, typename O = I>
    class BlockWithZeroCrossings : public BlockTypeSupports::BasicCppSupport::SimulationBlockCpp<I, O>
    {
        private:
            bool zeroCrossingDetection;

        protected:
            virtual std::vector<double> GetZeroCrossings(const std::vector<I>& inputs) const = 0;

            bool IsHeld(const SampleTimePointer& sampleTime, bool isMinorStep) const
            {
                return isMinorStep && zeroCrossingDetection && sampleTime->GetSampleTimeType() == PySysLinkBase::SampleTimeType::continuous;
            }

        public:
            BlockWithZeroCrossings(const ConfigurationValues& configuration, EventsHandler eventsHandler, int inputPortNumber, int outputPortNumber)
                : BlockTypeSupports::BasicCppSupport::SimulationBlockCpp<I, O>(configuration, eventsHandler, inputPortNumber, outputPortNumber, true),
                  zeroCrossingDetection(GetValue<bool>(configuration, "ZeroCrossingDetection", true))
            {
                this->sampleTime = InheritedSampleTime();
            }

            const std::vector<std::pair<double, double>> GetEvents(const std::vector<I> inputs, const SampleTimePointer, double, std::vector<double>, bool = false) const override
            {
                return zeroCrossingDetection ? ToEvents(GetZeroCrossings(inputs)) : std::vector<std::pair<double, double>>{};
            }
    };
} // namespace BlockLibraries::BasicBlocksBasicCpp

#endif /* BLOCK_LIBRARIES_BASIC_BLOCKS_BLOCK */
