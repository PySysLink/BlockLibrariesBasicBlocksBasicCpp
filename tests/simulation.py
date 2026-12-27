"""Helpers to test the blocks by running the simulator.

It is the one installed in /usr/local, or in the PYSYSLINK_PREFIX environment variable.
"""
import json
import os
import random
import subprocess
import tempfile

PREFIX = os.environ.get("PYSYSLINK_PREFIX", "/usr/local")
PLUGINS = os.path.join(PREFIX, "lib", "pysyslink_plugins")
EXPLICIT = {"ControlledSolver[string]": "runge_kutta_dopri5"}
IMPLICIT = {"ControlledSolver[string]": "rosenbrock4_controller"}


def _typed(name, value):
    """Name with its type, and the value: 2.0 is ("Gain[double]", 2.0), and a list of lists is a matrix."""
    types = {bool: "bool", int: "int", float: "double", complex: "complex_double", str: "string"}
    if isinstance(value, list) and value and isinstance(value[0], list):
        return f"{name}[matrix<{types[type(value[0][0])]}>]", str(value)
    if isinstance(value, list):
        return f"{name}[vector<{types[type(value[0])] if value else 'double'}>]", value
    return f"{name}[{types[type(value)]}]", str(value) if isinstance(value, complex) else value


def block(name, block_class, inputs=1, outputs=1, data_type="double", input_type=None, output_type=None, **configuration):
    """The types of the inputs and outputs are data_type, unless input_type (can be a list) or output_type are given."""
    input_types = input_type if isinstance(input_type, list) else [input_type or data_type] * inputs
    return {
        **dict(_typed(key, value) for key, value in configuration.items()),
        "Id[string]": name, "Name[string]": name, "BlockType[string]": "BasicCpp",
        "BlockClass[string]": f"BasicBlocks/{block_class}",
        "InputPortNumber[int]": len(input_types),
        "InputPortTypes[vector<string>]": [f"FullySupportedSignalValue.{t}" for t in input_types],
        "OutputPortNumber[int]": outputs,
        "OutputPortTypes[vector<string>]": [f"FullySupportedSignalValue.{output_type or data_type}"] * outputs,
    }


def constant(name, value):
    types = {bool: "bool", int: "int", float: "double", complex: "complex_double", str: "string"}
    data_type = f"matrix<{types[type(value[0][0])]}>" if isinstance(value, list) else types[type(value)]
    return block(name, "Constant", inputs=0, data_type=data_type, Value=value)


def table(name, times, values, **configuration):
    return block(name, "TableSource", inputs=0, Times=[float(t) for t in times], Values=[float(v) for v in values], **configuration)


def ramp(name, initial=0.0, slope=1.0, **configuration):
    return table(name, [0, 1], [initial, initial + slope], AfterEnd="extrapolate", **configuration)


def integrator(name, initial=0.0, **configuration):
    return block(name, "Integrator", InitialValue=initial, **configuration)


def saturation(lower, upper):
    return block("sat", "Saturation", LowerSaturation=lower, UpperSaturation=upper)


def output_type(blocks, name, port=0):
    source = next(b for b in blocks if b["Id[string]"] == name)
    return source["OutputPortTypes[vector<string>]"][port].split(".", 1)[1]


def simulate_system(system, stop=10.0, solver=IMPLICIT, start=0.0, shuffle=None, **solver_options):
    """
    Runs a low level system and returns the signal of each Display block: {id: [(time, value), ...]}.
    With shuffle, the blocks and links are in a random order, that must not change the result.
    """
    if shuffle is not None:
        system = {key: random.Random(shuffle).sample(items, len(items)) for key, items in system.items()}
    with tempfile.TemporaryDirectory() as folder:
        def path(name):
            return os.path.join(folder, name)
        options = {
            "StartTime": start, "StopTime": stop, "RunInNaturalTime": False, "NaturalTimeSpeedMultiplier": 1,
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
            displays = json.load(file).get("Displays") or {}
    prefix = "BasicCppBlock/"
    return {name.removeprefix(prefix): list(zip(display["times"], display["values"])) for name, display in displays.items()}


def simulate(blocks, links, shown, **options):
    """
    Links are (source, destination[, input port[, output port]]). Returns the first output of the shown blocks:
    {name: [(time, value), ...]}. The options are the ones of simulate_system.
    """
    displays = [block(f"display_{name}", "Display", outputs=0, data_type=output_type(blocks, name)) for name in shown]
    links = links + [(name, f"display_{name}") for name in shown]
    system = {"Blocks": blocks + displays, "Links": [{
        "Id[string]": f"link{i}", "Name[string]": f"link{i}",
        "SourceBlockId[string]": source, "SourcePortIdx[int]": ports[1] if len(ports) > 1 else 0,
        "DestinationBlockId[string]": destination, "DestinationPortIdx[int]": ports[0] if ports else 0,
    } for i, (source, destination, *ports) in enumerate(links)]}
    result = simulate_system(system, **options)
    return {name: result.get(f"display_{name}", []) for name in shown}


def evaluate(tested, *inputs):
    """Output of a block without memory for constant inputs."""
    blocks = [constant(f"u{i}", value) for i, value in enumerate(inputs)] + [tested]
    name = tested["Id[string]"]
    return simulate(blocks, [(f"u{i}", name, i) for i in range(len(inputs))], [name], stop=1.0)[name][0][1]
