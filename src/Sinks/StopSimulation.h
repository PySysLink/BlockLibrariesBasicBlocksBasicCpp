#ifndef BLOCK_LIBRARIES_BASIC_BLOCKS_STOP_SIMULATION
#define BLOCK_LIBRARIES_BASIC_BLOCKS_STOP_SIMULATION

#include <PySysLinkBase/BlockEvents/StopSimulationBlockEvent.h>
#include "../Common/Block.h"

namespace BlockLibraries::BasicBlocksBasicCpp
{
    // Ends the simulation, or makes it fail, when the input is StopWhen
    class StopSimulation : public BlockTypeSupports::BasicCppSupport::SimulationBlockCpp<bool>
    {
        private:
            enum class Action { Stop, Error };

            bool stopWhen;
            Action action;
            std::string message;

        public:
            StopSimulation(const ConfigurationValues& configuration, EventsHandler eventsHandler, int inputPortNumber, int outputPortNumber)
                : SimulationBlockCpp(configuration, eventsHandler, inputPortNumber, outputPortNumber, true),
                  stopWhen(GetValue<bool>(configuration, "StopWhen", true)),
                  action(GetOption<Action>(configuration, "Action", {"stop", "error"})),
                  message(GetValue<std::string>(configuration, "Message", ""))
            {
                this->sampleTime = InheritedSampleTime();
            }

            std::vector<bool> ComputeOutputsOfCppBlock(const std::vector<bool>, const SampleTimePointer, double, bool = false) override
            {
                return {};
            }

            void UpdateStatesOfCppBlock(const std::vector<bool> inputs, const SampleTimePointer, double currentTime) override
            {
                if (inputs[0] != stopWhen)
                {
                    return;
                }
                const std::string reason = "Block " + this->GetName() + " stopped the simulation at time " + std::to_string(currentTime) + (message.empty() ? "." : ": " + message);
                if (action == Action::Error)
                {
                    throw std::runtime_error(reason);
                }
                this->NotifyEvent(std::make_shared<PySysLinkBase::StopSimulationBlockEvent>(currentTime, reason));
            }
    };
} // namespace BlockLibraries::BasicBlocksBasicCpp

#endif /* BLOCK_LIBRARIES_BASIC_BLOCKS_STOP_SIMULATION */
