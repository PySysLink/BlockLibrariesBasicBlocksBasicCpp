#ifndef BLOCK_LIBRARIES_BASIC_BLOCKS_PRODUCT
#define BLOCK_LIBRARIES_BASIC_BLOCKS_PRODUCT

#include "../Common/Block.h"

namespace BlockLibraries::BasicBlocksBasicCpp
{
    // Multiplies and divides its inputs. Operations has one character for each input: "*" or "/".
    template <typename T>
    class Product : public BlockTypeSupports::BasicCppSupport::SimulationBlockCpp<T>
    {
        private:
            using Element = ElementOf<T>;
            enum class Multiplication { Elements, Matrices };

            std::string operations;
            Multiplication multiplication;

            static Element Divide(const Element& dividend, const Element& divisor)
            {
                if constexpr (std::is_integral_v<Element>)
                {
                    if (divisor == 0)
                    {
                        throw std::domain_error("Integer division by zero.");
                    }
                }
                return dividend / divisor;
            }

            T MultiplyMatrices(const std::vector<T>& inputs) const
            {
                if constexpr (isMatrix<T> && !std::is_integral_v<Element>)
                {
                    T result;
                    for (std::size_t i = 0; i < inputs.size(); i++)
                    {
                        T factor = inputs[i];
                        if (operations[i] == '/')
                        {
                            if (factor.rows() != factor.cols())
                            {
                                throw std::invalid_argument("Only square matrices can be inverted, not " + SizeText(factor) + ".");
                            }
                            factor = factor.partialPivLu().inverse().eval();
                        }
                        result = i == 0 ? factor : Multiply<T>(result, factor);
                    }
                    return result;
                }
                else
                {
                    T result = inputs[0];
                    for (std::size_t i = 1; i < inputs.size(); i++)
                    {
                        result = Multiply<T>(result, inputs[i]);
                    }
                    return result;
                }
            }

            T MultiplyElementByElement(const std::vector<T>& inputs) const
            {
                // Multiplies first, so that the division of integers only rounds at the end
                T result;
                bool isEmpty = true;
                for (std::size_t i = 0; i < inputs.size(); i++)
                {
                    if (operations[i] == '*')
                    {
                        result = isEmpty ? T(inputs[i]) : MultiplyElements<T>(result, inputs[i]);
                        isEmpty = false;
                    }
                }
                for (std::size_t i = 0; i < inputs.size(); i++)
                {
                    if (operations[i] == '/')
                    {
                        if (isEmpty)
                        {
                            result = MapElements<Element>(inputs[i], [](const Element& element, Eigen::Index) { return Divide(Element(1), element); });
                        }
                        else
                        {
                            result = MapElements<Element>(result, inputs[i], [](const Element& dividend, const Element& divisor, Eigen::Index) { return Divide(dividend, divisor); });
                        }
                        isEmpty = false;
                    }
                }
                return result;
            }

        public:
            Product(const ConfigurationValues& configuration, EventsHandler eventsHandler, int inputPortNumber, int outputPortNumber)
                : BlockTypeSupports::BasicCppSupport::SimulationBlockCpp<T>(configuration, eventsHandler, inputPortNumber, outputPortNumber, true),
                  operations(GetValue<std::string>(configuration, "Operations", std::string(inputPortNumber, '*'))),
                  multiplication(GetOption<Multiplication>(configuration, "Multiplication", {"element-wise", "matrix"}))
            {
                if (operations.empty() || operations.find_first_not_of("*/") != std::string::npos || operations.size() != static_cast<std::size_t>(inputPortNumber))
                {
                    throw std::invalid_argument("Operations must have one character, * or /, for each input.");
                }
                if (std::is_integral_v<Element> && multiplication == Multiplication::Matrices && operations.find('/') != std::string::npos)
                {
                    throw std::invalid_argument("A matrix of integers can not be inverted, use matrix<double>.");
                }
                this->sampleTime = InheritedSampleTime();
            }

            std::vector<T> ComputeOutputsOfCppBlock(const std::vector<T> inputs, const SampleTimePointer, double, bool = false) override
            {
                if (isMatrix<T> && multiplication == Multiplication::Matrices)
                {
                    return {MultiplyMatrices(inputs)};
                }
                return {MultiplyElementByElement(inputs)};
            }
    };
} // namespace BlockLibraries::BasicBlocksBasicCpp

#endif /* BLOCK_LIBRARIES_BASIC_BLOCKS_PRODUCT */
