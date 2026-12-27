#ifndef BLOCK_LIBRARIES_BASIC_BLOCKS_SWITCH
#define BLOCK_LIBRARIES_BASIC_BLOCKS_SWITCH

#include <PySysLinkBase/ISimulationBlock.h>
#include "../Common/Block.h"
#include "../Logic/Comparison.h"

namespace BlockLibraries::BasicBlocksBasicCpp
{
    // The output is one of the inputs, selected by the first input (the control):
    //   - condition: the second input when the control is true, or its comparison with Threshold is, and the third one when not.
    //   - index: the control is the number of the input, 0 for the one after the control.
    // The control has its own type, so this block does not have a type parameter.
    class Switch : public PySysLinkBase::ISimulationBlock
    {
        private:
            enum class Mode { Condition, Index };

            Mode mode;
            Comparison comparison;
            double threshold;
            bool zeroCrossingDetection;
            std::string controlType;
            std::size_t selectedInput = 0; // At the start of the step

            std::vector<std::shared_ptr<PySysLinkBase::InputPort>> inputPorts;
            std::vector<std::shared_ptr<PySysLinkBase::OutputPort>> outputPorts;
            SampleTimePointer sampleTime;

            double GetControl() const
            {
                const auto value = inputPorts[0]->GetValue();
                if (controlType == "bool") return value->TryCastToTyped<bool>()->GetPayload();
                if (controlType == "int") return value->TryCastToTyped<int>()->GetPayload();
                return value->TryCastToTyped<double>()->GetPayload();
            }

            std::size_t GetSelectedInput() const
            {
                const double control = GetControl();
                if (mode == Mode::Condition)
                {
                    return (controlType == "bool" ? control != 0 : Compare(comparison, control, threshold)) ? 0 : 1;
                }
                if (control < 0 || control >= inputPorts.size() - 1)
                {
                    throw std::out_of_range("Switch " + this->GetName() + " can not select input " + std::to_string(static_cast<int>(control)) + ", they go from 0 to " +
                                            std::to_string(inputPorts.size() - 2) + ".");
                }
                return static_cast<std::size_t>(control);
            }

        public:
            Switch(const ConfigurationValues& configuration, EventsHandler eventsHandler)
                : ISimulationBlock(configuration, eventsHandler),
                  mode(GetOption<Mode>(configuration, "Mode", {"condition", "index"})),
                  comparison(GetComparison(configuration)),
                  threshold(GetValue<double>(configuration, "Threshold", 0.0)),
                  zeroCrossingDetection(GetValue<bool>(configuration, "ZeroCrossingDetection", true)),
                  sampleTime(InheritedSampleTime())
            {
                if (this->inputPortTypes.size() < 2 || (mode == Mode::Condition && this->inputPortTypes.size() != 3) || this->outputPortTypes.size() != 1)
                {
                    throw std::invalid_argument("A switch needs a control, the inputs to select from (two in condition mode) and one output.");
                }
                const auto& control = this->inputPortTypes[0].signalValueType;
                controlType = control ? *control : "";
                if (controlType != "int" && controlType != "bool" && !(controlType == "double" && mode == Mode::Condition))
                {
                    throw std::invalid_argument("The control of a switch must be int or bool, or double in condition mode, not '" + controlType + "'.");
                }
                for (std::size_t i = 1; i < this->inputPortTypes.size(); i++)
                {
                    if (this->inputPortTypes[i].signalValueType != this->outputPortTypes[0].signalValueType)
                    {
                        throw std::invalid_argument("The inputs to select from and the output must have the same type.");
                    }
                }
                for (const auto& type : this->inputPortTypes)
                {
                    inputPorts.push_back(PySysLinkBase::CreateInputPortOfType(type, true));
                }
                outputPorts.push_back(PySysLinkBase::CreateOutputPortOfType(this->outputPortTypes[0]));
            }

            const std::shared_ptr<PySysLinkBase::SampleTime> GetSampleTime() const override { return sampleTime; }
            void SetSampleTime(std::shared_ptr<PySysLinkBase::SampleTime> newSampleTime) override { sampleTime = newSampleTime; }
            std::vector<std::shared_ptr<PySysLinkBase::InputPort>> GetInputPorts() const override { return inputPorts; }
            const std::vector<std::shared_ptr<PySysLinkBase::OutputPort>> GetOutputPorts() const override { return outputPorts; }

            const std::vector<std::shared_ptr<PySysLinkBase::OutputPort>> _ComputeOutputsOfBlock(const SampleTimePointer computedSampleTime, double, bool isMinorStep = false) override
            {
                std::size_t selected = selectedInput;
                const bool isHeld = isMinorStep && zeroCrossingDetection && computedSampleTime->GetSampleTimeType() == PySysLinkBase::SampleTimeType::continuous;
                if (!isHeld)
                {
                    selected = GetSelectedInput();
                    if (!isMinorStep)
                    {
                        selectedInput = selected;
                    }
                }
                outputPorts[0]->SetValue(inputPorts[selected + 1]->GetValue());
                return outputPorts;
            }

            const std::vector<std::pair<double, double>> GetEvents(const SampleTimePointer, double, std::vector<double>, bool = false) const override
            {
                std::vector<double> zeroCrossings;
                if (zeroCrossingDetection && mode == Mode::Condition && controlType == "double")
                {
                    AddZeroCrossings(comparison, GetControl(), threshold, zeroCrossings);
                }
                return ToEvents(zeroCrossings);
            }

            bool _TryUpdateConfigurationValue(std::string keyName, PySysLinkBase::ConfigurationValue value) override
            {
                return keyName == "Threshold" && TryUpdateValue(threshold, value);
            }
    };
} // namespace BlockLibraries::BasicBlocksBasicCpp

#endif /* BLOCK_LIBRARIES_BASIC_BLOCKS_SWITCH */
