#ifndef BLOCK_LIBRARIES_BASIC_BLOCKS_TABLE_SOURCE
#define BLOCK_LIBRARIES_BASIC_BLOCKS_TABLE_SOURCE

#include <algorithm>
#include <cmath>
#include <cstdint>
#include "../Common/Block.h"

namespace BlockLibraries::BasicBlocksBasicCpp
{
    // A signal given by its values at some times. Two equal times are a jump. The solver has a time hit in each of the
    // times, so corners and jumps are exact.
    class TableSource : public BlockTypeSupports::BasicCppSupport::SimulationBlockCpp<double>
    {
        private:
            enum class Interpolation { Linear, Hold };
            enum class BeforeStart { Hold, Extrapolate };
            enum class AfterEnd { Hold, Extrapolate, Repeat };

            std::vector<double> times;
            std::vector<double> values;
            Interpolation interpolation;
            BeforeStart beforeStart;
            AfterEnd afterEnd;
            double period = 0;
            double maximumInterval;

            // Where the signal is. It only changes at the time hits, so that during a step the solver sees a line that
            // goes on, without the jump that there may be at the end of the step.
            std::int64_t repetition = 0;
            std::ptrdiff_t segment = -1; // -1 before the first time, and times.size() - 1 after the last one

            double GetTime(std::int64_t repetition, std::size_t i) const
            {
                return times[i] + repetition * period;
            }

            void FindSegment(double time)
            {
                const double tolerance = 1e-12 * std::abs(time); // The time hits may have different rounding
                repetition = 0;
                if (afterEnd == AfterEnd::Repeat && time > times.front())
                {
                    repetition = static_cast<std::int64_t>(std::floor((time - times.front()) / period));
                    if (GetTime(repetition + 1, 0) <= time + tolerance)
                    {
                        repetition += 1;
                    }
                }
                segment = -1;
                while (segment + 1 < static_cast<std::ptrdiff_t>(times.size()) && GetTime(repetition, segment + 1) <= time + tolerance)
                {
                    segment += 1;
                }
            }

            double Evaluate(double time) const
            {
                const std::ptrdiff_t last = times.size() - 1;
                if (segment < 0 && beforeStart == BeforeStart::Hold)
                {
                    return values.front();
                }
                if (interpolation == Interpolation::Hold)
                {
                    return values[std::max<std::ptrdiff_t>(segment, 0)];
                }
                if (segment == last && afterEnd != AfterEnd::Extrapolate)
                {
                    return values[last];
                }
                const std::ptrdiff_t start = std::clamp<std::ptrdiff_t>(segment, 0, last - 1);
                const double slope = (values[start + 1] - values[start]) / (times[start + 1] - times[start]);
                return values[start] + slope * (time - GetTime(repetition, start));
            }

        public:
            TableSource(const ConfigurationValues& configuration, EventsHandler eventsHandler, int inputPortNumber, int outputPortNumber)
                : SimulationBlockCpp(configuration, eventsHandler, inputPortNumber, outputPortNumber, false),
                  times(GetValue<std::vector<double>>(configuration, "Times")),
                  values(GetValue<std::vector<double>>(configuration, "Values")),
                  interpolation(GetOption<Interpolation>(configuration, "Interpolation", {"linear", "hold"})),
                  beforeStart(GetOption<BeforeStart>(configuration, "BeforeStart", {"hold", "extrapolate"})),
                  afterEnd(GetOption<AfterEnd>(configuration, "AfterEnd", {"hold", "extrapolate", "repeat"})),
                  maximumInterval(GetValue<double>(configuration, "MaximumInterval", 0.0))
            {
                if (times.empty() || times.size() != values.size())
                {
                    throw std::invalid_argument("Times and Values must have the same number of elements, and at least one.");
                }
                if (!std::is_sorted(times.begin(), times.end()))
                {
                    throw std::invalid_argument("Times must be in ascending order.");
                }
                if (interpolation == Interpolation::Linear &&
                    ((beforeStart == BeforeStart::Extrapolate && (times.size() < 2 || times[0] == times[1])) ||
                     (afterEnd == AfterEnd::Extrapolate && (times.size() < 2 || times[times.size() - 1] == times[times.size() - 2]))))
                {
                    throw std::invalid_argument("Two different Times are needed to extrapolate.");
                }
                if (afterEnd == AfterEnd::Repeat)
                {
                    const double duration = times.back() - times.front();
                    period = GetValue<double>(configuration, "Period", 0.0);
                    if (period == 0)
                    {
                        period = duration;
                    }
                    if (!(period > 0) || period < duration)
                    {
                        throw std::invalid_argument("Period must be greater than 0 and at least the time between the first and last Times.");
                    }
                }
                this->sampleTime = SampleTimeFromTimeDomain(configuration);
            }

            std::vector<double> ComputeOutputsOfCppBlock(const std::vector<double>, const SampleTimePointer, double currentTime, bool isMinorStep = false) override
            {
                if (!isMinorStep)
                {
                    FindSegment(currentTime);
                }
                return {Evaluate(currentTime)};
            }

            const std::vector<double> GetKnownEvents(const SampleTimePointer, double simulationStartTime, double simulationEndTime) const override
            {
                std::vector<double> events;
                auto addEvent = [&](double time) {
                    if (time >= simulationStartTime && time <= simulationEndTime)
                    {
                        events.push_back(time);
                    }
                };

                // The ends that go on with the same line do not need a time hit
                const bool isLinear = interpolation == Interpolation::Linear;
                const std::size_t first = isLinear && beforeStart == BeforeStart::Extrapolate && afterEnd != AfterEnd::Repeat ? 1 : 0;
                const std::size_t last = times.size() - (isLinear && afterEnd == AfterEnd::Extrapolate ? 1 : 0);

                std::int64_t repetition = 0;
                if (afterEnd == AfterEnd::Repeat)
                {
                    repetition = std::max<std::int64_t>(0, static_cast<std::int64_t>(std::floor((simulationStartTime - times.front()) / period)));
                }
                do
                {
                    for (std::size_t i = first; i < last; i++)
                    {
                        addEvent(GetTime(repetition, i));
                    }
                    repetition += 1;
                } while (afterEnd == AfterEnd::Repeat && GetTime(repetition, 0) <= simulationEndTime);

                if (maximumInterval > 0)
                {
                    const double start = std::max(times.front(), simulationStartTime);
                    for (std::int64_t i = 0; start + i * maximumInterval <= simulationEndTime; i++)
                    {
                        addEvent(start + i * maximumInterval);
                    }
                }
                return events;
            }
    };
} // namespace BlockLibraries::BasicBlocksBasicCpp

#endif /* BLOCK_LIBRARIES_BASIC_BLOCKS_TABLE_SOURCE */
