#ifndef BLOCK_LIBRARIES_BASIC_BLOCKS_ELEMENTS
#define BLOCK_LIBRARIES_BASIC_BLOCKS_ELEMENTS

// The same operations for scalars and for each element of a matrix

#include <complex>
#include <stdexcept>
#include <string>
#include <Eigen/Dense>

namespace BlockLibraries::BasicBlocksBasicCpp
{
    template <typename T>
    using Matrix = Eigen::Matrix<T, Eigen::Dynamic, Eigen::Dynamic>;

    template <typename T>
    struct ElementTraits
    {
        using Element = T;
        static constexpr bool isMatrix = false;
        template <typename U> using WithElement = U;
    };

    template <typename T>
    struct ElementTraits<Matrix<T>>
    {
        using Element = T;
        static constexpr bool isMatrix = true;
        template <typename U> using WithElement = Matrix<U>;
    };

    template <typename T> using ElementOf = typename ElementTraits<T>::Element;
    template <typename T> constexpr bool isMatrix = ElementTraits<T>::isMatrix;
    template <typename T, typename U> using WithElement = typename ElementTraits<T>::template WithElement<U>;

    // Number of elements, 1 for scalars
    template <typename T>
    Eigen::Index ElementNumber(const T& value)
    {
        if constexpr (isMatrix<T>) return value.size();
        else return 1;
    }

    template <typename T>
    ElementOf<T> GetElement(const T& value, Eigen::Index i)
    {
        if constexpr (isMatrix<T>) return value(i);
        else return value;
    }

    // result(i) = function(value(i), i)
    template <typename O, typename T, typename F>
    WithElement<T, O> MapElements(const T& value, F&& function)
    {
        if constexpr (isMatrix<T>)
        {
            Matrix<O> result(value.rows(), value.cols());
            for (Eigen::Index i = 0; i < value.size(); i++)
            {
                result(i) = function(value(i), i);
            }
            return result;
        }
        else
        {
            return function(value, 0);
        }
    }

    template <typename T>
    std::string SizeText(const Matrix<T>& value)
    {
        return std::to_string(value.rows()) + "x" + std::to_string(value.cols());
    }

    // result(i) = function(value1(i), value2(i), i). A 1x1 matrix is used with all the elements of the other one.
    template <typename O, typename T, typename F>
    WithElement<T, O> MapElements(const T& value1, const T& value2, F&& function)
    {
        if constexpr (isMatrix<T>)
        {
            const bool isValue1Single = value1.size() == 1;
            const bool isValue2Single = value2.size() == 1;
            if (!isValue1Single && !isValue2Single && (value1.rows() != value2.rows() || value1.cols() != value2.cols()))
            {
                throw std::invalid_argument("The matrices do not have the same size: " + SizeText(value1) + " and " + SizeText(value2) + ".");
            }
            const T& largest = isValue1Single ? value2 : value1;
            Matrix<O> result(largest.rows(), largest.cols());
            for (Eigen::Index i = 0; i < largest.size(); i++)
            {
                result(i) = function(value1(isValue1Single ? 0 : i), value2(isValue2Single ? 0 : i), i);
            }
            return result;
        }
        else
        {
            return function(value1, value2, 0);
        }
    }

    template <typename T>
    T Add(const T& value1, const T& value2)
    {
        if constexpr (isMatrix<T>)
        {
            if (value1.rows() == value2.rows() && value1.cols() == value2.cols())
            {
                return value1 + value2;
            }
            return MapElements<ElementOf<T>>(value1, value2, [](const auto& element1, const auto& element2, Eigen::Index) { return element1 + element2; });
        }
        else
        {
            return value1 + value2;
        }
    }

    // Matrix product. A 1x1 matrix multiplies all the elements of the other one.
    template <typename T>
    T Multiply(const T& value1, const T& value2)
    {
        if constexpr (isMatrix<T>)
        {
            if (value1.cols() == value2.rows())
            {
                return value1 * value2;
            }
            if (value1.size() == 1)
            {
                return value1(0) * value2;
            }
            if (value2.size() == 1)
            {
                return value1 * value2(0);
            }
            throw std::invalid_argument("The matrices can not be multiplied: " + SizeText(value1) + " and " + SizeText(value2) + ".");
        }
        else
        {
            return value1 * value2;
        }
    }

    // Element by element. A 1x1 matrix multiplies all the elements of the other one.
    template <typename T>
    T MultiplyElements(const T& value1, const T& value2)
    {
        return MapElements<ElementOf<T>>(value1, value2, [](const auto& element1, const auto& element2, Eigen::Index) { return element1 * element2; });
    }
} // namespace BlockLibraries::BasicBlocksBasicCpp

#endif /* BLOCK_LIBRARIES_BASIC_BLOCKS_ELEMENTS */
