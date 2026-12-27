#ifndef BLOCK_LIBRARIES_BASIC_BLOCKS_GAIN
#define BLOCK_LIBRARIES_BASIC_BLOCKS_GAIN

#include "../Common/Block.h"

namespace BlockLibraries::BasicBlocksBasicCpp
{
    template <typename T>
    class Gain : public BlockTypeSupports::BasicCppSupport::SimulationBlockCpp<T>
    {
        private:
            enum class Multiplication { InputByGain, GainByInput, Elements };

            T gain;
            Multiplication multiplication;

        public:
            Gain(const ConfigurationValues& configuration, EventsHandler eventsHandler, int inputPortNumber, int outputPortNumber)
                : BlockTypeSupports::BasicCppSupport::SimulationBlockCpp<T>(configuration, eventsHandler, inputPortNumber, outputPortNumber, true),
                  gain(GetValue<T>(configuration, "Gain")),
                  multiplication(GetOption<Multiplication>(configuration, "Multiplication", {"input * gain", "gain * input", "element-wise"}))
            {
                this->sampleTime = InheritedSampleTime();
            }

            std::vector<T> ComputeOutputsOfCppBlock(const std::vector<T> inputs, const SampleTimePointer, double, bool = false) override
            {
                switch (multiplication)
                {
                    case Multiplication::GainByInput: return {Multiply<T>(gain, inputs[0])};
                    case Multiplication::Elements: return {MultiplyElements<T>(inputs[0], gain)};
                    default: return {Multiply<T>(inputs[0], gain)};
                }
            }

            bool _TryUpdateConfigurationValue(std::string keyName, PySysLinkBase::ConfigurationValue value) override
            {
                return keyName == "Gain" && TryUpdateValue(gain, value);
            }
    };
} // namespace BlockLibraries::BasicBlocksBasicCpp

#endif /* BLOCK_LIBRARIES_BASIC_BLOCKS_GAIN */
