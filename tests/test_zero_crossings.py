"""Zero crossings of the blocks in this library, checked by running the simulator.

    python3 tests/test_zero_crossings.py

Uses the installation in /usr/local, or the one in the PYSYSLINK_PREFIX environment variable.
"""
import json
import math
import os
import subprocess
import tempfile
import unittest

PREFIX = os.environ.get("PYSYSLINK_PREFIX", "/usr/local")
PLUGINS = os.path.join(PREFIX, "lib", "pysyslink_plugins")
DOUBLE = "FullySupportedSignalValue.double"
EXPLICIT = {"ControlledSolver[string]": "runge_kutta_dopri5"}
IMPLICIT = {"ControlledSolver[string]": "rosenbrock4_controller"}


def block(name, block_class, inputs=1, outputs=1, port_type=DOUBLE, **configuration):
    category, data_type = port_type.split(".")
    types = {bool: "bool", int: "int", float: "double"}
    result = {f"{key}[{types[type(value)] if type(value) in types else 'vector<double>'}]": value
              for key, value in configuration.items()}
    result.update({
        "Id[string]": name, "Name[string]": name, "BlockType[string]": "BasicCpp",
        "BlockClass[string]": f"BasicBlocks/{block_class}",
        "DataTypeCategory[string]": category, "DataType[string]": data_type,
        "InputPortNumber[int]": inputs, "InputPortTypes[vector<string>]": [port_type] * inputs,
        "OutputPortNumber[int]": outputs, "OutputPortTypes[vector<string>]": [port_type] * outputs,
    })
    return result


def integrator(name, initial=0.0, **configuration):
    return block(name, "Integrator", InitialValue=initial, ContinuousSampleTimeGroup=1, **configuration)


def saturation(lower, upper):
    return block("sat", "Saturation", LowerSaturation=lower, UpperSaturation=upper)


def simulate(blocks, links, shown, stop=10.0, solver=IMPLICIT, **solver_options):
    """Links are (source, destination[, input port]). Returns the output of the shown blocks: {name: [(time, value), ...]}."""
    blocks = blocks + [block(f"display_{name}", "Display", outputs=0) for name in shown]
    links = links + [(name, f"display_{name}") for name in shown]
    system = {"Blocks": blocks, "Links": [{
        "Id[string]": f"link{i}", "Name[string]": f"link{i}",
        "SourceBlockId[string]": source, "SourcePortIdx[int]": 0,
        "DestinationBlockId[string]": destination, "DestinationPortIdx[int]": port[0] if port else 0,
    } for i, (source, destination, *port) in enumerate(links)]}
    with tempfile.TemporaryDirectory() as folder:
        def path(name):
            return os.path.join(folder, name)
        options = {
            "StartTime": 0, "StopTime": stop, "RunInNaturalTime": False, "NaturalTimeSpeedMultiplier": 1,
            "SolversConfiguration": {"default": {
                "Type[string]": "odeint", "AbsoluteTolerance[double]": 1e-8,
                "RelativeTolerance[double]": 1e-8, **solver, **solver_options}},
            "BlockIdsInputOrOutputAndIndexesToLog": [],
            "PluginDirs": [os.path.join(PLUGINS, "block_type_supports", "basic_cpp_support_0_1_0")],
            "PluginConfiguration": {"BasicCppSupport/libraryPluginPath[string]": PLUGINS},
            "SaveToJson": True, "OutputJsonFile": path("output.json"),
        }
        # JSON is valid YAML
        for name, content in (("system.yaml", system), ("options.yaml", options)):
            with open(path(name), "w") as file:
                json.dump(content, file)
        run = subprocess.run([os.path.join(PREFIX, "bin", "PySysLinkBase"), path("system.yaml"), path("options.yaml")],
                             capture_output=True, text=True, timeout=30,
                             env={**os.environ, "LD_LIBRARY_PATH": os.path.join(PREFIX, "lib")})
        if run.returncode != 0:
            raise RuntimeError(run.stdout[-2000:] + run.stderr[-2000:])
        with open(path("output.json")) as file:
            displays = json.load(file)["Displays"]
    return {name: list(zip(*(displays[f"BasicCppBlock/display_{name}"][key] for key in ("times", "values"))))
            for name in shown}


def ramp(slope=1.0, initial=0.0, **configuration):
    """x = initial + slope * t"""
    return [block("slope", "Constant", inputs=0, Value=slope), integrator("x", initial, **configuration)], [("slope", "x")]


def sine(amplitude, **configuration):
    """x = amplitude * sin(t)"""
    return ([integrator("x", **configuration), integrator("v", amplitude, **configuration), block("minus", "Gain", Gain=-1.0)],
            [("v", "x"), ("x", "minus"), ("minus", "v")])


class ZeroCrossings(unittest.TestCase):
    solvers = {"explicit": EXPLICIT, "implicit": IMPLICIT, "euler backward": {
        "Type[string]": "EulerBackward", "MaximumIterations[double]": 50.0, "FirstTimeStep[double]": 0.03, "Tolerance[double]": 1e-10}}

    # The output file has 6 significant digits, and the default tolerance of the events is 1e-6
    def assertHasTimes(self, signal, expected, delta=2e-5):
        for time in expected:
            closest = min((t for t, _ in signal), key=lambda t: abs(t - time))
            self.assertAlmostEqual(closest, time, delta=delta)

    def test_ramp_into_saturation(self):
        blocks, links = ramp()
        for name, solver in self.solvers.items():
            with self.subTest(name):
                y = simulate(blocks + [saturation(-1.0, 1.0)], links + [("x", "sat")], ["sat"], solver=solver)["sat"]
                self.assertHasTimes(y, [1.0])
                for time, value in y:
                    self.assertAlmostEqual(value, min(time, 1.0), delta=1e-5)

    def test_ramp_leaves_lower_limit(self):
        blocks, links = ramp(initial=-3.0)
        y = simulate(blocks + [saturation(-1.0, 1.0)], links + [("x", "sat")], ["sat"])["sat"]
        self.assertHasTimes(y, [2.0, 4.0])

    def test_sine_finds_every_crossing(self):
        blocks, links = sine(2.0, ZeroCrossingDetection=False)
        expected = [math.pi * k + a for k in range(3) for a in (math.pi / 6, 5 * math.pi / 6)]
        for name in ("explicit", "implicit"):
            with self.subTest(name):
                y = simulate(blocks + [saturation(-1.0, 1.0)], links + [("x", "sat")], ["sat"], solver=self.solvers[name])["sat"]
                self.assertHasTimes(y, expected)
                for time, value in y:
                    self.assertAlmostEqual(value, max(-1.0, min(1.0, 2 * math.sin(time))), delta=1e-4)

    def test_saturation_into_integrator(self):
        blocks, links = ramp()
        for name in ("explicit", "implicit"):
            with self.subTest(name):
                y = simulate(blocks + [saturation(-1.0, 1.0), integrator("y")], links + [("x", "sat"), ("sat", "y")],
                             ["y"], solver=self.solvers[name])["y"]
                for time, value in y:
                    self.assertAlmostEqual(value, time**2 / 2 if time < 1 else time - 0.5, delta=2e-5)

    def test_matrix_saturation_checks_every_element(self):
        # Elements t and 2t, with upper limits 1 and 6
        matrix = "FullySupportedSignalValue.matrix<double>"
        sat = block("sat", "Saturation", port_type=matrix)
        sat.update({"UpperSaturation[matrix<double>]": "[[1.0, 6.0]]", "LowerSaturation[matrix<double>]": "[[-1.0, -1.0]]"})
        pack = block("pack", "PackMatrix", inputs=2, Rows=1, Columns=2)
        pack["OutputPortTypes[vector<string>]"] = [matrix]
        unpack = block("unpack", "UnpackMatrix", outputs=2, Rows=1, Columns=2)
        unpack["InputPortTypes[vector<string>]"] = [matrix]
        blocks, links = ramp()
        y = simulate(blocks + [block("double", "Gain", Gain=2.0), pack, sat, unpack],
                     links + [("x", "double"), ("x", "pack"), ("double", "pack", 1), ("pack", "sat"), ("sat", "unpack")],
                     ["unpack"])["unpack"]
        self.assertHasTimes(y, [1.0, 3.0])

    def test_events_can_be_deactivated(self):
        blocks, links = ramp()
        y = simulate(blocks + [saturation(-1.0, 1.0)], links + [("x", "sat")], ["sat"],
                     **{"ActivateEvents[bool]": False})["sat"]
        self.assertGreater(min(abs(t - 1.0) for t, _ in y), 0.1)

    def test_integrator_zero_crossing_option(self):
        for configuration, has_event in (({}, True), ({"ZeroCrossingDetection": True}, True),
                                         ({"ZeroCrossingDetection": False}, False)):
            with self.subTest(configuration):
                blocks, links = ramp(initial=-1.0, **configuration)
                x = simulate(blocks, links, ["x"])["x"]
                self.assertEqual(min(abs(t - 1.0) for t, _ in x) < 2e-5, has_event)

    def test_signal_resting_on_the_limit(self):
        # x' = 1 - x stays at the limit once it arrives, the simulation has to go on
        blocks = [block("one", "Constant", inputs=0, Value=1.0), block("error", "Adder", inputs=2, Gains=[1.0, -1.0]),
                  integrator("x"), saturation(-1.0, 1.0)]
        links = [("error", "x"), ("x", "sat"), ("one", "error"), ("x", "error", 1)]
        for name in ("explicit", "implicit"):
            with self.subTest(name):
                y = simulate(blocks, links, ["sat"], stop=200.0, solver=self.solvers[name])["sat"]
                self.assertAlmostEqual(y[-1][1], 1.0, delta=1e-5)
                self.assertLess(len(y), 2000)


if __name__ == "__main__":
    unittest.main()
