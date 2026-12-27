import operator
import unittest

from signals import SignalTestCase
from simulation import block, constant, evaluate, integrator, ramp, simulate


class Logic(SignalTestCase):
    def test_logical_operator(self):
        for name, expected in {"AND": [0, 0, 0, 1], "OR": [0, 1, 1, 1], "XOR": [0, 1, 1, 0], "NAND": [1, 1, 1, 0], "NOR": [1, 0, 0, 0], "XNOR": [1, 0, 0, 1]}.items():
            with self.subTest(name):
                tested = block("y", "LogicalOperator", inputs=2, data_type="matrix<bool>", Operator=name)
                self.assertEqual(evaluate(tested, [[False, False, True, True]], [[False, True, False, True]]), [[bool(x) for x in expected]])
        self.assertIs(evaluate(block("y", "LogicalOperator", data_type="bool", Operator="NOT"), True), False)
        self.assertIs(evaluate(block("y", "LogicalOperator", inputs=3, data_type="bool", Operator="XOR"), True, True, True), True)

    def test_relational_operator(self):
        for name, f in {"<": operator.lt, "<=": operator.le, ">": operator.gt, ">=": operator.ge, "==": operator.eq, "!=": operator.ne}.items():
            for data_type, convert in (("int", int), ("double", float)):
                tested = block("y", "RelationalOperator", inputs=2, data_type=f"matrix<{data_type}>", output_type="matrix<bool>", Operator=name)
                self.assertEqual(evaluate(tested, [[convert(x) for x in (1, 2, 3)]], [[convert(2)]]), [[f(x, 2) for x in (1, 2, 3)]])
            for slope in (1.0, -1.0):
                # In this simulation the ramp crosses the limit at time 2
                with self.subTest(name, slope=slope):
                    blocks = [ramp("u", 1 - 2 * slope, slope), constant("one", 1.0), integrator("integral"),
                              block("y", "RelationalOperator", inputs=2, output_type="bool", Operator=name),
                              block("number", "TypeConversion", input_type="bool")]
                    result = simulate(blocks, [("u", "y"), ("one", "y", 1), ("y", "number"), ("number", "integral")], ["y", "integral"], stop=5.0)
                    self.assertHasTimes(result["y"], [2])
                    self.assertFollows([(t, float(v)) for t, v in result["y"]], lambda t: float(f(slope * (t - 2), 0)), jumps=[2])
                    self.assertAlmostEqual(result["integral"][-1][1], 2 * f(-slope, 0) + 3 * f(slope, 0), delta=1e-5)


if __name__ == "__main__":
    unittest.main()
