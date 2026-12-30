import unittest

from signals import SignalTestCase
from simulation import block, constant, ramp, simulate


class StopSimulation(SignalTestCase):
    def simulate(self, source=None, **options):
        blocks = [source or ramp("u"), constant("limit", 2.0), block("is_over", "RelationalOperator", inputs=2, output_type="bool", Operator=">"),
                  block("stop", "StopSimulation", outputs=0, data_type="bool", **options)]
        return simulate(blocks, [("u", "is_over"), ("limit", "is_over", 1), ("is_over", "stop")], ["u"])["u"]

    def test_continuous(self):
        self.assertAlmostEqual(self.simulate()[-1][0], 2, delta=1e-5)

    def test_discrete(self):
        self.assertEqual(self.simulate(ramp("u", TimeDomain="discrete", SampleTime=0.5))[-1], (2.5, 2.5))

    def test_stop_when_false(self):
        self.assertEqual(self.simulate(StopWhen=False), [(0, 0)])

    def test_error(self):
        with self.assertRaisesRegex(RuntimeError, r"Error in block 'stop' \(BasicBlocks/StopSimulation, id stop\) at time 2.*: The block stopped the simulation: Too high"):
            self.simulate(Action="error", Message="Too high")


if __name__ == "__main__":
    unittest.main()
