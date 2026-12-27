#ifndef BLOCK_LIBRARIES_BASIC_BLOCKS_CONFIGURATION
#define BLOCK_LIBRARIES_BASIC_BLOCKS_CONFIGURATION

#include <algorithm>
#include <map>
#include <memory>
#include <stdexcept>
#include <string>
#include <variant>
#include <vector>
#include <PySysLinkBase/ConfigurationValue.h>
#include <PySysLinkBase/IBlockEventsHandler.h>
#include <PySysLinkBase/SampleTime.h>

namespace BlockLibraries::BasicBlocksBasicCpp
{
    using ConfigurationValues = std::map<std::string, PySysLinkBase::ConfigurationValue>;
    using EventsHandler = std::shared_ptr<PySysLinkBase::IBlockEventsHandler>;
    using SampleTimePointer = std::shared_ptr<PySysLinkBase::SampleTime>;

    template <typename T>
    T GetValue(const ConfigurationValues& configuration, const std::string& name)
    {
        return PySysLinkBase::ConfigurationValueManager::TryGetConfigurationValue<T>(name, configuration);
    }

    // The default is only for missing values. A value of the wrong type is an error.
    template <typename T>
    T GetValue(const ConfigurationValues& configuration, const std::string& name, const T& defaultValue)
    {
        return configuration.count(name) == 0 ? defaultValue : GetValue<T>(configuration, name);
    }

    // For the values that can change during the simulation. Returns false, without changes, if the type is not the correct one.
    template <typename T>
    bool TryUpdateValue(T& value, const PySysLinkBase::ConfigurationValue& newValue)
    {
        if (const T* typedValue = std::get_if<T>(&newValue))
        {
            value = *typedValue;
            return true;
        }
        return false;
    }

    // Index of the value in options, to convert it to an enumeration with the same order. The first option is the default.
    template <typename Enumeration>
    Enumeration GetOption(const ConfigurationValues& configuration, const std::string& name, const std::vector<std::string>& options)
    {
        const std::string value = GetValue<std::string>(configuration, name, options.front());
        const auto option = std::find(options.begin(), options.end(), value);
        if (option == options.end())
        {
            std::string message = name + " can not be '" + value + "', the options are:";
            for (const auto& validOption : options)
            {
                message += " '" + validOption + "'";
            }
            throw std::invalid_argument(message);
        }
        return static_cast<Enumeration>(option - options.begin());
    }

    inline SampleTimePointer InheritedSampleTime(const std::vector<PySysLinkBase::SampleTimeType>& supportedTypes = {
        PySysLinkBase::SampleTimeType::constant, PySysLinkBase::SampleTimeType::continuous, PySysLinkBase::SampleTimeType::discrete})
    {
        return std::make_shared<PySysLinkBase::SampleTime>(PySysLinkBase::SampleTimeType::inherited, supportedTypes);
    }

    inline SampleTimePointer ContinuousSampleTime(const ConfigurationValues& configuration)
    {
        return std::make_shared<PySysLinkBase::SampleTime>(
            PySysLinkBase::SampleTimeType::continuous, GetValue<int>(configuration, "ContinuousSampleTimeGroup", 0));
    }

    // From the SampleTime value, where -1 is inherited
    inline SampleTimePointer DiscreteSampleTime(const ConfigurationValues& configuration, const std::string& name = "SampleTime")
    {
        const double sampleTime = GetValue<double>(configuration, name, -1.0);
        if (sampleTime == -1)
        {
            return InheritedSampleTime({PySysLinkBase::SampleTimeType::discrete});
        }
        if (!(sampleTime > 0))
        {
            throw std::invalid_argument(name + " must be greater than 0 or equal to -1 for inherited sample time.");
        }
        return std::make_shared<PySysLinkBase::SampleTime>(PySysLinkBase::SampleTimeType::discrete, sampleTime);
    }

    enum class TimeDomain { Continuous, Discrete, Inherited };

    inline TimeDomain GetTimeDomain(const ConfigurationValues& configuration)
    {
        return GetOption<TimeDomain>(configuration, "TimeDomain", {"continuous", "discrete", "inherited"});
    }

    inline SampleTimePointer SampleTimeFromTimeDomain(const ConfigurationValues& configuration)
    {
        switch (GetTimeDomain(configuration))
        {
            case TimeDomain::Continuous: return ContinuousSampleTime(configuration);
            case TimeDomain::Discrete: return DiscreteSampleTime(configuration);
            default: return InheritedSampleTime({PySysLinkBase::SampleTimeType::continuous, PySysLinkBase::SampleTimeType::discrete});
        }
    }
} // namespace BlockLibraries::BasicBlocksBasicCpp

#endif /* BLOCK_LIBRARIES_BASIC_BLOCKS_CONFIGURATION */
