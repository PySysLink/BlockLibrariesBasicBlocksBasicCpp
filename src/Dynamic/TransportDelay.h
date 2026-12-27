#ifndef BLOCK_LIBRARIES_BASIC_BLOCKS_TRANSPORT_DELAY
#define BLOCK_LIBRARIES_BASIC_BLOCKS_TRANSPORT_DELAY

#include <algorithm>
#include <deque>
#include <limits>
#include <PySysLinkBase/TimeComparison.h>
#include "../Common/Block.h"

namespace BlockLibraries::BasicBlocksBasicCpp
{
    // The input of some time before. Between two time hits of the solver, the input is taken as a line.
    template <typename T>
    class TransportDelay : public BlockTypeSupports::BasicCppSupport::SimulationBlockCpp<T>
    {
        private:
            struct Sample
            {
                double time;
                T value;
            };

            double delay;
            T initialValue;
            bool zeroCrossingDetection;

            // Inputs from delay before the current time hit. Two samples with the same time are a jump of the input.
            std::deque<Sample> samples;
            double nextJump = std::numeric_limits<double>::infinity(); // Time of the first jump that the output has not made yet

            // Inputs at the end of the steps that the solver tries, to know the value at the left of a jump. The input
            // of the time hit itself is the one at the right.
            mutable std::vector<Sample> stepEnds;

            static bool AreDifferent(const T& value1, const T& value2)
            {
                if constexpr (isMatrix<T>)
                {
                    return value1.rows() != value2.rows() || value1.cols() != value2.cols() ||
                           (value1 - value2).cwiseAbs().maxCoeff() > 1e-9 * std::max(value1.cwiseAbs().maxCoeff(), value2.cwiseAbs().maxCoeff());
                }
                else
                {
                    return std::abs(value1 - value2) > 1e-9 * std::max(std::abs(value1), std::abs(value2));
                }
            }

            T GetInput(double time, bool isMinorStep) const
            {
                if (samples.empty())
                {
                    return initialValue;
                }

                auto next = samples.begin();
                if (isMinorStep && time >= nextJump)
                {
                    // The jump is for the next time hit, the solver has to see the value before it
                    next = std::find_if(samples.begin(), samples.end(), [this](const Sample& sample) { return sample.time >= nextJump; });
                    return next->value;
                }
                next = std::upper_bound(samples.begin(), samples.end(), time, [](double time, const Sample& sample) { return time < sample.time; });
                if (next != samples.end() && !isMinorStep && PySysLinkBase::AreTimesEqual(next->time, time))
                {
                    next = std::upper_bound(next, samples.end(), next->time, [](double time, const Sample& sample) { return time < sample.time; });
                }
                if (next == samples.end())
                {
                    return samples.back().value;
                }
                if (next == samples.begin())
                {
                    return initialValue;
                }
                const Sample& previous = *std::prev(next);
                const double fraction = std::clamp((time - previous.time) / (next->time - previous.time), 0.0, 1.0);
                if constexpr (isMatrix<T>)
                {
                    if (previous.value.size() != next->value.size())
                    {
                        return previous.value;
                    }
                }
                return previous.value + (next->value - previous.value) * fraction;
            }

        public:
            TransportDelay(const ConfigurationValues& configuration, EventsHandler eventsHandler, int inputPortNumber, int outputPortNumber)
                : BlockTypeSupports::BasicCppSupport::SimulationBlockCpp<T>(configuration, eventsHandler, inputPortNumber, outputPortNumber, false),
                  delay(GetValue<double>(configuration, "Delay")),
                  initialValue(GetValue<T>(configuration, "InitialValue")),
                  zeroCrossingDetection(GetValue<bool>(configuration, "ZeroCrossingDetection", true))
            {
                if (!(delay > 0))
                {
                    throw std::invalid_argument("Delay must be greater than 0.");
                }
                this->sampleTime = ContinuousSampleTime(configuration);
            }

            std::vector<T> ComputeOutputsOfCppBlock(const std::vector<T>, const SampleTimePointer, double currentTime, bool isMinorStep = false) override
            {
                return {GetInput(currentTime - delay, isMinorStep)};
            }

            void UpdateStatesOfCppBlock(const std::vector<T> inputs, const SampleTimePointer, double currentTime) override
            {
                for (const Sample& stepEnd : stepEnds)
                {
                    if (!samples.empty() && stepEnd.time > samples.back().time && PySysLinkBase::AreTimesEqual(stepEnd.time, currentTime) && AreDifferent(stepEnd.value, inputs[0]))
                    {
                        samples.push_back({currentTime, stepEnd.value});
                        break;
                    }
                }
                stepEnds.clear();
                if (samples.empty() && AreDifferent(initialValue, inputs[0]))
                {
                    samples.push_back({currentTime, initialValue});
                }
                samples.push_back({currentTime, inputs[0]});

                const double outputTime = currentTime - delay;
                while (samples.size() > 1 && (samples[1].time <= outputTime || PySysLinkBase::AreTimesEqual(samples[1].time, outputTime)))
                {
                    samples.pop_front();
                }

                nextJump = std::numeric_limits<double>::infinity();
                for (std::size_t i = 1; i < samples.size() && zeroCrossingDetection; i++)
                {
                    if (samples[i].time == samples[i - 1].time)
                    {
                        nextJump = samples[i].time;
                        break;
                    }
                }
            }

            const std::vector<std::pair<double, double>> GetEvents(const std::vector<T> inputs, const SampleTimePointer, double eventTime, std::vector<double>, bool = false) const override
            {
                if (!zeroCrossingDetection)
                {
                    return {};
                }
                stepEnds.push_back({eventTime, inputs[0]});
                return ToEvents({nextJump == std::numeric_limits<double>::infinity() ? 1.0 : eventTime - delay - nextJump});
            }

            // With steps not longer than the delay, the output only depends on inputs that are already known
            const std::vector<double> GetKnownEvents(const SampleTimePointer, double simulationStartTime, double simulationEndTime) const override
            {
                std::vector<double> events;
                for (std::int64_t i = 1; simulationStartTime + i * delay <= simulationEndTime; i++)
                {
                    events.push_back(simulationStartTime + i * delay);
                }
                return events;
            }
    };
} // namespace BlockLibraries::BasicBlocksBasicCpp

#endif /* BLOCK_LIBRARIES_BASIC_BLOCKS_TRANSPORT_DELAY */
