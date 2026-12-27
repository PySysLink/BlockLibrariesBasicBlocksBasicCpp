import math
import unittest

from signals import SignalTestCase
from simulation import block, integrator, ramp, simulate


class Rate(SignalTestCase):
    def test_continuous_to_discrete(self):
        for shuffle in (None, 1, 2, 3):
            blocks = [ramp("u"), block("y", "ContinuousToDiscrete", ContinuousSampleTimeGroup=0, DiscreteSampleTime=0.1)]
            y = simulate(blocks, [("u", "y")], ["y"], stop=1.0, shuffle=shuffle)["y"]
            self.assertEqual([round(t, 9) for t, _ in y], [round(0.1 * k, 9) for k in range(11)])
            self.assertFollows(y, lambda t: t)

    def test_discrete_to_continuous(self):
        def sampled(t):
            return math.floor(t / 0.5 + 1e-6) * 0.5
        for hold, f, area in (("zero order", sampled, 0.25 * 6), ("first order", lambda t: t if t >= 0.5 else 0, 2 - 0.125)):
            for shuffle in (None, 1, 2, 3):
                with self.subTest(hold, shuffle=shuffle):
                    blocks = [ramp("u", TimeDomain="discrete", SampleTime=0.5), block("y", "DiscreteToContinuous", Hold=hold), integrator("integral")]
                    result = simulate(blocks, [("u", "y"), ("y", "integral")], ["y", "integral"], stop=2.0, shuffle=shuffle)
                    self.assertFollows(result["y"], f)
                    self.assertAlmostEqual(result["integral"][-1][1], area, delta=1e-5)

    def test_sampled_control_loop(self):
        # x' = -x[k] / 2, with x[k] sampled every second: x[k + 1] = x[k] / 2
        blocks = [integrator("x", 1.0), block("sample", "ContinuousToDiscrete", ContinuousSampleTimeGroup=0, DiscreteSampleTime=1.0),
                  block("gain", "Gain", Gain=-0.5), block("hold", "DiscreteToContinuous")]
        for shuffle in (None, 1, 2, 3):
            result = simulate(blocks, [("x", "sample"), ("sample", "gain"), ("gain", "hold"), ("hold", "x")], ["sample"], stop=5.0, shuffle=shuffle)
            self.assertFollows(result["sample"], lambda t: 0.5**t)

    def test_the_solver_stops_at_the_samples(self):
        # They know their samples from their sample times, without declaring any event
        blocks = [ramp("u"), block("sample", "ContinuousToDiscrete", ContinuousSampleTimeGroup=0, DiscreteSampleTime=0.3),
                  ramp("d", TimeDomain="discrete", SampleTime=0.7), block("hold", "DiscreteToContinuous")]
        u = simulate(blocks, [("u", "sample"), ("d", "hold")], ["u"], stop=2.5)["u"]
        self.assertHasTimes(u, [0.3 * k for k in range(9)] + [0.7 * k for k in range(4)], delta=1e-12)

    def test_first_order_hold_needs_double(self):
        with self.assertRaises(RuntimeError):
            simulate([block("y", "DiscreteToContinuous", data_type="int", Hold="first order", DiscreteSampleTime=1.0)], [], ["y"])


if __name__ == "__main__":
    unittest.main()
