#ifndef BLOCK_LIBRARIES_BASIC_BLOCKS_ROUNDING
#define BLOCK_LIBRARIES_BASIC_BLOCKS_ROUNDING

#include <cmath>
#include <utility>

namespace BlockLibraries::BasicBlocksBasicCpp
{
    // Functions with jumps between constant values, used by the blocks that round.
    enum class SteppedFunction { Floor, Ceil, Round, Fix, Sign };

    inline double ApplySteppedFunction(SteppedFunction function, double x)
    {
        switch (function)
        {
            case SteppedFunction::Floor: return std::floor(x);
            case SteppedFunction::Ceil: return std::ceil(x);
            case SteppedFunction::Round: return std::round(x); // Halfway cases away from zero
            case SteppedFunction::Fix: return std::trunc(x);
            default: return static_cast<double>((x > 0) - (x < 0));
        }
    }

    // One of the two values changes between negative and not negative exactly when the result stops being y
    inline std::pair<double, double> GetSteppedFunctionZeroCrossings(SteppedFunction function, double x, double y)
    {
        // Limits that belong to the interval of y, or to the next ones
        auto closedLower = [x](double limit) { return x - limit; };
        auto openLower = [x](double limit) { return limit - x; };
        auto closedUpper = [x](double limit) { return limit - x; };
        auto openUpper = [x](double limit) { return x - limit; };

        switch (function)
        {
            case SteppedFunction::Floor:
                return {closedLower(y), openUpper(y + 1)};
            case SteppedFunction::Ceil:
                return {openLower(y - 1), closedUpper(y)};
            case SteppedFunction::Round:
                return {y > 0 ? closedLower(y - 0.5) : openLower(y - 0.5), y < 0 ? closedUpper(y + 0.5) : openUpper(y + 0.5)};
            case SteppedFunction::Fix:
                return {y > 0 ? closedLower(y) : openLower(y - 1), y < 0 ? closedUpper(y) : openUpper(y + 1)};
            default:
                return {y > 0 ? openLower(0) : closedLower(0), y < 0 ? openUpper(0) : closedUpper(0)};
        }
    }
} // namespace BlockLibraries::BasicBlocksBasicCpp

#endif /* BLOCK_LIBRARIES_BASIC_BLOCKS_ROUNDING */
