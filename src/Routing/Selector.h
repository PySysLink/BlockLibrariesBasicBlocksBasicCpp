#ifndef BLOCK_LIBRARIES_BASIC_BLOCKS_SELECTOR
#define BLOCK_LIBRARIES_BASIC_BLOCKS_SELECTOR

#include "../Common/Block.h"

namespace BlockLibraries::BasicBlocksBasicCpp
{
    // Some rows and columns of a matrix, in the given order. They are numbered from 0, and an empty list takes all of them.
    template <typename T>
    class Selector : public BlockTypeSupports::BasicCppSupport::SimulationBlockCpp<T>
    {
        private:
            std::vector<int> rows;
            std::vector<int> columns;

            std::vector<int> GetIndexes(const std::vector<int>& indexes, Eigen::Index size) const
            {
                std::vector<int> result = indexes;
                for (int i = 0; indexes.empty() && i < size; i++)
                {
                    result.push_back(i);
                }
                for (const int index : result)
                {
                    if (index < 0 || index >= size)
                    {
                        throw std::out_of_range("Selector " + this->GetName() + " can not take the row or column " + std::to_string(index) + ", they go from 0 to " + std::to_string(size - 1) + ".");
                    }
                }
                return result;
            }

        public:
            Selector(const ConfigurationValues& configuration, EventsHandler eventsHandler, int inputPortNumber, int outputPortNumber)
                : BlockTypeSupports::BasicCppSupport::SimulationBlockCpp<T>(configuration, eventsHandler, inputPortNumber, outputPortNumber, true),
                  rows(GetValue<std::vector<int>>(configuration, "Rows", {})),
                  columns(GetValue<std::vector<int>>(configuration, "Columns", {}))
            {
                this->sampleTime = InheritedSampleTime();
            }

            std::vector<T> ComputeOutputsOfCppBlock(const std::vector<T> inputs, const SampleTimePointer, double, bool = false) override
            {
                const T& input = inputs[0];
                const std::vector<int> selectedRows = GetIndexes(rows, input.rows());
                const std::vector<int> selectedColumns = GetIndexes(columns, input.cols());
                // Element by element, because Eigen can not take a list of indexes until its version 3.4
                T output(selectedRows.size(), selectedColumns.size());
                for (std::size_t row = 0; row < selectedRows.size(); row++)
                {
                    for (std::size_t column = 0; column < selectedColumns.size(); column++)
                    {
                        output(row, column) = input(selectedRows[row], selectedColumns[column]);
                    }
                }
                return {output};
            }
    };
} // namespace BlockLibraries::BasicBlocksBasicCpp

#endif /* BLOCK_LIBRARIES_BASIC_BLOCKS_SELECTOR */
