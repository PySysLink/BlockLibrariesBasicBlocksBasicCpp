import cmath
import math
import unittest

from signals import SignalTestCase
from simulation import block, constant, evaluate, integrator, ramp, simulate


def product(operations, data_type="double", **configuration):
    return block("y", "Product", inputs=len(operations), data_type=data_type, Operations=operations, **configuration)


def function(name, data_type="double", inputs=1, **configuration):
    return block("y", "ElementFunction", inputs=inputs, data_type=data_type, Function=name, **configuration)


class Constants(SignalTestCase):
    def assertResult(self, result, expected):
        if isinstance(expected, complex):
            result = complex(result["real"], result["imag"])
        self.assertAlmostEqual(result, expected, delta=1e-5 * max(1, abs(expected)))

    def test_adder(self):
        matrix = "matrix<double>"
        self.assertEqual(evaluate(block("y", "Adder", inputs=2, Gains=[1.0, -2.0]), 5.0, 1.0), 3)
        adder = block("y", "Adder", inputs=2, data_type=matrix)
        adder["Gains[vector<matrix<double>>]"] = ["[[1.0]]", "[[1.0]]"]
        self.assertEqual(evaluate(adder, [[1.0, 2.0]], [[10.0, 20.0]]), [[11, 22]])
        self.assertEqual(evaluate(adder, [[1.0, 2.0]], [[10.0]]), [[11, 12]])
        with self.assertRaisesRegex(RuntimeError, "same size"):
            evaluate(adder, [[1.0, 2.0]], [[1.0], [2.0]])

    def test_gain(self):
        u, K = [[1.0, 2.0], [3.0, 4.0]], [[0.0, 1.0], [1.0, 0.0]]
        for options, expected in (({}, [[2, 1], [4, 3]]), ({"Multiplication": "input * gain"}, [[2, 1], [4, 3]]),
                                  ({"Multiplication": "gain * input"}, [[3, 4], [1, 2]]), ({"Multiplication": "element-wise"}, [[0, 2], [3, 0]])):
            with self.subTest(options):
                self.assertEqual(evaluate(block("y", "Gain", data_type="matrix<double>", Gain=K, **options), u), expected)

    def test_product(self):
        self.assertEqual(evaluate(product("**/"), 3.0, 4.0, 6.0), 2)
        self.assertEqual(evaluate(product("/"), 4.0), 0.25)
        self.assertEqual(evaluate(product("/*", "int"), 2, 7), 3)
        self.assertEqual(evaluate(product("**", "matrix<double>"), [[1.0, 2.0]], [[3.0, 4.0]]), [[3, 8]])
        self.assertEqual(evaluate(product("**", "matrix<double>", Multiplication="matrix"), [[1.0, 2.0]], [[3.0], [4.0]]), [[11]])
        self.assertEqual(evaluate(product("*/", "matrix<double>", Multiplication="matrix"), [[2.0, 4.0]], [[2.0, 0.0], [0.0, 4.0]]), [[1, 1]])
        with self.assertRaisesRegex(RuntimeError, "division by zero"):
            evaluate(product("*/", "int"), 1, 0)

    def test_min_max(self):
        for name, expected in (("min", 1), ("max", 3)):
            self.assertEqual(evaluate(block("y", "MinMax", inputs=3, Function=name), 2.0, 3.0, 1.0), expected)
        self.assertEqual(evaluate(block("y", "MinMax", inputs=2, data_type="matrix<int>", Function="max"), [[1, 5]], [[2]]), [[2, 5]])

    def test_functions(self):
        x = 0.7
        for name, expected in {
            "abs": x, "square": x * x, "reciprocal": 1 / x, "sqrt": math.sqrt(x), "exp": math.exp(x), "log": math.log(x), "log10": math.log10(x),
            "log2": math.log2(x), "sin": math.sin(x), "cos": math.cos(x), "tan": math.tan(x), "asin": math.asin(x), "acos": math.acos(x),
            "atan": math.atan(x), "sinh": math.sinh(x), "cosh": math.cosh(x), "tanh": math.tanh(x), "asinh": math.asinh(x), "atanh": math.atanh(x),
        }.items():
            with self.subTest(name):
                self.assertResult(evaluate(function(name), x), expected)
        self.assertResult(evaluate(function("acosh"), 2.0), math.acosh(2))

    def test_functions_of_two_inputs(self):
        for name, a, b, expected in (("pow", 2.0, 3.0, 8), ("hypot", 3.0, 4.0, 5), ("atan2", 1.0, -1.0, 3 * math.pi / 4),
                                     ("mod", -7.0, 3.0, 2), ("rem", -7.0, 3.0, -1), ("mod", 7.0, -3.0, -2), ("mod", 5.0, 0.0, 5)):
            with self.subTest(name):
                self.assertResult(evaluate(function(name, inputs=2), a, b), expected)
                if name in ("mod", "rem"):
                    self.assertEqual(evaluate(function(name, "int", inputs=2), int(a), int(b)), expected)

    def test_rounding(self):
        for name, expected in {"floor": [-3, -2, 1, 2], "ceil": [-2, -1, 2, 3], "round": [-3, -2, 2, 3], "fix": [-2, -1, 1, 2], "sign": [-1, -1, 1, 1]}.items():
            with self.subTest(name):
                self.assertEqual(evaluate(function(name, "matrix<double>"), [[-2.5, -1.7, 1.7, 2.5]]), [expected])

    def test_complex_and_wrong_functions(self):
        self.assertResult(evaluate(function("exp", "complex_double"), 1 + 2j), cmath.exp(1 + 2j))
        self.assertResult(evaluate(function("conj", "complex_double"), 1 + 2j), 1 - 2j)
        for wrong in (function("floor", "complex_double"), function("unknown"), function("pow")):
            with self.assertRaises(RuntimeError):
                evaluate(wrong, 1 + 2j if "complex" in wrong["InputPortTypes[vector<string>]"][0] else 1.0)

    def test_matrix_functions(self):
        u = [[1.0, 2.0], [3.0, 5.0]]

        def matrix(name, output, value=u, **configuration):
            return evaluate(block("y", "MatrixFunction", input_type="matrix<double>", output_type=output, Function=name, **configuration), value)
        for name, expected in (("determinant", -1), ("trace", 6), ("sum", 11), ("product", 30), ("mean", 2.75), ("min", 1), ("max", 5), ("norm", math.sqrt(39))):
            with self.subTest(name):
                self.assertResult(matrix(name, "double"), expected)
        self.assertEqual(matrix("transpose", "matrix<double>"), [[1, 3], [2, 5]])
        for row, expected in zip(matrix("inverse", "matrix<double>"), [[-5, 2], [3, -1]]):
            for value, expected_value in zip(row, expected):
                self.assertAlmostEqual(value, expected_value)
        self.assertEqual(matrix("sum", "matrix<double>", Dimension="columns"), [[4, 7]])
        self.assertEqual(matrix("max", "matrix<double>", Dimension="rows"), [[2], [5]])
        self.assertAlmostEqual(matrix("pseudo inverse", "matrix<double>", [[1.0, 1.0]])[1][0], 0.5)
        for arguments in (("determinant", "double", [[1.0, 2.0]]), ("transpose", "double"), ("inverse", "matrix<double>", [[1.0, 2.0]])):
            with self.assertRaises(RuntimeError):
                matrix(*arguments)


class Continuous(SignalTestCase):
    """Corners and jumps, with inputs that cross them in both directions."""

    def simulate(self, tested, initial=-3.0, slope=1.0, **options):
        blocks = [ramp("u", initial, slope), tested, integrator("integral")]
        return simulate(blocks, [("u", "y"), ("y", "integral")], ["y", "integral"], stop=6.0, **options)

    def test_jumps_are_time_hits(self):
        # Rounding of a ramp from -3 to 3, and from 3 to -3
        for name, f, jumps in (("floor", math.floor, range(7)), ("ceil", math.ceil, range(7)), ("fix", math.trunc, [0, 1, 2, 4, 5, 6]),
                               ("round", lambda x: math.copysign(math.floor(abs(x) + 0.5), x), [k + 0.5 for k in range(6)]),
                               ("sign", lambda x: (x > 0) - (x < 0), [3])):
            for slope in (1.0, -1.0):
                with self.subTest(name, slope=slope):
                    result = self.simulate(function(name), -3 * slope, slope)
                    self.assertHasTimes(result["y"], jumps)
                    self.assertFollows(result["y"], lambda t: f(slope * (t - 3)), jumps=jumps)
                    exact = sum(f(slope * ((i + 0.5) / 100 - 3)) for i in range(600)) / 100
                    self.assertAlmostEqual(result["integral"][-1][1], exact, delta=1e-4)

    def test_mod(self):
        blocks = [ramp("u", -3.0), constant("two", 2.0), function("mod", inputs=2), integrator("integral")]
        result = simulate(blocks, [("u", "y"), ("two", "y", 1), ("y", "integral")], ["y", "integral"], stop=6.0)
        self.assertFollows(result["y"], lambda t: (t - 3) % 2, jumps=[1, 3, 5])
        self.assertAlmostEqual(result["integral"][-1][1], 6, delta=1e-4)

    def test_absolute_value(self):
        result = self.simulate(function("abs"))
        self.assertHasTimes(result["y"], [3])
        self.assertAlmostEqual(result["integral"][-1][1], 9, delta=1e-4)

    def test_min_max_corner(self):
        for name, f in (("min", min), ("max", max)):
            blocks = [ramp("u", -3.0), ramp("v", 2.0, -1.0), constant("zero", 0.2), block("y", "MinMax", inputs=3, Function=name)]
            y = simulate(blocks, [("u", "y"), ("v", "y", 1), ("zero", "y", 2)], ["y"], stop=6.0)["y"]
            self.assertFollows(y, lambda t: f(t - 3, 2 - t, 0.2))
            self.assertHasTimes(y, [2.5] if name == "min" else [1.8, 3.2])

    def test_zero_crossing_detection_off(self):
        # Without it, the solver needs many small steps to go through each jump
        with_detection = self.simulate(function("floor"))["y"]
        without_detection = self.simulate(function("floor", ZeroCrossingDetection=False))["y"]
        self.assertLess(len(with_detection), len(without_detection) / 2)


if __name__ == "__main__":
    unittest.main()
