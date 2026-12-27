#ifndef BLOCK_LIBRARIES_BASIC_BLOCKS_ELEMENT_FUNCTION
#define BLOCK_LIBRARIES_BASIC_BLOCKS_ELEMENT_FUNCTION

#include <map>
#include <optional>
#include "../Common/Block.h"
#include "Rounding.h"

namespace BlockLibraries::BasicBlocksBasicCpp
{
    // Applies a function to each element of the input, or to each pair of elements of its two inputs
    template <typename T>
    class ElementFunction : public BlockWithZeroCrossings<T>
    {
        private:
            using Element = ElementOf<T>;
            using Function1 = Element (*)(Element);
            using Function2 = Element (*)(Element, Element);

            static constexpr bool isInteger = std::is_integral_v<Element>;
            static constexpr bool isReal = std::is_same_v<Element, double>;

            // One of these
            Function1 function1 = nullptr;
            Function2 function2 = nullptr;
            std::optional<SteppedFunction> steppedFunction;     // Rounding and sign
            std::optional<SteppedFunction> remainderFunction;   // x - y * floor(x / y) for mod, and with fix for rem
            bool isAbsoluteValue = false;

            std::vector<double> steps; // Value of the function with jumps for each element, at the start of the step

            static std::map<std::string, Function1> GetFunctions1()
            {
                std::map<std::string, Function1> functions = {
                    {"square", [](Element x) { return x * x; }},
                };
                if constexpr (isInteger)
                {
                    functions["abs"] = [](Element x) { return std::abs(x); };
                }
                else
                {
                    functions.insert({
                        {"reciprocal", [](Element x) { return 1.0 / x; }},
                        {"sqrt", [](Element x) { return Element(std::sqrt(x)); }},
                        {"exp", [](Element x) { return Element(std::exp(x)); }},
                        {"log", [](Element x) { return Element(std::log(x)); }},
                        {"log10", [](Element x) { return Element(std::log10(x)); }},
                        {"sin", [](Element x) { return Element(std::sin(x)); }},
                        {"cos", [](Element x) { return Element(std::cos(x)); }},
                        {"tan", [](Element x) { return Element(std::tan(x)); }},
                        {"asin", [](Element x) { return Element(std::asin(x)); }},
                        {"acos", [](Element x) { return Element(std::acos(x)); }},
                        {"atan", [](Element x) { return Element(std::atan(x)); }},
                        {"sinh", [](Element x) { return Element(std::sinh(x)); }},
                        {"cosh", [](Element x) { return Element(std::cosh(x)); }},
                        {"tanh", [](Element x) { return Element(std::tanh(x)); }},
                        {"asinh", [](Element x) { return Element(std::asinh(x)); }},
                        {"acosh", [](Element x) { return Element(std::acosh(x)); }},
                        {"atanh", [](Element x) { return Element(std::atanh(x)); }},
                    });
                    if constexpr (isReal)
                    {
                        functions["abs"] = [](Element x) { return std::abs(x); };
                        functions["log2"] = [](Element x) { return std::log2(x); };
                    }
                    else
                    {
                        functions["conj"] = [](Element x) { return std::conj(x); };
                    }
                }
                return functions;
            }

            static std::map<std::string, Function2> GetFunctions2()
            {
                std::map<std::string, Function2> functions;
                if constexpr (!isInteger)
                {
                    functions["pow"] = [](Element x, Element y) { return Element(std::pow(x, y)); };
                }
                if constexpr (isReal)
                {
                    functions["hypot"] = [](Element x, Element y) { return std::hypot(x, y); };
                    functions["atan2"] = [](Element y, Element x) { return std::atan2(y, x); };
                }
                if constexpr (isInteger)
                {
                    functions["rem"] = [](Element x, Element y) { return y == 0 ? x : x % y; };
                    functions["mod"] = [](Element x, Element y) {
                        const Element remainder = y == 0 ? x : x % y;
                        return remainder != 0 && y != 0 && (remainder < 0) != (y < 0) ? remainder + y : remainder;
                    };
                }
                return functions;
            }

            static std::map<std::string, SteppedFunction> GetSteppedFunctions()
            {
                if constexpr (isReal)
                {
                    return {{"floor", SteppedFunction::Floor}, {"ceil", SteppedFunction::Ceil}, {"round", SteppedFunction::Round},
                            {"fix", SteppedFunction::Fix}, {"sign", SteppedFunction::Sign}};
                }
                else if constexpr (isInteger)
                {
                    return {{"sign", SteppedFunction::Sign}};
                }
                else
                {
                    return {};
                }
            }

            static std::map<std::string, SteppedFunction> GetRemainderFunctions()
            {
                if constexpr (isReal)
                {
                    return {{"mod", SteppedFunction::Floor}, {"rem", SteppedFunction::Fix}};
                }
                else
                {
                    return {};
                }
            }

            template <typename F>
            static bool Find(const std::map<std::string, F>& functions, const std::string& name, F& function)
            {
                const auto found = functions.find(name);
                if (found != functions.end())
                {
                    function = found->second;
                }
                return found != functions.end();
            }

            template <typename F>
            static void AddNames(const std::map<std::string, F>& functions, std::string& names)
            {
                for (const auto& [name, unused] : functions)
                {
                    names += " " + name;
                }
            }

            double GetStep(double x, Eigen::Index i, SteppedFunction function, bool isHeld, bool isMinorStep)
            {
                if (steps.size() <= static_cast<std::size_t>(i))
                {
                    steps.resize(i + 1);
                    isHeld = false;
                }
                if (isHeld)
                {
                    return steps[i];
                }
                const double step = ApplySteppedFunction(function, x);
                if (!isMinorStep)
                {
                    steps[i] = step;
                }
                return step;
            }

        protected:
            std::vector<double> GetZeroCrossings(const std::vector<T>& inputs) const override
            {
                std::vector<double> zeroCrossings;
                if constexpr (isReal)
                {
                    auto add = [&](SteppedFunction function, double x, Eigen::Index i) {
                        const auto values = GetSteppedFunctionZeroCrossings(function, x, steps.at(i));
                        zeroCrossings.push_back(values.first);
                        zeroCrossings.push_back(values.second);
                    };
                    if (steppedFunction)
                    {
                        MapElements<double>(inputs[0], [&](double x, Eigen::Index i) { add(*steppedFunction, x, i); return 0.0; });
                    }
                    else if (remainderFunction)
                    {
                        MapElements<double>(inputs[0], inputs[1], [&](double x, double y, Eigen::Index i) { add(*remainderFunction, y == 0 ? 0 : x / y, i); return 0.0; });
                    }
                    else if (isAbsoluteValue)
                    {
                        MapElements<double>(inputs[0], [&](double x, Eigen::Index) { zeroCrossings.push_back(x); return 0.0; });
                    }
                }
                return zeroCrossings;
            }

        public:
            ElementFunction(const ConfigurationValues& configuration, EventsHandler eventsHandler, int inputPortNumber, int outputPortNumber)
                : BlockWithZeroCrossings<T>(configuration, eventsHandler, inputPortNumber, outputPortNumber)
            {
                const std::string name = GetValue<std::string>(configuration, "Function");
                SteppedFunction function;
                int functionInputs = 1;
                if (Find(GetSteppedFunctions(), name, function))
                {
                    steppedFunction = function;
                }
                else if (Find(GetRemainderFunctions(), name, function))
                {
                    remainderFunction = function;
                    functionInputs = 2;
                }
                else if (Find(GetFunctions2(), name, function2))
                {
                    functionInputs = 2;
                }
                else if (!Find(GetFunctions1(), name, function1))
                {
                    std::string names;
                    AddNames(GetFunctions1(), names);
                    AddNames(GetFunctions2(), names);
                    AddNames(GetSteppedFunctions(), names);
                    AddNames(GetRemainderFunctions(), names);
                    throw std::invalid_argument("Function '" + name + "' is not available for this data type. The available ones are:" + names);
                }
                isAbsoluteValue = name == "abs";

                if (inputPortNumber != functionInputs)
                {
                    throw std::invalid_argument("Function '" + name + "' needs " + std::to_string(functionInputs) + " inputs, not " + std::to_string(inputPortNumber) + ".");
                }
            }

            std::vector<T> ComputeOutputsOfCppBlock(const std::vector<T> inputs, const SampleTimePointer sampleTime, double, bool isMinorStep = false) override
            {
                if (function1)
                {
                    return {MapElements<Element>(inputs[0], [this](const Element& x, Eigen::Index) { return function1(x); })};
                }
                if (function2)
                {
                    return {MapElements<Element>(inputs[0], inputs[1], [this](const Element& x, const Element& y, Eigen::Index) { return function2(x, y); })};
                }
                if constexpr (isReal || isInteger)
                {
                    const bool isHeld = this->IsHeld(sampleTime, isMinorStep);
                    if (steppedFunction)
                    {
                        return {MapElements<Element>(inputs[0], [&](const Element& x, Eigen::Index i) {
                            return static_cast<Element>(GetStep(x, i, *steppedFunction, isHeld, isMinorStep));
                        })};
                    }
                    return {MapElements<Element>(inputs[0], inputs[1], [&](const Element& x, const Element& y, Eigen::Index i) {
                        const double step = GetStep(y == 0 ? 0 : static_cast<double>(x) / y, i, *remainderFunction, isHeld, isMinorStep);
                        return static_cast<Element>(y == 0 ? x : x - y * step);
                    })};
                }
                throw std::logic_error("ElementFunction without a function.");
            }
    };
} // namespace BlockLibraries::BasicBlocksBasicCpp

#endif /* BLOCK_LIBRARIES_BASIC_BLOCKS_ELEMENT_FUNCTION */
