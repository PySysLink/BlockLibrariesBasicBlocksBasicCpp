#ifndef BLOCK_LIBRARIES_BASIC_BLOCKS_SUMATOR
#define BLOCK_LIBRARIES_BASIC_BLOCKS_SUMATOR

#include <map>
#include <vector>
#include <variant>
#include <BlockTypeSupports/BasicCppSupport/SimulationBlockCpp.h>
#include <PySysLinkBase/SampleTime.h>
#include "../Common/Elements.h"

namespace BlockLibraries::BasicBlocksBasicCpp
{
    template <typename T>
    class Adder : public BlockTypeSupports::BasicCppSupport::SimulationBlockCpp<T>
    {
        private:
            std::vector<T> gains;

        public:
            Adder(std::map<std::string, PySysLinkBase::ConfigurationValue> configurationValues, std::shared_ptr<PySysLinkBase::IBlockEventsHandler> eventHandler, int inputPortNumber, int outputPortNumber);

            std::vector<T> ComputeOutputsOfCppBlock(const std::vector<T> inputs, std::shared_ptr<PySysLinkBase::SampleTime> sampleTime, double currentTime, bool isMinorStep=false) override;

            bool _TryUpdateConfigurationValue(std::string keyName, PySysLinkBase::ConfigurationValue value) override;
    };

    template <typename T>
    Adder<T>::Adder(std::map<std::string, PySysLinkBase::ConfigurationValue> configurationValues, std::shared_ptr<PySysLinkBase::IBlockEventsHandler> eventHandler, int inputPortNumber, int outputPortNumber)
        : BlockTypeSupports::BasicCppSupport::SimulationBlockCpp<T>(configurationValues, eventHandler, inputPortNumber, outputPortNumber, true)
    {
        this->gains = PySysLinkBase::ConfigurationValueManager::TryGetConfigurationValue<std::vector<T>>("Gains", configurationValues);
        if (inputPortNumber < 1 || this->gains.size() != static_cast<std::size_t>(inputPortNumber))
        {
            throw std::invalid_argument("The number of Gains and inputs must be the same, and at least one.");
        }
        this->sampleTime = std::make_shared<PySysLinkBase::SampleTime>(PySysLinkBase::SampleTimeType::inherited,
                                                                     std::vector<PySysLinkBase::SampleTimeType>{PySysLinkBase::SampleTimeType::constant,
                                                                                                                PySysLinkBase::SampleTimeType::continuous,
                                                                                                                PySysLinkBase::SampleTimeType::discrete});
    }

    template <typename T>
    std::vector<T> Adder<T>::ComputeOutputsOfCppBlock(const std::vector<T> inputs, std::shared_ptr<PySysLinkBase::SampleTime> sampleTime, double currentTime, bool isMinorStep)
    {
        T sumation = Multiply<T>(inputs[0], gains[0]);

        for (size_t i = 1; i < inputs.size(); ++i)
        {
            sumation = Add<T>(sumation, Multiply<T>(inputs[i], gains[i]));
        }
        return {sumation};
    }

    template <typename T>
    bool Adder<T>::_TryUpdateConfigurationValue(std::string keyName, PySysLinkBase::ConfigurationValue value)
    {
        if (keyName == "Gains")
        {
            const auto* newGains = std::get_if<std::vector<T>>(&value);
            if (newGains == nullptr || newGains->size() != this->gains.size())
            {
                return false;
            }
            this->gains = *newGains;
            return true;
        }
        return false;
    }
} // namespace BlockLibraries::BasicBlocksBasicCpp

#endif /* BLOCK_LIBRARIES_BASIC_BLOCKS_SUMATOR */
