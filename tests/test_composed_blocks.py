"""Models with the blocks of toolkit_composed_blocks_plugin, compiled with the toolkit and simulated.

Needs pysyslink_toolkit, so it has to run with the Python of its environment.
"""
import contextlib
import io
import json
import math
import os
import pathlib
import tempfile
import unittest

import yaml

from pysyslink_toolkit.HighLevelBlock import HighLevelBlock
from pysyslink_toolkit.block_libraries.ParseBlockLibraries import load_block_library_plugins_from_paths
from pysyslink_toolkit.compile_system import compile_pslk_to_yaml
from signals import SignalTestCase
from simulation import EXPLICIT, IMPLICIT, PREFIX, simulate_system

COMPOSED_BLOCKS = str(pathlib.Path(__file__).parents[1] / "toolkit_composed_blocks_plugin")
BASIC_BLOCKS = os.path.join(PREFIX, "lib", "pysyslink_plugins", "basic_blocks_basic_cpp_0_1_0")
# The toolkit prints a lot
with contextlib.redirect_stdout(io.StringIO()):
    PLUGINS = {plugin.block_library_plugin_config.pluginName: plugin
               for plugin in load_block_library_plugins_from_paths([COMPOSED_BLOCKS, BASIC_BLOCKS])}


def block(name, block_type, **properties):
    """A block like the ones of the editor, that asks the toolkit for its ports. The other properties are the default ones."""
    is_composed = any(block_type == t.name for t in PLUGINS["composed_blocks_plugin"].block_library_plugin_config.blockLibraries[0].blockTypes)
    library, plugin = ("composed_blocks", PLUGINS["composed_blocks_plugin"]) if is_composed else ("core_BasicBlocks", PLUGINS["basic_blocks_basic_cpp"])
    types = plugin.get_block_type_config(library, block_type).configurationValues
    result = {
        "id": name, "label": name, "blockLibrary": library, "blockType": block_type,
        "properties": {key: {"type": types[key].type, "value": value} for key, value in properties.items()},
        "inputPorts": 0, "inputPortTypes": [], "outputPorts": 0, "outputPortTypes": [],
    }
    with contextlib.redirect_stdout(io.StringIO()):
        render = plugin.get_block_render_information(HighLevelBlock.from_dict(result, {}), "").to_dict()
    result.update(inputPorts=render["input_ports"], inputPortTypes=render["input_port_types"],
                  outputPorts=render["output_ports"], outputPortTypes=render["output_port_types"], blockRenderInformation=render)
    return result


def compile_model(blocks, links, folder):
    """The low level system. Links are (source, destination[, input port])."""
    def path(name):
        return os.path.join(folder, name)
    model = {
        "simulation_configuration": "", "initialization_python_script_path": "", "toolkit_configuration_path": "", "blocks": blocks, "subsystems": [],
        "links": [{
            "id": f"link{i}", "sourceId": source, "sourcePort": 0, "sourceX": 0, "sourceY": 0,
            "segmentNode": {"id": f"segment{i}", "orientation": "Horizontal", "xOrY": 0, "children": []},
            "targetNodes": {f"segment{i}": {"targetId": destination, "port": port[0] if port else 0, "x": 0, "y": 0}},
        } for i, (source, destination, *port) in enumerate(links)],
    }
    for name, content in (("model.pslk", model), ("toolkit_config.yaml", {"plugin_paths": [COMPOSED_BLOCKS, BASIC_BLOCKS]})):
        with open(path(name), "w") as file:
            json.dump(content, file)
    with contextlib.redirect_stdout(io.StringIO()):
        compile_pslk_to_yaml(path("model.pslk"), path("toolkit_config.yaml"), path("system.yaml"))
    with open(path("system.yaml")) as file:
        return yaml.safe_load(file)


def simulate(blocks, links, shown, files=None, **options):
    """Output of the shown blocks: {name: [(time, value), ...]}."""
    displays = [block(f"display_{name}", "Display", DataTypeCategory="Inherited") for name in shown]
    with tempfile.TemporaryDirectory() as folder:
        for name, content in (files or {}).items():
            pathlib.Path(folder, name).write_text(content)
        system = compile_model(blocks + displays, links + [(name, f"display_{name}") for name in shown], folder)
    result = simulate_system(system, **options)
    return {name: result[f"display_{name}"] for name in shown}


def table(name, times, values, **options):
    return block(name, "TableSource", Times=times, Values=values, **options)


class Sources(SignalTestCase):
    def simulate(self, source, **options):
        return simulate([source, block("integral", "Integrator")], [("u", "integral")], ["u", "integral"], **options)

    def test_clock_step_and_ramp(self):
        self.assertFollows(self.simulate(block("u", "Clock"))["u"], lambda t: t)
        self.assertFollows(self.simulate(block("u", "Clock"), start=-3.0)["u"], lambda t: t)
        self.assertFollows(self.simulate(block("u", "Step", StepTime=2, InitialValue=1, FinalValue=3))["u"], lambda t: 1 if t < 2 else 3, delta=0)
        self.assertFollows(self.simulate(block("u", "Ramp", StartTime=2, InitialValue=1, Slope=-2))["u"], lambda t: 1 - 2 * max(0, t - 2))

    def test_discrete(self):
        step = block("u", "Step", TimeDomain="discrete", SampleTime=0.4)
        u = simulate([step], [], ["u"], stop=1.5)["u"]
        self.assertEqual([(round(time, 9), value) for time, value in u], [(0, 0), (0.4, 0), (0.8, 0), (1.2, 1)])

    def test_signal_generator(self):
        def fraction(t, frequency, phase):
            return (t * frequency + phase / (2 * math.pi)) % 1
        waveforms = {
            "sine": lambda x: math.sin(2 * math.pi * x),
            "square": lambda x: 1 if x < 0.3 else -1,
            "sawtooth": lambda x: 2 * x - 1,
            "triangle": lambda x: 4 * x if x < 0.25 else 2 - 4 * x if x < 0.75 else 4 * x - 4,
        }
        for name, f in waveforms.items():
            for phase in (0, 1.0, -2.0):
                with self.subTest(name, phase=phase):
                    source = block("u", "SignalGenerator", Waveform=name, Amplitude=3, Offset=5, Frequency=0.4, Phase=phase, DutyCycle=0.3)
                    result = self.simulate(source, solver=EXPLICIT)
                    offset = phase / (2 * math.pi)
                    jumps = [(k + x - offset) / 0.4 for k in range(-1, 6) for x in (0, 0.3)] if name in ("square", "sawtooth") else []
                    self.assertFollows(result["u"], lambda t: 5 + 3 * f(fraction(t, 0.4, phase)), delta=5e-5, jumps=jumps)
                    self.assertAlmostEqual(result["integral"][-1][1], 50 + 3 * 10 * (-0.4 if name == "square" else 0), delta=1e-4)

    def test_sine_is_sampled_often(self):
        u = simulate([block("u", "SignalGenerator", Frequency=1)], [], ["u"])["u"]
        self.assertLessEqual(max(b - a for (a, _), (b, _) in zip(u, u[1:])), 0.0501)

    def test_from_file(self):
        for text in ("time,value\n0,1\n1,3\n2,3\n", "# comment\n0 9 1\n1 9 3\n\n2 9 3\n", "t;v\r\n0;1\r\n1;3\r\n2;3\r\n"):
            column = 2 if "9" in text else 1
            result = simulate([block("u", "FromFile", File="data.csv", ValueColumn=column)], [], ["u"], files={"data.csv": text})["u"]
            self.assertFollows(result, lambda t: min(1 + 2 * t, 3))
        for text in ("", "0,1\n1,a\n"):
            with self.assertRaisesRegex(RuntimeError, r"Error compiling block 'u' \(FromFile, id u\): .*numbers"):
                simulate([block("u", "FromFile", File="data.csv")], [], ["u"], files={"data.csv": text})


class WithoutMemory(SignalTestCase):
    def evaluate(self, tested, *inputs, data_type="double"):
        blocks = [block(f"u{i}", "Constant", DataType=data_type, Value=value) for i, value in enumerate(inputs)] + [tested]
        return simulate(blocks, [(f"u{i}", tested["id"], i) for i in range(len(inputs))], [tested["id"]], stop=1.0)[tested["id"]][0][1]

    def test_functions(self):
        self.assertAlmostEqual(self.evaluate(block("y", "MathFunction", Function="pow"), 2, 3), 8)
        self.assertEqual(self.evaluate(block("y", "MathFunction", DataType="int", Function="mod"), -7, 3, data_type="int"), 2)
        self.assertAlmostEqual(self.evaluate(block("y", "Trigonometry", Function="cos"), 0), 1)
        self.assertAlmostEqual(self.evaluate(block("y", "Trigonometry", Function="atan2"), 1, 0), math.pi / 2, delta=1e-5)
        self.assertEqual(self.evaluate(block("y", "Rounding", DataType="matrix<double>", Function="floor"), [[1.5, -1.5]], data_type="matrix<double>"), [[1, -2]])

    def test_port_labels(self):
        for block_type, options, expected in (
            ("Adder", {"Gains": [1, -1, 2, "1/3"]}, ["+", "−", "2", "0.333333"]), ("Product", {"Operations": "*/"}, ["×", "÷"]),
            ("Concatenate", {"NumberOfInputs": 3}, ["1", "2", "3"]), ("MathFunction", {"Function": "pow"}, ["base", "exponent"]),
            ("MathFunction", {"Function": "mod"}, ["x", "y"]), ("MathFunction", {"Function": "abs"}, [""]), ("Gain", {}, [None]),
        ):
            with self.subTest(block_type, **options):
                self.assertEqual(block("y", block_type, **options)["blockRenderInformation"]["input_port_labels"], expected)

    def test_inherited_types(self):
        for block_type, options, expected in (("MathFunction", {"Function": "abs"}, [[1.5, 1.5]]), ("DeadZone", {}, [[1, -1]]),
                                              ("Quantizer", {"Interval": 1}, [[2, -2]])):
            with self.subTest(block_type):
                tested = block("y", block_type, DataTypeCategory="Inherited", **options)
                self.assertEqual(self.evaluate(tested, [[1.5, -1.5]], data_type="matrix<double>"), expected)
        # Also the ones of the core library, whose configuration values have the type of the signal
        self.assertEqual(self.evaluate(block("y", "Gain", DataTypeCategory="Inherited", Gain=3), [[1, 2]], data_type="matrix<int>"), [[3, 6]])

    def test_matrices(self):
        u, matrix = [[1, 2], [3, 4]], "matrix<double>"
        self.assertEqual(self.evaluate(block("y", "Transpose"), u, data_type=matrix), [[1, 3], [2, 4]])
        self.assertAlmostEqual(self.evaluate(block("y", "MatrixInverse"), u, data_type=matrix)[0][0], -2, delta=1e-5)
        for options, expected in (({}, 10), ({"Function": "determinant"}, -2), ({"Function": "max", "Dimension": "rows"}, [[2], [4]]),
                                  ({"Function": "trace", "Dimension": "rows"}, 5)):
            with self.subTest(options):
                result = self.evaluate(block("y", "Reduce", **options), u, data_type=matrix)
                self.assertEqual(result, expected)
        self.assertEqual(self.evaluate(block("y", "Reduce", DataType="matrix<int>"), u, data_type="matrix<int>"), 10)

    def test_dead_zone_and_quantizer(self):
        blocks = [block("u", "Ramp", InitialValue=-2), block("dead", "DeadZone", Start=-1, End=0.5), block("steps", "Quantizer", Interval=0.4)]
        result = simulate(blocks, [("u", "dead"), ("u", "steps")], ["dead", "steps"], stop=4.0)
        self.assertFollows(result["dead"], lambda t: min(t - 2 + 1, 0) + max(t - 2 - 0.5, 0))
        self.assertHasTimes(result["dead"], [1, 2.5])
        jumps = [2 + 0.4 * (k + 0.5) for k in range(-6, 6)]
        self.assertFollows(result["steps"], lambda t: 0.4 * round((t - 2) / 0.4), jumps=jumps)
        self.assertHasTimes(result["steps"], [t for t in jumps if 0 < t < 4])

    def test_compare_to_constant(self):
        self.assertIs(self.evaluate(block("y", "CompareToConstant", Constant=2, Operator="<"), 1), True)
        self.assertEqual(self.evaluate(block("y", "CompareToConstant", DataType="matrix<int>", Constant=2, Operator="=="), [[1, 2]], data_type="matrix<int>"),
                         [[False, True]])


class SamplesTestCase(SignalTestCase):
    def assertSamples(self, tested, inputs, expected, shuffles=(None, 1, 2), input_type=None):
        """Output of a block with sample time 1, for a list of samples of each input."""
        sources = [table(f"u{i}", list(range(len(values))), values, Interpolation="hold", TimeDomain="discrete", SampleTime=1) for i, values in enumerate(inputs)]
        links = [(f"u{i}", "y", i) for i in range(len(inputs))]
        if input_type == "bool":
            sources.append(block("bool", "TypeConversion", InputDataType="double", OutputDataType="bool"))
            links = [("u0", "bool"), ("bool", "y")]
        for shuffle in shuffles:
            y = simulate(sources + [tested], links, ["y"], stop=len(inputs[0]) - 1, shuffle=shuffle)["y"]
            self.assertEqual(len(y), len(expected))
            for (time, value), expected_value in zip(y, expected):
                self.assertAlmostEqual(value, expected_value, delta=1e-5 * max(1, abs(expected_value)), msg=f"at time {time}")


class WithMemory(SamplesTestCase):
    def test_edge_detector(self):
        for edge, expected in (("rising", [1, 0, 0, 1]), ("falling", [0, 0, 1, 0]), ("either", [1, 0, 1, 1])):
            with self.subTest(edge):
                self.assertSamples(block("y", "EdgeDetector", Edge=edge), [[1, 1, 0, 1]], expected, input_type="bool")

    def test_discrete_integrator(self):
        u = [1, 2, -4, -8, 3, 5]
        for method in ("forward Euler", "backward Euler", "trapezoidal"):
            for limits in (None, (-2.0, 2.5)):
                state, expected = 1.0, []
                def limit(x):
                    return min(max(x, limits[0]), limits[1]) if limits else x
                for value in u:
                    if method == "forward Euler":
                        expected.append(state)
                        state = limit(state + value)
                    elif method == "backward Euler":
                        state = limit(state + value)
                        expected.append(state)
                    else:
                        output = limit(state + value / 2)
                        expected.append(output)
                        state = output + value / 2
                options = {"LimitOutput": True, "LowerLimit": limits[0], "UpperLimit": limits[1]} if limits else {}
                with self.subTest(method, limits=limits):
                    self.assertSamples(block("y", "DiscreteIntegrator", Method=method, InitialValue=1, SampleTime=1, **options), [u], expected)

    def test_rate_limiter(self):
        self.assertSamples(block("y", "RateLimiter", TimeDomain="discrete", SampleTime=1, RisingLimit=2, FallingLimit=-1, InitialValue=1),
                           [[1, 6, 6, 6, 0, 0, 5.5]], [1, 3, 5, 6, 5, 4, 5.5])
        # The continuous one is an approximation, with a delay of TimeConstant
        y = simulate([table("u", [1, 1, 6, 6], [0, 3, 3, 0]), block("y", "RateLimiter", RisingLimit=1, FallingLimit=-2, TimeConstant=0.001)], [("u", "y")], ["y"])["y"]
        self.assertFollows(y, lambda t: max(0, min(t - 1, 3)) if t < 6 else max(0, 3 - 2 * (t - 6)), delta=3e-3)

    def test_discrete_transfer_function(self):
        # y[k] = 0.5 y[k-1] - 0.2 y[k-2] + 2 u[k] + u[k-1] + 3 u[k-2]
        u = [1, 0, 2, -1, 0, 4, 1]
        def respond(b, a):
            y = []
            for k in range(len(u)):
                y.append(sum(c * u[k - i] for i, c in enumerate(b) if k >= i) - sum(c * y[k - i - 1] for i, c in enumerate(a) if k > i))
            return y
        options = {"TimeDomain": "discrete", "SampleTime": 1}
        self.assertSamples(block("y", "TransferFunction", Numerator=[4, 2, 6], Denominator=[2, -1, 0.4], **options), [u], respond([2, 1, 3], [-0.5, 0.2]))
        self.assertSamples(block("y", "TransferFunction", Numerator=[1], Denominator=[1, 0], **options), [u], respond([0, 1], []))
        self.assertSamples(block("y", "TransferFunction", Numerator=[3], Denominator=[2], **options), [u], respond([1.5], []))
        self.assertSamples(block("y", "TransferFunction", Form="zeros and poles", Zeros=["1"], Poles=["0.5+0.5j", "0.5-0.5j"], Gain=2, **options),
                           [u], respond([0, 2, -2], [-1, 0.5]))

    def test_continuous_transfer_function(self):
        for solver in (EXPLICIT, IMPLICIT):
            # 1 / (s^2 + 2 s + 5), and (s + 2) / (s + 1)
            blocks = [block("u", "Constant", Value=1), block("second", "TransferFunction", Denominator=[1, 2, 5]),
                      block("lead", "TransferFunction", Numerator=[1, 2], Denominator=[1, 1])]
            result = simulate(blocks, [("u", "second"), ("u", "lead")], ["second", "lead"], solver=solver)
            self.assertFollows(result["second"], lambda t: (1 - math.exp(-t) * (math.cos(2 * t) + math.sin(2 * t) / 2)) / 5)
            self.assertFollows(result["lead"], lambda t: 2 - math.exp(-t))

    def test_wrong_transfer_function(self):
        for options in ({"Numerator": [1, 0, 0]}, {"Denominator": [0]}, {"Form": "zeros and poles", "Poles": ["1j"]}):
            with self.subTest(options), self.assertRaisesRegex(RuntimeError, r"Error compiling block 'y' \(TransferFunction, id y\): "):
                simulate([block("u", "Constant"), block("y", "TransferFunction", **options)], [("u", "y")], ["y"])

    def test_derivative(self):
        self.assertSamples(block("y", "Derivative", TimeDomain="discrete", SampleTime=1, InitialInput=1), [[1, 3, 3, 0]], [0, 2, 0, -3])
        y = simulate([block("u", "Ramp", Slope=2), block("y", "Derivative", FilterTimeConstant=0.1)], [("u", "y")], ["y"])["y"]
        self.assertFollows(y, lambda t: 2 * (1 - math.exp(-t / 0.1)))


class PID(SamplesTestCase):
    r = [1, 1, 1, 3, 3, -2, -2, -2]
    y = [0, 0.5, 0.8, 1, 2, 2, 0, -1]

    def expected_discrete(self, p, inputs):
        integral, previous, derivative, result = p.get("InitialIntegral", 0), 0, 0, []
        Kp, Ki, Kd, N = p["Kp"], p["Ki"], p["Kd"], p.get("FilterCoefficient", 100)
        for sample in zip(*inputs):
            r, y = sample if len(sample) == 2 else (sample[0], 0)
            both = len(sample) == 2
            filtered_input = (p.get("DerivativeSetpointWeight", 0) if both else 1) * r - y
            derivative = (derivative + Kd * N * (filtered_input - previous)) / (1 + N)
            previous = filtered_input
            unlimited = Kp * ((p.get("ProportionalSetpointWeight", 1) if both else 1) * r - y) + integral + derivative
            output = unlimited
            change = Ki * (r - y)
            if p.get("LimitOutput"):
                output = min(max(unlimited, p["LowerLimit"]), p["UpperLimit"])
                if p["AntiWindup"] == "back calculation":
                    change += p["BackCalculationGain"] * (output - unlimited)
            integral += change
            if p.get("LimitOutput") and p["AntiWindup"] == "limit integral":
                integral = min(max(integral, p["LowerLimit"]), p["UpperLimit"])
            result.append(output)
        return result

    def test_discrete(self):
        gains = {"Kp": 2, "Ki": 0.5, "Kd": 1.5, "FilterCoefficient": 3}
        limits = {"LimitOutput": True, "LowerLimit": -3, "UpperLimit": 2.5}
        two_inputs = {"Inputs": "setpoint and measurement", "ProportionalSetpointWeight": 0.7, "DerivativeSetpointWeight": 0.2}
        for options in ({"Ki": 0, "Kd": 0}, {}, {"InitialIntegral": 4}, two_inputs, {**limits, "AntiWindup": "none"},
                        {**limits, "AntiWindup": "back calculation", "BackCalculationGain": 0.4}, {**limits, **two_inputs, "AntiWindup": "limit integral"}):
            with self.subTest(options):
                p = {**gains, **options}
                inputs = [self.r, self.y] if "Inputs" in p else [self.r]
                self.assertSamples(block("y", "PID", TimeDomain="discrete", SampleTime=1, **p), inputs, self.expected_discrete(p, inputs), shuffles=(None, 1))

    def test_continuous_open_loop(self):
        # For a ramp t: Kp t + Ki t^2 / 2 + Kd (1 - exp(-N t))
        y = simulate([block("u", "Clock"), block("y", "PID", Kp=2, Ki=3, Kd=4, FilterCoefficient=5)], [("u", "y")], ["y"], stop=3.0)["y"]
        self.assertFollows(y, lambda t: 2 * t + 1.5 * t * t + 4 * (1 - math.exp(-5 * t)), delta=1e-4)

    def closed_loop(self, solver=IMPLICIT, **options):
        """A plant 1 / (s + 1) with limits in its input, that takes the setpoint to 2 and later to 0."""
        blocks = [block("r", "Step", StepTime=6, InitialValue=2, FinalValue=0),
                  block("pid", "PID", Inputs="setpoint and measurement", Kp=2, Ki=3, Kd=0.1, **options), block("plant", "TransferFunction")]
        return simulate(blocks, [("r", "pid"), ("plant", "pid", 1), ("pid", "plant")], ["plant", "pid"], stop=12.0, solver=solver)

    def test_closed_loop(self):
        plain = self.closed_loop()["plant"]
        self.assertAlmostEqual(plain[-1][1], 0, delta=1e-2)
        limits = {"LimitOutput": True, "LowerLimit": 0, "UpperLimit": 2.5}
        overshoot = {}
        for anti_windup in ("none", "back calculation", "limit integral"):
            for solver in (IMPLICIT, EXPLICIT):
                result = self.closed_loop(solver, AntiWindup=anti_windup, BackCalculationGain=5, **limits)
                overshoot[anti_windup] = max(v for _, v in result["plant"]) - 2
                self.assertLessEqual(max(v for _, v in result["pid"]), 2.5 + 1e-5)
                self.assertGreaterEqual(min(v for _, v in result["pid"]), -1e-5)
                self.assertLess(len(result["pid"]), 3000)
        self.assertGreater(overshoot["none"], 3 * overshoot["back calculation"])


if __name__ == "__main__":
    unittest.main()
