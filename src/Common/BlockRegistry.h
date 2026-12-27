#ifndef BLOCK_LIBRARIES_BASIC_BLOCKS_BLOCK_REGISTRY
#define BLOCK_LIBRARIES_BASIC_BLOCKS_BLOCK_REGISTRY

#include <complex>
#include <functional>
#include <map>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>
#include <PySysLinkBase/FullySupportedSignalValue.h>
#include <PySysLinkBase/ISimulationBlock.h>
#include "Configuration.h"

namespace BlockLibraries::BasicBlocksBasicCpp
{
    using ComplexDouble = std::complex<double>;
    using PySysLinkBase::IntMatrix;
    using PySysLinkBase::DoubleMatrix;
    using PySysLinkBase::BoolMatrix;
    using PySysLinkBase::ComplexMatrix;

    template <typename T> inline const char* TypeName();
    template <> inline const char* TypeName<int>() { return "int"; }
    template <> inline const char* TypeName<double>() { return "double"; }
    template <> inline const char* TypeName<bool>() { return "bool"; }
    template <> inline const char* TypeName<ComplexDouble>() { return "complex_double"; }
    template <> inline const char* TypeName<std::string>() { return "string"; }
    template <> inline const char* TypeName<IntMatrix>() { return "matrix<int>"; }
    template <> inline const char* TypeName<DoubleMatrix>() { return "matrix<double>"; }
    template <> inline const char* TypeName<BoolMatrix>() { return "matrix<bool>"; }
    template <> inline const char* TypeName<ComplexMatrix>() { return "matrix<complex_double>"; }

    // Knows how to create each block class for each combination of input and output types
    class BlockRegistry
    {
        public:
            using Creator = std::function<std::unique_ptr<PySysLinkBase::ISimulationBlock>(const ConfigurationValues&, EventsHandler, int, int)>;

        private:
            std::map<std::string, std::map<std::pair<std::string, std::string>, Creator>> creators;

        public:
            void AddCreator(const std::string& blockClass, const std::string& inputType, const std::string& outputType, Creator creator)
            {
                creators[blockClass][{inputType, outputType}] = std::move(creator);
            }

            // A block for given input and output types: registry.AddTyped<TypeConversion<double, int>, double, int>("TypeConversion")
            template <typename Block, typename Input, typename Output = Input>
            void AddTyped(const std::string& blockClass)
            {
                AddCreator(blockClass, TypeName<Input>(), TypeName<Output>(),
                    [](const ConfigurationValues& configuration, EventsHandler eventsHandler, int inputPortNumber, int outputPortNumber) {
                        return std::make_unique<Block>(configuration, eventsHandler, inputPortNumber, outputPortNumber);
                    });
            }

            // A block with the same type in inputs and outputs, for several types: registry.Add<Gain, int, double>("Gain")
            template <template <typename> class Block, typename... Types>
            void Add(const std::string& blockClass)
            {
                (AddTyped<Block<Types>, Types>(blockClass), ...);
            }

            // For blocks that find the types of their ports in the configuration
            void AddForAnyType(const std::string& blockClass, Creator creator)
            {
                creators[blockClass][{"any", "any"}] = std::move(creator);
            }

            std::vector<std::string> GetBlockClasses() const
            {
                std::vector<std::string> blockClasses;
                for (const auto& [blockClass, creatorsOfClass] : creators)
                {
                    blockClasses.push_back(blockClass);
                }
                return blockClasses;
            }

            std::unique_ptr<PySysLinkBase::ISimulationBlock> Create(
                const std::string& blockClass, const std::string& inputType, const std::string& outputType,
                const ConfigurationValues& configuration, EventsHandler eventsHandler, int inputPortNumber, int outputPortNumber) const
            {
                const auto creatorsOfClass = creators.find(blockClass);
                if (creatorsOfClass == creators.end())
                {
                    throw std::out_of_range("Block type not found: " + blockClass);
                }

                auto creator = creatorsOfClass->second.find({inputType, outputType});
                if (creator == creatorsOfClass->second.end())
                {
                    creator = creatorsOfClass->second.find({"any", "any"});
                }
                if (creator == creatorsOfClass->second.end())
                {
                    std::string message = blockClass + " does not support input type " + inputType + " with output type " + outputType + ". Supported types:";
                    for (const auto& [types, unused] : creatorsOfClass->second)
                    {
                        message += "\n  - " + (types.first == types.second ? types.first : types.first + " -> " + types.second);
                    }
                    throw std::invalid_argument(message);
                }

                try
                {
                    return creator->second(configuration, eventsHandler, inputPortNumber, outputPortNumber);
                }
                catch (const std::exception& error)
                {
                    throw std::runtime_error("Error in block " + GetValue<std::string>(configuration, "Name", blockClass) + " (" + blockClass + "): " + error.what());
                }
            }
    };
} // namespace BlockLibraries::BasicBlocksBasicCpp

#endif /* BLOCK_LIBRARIES_BASIC_BLOCKS_BLOCK_REGISTRY */
