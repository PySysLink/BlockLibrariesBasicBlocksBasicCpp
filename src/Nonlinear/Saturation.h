#ifndef BLOCK_LIBRARIES_BASIC_BLOCKS_SATURATION
#define BLOCK_LIBRARIES_BASIC_BLOCKS_SATURATION

#include "../Common/Block.h"

namespace BlockLibraries::BasicBlocksBasicCpp
{
    // Limits each element of the input. A 1x1 limit is used for all the elements.
    template <typename T>
    class Saturation : public BlockWithZeroCrossings<T>
    {
        private:
            using Element = ElementOf<T>;

            T upperSaturation;
            T lowerSaturation;

            static bool AreLimitsValid(const T& lower, const T& upper)
            {
                bool areValid = true;
                MapElements<bool>(lower, upper, [&](const Element& lowerElement, const Element& upperElement, Eigen::Index) {
                    return areValid = areValid && lowerElement <= upperElement;
                });
                return areValid;
            }

        protected:
            // Without this, the solver could step over the corners of the output
            std::vector<double> GetZeroCrossings(const std::vector<T>& inputs) const override
            {
                std::vector<double> zeroCrossings;
                for (const T* limit : {&upperSaturation, &lowerSaturation})
                {
                    MapElements<bool>(inputs[0], *limit, [&](const Element& input, const Element& limitElement, Eigen::Index) {
                        zeroCrossings.push_back(static_cast<double>(input) - static_cast<double>(limitElement));
                        return true;
                    });
                }
                return zeroCrossings;
            }

        public:
            Saturation(const ConfigurationValues& configuration, EventsHandler eventsHandler, int inputPortNumber, int outputPortNumber)
                : BlockWithZeroCrossings<T>(configuration, eventsHandler, inputPortNumber, outputPortNumber),
                  upperSaturation(GetValue<T>(configuration, "UpperSaturation")),
                  lowerSaturation(GetValue<T>(configuration, "LowerSaturation"))
            {
                if (!AreLimitsValid(lowerSaturation, upperSaturation))
                {
                    throw std::invalid_argument("LowerSaturation must be <= UpperSaturation.");
                }
            }

            std::vector<T> ComputeOutputsOfCppBlock(const std::vector<T> inputs, const SampleTimePointer, double, bool = false) override
            {
                const T belowUpper = MapElements<Element>(inputs[0], upperSaturation, [](const Element& input, const Element& limit, Eigen::Index) {
                    return std::min(input, limit);
                });
                return {MapElements<Element>(belowUpper, lowerSaturation, [](const Element& input, const Element& limit, Eigen::Index) {
                    return std::max(input, limit);
                })};
            }

            bool _TryUpdateConfigurationValue(std::string keyName, PySysLinkBase::ConfigurationValue value) override
            {
                return (keyName == "UpperSaturation" && TryUpdateValue(upperSaturation, value)) ||
                       (keyName == "LowerSaturation" && TryUpdateValue(lowerSaturation, value));
            }
    };
} // namespace BlockLibraries::BasicBlocksBasicCpp

#endif /* BLOCK_LIBRARIES_BASIC_BLOCKS_SATURATION */
