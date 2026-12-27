#ifndef BLOCK_LIBRARIES_BASIC_BLOCKS_LOOKUP_TABLE
#define BLOCK_LIBRARIES_BASIC_BLOCKS_LOOKUP_TABLE

#include <algorithm>
#include "../Common/Block.h"

namespace BlockLibraries::BasicBlocksBasicCpp
{
    // Table of one or two dimensions. With two, the first input selects the row and the second one the column.
    template <typename T>
    class LookupTable : public BlockWithZeroCrossings<T>
    {
        private:
            enum class Interpolation { Linear, Nearest, Previous };
            enum class Extrapolation { Clamp, Linear, Error };

            struct Position
            {
                std::ptrdiff_t start;
                std::ptrdiff_t end;
                double fraction;
            };

            struct Axis
            {
                std::vector<double> breakpoints;
                std::vector<double> boundaries;       // Where the function has a corner or a jump
                std::vector<std::ptrdiff_t> regions;  // For each element, number of boundaries below it at the start of the step

                std::ptrdiff_t FindRegion(double input) const
                {
                    return std::upper_bound(boundaries.begin(), boundaries.end(), input) - boundaries.begin();
                }
            };

            Interpolation interpolation;
            Extrapolation extrapolation;
            std::vector<Axis> axes;
            Matrix<double> table; // A column with one dimension

            Position GetPosition(const Axis& axis, double input, std::ptrdiff_t region) const
            {
                const std::ptrdiff_t last = axis.breakpoints.size() - 1;
                if (interpolation == Interpolation::Nearest)
                {
                    return {region, region, 0};
                }
                if (interpolation == Interpolation::Previous)
                {
                    const std::ptrdiff_t index = std::max<std::ptrdiff_t>(region - 1, 0);
                    return {index, index, 0};
                }
                if (extrapolation == Extrapolation::Clamp && (region == 0 || region == last + 1))
                {
                    const std::ptrdiff_t index = region == 0 ? 0 : last;
                    return {index, index, 0};
                }
                const std::ptrdiff_t start = std::clamp<std::ptrdiff_t>(region - 1, 0, last - 1);
                const double x0 = axis.breakpoints[start];
                return {start, start + 1, (input - x0) / (axis.breakpoints[start + 1] - x0)};
            }

            void AddAxis(const ConfigurationValues& configuration, const std::string& name)
            {
                Axis axis;
                axis.breakpoints = GetValue<std::vector<double>>(configuration, name);
                if (axis.breakpoints.size() < 2)
                {
                    throw std::invalid_argument(name + " must have at least two values.");
                }
                for (std::size_t i = 1; i < axis.breakpoints.size(); i++)
                {
                    if (!(axis.breakpoints[i] > axis.breakpoints[i - 1]))
                    {
                        throw std::invalid_argument(name + " must be in strictly ascending order.");
                    }
                    if (interpolation == Interpolation::Nearest)
                    {
                        axis.boundaries.push_back((axis.breakpoints[i] + axis.breakpoints[i - 1]) / 2);
                    }
                }
                if (interpolation != Interpolation::Nearest)
                {
                    axis.boundaries = axis.breakpoints;
                }
                axes.push_back(axis);
            }

        protected:
            std::vector<double> GetZeroCrossings(const std::vector<T>& inputs) const override
            {
                std::vector<double> zeroCrossings;
                for (std::size_t axisIndex = 0; axisIndex < axes.size(); axisIndex++)
                {
                    const Axis& axis = axes[axisIndex];
                    for (std::size_t i = 0; i < axis.regions.size(); i++)
                    {
                        const double input = GetElement(inputs[axisIndex], ElementNumber(inputs[axisIndex]) == 1 ? 0 : i);
                        const std::ptrdiff_t region = axis.regions[i];
                        zeroCrossings.push_back(region == 0 ? 1 : input - axis.boundaries[region - 1]);
                        zeroCrossings.push_back(region == static_cast<std::ptrdiff_t>(axis.boundaries.size()) ? 1 : input - axis.boundaries[region]);
                    }
                }
                return zeroCrossings;
            }

        public:
            LookupTable(const ConfigurationValues& configuration, EventsHandler eventsHandler, int inputPortNumber, int outputPortNumber)
                : BlockWithZeroCrossings<T>(configuration, eventsHandler, inputPortNumber, outputPortNumber),
                  interpolation(GetOption<Interpolation>(configuration, "Interpolation", {"linear", "nearest", "previous"})),
                  extrapolation(GetOption<Extrapolation>(configuration, "Extrapolation", {"clamp", "linear", "error"}))
            {
                if (inputPortNumber == 1)
                {
                    AddAxis(configuration, "Breakpoints");
                    const auto values = GetValue<std::vector<double>>(configuration, "Values");
                    table = Eigen::Map<const Matrix<double>>(values.data(), values.size(), 1);
                    if (values.size() != axes[0].breakpoints.size())
                    {
                        throw std::invalid_argument("Breakpoints and Values must have the same number of elements.");
                    }
                }
                else if (inputPortNumber == 2)
                {
                    AddAxis(configuration, "RowBreakpoints");
                    AddAxis(configuration, "ColumnBreakpoints");
                    table = GetValue<Matrix<double>>(configuration, "Table");
                    if (table.rows() != static_cast<Eigen::Index>(axes[0].breakpoints.size()) || table.cols() != static_cast<Eigen::Index>(axes[1].breakpoints.size()))
                    {
                        throw std::invalid_argument("Table must have a row for each of the RowBreakpoints and a column for each of the ColumnBreakpoints.");
                    }
                }
                else
                {
                    throw std::invalid_argument("The table can only have one or two inputs.");
                }
            }

            std::vector<T> ComputeOutputsOfCppBlock(const std::vector<T> inputs, const SampleTimePointer sampleTime, double, bool isMinorStep = false) override
            {
                const bool isHeld = this->IsHeld(sampleTime, isMinorStep);
                auto locate = [&](Axis& axis, double input, Eigen::Index i) {
                    if (static_cast<std::size_t>(i) >= axis.regions.size())
                    {
                        axis.regions.resize(i + 1, axis.FindRegion(input));
                    }
                    const std::ptrdiff_t region = isHeld ? axis.regions[i] : axis.FindRegion(input);
                    if (!isMinorStep)
                    {
                        axis.regions[i] = region;
                        // The solver can try values out of the table, only the ones that it accepts are an error
                        if (extrapolation == Extrapolation::Error && !(input >= axis.breakpoints.front() && input <= axis.breakpoints.back()))
                        {
                            throw std::out_of_range("Input " + std::to_string(input) + " is out of the table of block " + this->GetName() + ", from " +
                                                    std::to_string(axis.breakpoints.front()) + " to " + std::to_string(axis.breakpoints.back()) + ".");
                        }
                    }
                    return GetPosition(axis, input, region);
                };
                auto interpolate = [](double start, double end, double fraction) {
                    return fraction == 0 ? start : start + (end - start) * fraction;
                };

                if (axes.size() == 1)
                {
                    return {MapElements<double>(inputs[0], [&](double input, Eigen::Index i) {
                        const Position row = locate(axes[0], input, i);
                        return interpolate(table(row.start, 0), table(row.end, 0), row.fraction);
                    })};
                }
                return {MapElements<double>(inputs[0], inputs[1], [&](double rowInput, double columnInput, Eigen::Index i) {
                    const Position row = locate(axes[0], rowInput, i);
                    const Position column = locate(axes[1], columnInput, i);
                    return interpolate(interpolate(table(row.start, column.start), table(row.start, column.end), column.fraction),
                                       interpolate(table(row.end, column.start), table(row.end, column.end), column.fraction), row.fraction);
                })};
            }
    };
} // namespace BlockLibraries::BasicBlocksBasicCpp

#endif /* BLOCK_LIBRARIES_BASIC_BLOCKS_LOOKUP_TABLE */
