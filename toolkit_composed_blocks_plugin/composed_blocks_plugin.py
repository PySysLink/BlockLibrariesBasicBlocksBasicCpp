"""Blocks made of low level blocks of the BasicBlocks library, when the system is compiled.

Each function builds one block type. It gets the composition to fill and the values of the properties of the block.
"""
import math
import os
import re

import numpy as np

import pysyslink_toolkit
from pysyslink_toolkit.HighLevelBlock import HighLevelBlock
from pysyslink_toolkit.LowLevelBlockStructure import LowLevelBlockStructure
from pysyslink_toolkit.block_libraries.BlockComposition import BlockComposition, Signal


# ---------------------------------------------------------------------------------------------------------------------
# Low level blocks
# ---------------------------------------------------------------------------------------------------------------------

def _add(composition: BlockComposition, name: str, terms: list, output_type: str | None = None) -> Signal:
    """Sum of (gain, signal) terms."""
    data_type = output_type or next(signal.data_type for _, signal in terms if isinstance(signal, Signal))
    return composition.add(name, "BasicBlocks/Adder", [signal for _, signal in terms],
                           {"Gains": (f"{data_type}[]", [gain for gain, _ in terms])}, data_type)


def _gain(composition, name, signal, gain):
    return composition.add(name, "BasicBlocks/Gain", [signal], {"Gain": (signal.data_type, gain)})


def _saturation(composition, name, signal, lower, upper):
    return composition.add(name, "BasicBlocks/Saturation", [signal],
                           {"LowerSaturation": (signal.data_type, lower), "UpperSaturation": (signal.data_type, upper)})


def _function(composition, name, inputs, function):
    return composition.add(name, "BasicBlocks/ElementFunction", inputs, {"Function": ("string", function)})


def _delay(composition, name, signal, initial_value, sample_time):
    data_type = signal.data_type if isinstance(signal, Signal) else signal
    return composition.add(name, "BasicBlocks/Delay", [signal],
                           {"InitialValue": (data_type, initial_value), "SampleTime": ("double", sample_time)})


def _state_space(composition, name, signal, matrices, initial_state, sample_time):
    A, B, C, D = matrices
    return composition.add(name, "BasicBlocks/StateSpace", [signal], {
        "A": ("matrix<double>", A), "B": ("matrix<double>", B), "C": ("matrix<double>", C), "D": ("matrix<double>", D),
        "InitialState": ("double[]", initial_state), **sample_time,
    })


def _table_source(composition, name, times, values, properties, **options):
    return composition.add(name, "BasicBlocks/TableSource", [], {
        "Times": ("double[]", times), "Values": ("double[]", values), **options, **_sample_time(properties),
    }, "double")


def _sample_time(properties):
    """Configuration of a low level block for the TimeDomain of the composed one."""
    if properties["TimeDomain"] == "continuous":
        return {"TimeDomain": ("string", "continuous"),
                "ContinuousSampleTimeGroup": ("int", properties["ContinuousSampleTimeGroup"])}
    return {"TimeDomain": ("string", "discrete"), "SampleTime": ("double", properties["SampleTime"])}


def _discrete_period(properties):
    """For the blocks with the sample time in their equations, that can not inherit it."""
    if not properties["SampleTime"] > 0:
        raise ValueError("SampleTime must be greater than 0, it can not be inherited in this block")
    return float(properties["SampleTime"])


# ---------------------------------------------------------------------------------------------------------------------
# Sources
# ---------------------------------------------------------------------------------------------------------------------

def _clock(composition, properties):
    composition.set_output(0, _table_source(
        composition, "time", [0, 1], [0, 1], properties,
        BeforeStart=("string", "extrapolate"), AfterEnd=("string", "extrapolate")))


def _step(composition, properties):
    time = properties["StepTime"]
    composition.set_output(0, _table_source(
        composition, "step", [time, time], [properties["InitialValue"], properties["FinalValue"]], properties,
        Interpolation=("string", "hold")))


def _ramp(composition, properties):
    time, value = properties["StartTime"], properties["InitialValue"]
    composition.set_output(0, _table_source(
        composition, "ramp", [time, time + 1], [value, value + properties["Slope"]], properties,
        AfterEnd=("string", "extrapolate")))


def _shift_periodic(points, shift):
    """Points (x, y) of one period of a function, with x from 0 to 1, for the function f(x + shift)."""
    def value_at(x, is_right):
        for (x0, y0), (x1, y1) in zip(points, points[1:]):
            if (x0 <= x < x1) if is_right else (x0 < x <= x1):
                return y0 + (y1 - y0) * (x - x0) / (x1 - x0)
        raise ValueError("The points do not cover the period")

    if shift == 0:
        return points
    after = [(x - shift, y) for x, y in points if x > shift]
    before = [(x - shift + 1, y) for x, y in points if x < shift]
    return [(0, value_at(shift, True)), *after, *before, (1, value_at(shift, False))]


def _signal_generator(composition, properties):
    amplitude, offset, frequency = properties["Amplitude"], properties["Offset"], properties["Frequency"]
    if not frequency > 0:
        raise ValueError("Frequency must be greater than 0")
    period = 1 / frequency
    waveform = properties["Waveform"]

    if waveform == "sine":
        # The angle goes back every period, so that it does not lose precision in long simulations
        phase = properties["Phase"]
        angle = _table_source(composition, "angle", [0, period], [phase, phase + 2 * math.pi], properties,
                              AfterEnd=("string", "repeat"), MaximumInterval=("double", period / 20))
        output = _function(composition, "sine", [angle], "sin")
        if offset != 0:
            constant = composition.add("offset", "BasicBlocks/Constant", [], {"Value": ("double", offset)}, "double")
            output = _add(composition, "sum", [(amplitude, output), (1, constant)])
        elif amplitude != 1:
            output = _gain(composition, "amplitude", output, amplitude)
        composition.set_output(0, output)
        return

    duty_cycle = properties["DutyCycle"]
    if not 0 < duty_cycle < 1:
        raise ValueError("DutyCycle must be between 0 and 1")
    points = {
        "square": [(0, 1), (duty_cycle, 1), (duty_cycle, -1), (1, -1)],
        "sawtooth": [(0, -1), (1, 1)],
        "triangle": [(0, 0), (0.25, 1), (0.75, -1), (1, 0)],
    }[waveform]
    points = _shift_periodic(points, properties["Phase"] / (2 * math.pi) % 1)
    composition.set_output(0, _table_source(
        composition, waveform, [x * period for x, _ in points], [offset + amplitude * y for _, y in points], properties,
        AfterEnd=("string", "repeat"), Period=("double", period)))


def _read_columns(path, columns):
    """Columns of numbers of a text file, separated by commas, semicolons, tabs or spaces. Can have lines of headers."""
    rows = []
    with open(path, encoding="utf-8-sig") as file:
        for line_number, line in enumerate(file, 1):
            cells = re.split(r"\s*[,;\t]\s*|\s+", line.strip())
            if cells == [""] or line.startswith("#"):
                continue
            try:
                rows.append([float(cells[column]) for column in columns])
            except (ValueError, IndexError) as error:
                if rows:
                    raise ValueError(f"Line {line_number} of {path} does not have numbers in columns {columns}") from error
    if not rows:
        raise ValueError(f"There are no numbers in columns {columns} of {path}")
    return [list(column) for column in zip(*rows)]


def _from_file(composition, properties, pslk_path):
    if not properties["File"]:
        raise ValueError("File is empty")
    path = os.path.join(os.path.dirname(os.path.abspath(pslk_path)), properties["File"])
    times, values = _read_columns(path, [properties["TimeColumn"], properties["ValueColumn"]])
    composition.set_output(0, _table_source(
        composition, "table", times, values, properties,
        Interpolation=("string", properties["Interpolation"]), AfterEnd=("string", properties["AfterEnd"])))


# ---------------------------------------------------------------------------------------------------------------------
# Math
# ---------------------------------------------------------------------------------------------------------------------

def _element_function(composition, properties):
    composition.set_output(0, _function(composition, "function", composition.inputs, properties["Function"]))


def _matrix_function(composition, function, dimension="all", output_type=None):
    composition.set_output(0, composition.add(
        "function", "BasicBlocks/MatrixFunction", composition.inputs,
        {"Function": ("string", function), "Dimension": ("string", dimension)}, output_type))


def _transpose(composition, properties):
    _matrix_function(composition, "conjugate transpose" if properties["Conjugate"] else "transpose")


def _matrix_inverse(composition, properties):
    _matrix_function(composition, "pseudo inverse" if properties["PseudoInverse"] else "inverse")


def _reduce(composition, properties):
    matrix_type = composition.inputs[0].data_type
    function, dimension = properties["Function"], properties["Dimension"]
    if function in ("norm", "trace", "determinant"):
        dimension = "all"
    element_type = matrix_type[len("matrix<"):-1]
    _matrix_function(composition, function, dimension, element_type if dimension == "all" else matrix_type)


# ---------------------------------------------------------------------------------------------------------------------
# Nonlinear
# ---------------------------------------------------------------------------------------------------------------------

def _dead_zone(composition, properties):
    u = composition.inputs[0]
    inside = _saturation(composition, "saturation", u, properties["Start"], properties["End"])
    composition.set_output(0, _add(composition, "difference", [(1, u), (-1, inside)]))


def _quantizer(composition, properties):
    interval = properties["Interval"]
    if not interval > 0:
        raise ValueError("Interval must be greater than 0")
    steps = _function(composition, "round", [_gain(composition, "scale", composition.inputs[0], 1 / interval)], "round")
    composition.set_output(0, _gain(composition, "interval", steps, interval))


def _rate_limiter(composition, properties):
    u = composition.inputs[0]
    rising, falling, initial_value = (properties[name] for name in ("RisingLimit", "FallingLimit", "InitialValue"))
    if properties["TimeDomain"] == "discrete":
        # The output is the previous one plus a limited change
        period = _discrete_period(properties)
        previous = _delay(composition, "previous", "double", initial_value, period)
        change = _add(composition, "change", [(1, u), (-1, previous)])
        change = _saturation(composition, "limits", change, falling * period, rising * period)
        output = _add(composition, "output", [(1, previous), (1, change)])
        composition.connect(output, previous)
    else:
        # Follows the input with a time constant, and with a limited derivative
        time_constant = properties["TimeConstant"]
        if not time_constant > 0:
            raise ValueError("TimeConstant must be greater than 0")
        output = composition.add("output", "BasicBlocks/Integrator", ["double"], {
            "InitialValue": ("double", initial_value), "ZeroCrossingDetection": ("bool", False),
            "ContinuousSampleTimeGroup": ("int", properties["ContinuousSampleTimeGroup"]),
        })
        rate = _add(composition, "rate", [(1 / time_constant, u), (-1 / time_constant, output)])
        composition.connect(_saturation(composition, "limits", rate, falling, rising), output)
    composition.set_output(0, output)


# ---------------------------------------------------------------------------------------------------------------------
# Logic
# ---------------------------------------------------------------------------------------------------------------------

def _compare_to_constant(composition, properties):
    u = composition.inputs[0]
    constant = composition.add("constant", "BasicBlocks/Constant", [], {"Value": (u.data_type, properties["Constant"])}, u.data_type)
    composition.set_output(0, composition.add(
        "comparison", "BasicBlocks/RelationalOperator", [u, constant],
        {"Operator": ("string", properties["Operator"]), "ZeroCrossingDetection": ("bool", properties["ZeroCrossingDetection"])},
        "matrix<bool>" if u.data_type.startswith("matrix<") else "bool"))


def _edge_detector(composition, properties):
    def logic(name, operator, *inputs):
        return composition.add(name, "BasicBlocks/LogicalOperator", list(inputs), {"Operator": ("string", operator)})

    u = composition.inputs[0]
    previous = _delay(composition, "previous", u, properties["InitialValue"], properties["SampleTime"])
    if properties["Edge"] == "either":
        output = logic("edge", "XOR", u, previous)
    elif properties["Edge"] == "rising":
        output = logic("edge", "AND", u, logic("not", "NOT", previous))
    else:
        output = logic("edge", "AND", logic("not", "NOT", u), previous)
    composition.set_output(0, output)


# ---------------------------------------------------------------------------------------------------------------------
# Dynamic
# ---------------------------------------------------------------------------------------------------------------------

def _real_polynomial(roots, name):
    polynomial = np.atleast_1d(np.poly(roots))
    if np.iscomplexobj(polynomial):
        if np.abs(polynomial.imag).max() > 1e-9 * np.abs(polynomial).max():
            raise ValueError(f"The complex {name} must be in conjugate pairs")
        polynomial = polynomial.real
    return polynomial


def _transfer_function(composition, properties):
    if properties["Form"] == "coefficients":
        numerator = np.atleast_1d(np.asarray(properties["Numerator"], dtype=float))
        denominator = np.atleast_1d(np.asarray(properties["Denominator"], dtype=float))
    else:
        numerator = properties["Gain"] * _real_polynomial([complex(zero) for zero in properties["Zeros"]], "zeros")
        denominator = _real_polynomial([complex(pole) for pole in properties["Poles"]], "poles")
    numerator, denominator = np.trim_zeros(numerator, "f"), np.trim_zeros(denominator, "f")
    if len(denominator) == 0:
        raise ValueError("The denominator can not be zero")
    if len(numerator) > len(denominator):
        raise ValueError("The numerator can not have a higher order than the denominator")

    u = composition.inputs[0]
    order = len(denominator) - 1
    numerator = np.concatenate([np.zeros(order + 1 - len(numerator)), numerator]) / denominator[0]
    denominator = denominator / denominator[0]
    if order == 0:
        composition.set_output(0, _gain(composition, "gain", u, numerator[0]))
        return
    # Controllable canonical form
    A = np.vstack([-denominator[1:], np.eye(order - 1, order)])
    B = np.eye(order, 1)
    C = [numerator[1:] - numerator[0] * denominator[1:]]
    composition.set_output(0, _state_space(
        composition, "state_space", u, (A, B, C, numerator[0]), [], _sample_time(properties)))


def _derivative(composition, properties):
    # The state is the filtered input, or the previous one when it is discrete
    if properties["TimeDomain"] == "discrete":
        time, A, B = _discrete_period(properties), 0, 1
    else:
        time = properties["FilterTimeConstant"]
        if not time > 0:
            raise ValueError("FilterTimeConstant must be greater than 0")
        A, B = -1 / time, 1 / time
    composition.set_output(0, _state_space(
        composition, "state_space", composition.inputs[0], (A, B, -1 / time, 1 / time), [properties["InitialInput"]],
        _sample_time(properties)))


def _discrete_integrator(composition, properties):
    u = composition.inputs[0]
    period = _discrete_period(properties)
    initial_value = properties["InitialValue"]
    # Part of the current input that is already in the output
    feedthrough = {"forward Euler": 0, "backward Euler": period, "trapezoidal": period / 2}[properties["Method"]]

    if not properties["LimitOutput"]:
        composition.set_output(0, _state_space(
            composition, "state_space", u, (1, period, 1, feedthrough), [initial_value],
            {"TimeDomain": ("string", "discrete"), "SampleTime": ("double", period)}))
        return

    lower, upper = properties["LowerLimit"], properties["UpperLimit"]
    if feedthrough == 0:
        state = _delay(composition, "state", "double", min(max(initial_value, lower), upper), period)
        next_state = _add(composition, "sum", [(1, state), (period, u)])
        composition.connect(_saturation(composition, "limits", next_state, lower, upper), state)
        composition.set_output(0, state)
        return
    state = _delay(composition, "state", "double", initial_value, period)
    output = _saturation(composition, "limits", _add(composition, "sum", [(1, state), (feedthrough, u)]), lower, upper)
    if feedthrough == period:
        composition.connect(output, state)
    else:
        composition.connect(_add(composition, "next_state", [(1, output), (period - feedthrough, u)]), state)
    composition.set_output(0, output)


def _pid(composition, properties):
    """
    u = Kp (b r - y) + Ki integral(r - y) + Kd derivative(c r - y), with a filter in the derivative: N s / (s + N).
    When the input is the error, both weights are 1.
    """
    is_discrete = properties["TimeDomain"] == "discrete"
    period = _discrete_period(properties) if is_discrete else None
    Kp, Ki, Kd = (properties[name] for name in ("Kp", "Ki", "Kd"))
    limits = (properties["LowerLimit"], properties["UpperLimit"]) if properties["LimitOutput"] else None
    anti_windup = properties["AntiWindup"] if limits else "none"

    def error_terms(gain, setpoint_weight=1):
        if len(composition.inputs) == 1:
            return [(gain, composition.inputs[0])]
        setpoint, measurement = composition.inputs
        return [(gain * setpoint_weight, setpoint), (-gain, measurement)]

    terms = error_terms(Kp, properties["ProportionalSetpointWeight"])

    integral = None
    if Ki != 0 or properties["InitialIntegral"] != 0:
        integral, connect_integral = _pid_integral(composition, properties, period, limits if anti_windup == "limit integral" else None)
        terms.append((1, integral))

    if Kd != 0:
        N = properties["FilterCoefficient"]
        if not N > 0:
            raise ValueError("FilterCoefficient must be greater than 0")
        derivative_input = composition.inputs[0]
        if len(composition.inputs) > 1:
            derivative_input = _add(composition, "derivative_error", error_terms(1, properties["DerivativeSetpointWeight"]))
        if is_discrete:
            a = 1 / (1 + N * period)
            matrices = (a, 1, Kd * N * a * (a - 1), Kd * N * a)
        else:
            matrices = (-N, N, -Kd * N, Kd * N)
        terms.append((1, _state_space(composition, "derivative", derivative_input, matrices, [], _sample_time(properties))))

    output = _add(composition, "sum", terms)
    if limits:
        unlimited = output
        output = _saturation(composition, "limits", unlimited, *limits)
    if integral is not None:
        integral_terms = error_terms(Ki)
        if anti_windup == "back calculation":
            integral_terms += [(properties["BackCalculationGain"], output), (-properties["BackCalculationGain"], unlimited)]
        connect_integral(integral_terms)
    composition.set_output(0, output)


def _pid_integral(composition, properties, period, limits):
    """The integral, and a function to connect the terms to integrate. Its output does not depend on the current input."""
    initial_value = properties["InitialIntegral"]
    if period is None:
        integral = composition.add("integral", "BasicBlocks/Integrator", ["double"], {
            "InitialValue": ("double", initial_value),
            "ContinuousSampleTimeGroup": ("int", properties["ContinuousSampleTimeGroup"]),
            "ZeroCrossingDetection": ("bool", limits is not None),
            **({"LimitOutput": ("bool", True), "LowerLimit": ("double", limits[0]), "UpperLimit": ("double", limits[1])} if limits else {}),
        })

        def connect(terms):
            composition.connect(_add(composition, "integral_input", terms), integral)
    else:
        integral = _delay(composition, "integral", "double", initial_value, period)

        def connect(terms):
            next_integral = _add(composition, "next_integral", [(1, integral)] + [(period * gain, signal) for gain, signal in terms])
            if limits:
                next_integral = _saturation(composition, "integral_limits", next_integral, *limits)
            composition.connect(next_integral, integral)
    return integral, connect


_BLOCK_TYPES = {
    "Clock": _clock,
    "Step": _step,
    "Ramp": _ramp,
    "SignalGenerator": _signal_generator,
    "MathFunction": _element_function,
    "Trigonometry": _element_function,
    "Rounding": _element_function,
    "Transpose": _transpose,
    "MatrixInverse": _matrix_inverse,
    "Reduce": _reduce,
    "DeadZone": _dead_zone,
    "Quantizer": _quantizer,
    "RateLimiter": _rate_limiter,
    "CompareToConstant": _compare_to_constant,
    "EdgeDetector": _edge_detector,
    "TransferFunction": _transfer_function,
    "Derivative": _derivative,
    "DiscreteIntegrator": _discrete_integrator,
    "PID": _pid,
}


class ComposedBlocksPlugin(pysyslink_toolkit.BlockLibraryPlugin):
    def _compile_block(self, high_level_block: HighLevelBlock, pslk_path: str) -> LowLevelBlockStructure:
        composition = BlockComposition(high_level_block)
        properties = {name: entry["value"] for name, entry in high_level_block.properties.items()}
        try:
            if high_level_block.block_type == "FromFile":
                _from_file(composition, properties, pslk_path)
            else:
                _BLOCK_TYPES[high_level_block.block_type](composition, properties)
        except (ValueError, OSError) as error:
            raise ValueError(f"Block {high_level_block.label} ({high_level_block.block_type}): {error}") from error
        return composition.build()
