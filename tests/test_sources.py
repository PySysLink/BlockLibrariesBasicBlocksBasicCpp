import math
import statistics
import unittest

from signals import SignalTestCase
from simulation import EXPLICIT, block, constant, integrator, ramp, simulate, table


class TableSource(SignalTestCase):
    def simulate(self, *args, stop=10.0, **configuration):
        return simulate([table("u", *args, **configuration), integrator("y")], [("u", "y")], ["u", "y"], stop=stop, solver=EXPLICIT)

    def test_linear_with_corners(self):
        result = self.simulate([1, 2, 4], [1, 3, -1])
        self.assertHasTimes(result["u"], [1, 2, 4], delta=0)
        self.assertFollows(result["u"], lambda t: 1 if t < 1 else 1 + 2 * (t - 1) if t < 2 else 3 - 2 * (t - 2) if t < 4 else -1)
        self.assertAlmostEqual(result["y"][-1][1], 1 + 4 / 2 + 2 - 6, delta=1e-5)

    def test_jump_is_exact(self):
        result = self.simulate([3, 3], [2, 5])
        self.assertFollows(result["u"], lambda t: 2 if t < 3 else 5, delta=0)
        self.assertFollows(result["y"], lambda t: 2 * t if t < 3 else 6 + 5 * (t - 3))

    def test_hold(self):
        result = self.simulate([0, 1, 2], [1, 2, 4], Interpolation="hold")
        self.assertFollows(result["u"], lambda t: 1 if t < 1 else 2 if t < 2 else 4, delta=0)

    def test_extrapolate(self):
        result = self.simulate([1, 2], [1, 2], BeforeStart="extrapolate", AfterEnd="extrapolate")
        self.assertFollows(result["u"], lambda t: t)
        self.assertNotIn(1.0, [t for t, _ in result["u"]])  # No reason to stop there

    def test_repeat(self):
        # Square wave of period 0.3, that is not exact in binary
        result = self.simulate([0, 0.1, 0.1], [1, 1, 0], AfterEnd="repeat", Period=0.3, stop=30.0)
        self.assertAlmostEqual(result["y"][-1][1], 10, delta=1e-4)
        self.assertEqual(sum(a != b for (_, a), (_, b) in zip(result["u"], result["u"][1:])), 200)

    def test_repeat_in_the_last_period_of_many(self):
        result = self.simulate([0, 1], [0, 1], AfterEnd="repeat", stop=1000.0)
        self.assertAlmostEqual(result["y"][-1][1], 500, delta=1e-2)

    def test_long_repetitions(self):
        # 1e12 periods, stopped at the first time hit after the limit
        blocks = [table("u", [0, 3e-7, 3e-7], [1, 1, 0], AfterEnd="repeat", Period=1e-6, MaximumInterval=2e-7), ramp("t"), constant("limit", 19.9e-6),
                  block("is_over", "RelationalOperator", inputs=2, output_type="bool", Operator=">"), block("stop", "StopSimulation", outputs=0, data_type="bool")]
        u = simulate(blocks, [("t", "is_over"), ("limit", "is_over", 1), ("is_over", "stop")], ["u"], stop=1e6)["u"]
        self.assertEqual(sum(a != b for (_, a), (_, b) in zip(u, u[1:])), 40)  # Until the edge at 20e-6
        self.assertLessEqual(max(b - a for (a, _), (b, _) in zip(u, u[1:])), 2e-7 + 1e-12)

    def test_discrete(self):
        result = simulate([ramp("u", TimeDomain="discrete", SampleTime=0.5)], [], ["u"], stop=2.0)["u"]
        self.assertEqual(result, [(0, 0), (0.5, 0.5), (1, 1), (1.5, 1.5), (2, 2)])

    def test_maximum_interval(self):
        times = [t for t, _ in self.simulate([0, 1], [0, 0], MaximumInterval=0.25)["u"]]
        self.assertLessEqual(max(b - a for a, b in zip(times, times[1:])), 0.25 + 1e-9)

    def test_wrong_configuration(self):
        for args, configuration in (([[1, 0], [0, 0]], {}), ([[0, 1], [0]], {}), ([[], []], {}), ([[0], [0]], {"AfterEnd": "extrapolate"}),
                                    ([[0, 2], [0, 0]], {"AfterEnd": "repeat", "Period": 1.0}), ([[0, 1], [0, 0]], {"Interpolation": "cubic"})):
            with self.subTest(args), self.assertRaises(RuntimeError):
                self.simulate(*args, **configuration)


class RandomNumber(unittest.TestCase):
    def simulate(self, **configuration):
        return [v for _, v in simulate([block("r", "RandomNumber", inputs=0, SampleTime=0.001, **configuration)], [], ["r"])["r"]]

    def test_uniform(self):
        values = self.simulate(Minimum=2.0, Maximum=4.0)
        self.assertGreaterEqual(min(values), 2)
        self.assertLessEqual(max(values), 4)
        self.assertAlmostEqual(statistics.mean(values), 3, delta=0.05)
        self.assertAlmostEqual(statistics.pstdev(values), 2 / math.sqrt(12), delta=0.02)

    def test_normal(self):
        values = self.simulate(Distribution="normal", Mean=1.0, StandardDeviation=2.0)
        self.assertAlmostEqual(statistics.mean(values), 1, delta=0.1)
        self.assertAlmostEqual(statistics.pstdev(values), 2, delta=0.1)

    def test_seed(self):
        self.assertEqual(self.simulate(Seed=1), self.simulate(Seed=1))
        self.assertNotEqual(self.simulate(Seed=1), self.simulate(Seed=2))


if __name__ == "__main__":
    unittest.main()
