import math
import unittest

from signals import SignalTestCase
from simulation import block, evaluate, integrator, ramp, simulate, table


def lookup(**configuration):
    return block("y", "LookupTable", **configuration)


def lookup_2d(**configuration):
    return block("y", "LookupTable", inputs=2, RowBreakpoints=[0.0, 1.0], ColumnBreakpoints=[0.0, 1.0, 2.0],
                 Table=[[0.0, 1.0, 2.0], [10.0, 11.0, 22.0]], **configuration)


class Relay(SignalTestCase):
    def test_hysteresis(self):
        # Triangle wave between -2 and 2: on when it reaches 1, off when it goes below -1
        for shuffle in (None, 1, 2):
            blocks = [table("u", [0, 1, 3, 4], [0, 2, -2, 0], AfterEnd="repeat"), integrator("integral"),
                      block("y", "Relay", OnThreshold=1.0, OffThreshold=-1.0, OnValue=5.0, OffValue=-5.0)]
            result = simulate(blocks, [("u", "y"), ("y", "integral")], ["y", "integral"], stop=8.0, shuffle=shuffle)
            changes = [0.5, 2.5, 4.5, 6.5]
            self.assertHasTimes(result["y"], changes)
            self.assertFollows(result["y"], lambda t: 5 if 0.5 < t % 4 < 2.5 else -5, delta=0, jumps=changes)
            self.assertAlmostEqual(result["integral"][-1][1], 0, delta=1e-4)

    def test_same_threshold(self):
        blocks = [table("u", [0, 2, 4], [-1, 1, -1]), block("y", "Relay", OnThreshold=0.0, OffThreshold=0.0)]
        y = simulate(blocks, [("u", "y")], ["y"], stop=4.0)["y"]
        self.assertFollows(y, lambda t: 1 if 1 < t < 3 else 0, delta=0, jumps=[1, 3])
        self.assertHasTimes(y, [1, 3])

    def test_initial_state_and_elements(self):
        for initially_on in (False, True):
            relay = block("y", "Relay", data_type="matrix<double>", OnThreshold=1.0, OffThreshold=-1.0, InitiallyOn=initially_on)
            self.assertEqual(evaluate(relay, [[-2.0, 0.0, 2.0]]), [[0, int(initially_on), 1]])


class LookupTable(SignalTestCase):
    def test_interpolation(self):
        table = {"Breakpoints": [0.0, 1.0, 3.0], "Values": [0.0, 10.0, 20.0]}
        u = [[-1.0, 0.0, 0.4, 0.6, 1.0, 2.5, 3.0, 4.0]]
        for options, expected in (({}, [0, 0, 4, 6, 10, 17.5, 20, 20]), ({"Extrapolation": "linear"}, [-10, 0, 4, 6, 10, 17.5, 20, 25]),
                                  ({"Interpolation": "nearest"}, [0, 0, 0, 10, 10, 20, 20, 20]), ({"Interpolation": "previous"}, [0, 0, 0, 0, 10, 10, 20, 20])):
            with self.subTest(options):
                result = evaluate(lookup(data_type="matrix<double>", **table, **options), u)[0]
                for value, expected_value in zip(result, expected):
                    self.assertAlmostEqual(value, expected_value, delta=1e-4)
        with self.assertRaisesRegex(RuntimeError, "out of the table"):
            evaluate(lookup(**table, Extrapolation="error"), 3.5)
        self.assertEqual(evaluate(lookup(**table, Extrapolation="error"), 3.0), 20)

    def test_two_dimensions(self):
        self.assertAlmostEqual(evaluate(lookup_2d(), 0.5, 0.5), 5.5)
        self.assertAlmostEqual(evaluate(lookup_2d(), 1.0, 1.5), 16.5)
        self.assertAlmostEqual(evaluate(lookup_2d(), 5.0, 9.0), 22)
        self.assertAlmostEqual(evaluate(lookup_2d(Interpolation="previous"), 0.9, 1.9), 1)

    def test_corners_and_jumps(self):
        values = {"Breakpoints": [1.0, 2.0, 4.0], "Values": [0.0, 3.0, -1.0]}
        for slope, start in ((1.0, 0.0), (-1.0, 5.0)):
            for options, area, times in (({}, 1.5 + 2 - 1, [1, 2, 4]), ({"Interpolation": "previous"}, 0 + 6 - 1, [1, 2, 4]),
                                         ({"Interpolation": "nearest"}, 0 + 4.5 - 2, [1.5, 3])):
                with self.subTest(options, slope=slope):
                    result = simulate([ramp("u", start, slope), lookup(**values, **options), integrator("integral")],
                                      [("u", "y"), ("y", "integral")], ["y", "integral"], stop=5.0)
                    self.assertHasTimes(result["y"], times if slope > 0 else [5 - t for t in times])
                    self.assertAlmostEqual(result["integral"][-1][1], area, delta=1e-4)

    def test_error_only_for_accepted_steps(self):
        # x' = -x from 1 never goes below 0
        minus = block("minus", "Gain", Gain=-1.0)
        blocks = [integrator("x", 1.0), minus, lookup(Breakpoints=[0.0, 1.0], Values=[0.0, 1.0], Extrapolation="error")]
        y = simulate(blocks, [("x", "minus"), ("minus", "x"), ("x", "y")], ["y"], stop=5.0)["y"]
        self.assertFollows(y, lambda t: math.exp(-t))

    def test_wrong_configuration(self):
        for wrong in ({"Breakpoints": [0.0], "Values": [0.0]}, {"Breakpoints": [0.0, 0.0], "Values": [0.0, 1.0]}, {"Breakpoints": [0.0, 1.0], "Values": [0.0]}):
            with self.assertRaises(RuntimeError):
                evaluate(lookup(**wrong), 0.0)


if __name__ == "__main__":
    unittest.main()
