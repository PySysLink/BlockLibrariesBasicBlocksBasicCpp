import math
import unittest

from signals import SignalTestCase
from simulation import EXPLICIT, IMPLICIT, block, constant, integrator, ramp, simulate, table

ORDERS = (None, 1, 2, 3)


def discrete_ramp(sample_time=1.0, data_type="double"):
    """0, 1, 2..."""
    return ramp("u", slope=1 / sample_time, TimeDomain="discrete", SampleTime=sample_time)


class Discrete(SignalTestCase):
    """The results can not depend on the order of the blocks, nor on blocks with other sample times."""

    def simulate(self, *tested, stop=5.0, sample_time=1.0, **options):
        """The blocks in a chain after a discrete ramp."""
        names = ["u"] + [b["Id[string]"] for b in tested]
        results = []
        for shuffle in ORDERS:
            for other_sample_time in (None, 0.3):
                other = [ramp("other", TimeDomain="discrete", SampleTime=other_sample_time)] if other_sample_time else []
                results.append(simulate([discrete_ramp(sample_time), *tested, *other], list(zip(names, names[1:])), [names[-1]],
                                        stop=stop, shuffle=shuffle, **options)[names[-1]])
        for result in results:
            self.assertEqual(result, results[0])
        return [value for _, value in results[0]]

    def test_delay(self):
        self.assertEqual(self.simulate(block("y", "Delay", InitialValue=7.0)), [7, 0, 1, 2, 3, 4])
        self.assertEqual(self.simulate(block("y", "Delay", InitialValue=7.0, Samples=3)), [7, 7, 7, 0, 1, 2])
        self.assertEqual(self.simulate(*(block(name, "Delay", InitialValue=7.0) for name in "abc")), [7, 7, 7, 0, 1, 2])
        with self.assertRaises(RuntimeError):
            self.simulate(block("y", "Delay", InitialValue=7.0, Samples=0))

    def test_accumulator(self):
        self.assertEqual(self.simulate(block("y", "Accumulator")), [0, 0, 1, 3, 6, 10])
        self.assertEqual(self.simulate(block("a", "Accumulator"), block("y", "Accumulator", InitialValue=1.0)), [1, 1, 1, 2, 5, 11])

    def test_state_space(self):
        system = {"A": [[0.5]], "B": [[1.0]], "C": [[2.0]], "TimeDomain": "discrete", "SampleTime": 1.0}
        self.assertEqual(self.simulate(block("y", "StateSpace", **system, D=[[0.0]], InitialState=[4.0])), [8, 4, 4, 6, 9, 12.5])
        self.assertEqual(self.simulate(block("y", "StateSpace", **system, D=[[1.0]])), [0, 1, 4, 8, 12.5, 17.25])

    def test_loop(self):
        # y[k] = y[k - 1] / 2 + 1
        blocks = [constant("one", 1.0), block("sum", "Adder", inputs=2, Gains=[0.5, 1.0]), block("y", "Delay", InitialValue=0.0, SampleTime=1.0)]
        for shuffle in ORDERS:
            y = simulate(blocks, [("sum", "y"), ("y", "sum"), ("one", "sum", 1)], ["y"], stop=4.0, shuffle=shuffle)["y"]
            self.assertEqual(y, [(0, 0), (1, 1), (2, 1.5), (3, 1.75), (4, 1.875)])

    def test_other_types(self):
        blocks = [constant("u", "new"), block("y", "Delay", data_type="string", InitialValue="old", SampleTime=1.0)]
        self.assertEqual(simulate(blocks, [("u", "y")], ["y"], stop=1.0)["y"], [(0, "old"), (1, "new")])
        blocks = [constant("u", [[1, 2]]), block("y", "Delay", data_type="matrix<int>", InitialValue=[[0]], SampleTime=1.0)]
        self.assertEqual(simulate(blocks, [("u", "y")], ["y"], stop=1.0)["y"], [(0, [[0]]), (1, [[1, 2]])])


class Continuous(SignalTestCase):
    def test_state_space(self):
        # x'' = u - x, whose response to a step is 1 - cos(t), and its derivative as a second output
        system = {"A": [[0.0, 1.0], [-1.0, 0.0]], "B": [[0.0], [1.0]]}
        for solver in (EXPLICIT, IMPLICIT):
            blocks = [constant("u", 1.0), block("y", "StateSpace", C=[[1.0, 0.0]], D=[[0.0]], **system)]
            self.assertFollows(simulate(blocks, [("u", "y")], ["y"], solver=solver)["y"], lambda t: 1 - math.cos(t))
            blocks = [constant("u", [[1.0]]), block("y", "StateSpace", data_type="matrix<double>", C=[[1.0, 0.0], [0.0, 1.0]], D=[[0.0], [5.0]], **system),
                      block("second", "Selector", data_type="matrix<double>", Rows=[1]),
                      block("value", "UnpackMatrix", input_type="matrix<double>", Rows=1, Columns=1)]
            y = simulate(blocks, [("u", "y"), ("y", "second"), ("second", "value")], ["value"], solver=solver)["value"]
            self.assertFollows(y, lambda t: 5 + math.sin(t))

    def test_state_space_with_direct_feedthrough_does_not_lag(self):
        system = block("y", "StateSpace", A=[[-1.0]], B=[[0.0]], C=[[0.0]], D=[[2.0]])
        for shuffle in ORDERS:
            y = simulate([ramp("u"), system], [("u", "y")], ["y"], shuffle=shuffle)["y"]
            self.assertFollows(y, lambda t: 2 * t)

    def test_state_space_wrong_configuration(self):
        correct = {"A": [[0.0]], "B": [[1.0]], "C": [[1.0]], "D": [[0.0]]}
        for wrong in ({"B": [[1.0], [1.0]]}, {"C": [[1.0, 1.0]]}, {"D": [[1.0, 1.0]]}, {"InitialState": [1.0, 2.0]}, {"B": [[1.0, 1.0]], "D": [[0.0, 0.0]]}):
            with self.subTest(wrong), self.assertRaises(RuntimeError):
                simulate([constant("u", 1.0), block("y", "StateSpace", **{**correct, **wrong})], [("u", "y")], ["y"])

    def test_integrator_limits(self):
        # The input is 1 until 3, and then -1. The integrator is at its limit from 2 to 3, and at the other one from 6
        for solver in (EXPLICIT, IMPLICIT):
            blocks = [table("u", [3, 3], [1, -1]), integrator("x", LimitOutput=True, UpperLimit=2.0, LowerLimit=-1.0), integrator("integral")]
            result = simulate(blocks, [("u", "x"), ("x", "integral")], ["x", "integral"], solver=solver)
            self.assertFollows(result["x"], lambda t: max(-1, min(t, 2, 5 - t)))
            self.assertHasTimes(result["x"], [2, 3, 6])
            self.assertAlmostEqual(result["integral"][-1][1], 2 + 2 + 2 - 0.5 - 4, delta=1e-4)

    def test_integrator_leaves_the_limit_with_a_continuous_input(self):
        # The integral of cos(t) + 1/2 is over 1 from the start. At the limit, the input changes its sign at 2 pi / 3
        blocks = [ramp("t"), block("cos", "ElementFunction", Function="cos"), constant("half", 0.5), block("u", "Adder", inputs=2, Gains=[1.0, 1.0]),
                  integrator("x", 1.0, LimitOutput=True, UpperLimit=1.0, LowerLimit=-10.0)]
        x = simulate(blocks, [("t", "cos"), ("cos", "u"), ("half", "u", 1), ("u", "x")], ["x"], stop=4.0)["x"]
        leaves = 2 * math.pi / 3
        self.assertHasTimes(x, [leaves])
        self.assertFollows(x, lambda t: 1 if t < leaves else 1 + math.sin(t) - math.sin(leaves) + (t - leaves) / 2)

    def test_matrix_integrator(self):
        blocks = [constant("u", [[1.0, -2.0]]), block("x", "Integrator", data_type="matrix<double>", InitialValue=[[0.0, 1.0]]),
                  block("y", "UnpackMatrix", outputs=2, input_type="matrix<double>", Rows=1, Columns=2),
                  block("sum", "Adder", inputs=2, Gains=[1.0, 10.0])]
        y = simulate(blocks, [("u", "x"), ("x", "y"), ("y", "sum"), ("y", "sum", 1, 1)], ["sum"])["sum"]
        self.assertFollows(y, lambda t: t + 10 * (1 - 2 * t), delta=1e-3)
        blocks[1] = block("x", "Integrator", data_type="matrix<double>", InitialValue=[[0.0]])
        with self.assertRaisesRegex(RuntimeError, "InitialValue is 1x1"):
            simulate(blocks[:2], [("u", "x")], ["x"])


class TransportDelay(SignalTestCase):
    def simulate(self, source, *blocks, delay=0.7, shown=("y",), **options):
        return simulate([source, block("y", "TransportDelay", Delay=delay, InitialValue=5.0), integrator("integral"), *blocks],
                        [("u", "y"), ("y", "integral")], ["y", "integral"], **options)

    def test_ramp(self):
        for shuffle in ORDERS:
            result = self.simulate(ramp("u"), shuffle=shuffle)
            self.assertFollows(result["y"], lambda t: 5 if t < 0.7 else t - 0.7, jumps=[0.7])
            self.assertAlmostEqual(result["integral"][-1][1], 3.5 + 9.3**2 / 2, delta=2e-4)

    def test_jumps(self):
        for solver in (EXPLICIT, IMPLICIT):
            result = self.simulate(table("u", [0, 1.1, 1.1], [1, 1, 3], AfterEnd="repeat", Period=2.0), solver=solver)
            jumps = [0.7] + [k * 2 + offset for k in range(5) for offset in (1.8, 2.7)]
            self.assertFollows(result["y"], lambda t: 5 if t < 0.7 else 1 if (t - 0.7) % 2 < 1.1 else 3, jumps=jumps)
            self.assertAlmostEqual(result["integral"][-1][1], 3.5 + 4 * (1.1 + 2.7) + 1.1 + 0.2 * 3, delta=2e-4)
            self.assertLess(len(result["y"]), 400)

    def test_delay_longer_than_the_simulation(self):
        self.assertFollows(self.simulate(ramp("u"), delay=20.0)["y"], lambda t: 5)

    def test_smooth_signal(self):
        blocks = [ramp("t"), block("u", "ElementFunction", Function="sin"), block("y", "TransportDelay", Delay=1.0, InitialValue=0.0)]
        y = simulate(blocks, [("t", "u"), ("u", "y")], ["y"], **{"MaximumTimeStep[double]": 0.01})["y"]
        self.assertFollows(y, lambda t: math.sin(t - 1) if t > 1 else 0)

    def test_loop(self):
        # x' = -x(t - 1), with x = 1 before the start: 1 - t until 1, and 1 - t + (t - 1)^2 / 2 until 2
        blocks = [integrator("x", 1.0), block("delay", "TransportDelay", Delay=1.0, InitialValue=1.0), block("minus", "Gain", Gain=-1.0)]
        x = simulate(blocks, [("x", "delay"), ("delay", "minus"), ("minus", "x")], ["x"], stop=2.0)["x"]
        self.assertFollows(x, lambda t: 1 - t + max(0, t - 1) ** 2 / 2)


if __name__ == "__main__":
    unittest.main()
