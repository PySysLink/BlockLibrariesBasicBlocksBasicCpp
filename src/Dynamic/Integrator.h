#ifndef BLOCK_LIBRARIES_BASIC_BLOCKS_INTEGRATOR
#define BLOCK_LIBRARIES_BASIC_BLOCKS_INTEGRATOR

#include <BlockTypeSupports/BasicCppSupport/SimulationBlockCppWithContinuousStates.h>
#include "../Common/Block.h"

namespace BlockLibraries::BasicBlocksBasicCpp
{
    // Integral of each element of the input. The size of a matrix is the one of InitialValue.
    template <typename T>
    class Integrator : public BlockTypeSupports::BasicCppSupport::SimulationBlockCppWithContinuousStates<T>
    {
        private:
            enum class Mode { Free, AtUpperLimit, AtLowerLimit };

            T initialValue; // Only its size is used after the start
            std::vector<double> states;
            bool zeroCrossingDetection;

            // An integrator that reaches a limit stays there until its input takes it back. The mode only changes at the
            // time hits, so that the solver does not see jumps in the derivative.
            bool limitOutput;
            double upperLimit;
            double lowerLimit;
            std::vector<Mode> modes;

            Mode GetMode(double state, double input) const
            {
                if (limitOutput && state >= upperLimit && input >= 0) return Mode::AtUpperLimit;
                if (limitOutput && state <= lowerLimit && input <= 0) return Mode::AtLowerLimit;
                return Mode::Free;
            }

            void CheckSize(const T& input) const
            {
                if constexpr (isMatrix<T>)
                {
                    if (input.rows() != initialValue.rows() || input.cols() != initialValue.cols())
                    {
                        throw std::invalid_argument("The input of integrator " + this->GetName() + " is " + SizeText(input) + ", but its InitialValue is " + SizeText(initialValue) + ".");
                    }
                }
            }

        public:
            Integrator(const ConfigurationValues& configuration, EventsHandler eventsHandler, int inputPortNumber, int outputPortNumber)
                : BlockTypeSupports::BasicCppSupport::SimulationBlockCppWithContinuousStates<T>(configuration, eventsHandler, inputPortNumber, outputPortNumber, false),
                  initialValue(GetValue<T>(configuration, "InitialValue", T{})),
                  zeroCrossingDetection(GetValue<bool>(configuration, "ZeroCrossingDetection", true)),
                  limitOutput(GetValue<bool>(configuration, "LimitOutput", false)),
                  upperLimit(GetValue<double>(configuration, "UpperLimit", 1.0)),
                  lowerLimit(GetValue<double>(configuration, "LowerLimit", -1.0))
            {
                if (limitOutput && !(lowerLimit < upperLimit))
                {
                    throw std::invalid_argument("LowerLimit must be < UpperLimit.");
                }
                for (Eigen::Index i = 0; i < ElementNumber(initialValue); i++)
                {
                    const double state = GetElement(initialValue, i);
                    states.push_back(limitOutput ? std::clamp(state, lowerLimit, upperLimit) : state);
                }
                modes.assign(states.size(), Mode::Free);
                this->sampleTime = ContinuousSampleTime(configuration);
            }

            std::vector<T> ComputeOutputsOfCppBlock(const std::vector<T>, const SampleTimePointer, double, bool isMinorStep = false) override
            {
                const bool isLimited = limitOutput && !(isMinorStep && zeroCrossingDetection);
                return {MapElements<double>(initialValue, [&](double, Eigen::Index i) {
                    return isLimited ? std::clamp(states[i], lowerLimit, upperLimit) : states[i];
                })};
            }

            void UpdateStatesOfCppBlock(const std::vector<T> inputs, const SampleTimePointer, double) override
            {
                CheckSize(inputs[0]);
                if (limitOutput)
                {
                    for (std::size_t i = 0; i < states.size(); i++)
                    {
                        states[i] = std::clamp(states[i], lowerLimit, upperLimit);
                        modes[i] = GetMode(states[i], GetElement(inputs[0], i));
                    }
                }
            }

            const std::vector<double> GetContinuousStates() const override
            {
                return states;
            }

            void SetContinuousStates(std::vector<double> newStates) override
            {
                states = newStates;
            }

            const std::vector<double> GetContinuousStateDerivativesOfCppBlock(const std::vector<T> inputs, const SampleTimePointer, double) const override
            {
                CheckSize(inputs[0]);
                std::vector<double> derivatives(states.size());
                for (std::size_t i = 0; i < states.size(); i++)
                {
                    const double input = GetElement(inputs[0], i);
                    const Mode mode = zeroCrossingDetection ? modes[i] : GetMode(states[i], input);
                    derivatives[i] = mode == Mode::Free ? input : 0.0;
                }
                return derivatives;
            }

            const std::vector<std::pair<double, double>> GetEvents(const std::vector<T> inputs, const SampleTimePointer, double, std::vector<double> eventTimeStates, bool = false) const override
            {
                std::vector<double> zeroCrossings;
                for (std::size_t i = 0; zeroCrossingDetection && i < eventTimeStates.size(); i++)
                {
                    const double input = GetElement(inputs[0], i);
                    zeroCrossings.push_back(eventTimeStates[i]);
                    if (limitOutput)
                    {
                        zeroCrossings.push_back(modes[i] == Mode::Free ? eventTimeStates[i] - upperLimit : modes[i] == Mode::AtUpperLimit ? input : -input);
                        zeroCrossings.push_back(modes[i] == Mode::Free ? eventTimeStates[i] - lowerLimit : 1.0);
                    }
                }
                return ToEvents(zeroCrossings);
            }
    };
} // namespace BlockLibraries::BasicBlocksBasicCpp

#endif /* BLOCK_LIBRARIES_BASIC_BLOCKS_INTEGRATOR */
