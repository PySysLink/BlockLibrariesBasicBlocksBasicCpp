#ifndef BLOCK_LIBRARIES_BASIC_BLOCKS_RELAY
#define BLOCK_LIBRARIES_BASIC_BLOCKS_RELAY

#include "../Common/Block.h"

namespace BlockLibraries::BasicBlocksBasicCpp
{
    // Each element turns on when its input reaches OnThreshold, and off when it goes below OffThreshold
    template <typename T>
    class Relay : public BlockWithZeroCrossings<T>
    {
        private:
            double onThreshold;
            double offThreshold;
            double onValue;
            double offValue;
            bool isInitiallyOn;

            std::vector<bool> isOnBefore; // Before the current time hit
            std::vector<bool> isOn;       // After it

            bool GetNext(double input, Eigen::Index i) const
            {
                return isOnBefore[i] ? input >= offThreshold : input >= onThreshold;
            }

        protected:
            std::vector<double> GetZeroCrossings(const std::vector<T>& inputs) const override
            {
                std::vector<double> zeroCrossings;
                for (std::size_t i = 0; i < isOn.size(); i++)
                {
                    zeroCrossings.push_back(GetElement(inputs[0], i) - (isOn[i] ? offThreshold : onThreshold));
                }
                return zeroCrossings;
            }

        public:
            Relay(const ConfigurationValues& configuration, EventsHandler eventsHandler, int inputPortNumber, int outputPortNumber)
                : BlockWithZeroCrossings<T>(configuration, eventsHandler, inputPortNumber, outputPortNumber),
                  onThreshold(GetValue<double>(configuration, "OnThreshold")),
                  offThreshold(GetValue<double>(configuration, "OffThreshold")),
                  onValue(GetValue<double>(configuration, "OnValue", 1.0)),
                  offValue(GetValue<double>(configuration, "OffValue", 0.0)),
                  isInitiallyOn(GetValue<bool>(configuration, "InitiallyOn", false))
            {
                if (offThreshold > onThreshold)
                {
                    throw std::invalid_argument("OffThreshold must be <= OnThreshold.");
                }
            }

            std::vector<T> ComputeOutputsOfCppBlock(const std::vector<T> inputs, const SampleTimePointer sampleTime, double, bool isMinorStep = false) override
            {
                if (isOn.size() != static_cast<std::size_t>(ElementNumber(inputs[0])))
                {
                    isOn.assign(ElementNumber(inputs[0]), isInitiallyOn);
                    isOnBefore = isOn;
                }
                const bool isHeld = this->IsHeld(sampleTime, isMinorStep);
                return {MapElements<double>(inputs[0], [&](double input, Eigen::Index i) {
                    const bool isElementOn = isHeld ? isOn[i] : GetNext(input, i);
                    if (!isMinorStep)
                    {
                        isOn[i] = isElementOn;
                    }
                    return isElementOn ? onValue : offValue;
                })};
            }

            void UpdateStatesOfCppBlock(const std::vector<T>, const SampleTimePointer, double) override
            {
                isOnBefore = isOn;
            }
    };
} // namespace BlockLibraries::BasicBlocksBasicCpp

#endif /* BLOCK_LIBRARIES_BASIC_BLOCKS_RELAY */
