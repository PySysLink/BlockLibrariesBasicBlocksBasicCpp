#ifndef BLOCK_LIBRARIES_BASIC_BLOCKS_LOGICAL_OPERATOR
#define BLOCK_LIBRARIES_BASIC_BLOCKS_LOGICAL_OPERATOR

#include "../Common/Block.h"

namespace BlockLibraries::BasicBlocksBasicCpp
{
    // Element by element. XOR is true when an odd number of inputs are true.
    template <typename T>
    class LogicalOperator : public BlockTypeSupports::BasicCppSupport::SimulationBlockCpp<T>
    {
        private:
            enum class Operator { And, Or, Xor, Nand, Nor, Xnor, Not };

            Operator logicalOperator;

        public:
            LogicalOperator(const ConfigurationValues& configuration, EventsHandler eventsHandler, int inputPortNumber, int outputPortNumber)
                : BlockTypeSupports::BasicCppSupport::SimulationBlockCpp<T>(configuration, eventsHandler, inputPortNumber, outputPortNumber, true),
                  logicalOperator(GetOption<Operator>(configuration, "Operator", {"AND", "OR", "XOR", "NAND", "NOR", "XNOR", "NOT"}))
            {
                if (inputPortNumber < 1 || (logicalOperator == Operator::Not && inputPortNumber != 1))
                {
                    throw std::invalid_argument("NOT needs one input, and the other operators at least one.");
                }
                this->sampleTime = InheritedSampleTime();
            }

            std::vector<T> ComputeOutputsOfCppBlock(const std::vector<T> inputs, const SampleTimePointer, double, bool = false) override
            {
                T result = inputs[0];
                for (std::size_t i = 1; i < inputs.size(); i++)
                {
                    result = MapElements<bool>(result, T(inputs[i]), [this](bool a, bool b, Eigen::Index) {
                        switch (logicalOperator)
                        {
                            case Operator::And: case Operator::Nand: return a && b;
                            case Operator::Or: case Operator::Nor: return a || b;
                            default: return a != b;
                        }
                    });
                }
                if (logicalOperator >= Operator::Nand)
                {
                    result = MapElements<bool>(result, [](bool a, Eigen::Index) { return !a; });
                }
                return {result};
            }
    };
} // namespace BlockLibraries::BasicBlocksBasicCpp

#endif /* BLOCK_LIBRARIES_BASIC_BLOCKS_LOGICAL_OPERATOR */
