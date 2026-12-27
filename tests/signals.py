import unittest

# The output file has 6 significant digits, and the default tolerance of the events is 1e-6
TOLERANCE = 2e-5


class SignalTestCase(unittest.TestCase):
    def assertHasTimes(self, signal, expected, delta=TOLERANCE):
        for time in expected:
            closest = min((t for t, _ in signal), key=lambda t: abs(t - time))
            self.assertAlmostEqual(closest, time, delta=delta)

    def assertFollows(self, signal, function, delta=TOLERANCE, jumps=()):
        """The signal is function(time). The time hits next to the jumps can have either value."""
        self.assertGreater(len(signal), 1)
        for time, value in signal:
            if any(abs(time - jump) < TOLERANCE for jump in jumps):
                continue
            self.assertAlmostEqual(value, function(time), delta=delta, msg=f"at time {time}")
