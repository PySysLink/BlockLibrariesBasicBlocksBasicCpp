#ifndef SRC_BASIC_CPP_FACTORY
#define SRC_BASIC_CPP_FACTORY

#include <memory>
#include <string>
#include <vector>
#include <BlockTypeSupports/BasicCppSupport/IBasicCppBlockFactory.h>
#include "Common/Categories.h"

namespace BlockLibraries::BasicBlocksBasicCpp
{
    class BasicCppFactory : public BlockTypeSupports::BasicCppSupport::IBasicCppBlockFactory
    {
        private:
            BlockRegistry registry;

        public:
            BasicCppFactory()
            {
                RegisterSources(registry);
                RegisterMath(registry);
                RegisterNonlinear(registry);
                RegisterLogic(registry);
                RegisterDynamic(registry);
                RegisterRate(registry);
                RegisterRouting(registry);
                RegisterSinks(registry);
            }

            std::vector<std::string> GetSupportedBlockClasses() const override
            {
                return registry.GetBlockClasses();
            }

            std::unique_ptr<PySysLinkBase::ISimulationBlock> CreateBlock(std::string blockClass, std::map<std::string, PySysLinkBase::ConfigurationValue> blockConfiguration, 
                                                                         std::shared_ptr<PySysLinkBase::IBlockEventsHandler> blockEventsHandler,
                                                                         std::string inputDataType, std::string outputDataType, int inputPortAmount, int outputPortAmount) override
            {
                return registry.Create(blockClass, inputDataType, outputDataType, blockConfiguration, blockEventsHandler, inputPortAmount, outputPortAmount);
            }
    };
} // namespace BlockLibraries::BasicBlocksBasicCpp

#endif /* SRC_BASIC_CPP_FACTORY */
