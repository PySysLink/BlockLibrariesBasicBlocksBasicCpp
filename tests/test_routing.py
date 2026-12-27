import math
import unittest

from signals import SignalTestCase
from simulation import block, constant, evaluate, integrator, ramp, simulate


def switch(control_type, *configuration, data_type="double", inputs=2, **options):
    return block("y", "Switch", input_type=[control_type] + [data_type] * inputs, output_type=data_type, **options)


class Routing(SignalTestCase):
    def test_switch(self):
        self.assertEqual(evaluate(switch("bool"), True, 1.0, 2.0), 1)
        self.assertEqual(evaluate(switch("bool"), False, 1.0, 2.0), 2)
        self.assertEqual(evaluate(switch("int", Operator="==", Threshold=3.0), 3, 1.0, 2.0), 1)
        self.assertEqual(evaluate(switch("double", Operator="<", Threshold=3.0), 3.0, 1.0, 2.0), 2)
        self.assertEqual(evaluate(switch("bool", data_type="string"), False, "a", "b"), "b")
        self.assertEqual(evaluate(switch("bool", data_type="matrix<int>"), True, [[1, 2]], [[3]]), [[1, 2]])
        self.assertEqual(evaluate(switch("int", Mode="index", inputs=3), 2, 1.0, 2.0, 3.0), 3)
        with self.assertRaisesRegex(RuntimeError, "from 0 to 2"):
            evaluate(switch("int", Mode="index", inputs=3), 3, 1.0, 2.0, 3.0)
        with self.assertRaises(RuntimeError):
            evaluate(switch("double", Mode="index"), 1.0, 1.0, 2.0)

    def test_switch_finds_the_change(self):
        for operator, area in ((">=", 2 * 7 + 5 * 3), ("<", 2 * 5 + 5 * 7)):
            blocks = [ramp("u"), constant("a", 5.0), constant("b", 7.0), switch("double", Operator=operator, Threshold=2.0), integrator("integral")]
            result = simulate(blocks, [("u", "y"), ("a", "y", 1), ("b", "y", 2), ("y", "integral")], ["y", "integral"],
                              stop=5.0 if operator == ">=" else 7.0)
            self.assertHasTimes(result["y"], [2])
            self.assertAlmostEqual(result["integral"][-1][1], area, delta=1e-4)

    def test_concatenate(self):
        def concatenate(**options):
            return block("y", "Concatenate", inputs=2, data_type="matrix<int>", **options)
        self.assertEqual(evaluate(concatenate(), [[1, 2]], [[3, 4], [5, 6]]), [[1, 2], [3, 4], [5, 6]])
        self.assertEqual(evaluate(concatenate(Direction="horizontal"), [[1], [2]], [[3, 4], [5, 6]]), [[1, 3, 4], [2, 5, 6]])
        with self.assertRaisesRegex(RuntimeError, "can not join"):
            evaluate(concatenate(), [[1, 2]], [[3]])

    def test_selector(self):
        def select(**options):
            return evaluate(block("y", "Selector", data_type="matrix<int>", **options), [[1, 2, 3], [4, 5, 6]])
        self.assertEqual(select(), [[1, 2, 3], [4, 5, 6]])
        self.assertEqual(select(Rows=[1]), [[4, 5, 6]])
        self.assertEqual(select(Rows=[1, 0], Columns=[2, 2, 0]), [[6, 6, 4], [3, 3, 1]])
        with self.assertRaisesRegex(RuntimeError, "from 0 to 1"):
            select(Rows=[2])

    def test_type_conversion(self):
        def convert(value, input_type, output_type, **options):
            result = evaluate(block("y", "TypeConversion", input_type=input_type, output_type=output_type, **options), value)
            return result
        self.assertEqual(convert(3, "int", "double"), 3)
        self.assertIs(convert(0.5, "double", "bool"), True)
        self.assertEqual(convert(True, "bool", "int"), 1)
        for rounding, expected in (("nearest", -3), ("floor", -3), ("ceil", -2), ("fix", -2)):
            self.assertEqual(convert(-2.6, "double", "int", Rounding=rounding), expected)
        self.assertEqual(convert([[1.2, 0.0]], "matrix<double>", "matrix<bool>"), [[True, False]])
        self.assertEqual(convert(2, "int", "complex_double"), {"real": 2, "imag": 0})
        for part, expected in (("real", 3), ("imaginary", -4), ("magnitude", 5), ("phase", math.atan2(-4, 3))):
            self.assertAlmostEqual(convert(3 - 4j, "complex_double", "double", ComplexPart=part), expected, delta=1e-5)
        with self.assertRaisesRegex(RuntimeError, "can not convert"):
            convert(1e12, "double", "int")
        with self.assertRaisesRegex(RuntimeError, "does not support"):
            convert(1.0, "double", "matrix<double>")

    def test_pack_and_unpack(self):
        blocks = [constant(str(i), i) for i in range(4)] + [
            block("pack", "PackMatrix", inputs=4, input_type="int", output_type="matrix<int>", Rows=2, Columns=2),
            block("unpack", "UnpackMatrix", outputs=4, input_type="matrix<int>", output_type="int", Rows=2, Columns=2),
            block("sum", "Adder", inputs=4, data_type="int", Gains=[1, 10, 100, 1000])]
        links = [(str(i), "pack", i) for i in range(4)] + [("pack", "unpack")] + [("unpack", "sum", i, i) for i in range(4)]
        result = simulate(blocks, links, ["pack", "sum"], stop=1.0)
        self.assertEqual(result["pack"][0][1], [[0, 1], [2, 3]])
        self.assertEqual(result["sum"][0][1], 3210)


if __name__ == "__main__":
    unittest.main()
