#ifndef BLOCK_LIBRARIES_BASIC_BLOCKS_COMPARISON
#define BLOCK_LIBRARIES_BASIC_BLOCKS_COMPARISON

#include <vector>
#include "../Common/Configuration.h"

namespace BlockLibraries::BasicBlocksBasicCpp
{
    enum class Comparison { Less, LessOrEqual, Greater, GreaterOrEqual, Equal, NotEqual };

    inline Comparison GetComparison(const ConfigurationValues& configuration)
    {
        const std::vector<std::string> options = {"<", "<=", ">", ">=", "==", "!="};
        if (configuration.count("Operator") == 0)
        {
            return Comparison::GreaterOrEqual;
        }
        return GetOption<Comparison>(configuration, "Operator", options);
    }

    template <typename T>
    bool Compare(Comparison comparison, const T& a, const T& b)
    {
        switch (comparison)
        {
            case Comparison::Less: return a < b;
            case Comparison::LessOrEqual: return a <= b;
            case Comparison::Greater: return a > b;
            case Comparison::GreaterOrEqual: return a >= b;
            case Comparison::Equal: return a == b;
            default: return a != b;
        }
    }

    // One of the values changes between negative and not negative exactly when the result of the comparison changes
    inline void AddZeroCrossings(Comparison comparison, double a, double b, std::vector<double>& zeroCrossings)
    {
        if (comparison != Comparison::Greater && comparison != Comparison::LessOrEqual)
        {
            zeroCrossings.push_back(a - b);
        }
        if (comparison != Comparison::Less && comparison != Comparison::GreaterOrEqual)
        {
            zeroCrossings.push_back(b - a);
        }
    }
} // namespace BlockLibraries::BasicBlocksBasicCpp

#endif /* BLOCK_LIBRARIES_BASIC_BLOCKS_COMPARISON */
