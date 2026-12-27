#ifndef BLOCK_LIBRARIES_BASIC_BLOCKS_TYPE_CONVERSION
#define BLOCK_LIBRARIES_BASIC_BLOCKS_TYPE_CONVERSION

#include <cmath>
#include <limits>
#include "../Common/Block.h"

namespace BlockLibraries::BasicBlocksBasicCpp
{
    // Converts a scalar to another type, or each element of a matrix.
    template <typename I, typename O>
    class TypeConversion : public BlockTypeSupports::BasicCppSupport::SimulationBlockCpp<I, O>
    {
        private:
            using InputElement = ElementOf<I>;
            using OutputElement = ElementOf<O>;
            enum class RoundingMode { Nearest, Floor, Ceil, Fix };
            enum class ComplexPart { Real, Imaginary, Magnitude, Phase };

            RoundingMode rounding;   // From double to int
            ComplexPart complexPart; // From complex_double to any other type

            OutputElement ConvertReal(double value) const
            {
                if constexpr (std::is_same_v<OutputElement, int>)
                {
                    switch (rounding)
                    {
                        case RoundingMode::Nearest: value = std::round(value); break;
                        case RoundingMode::Floor: value = std::floor(value); break;
                        case RoundingMode::Ceil: value = std::ceil(value); break;
                        case RoundingMode::Fix: value = std::trunc(value); break;
                    }
                    if (!(value >= std::numeric_limits<int>::min() && value <= std::numeric_limits<int>::max()))
                    {
                        throw std::out_of_range("Block " + this->GetName() + " can not convert " + std::to_string(value) + " to int.");
                    }
                    return static_cast<int>(value);
                }
                else if constexpr (std::is_same_v<OutputElement, bool>)
                {
                    return value != 0;
                }
                else
                {
                    return value;
                }
            }

            OutputElement Convert(const InputElement& value) const
            {
                if constexpr (std::is_same_v<InputElement, OutputElement>)
                {
                    return value;
                }
                else if constexpr (std::is_same_v<InputElement, std::complex<double>>)
                {
                    switch (complexPart)
                    {
                        case ComplexPart::Real: return ConvertReal(value.real());
                        case ComplexPart::Imaginary: return ConvertReal(value.imag());
                        case ComplexPart::Magnitude: return ConvertReal(std::abs(value));
                        default: return ConvertReal(std::arg(value));
                    }
                }
                else
                {
                    return ConvertReal(value);
                }
            }

        public:
            TypeConversion(const ConfigurationValues& configuration, EventsHandler eventsHandler, int inputPortNumber, int outputPortNumber)
                : BlockTypeSupports::BasicCppSupport::SimulationBlockCpp<I, O>(configuration, eventsHandler, inputPortNumber, outputPortNumber, true),
                  rounding(GetOption<RoundingMode>(configuration, "Rounding", {"nearest", "floor", "ceil", "fix"})),
                  complexPart(GetOption<ComplexPart>(configuration, "ComplexPart", {"real", "imaginary", "magnitude", "phase"}))
            {
                this->sampleTime = InheritedSampleTime();
            }

            std::vector<O> ComputeOutputsOfCppBlock(const std::vector<I> inputs, const SampleTimePointer, double, bool = false) override
            {
                return {MapElements<OutputElement>(I(inputs[0]), [this](const InputElement& value, Eigen::Index) { return Convert(value); })};
            }
    };
} // namespace BlockLibraries::BasicBlocksBasicCpp

#endif /* BLOCK_LIBRARIES_BASIC_BLOCKS_TYPE_CONVERSION */
