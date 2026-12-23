"""Every language does what the simulation does: the generated source is built, gets the same events, and its calls,
guards and states are compared. Guards answer by a rule that is written into every program: (step * 7 + index * 3) % 5 < 2.
A language whose compiler is not here is skipped."""
import json
import os
import re
import shutil
import subprocess
from pathlib import Path

import pytest
from machines import anything, build

from chsm.languages import flat
from chsm.project import generate, machine
from chsm.simulate import Simulator

SEEDS = [int(s) for s in os.environ.get("CHSM_SEEDS", "1 2 3 4").split()]
MODELS = {f"m{s}": anything(s) for s in SEEDS}
# A guarded transition back into its own state is internal: when its guard holds, nothing after it runs (the DAC8565 module).
MODELS["again"] = build({"s1": ("", ["entry/ in_s1()"]), "s2": ("", ["entry/ in_s2()"]), "*": ("", [])},
                               [("*", "s1", ""), ("s1", "s2", "A [g0()]/ f0()"), ("s2", "s2", "B [g1()]/ f1()"),
                                ("s2", "s2", "B [g2(3)]/ f2(7)"), ("s2", "s1", "B/ f0()"), ("s2", "s1", "A")],
                               variables=anything(1)["variables"])
EVENTS = 60


def events(model, name):
    import random
    r = random.Random(name)
    return [r.choice(machine(model)["user_signals"]) for _ in range(EVENTS)]


def answers(model):
    return sorted({g["name"] for g in flat(machine(model), "cpp")["guards"]})


def simulated(model, name):
    """One line per event: the calls and guards in their order, and the state."""
    out, line, step = [], [], [0]
    guards = answers(model)

    def host(function, parameters):
        text = ",".join(str(getattr(p, "name", p)) for p in parameters)
        line.append(f"{function}({text})")
        return (step[0] * 7 + guards.index(function) * 3) % 5 < 2 if function in guards else None

    s = Simulator(model, constants={"LIMIT": 0}, host=host)
    s.start()
    out.append(" ".join(line + [s.view()["state"]]))
    for signal in events(model, name):
        line.clear()
        step[0] += 1
        s.send(signal)
        out.append(" ".join(line + [s.view()["state"]]))
    return out


def run(command, folder, **options):
    done = subprocess.run(command, cwd=folder, capture_output=True, text=True, timeout=300, **options)
    assert done.returncode == 0, f"{command}\n{done.stdout[-3000:]}\n{done.stderr[-3000:]}"
    return done.stdout


def save(files, folder, only=None):
    for file, text in files.items():
        if only is None or file in only:
            (folder / file).write_text(text)


# one program per language: overrides every function to write its name and parameters ---------------------------------
def c(model, name, folder):
    files, m, signals = generate(model, name, "c"), flat(machine(model), "cpp"), events(model, name)
    body = [f'#include <stdio.h>\n#include "{name}.h"\nstatic int step_;']
    declared = "\n".join(re.findall(r"^(?:void|bool) \w+\(.*\);", files[f"{name}.h"].split("Written by you")[1], re.M))
    for kind, function, rest in re.findall(r"^(void|bool) (\w+)\((.*)\);", declared, re.M):
        wanted = rest.split(", ")[1:]
        form = ",".join("%s" if "char" in a else "%d" for a in wanted)
        values = "".join(f", {re.split(r'[ *]', a)[-1]}" for a in wanted)
        answer = f"return (step_ * 7 + {answers(model).index(function)} * 3) % 5 < 2;" if kind == "bool" else ""
        body.append(f'{kind} {function}({rest}) {{ (void)self; printf("{function}({form}) "{values}); {answer} }}')
    body.append(f"int main(void) {{ static const int e[] = {{{', '.join(f'{name.upper()}_{s.upper()}' for s in signals)}}}; {name}_t m; {name}_init(&m);"
                f' puts({name}_state_name(m.state)); for (int i = 0; i < {EVENTS}; i++) {{ step_++; {name}_dispatch(&m, ({name}_signal_t)e[i]);'
                f' puts({name}_state_name(m.state)); }} return m.count != 3; }}')
    save(files, folder, [f"{name}.c", f"{name}.h", f"{name}_config.h"])
    (folder / "main.c").write_text("\n".join(body))
    run(["gcc", "-std=c99", "-Wall", "-Wextra", "-Werror", "-o", "run", "main.c", f"{name}.c"], folder)
    return run(["./run"], folder)


CRF = Path(__file__).resolve().parent.parent / "languages" / "c" / "c_rf"


def crf(model, name, folder):
    """The same machine on the CRF library, its events out of the queue. The states are static: main.c has them inside."""
    files, m, signals = generate(model, name, "crf"), flat(machine(model), "cpp"), events(model, name)
    body = [f'#include <stdio.h>\n#include "{name}.c"\ncrf_tst crf;\nstatic int step_;']
    declared = set(re.findall(r"^(void|bool) (\w+) ?\((chsm_tst \*self.*)\);", files[f"{name}.h"] + files[f"{name}_functions.h"], re.M))
    assert {f for _, f, _ in declared} == {f["name"] for f in [*m["functions"], *m["guards"]]}
    for kind, function, rest in sorted(declared):
        wanted = rest.split(", ")[2:]
        form = ",".join("%s" if "char" in a else "%d" for a in wanted)
        values = "".join(f", {re.split(r'[ *]', a)[-1]}" for a in wanted)
        answer = f"return (step_ * 7 + {answers(model).index(function)} * 3) % 5 < 2;" if kind == "bool" else ""
        body.append(f'{kind} {function}({rest}) {{ (void)self; (void)e_pst; printf("{function}({form}) "{values}); {answer} }}')
    names = "".join(f'if (chsm_get_state(&m.super) == {s["name"]}) puts("{s["name"]}");' for s in m["states"])
    ctor = files[f"{name}_functions.c"].split(f"void {name}_ctor")[1].split("\n}\n")[0]
    body.append(f"void {name}_ctor{ctor}\n}}\nstatic {name}_tst m; static chsm_tst *all[] = {{&m.super, NULL}}; static void say(void) {{ {names} }}"
                f" int main(void) {{ static const cevent_tst e[] = {{{', '.join('{.sig = ' + s + '}' for s in signals)}}}; {name}_ctor(&m); crf_init(&crf, all, NULL, 0); chsm_init(&m.super); say();"
                f" for (int i = 0; i < {EVENTS}; i++) {{ step_++; CRF_POST(&e[i], &m); while (CRF_STEP()) {{}} say(); }} return m.count != 3; }}")
    save(files, folder)
    (folder / "main.c").write_text("\n".join(body))
    strict = ["gcc", "-std=c11", "-Wall", "-Wextra", "-Werror", f"-I{CRF / 'inc'}"]
    run([*strict, "-c", f"{name}_functions.c"], folder)               # what the user begins with
    run([*strict, "-o", "run", "main.c", *(str(CRF / "src" / f"{f}.c") for f in ("chsm", "cpool", "cqueue", "crf"))], folder)
    return run(["./run"], folder)


def cpp(model, name, folder):
    m, signals = flat(machine(model), "cpp"), events(model, name)
    cls = name.capitalize()
    body = [f'#include <iostream>\n#include "{name}.hpp"\nstruct T : {cls} {{ int step = 0;']
    for kind in ("functions", "guards"):
        for i, f in enumerate(m[kind]):
            shown = ' << "," '.join(f"<< {a['name']}" for a in f["parameters"])
            body.append(f"{'bool' if kind == 'guards' else 'void'} {f['name']}({', '.join(a['type'] + ' ' + a['name'] for a in f['parameters'])}) override "
                        f'{{ std::cout << "{f["name"]}(" {shown} << ") "; ' + (f"return (step * 7 + {i} * 3) % 5 < 2;" if kind == "guards" else "") + "}")
    body.append(f"}}; int main() {{ T t; t.start(); std::cout << T::name(t.state()) << '\\n'; for (auto s : {{{', '.join('T::Signal::' + s for s in signals)}}})"
                " { t.step++; t.dispatch(s); std::cout << T::name(t.state()) << '\\n'; } return t.count != 3; }")
    save(generate(model, name, "cpp"), folder)
    (folder / "main.cpp").write_text("\n".join(body))
    run(["g++", "-std=c++17", "-Wall", "-Wextra", "-Werror", "-o", "run", "main.cpp", f"{name}.cpp"], folder)
    return run(["./run"], folder)


def python(model, name, folder):
    m, signals = flat(machine(model), "python"), events(model, name)
    save(generate(model, name, "python"), folder)
    body = [f"import {name} as g\nclass T(g.{name.capitalize()}):\n    step = 0; line = ''"]
    for kind in ("functions", "guards"):
        for i, f in enumerate(m[kind]):
            body.append(f"    def {f['name']}(self, *a):\n        self.line += '{f['name']}(' + ','.join(map(str, a)) + ') '"
                        + (f"\n        return (self.step * 7 + {i} * 3) % 5 < 2" if kind == "guards" else ""))
    body.append(f"t = T(); t.start(); print(t.line + t.state.value)\nfor s in {signals}:\n    t.line = ''; t.step += 1; t.dispatch(g.Signal(s)); print(t.line + t.state.value)\nassert t.count == 3")
    (folder / "main.py").write_text("\n".join(body))
    return run(["python3", "main.py"], folder)


def javascript(model, name, folder, language="javascript", suffix="mjs"):
    m, signals = flat(machine(model), language), events(model, name)
    save(generate(model, name, language), folder)
    body = [f"import {{ {name.capitalize()}, Signal }} from './{name}.{suffix}';\nclass T extends {name.capitalize()} {{ step = 0; line = '';"]
    for kind in ("functions", "guards"):
        for i, f in enumerate(m[kind]):
            body.append(f"{f['name']}(...a) {{ this.line += '{f['name']}(' + a.join(',') + ') ';" + (f" return (this.step * 7 + {i} * 3) % 5 < 2;" if kind == "guards" else "") + " }")
    body.append("} const t = new T(); t.start(); console.log(t.line + t.state); for (const s of " + json.dumps(signals)
                + ") { t.line = ''; t.step++; t.dispatch(Signal[s]); console.log(t.line + t.state); } if (t.count !== 3) process.exit(1);")
    (folder / "main.mjs").write_text("\n".join(body))
    return run(["node", "--no-warnings", "main.mjs"], folder)


def typescript(model, name, folder):
    tsc = os.environ.get("TSC")
    if tsc:                                               # the types too; node only leaves them out
        save(generate(model, name, "typescript"), folder)
        run(["node", tsc, "--noEmit", "--strict", "--target", "es2022", "--noUnusedLocals", f"{name}.ts"], folder)
    return javascript(model, name, folder, "typescript", "ts")


def classes(m, language, override, text):
    """The overriding functions for Java and C#."""
    for kind in ("functions", "guards"):
        for i, f in enumerate(m[kind]):
            shown = ' + "," '.join(f"+ {a['name']}" for a in f["parameters"])
            yield (f"{override} {({'java': 'boolean', 'csharp': 'bool'}[language]) if kind == 'guards' else 'void'} {f['name']}"
                   f"({', '.join(a['type'] + ' ' + a['name'] for a in f['parameters'])}) {{ {text}(\"{f['name']}(\" {shown} + \") \"); "
                   + (f"return (step * 7 + {i} * 3) % 5 < 2;" if kind == "guards" else "") + " }")


def java(model, name, folder):
    m, cls = flat(machine(model), "java"), name.capitalize()
    save(generate(model, name, "java"), folder)
    (folder / "Main.java").write_text("\n".join([f"public class Main extends {cls} {{ int step = 0;", *classes(m, "java", "@Override protected", "System.out.print"),
        f"public static void main(String[] a) {{ Main t = new Main(); t.start(); System.out.println(t.getState()); for (String s : \"{' '.join(events(model, name))}\".split(\" \"))"
        " { t.step++; t.dispatch(Signal.valueOf(s)); System.out.println(t.getState()); } if (t.count != 3) System.exit(1); } }"]))
    run(["javac", "-Xlint:all", "-Werror", "Main.java", f"{cls}.java"], folder)
    return run(["java", "Main"], folder)


def csharp(model, name, folder):
    m, cls = flat(machine(model), "csharp"), name.capitalize()
    save(generate(model, name, "csharp"), folder)
    (folder / "Main.cs").write_text("\n".join(["using System;", f"class T : {cls} {{ int step = 0;", *classes(m, "csharp", "protected override", "Console.Write"),
        f"static int Main() {{ var t = new T(); t.Start(); Console.WriteLine(t.CurrentState); foreach (var s in \"{' '.join(events(model, name))}\".Split(' '))"
        " { t.step++; t.Dispatch(Enum.Parse<Signal>(s)); Console.WriteLine(t.CurrentState); } return t.count == 3 ? 0 : 1; } }"]))
    (folder / "run.csproj").write_text('<Project Sdk="Microsoft.NET.Sdk"><PropertyGroup><OutputType>Exe</OutputType><TargetFramework>'
        f'{os.environ.get("CHSM_DOTNET", "net8.0")}</TargetFramework><Nullable>enable</Nullable><TreatWarningsAsErrors>true</TreatWarningsAsErrors></PropertyGroup></Project>')
    run(["dotnet", "build", "-v", "q", "-o", "out", "run.csproj"], folder)
    return run(["dotnet", "out/run.dll"], folder)


def rust(model, name, folder):
    m, cls = flat(machine(model), "rust"), name.capitalize()
    save(generate(model, name, "rust"), folder)
    body = [f"mod {name}; use {name}::*; struct T {{ step: i32 }} impl Actions for T {{"]
    for kind in ("functions", "guards"):
        for i, f in enumerate(m[kind]):
            body.append(f"fn {f['name']}(&mut self, _v: &mut Variables{''.join(', ' + a['name'] + ': ' + a['type'] for a in f['parameters'])}){' -> bool' if kind == 'guards' else ''} "
                        f"{{ print!(\"{f['name']}({','.join(['{}'] * len(f['parameters']))}) \"{''.join(', ' + a['name'] for a in f['parameters'])}); "
                        + (f"(self.step * 7 + {i} * 3) % 5 < 2" if kind == "guards" else "") + " }")
    body.append(f"}} fn main() {{ let mut t = {cls}::new(T {{ step: 0 }}); t.start(); println!(\"{{:?}}\", t.state); for s in [{', '.join('Signal::' + s for s in events(model, name))}]"
                " { t.actions.step += 1; t.dispatch(s); println!(\"{:?}\", t.state); } assert!(t.variables.count == 3); }")
    (folder / "main.rs").write_text("\n".join(body))
    run(["rustc", "--edition", "2021", "-D", "warnings", "-o", "run", "main.rs"], folder)
    return run(["./run"], folder)


# hardware: no order among the calls of one event, and all guards are read at once -----------------------------------
def pulses(lines):
    return [(sorted({w for w in re.findall(r'\w+\((?:"[^"]*"|[^)]*)\)', line) if not re.match(r"g\d", w)}), line.split()[-1]) for line in lines]


def verilog(model, name, folder):
    m, signals = flat(machine(model), "verilog"), events(model, name)
    save(generate(model, name, "verilog"), folder)
    guards, ports = answers(model), m["ports"]
    numbers = [s["name"] for s in m["signals"]]
    wires = "".join(f"wire {p['name']} = (step * 7 + {guards.index(p['text'].split('(')[0])} * 3) % 5 < 2;\n" for p in ports["guards"]) + \
        "".join(f"wire {p['name']};\n" for p in ports["calls"])
    show = "".join(f'if ({p["name"]}) $write("{_shown(p)} "); ' for p in ports["calls"])
    states = " ".join(f'{i}: $display("{s["name"]}");' for i, s in enumerate(m["states"]))
    (folder / "tb.v").write_text(f"""module tb; reg clk = 0, rst = 1, valid = 0; integer step = 0; reg [7:0] event_; wire ready; wire [7:0] state;
{wires}
wire [{max(1, (len(m['states']) - 1).bit_length()) - 1}:0] st; assign state = st;
{name} dut(.clk(clk), .rst(rst), .valid(valid), .signal(event_[{max(1, (len(numbers) - 1).bit_length()) - 1}:0]), .ready(ready), .state(st){''.join(f", .{p['name']}({p['name']})" for k in ('guards', 'calls') for p in ports[k])});
always #5 clk = ~clk;
task show; begin {show} case (state) {states} endcase end endtask
task send(input [7:0] e); begin valid = 1; event_ = e; step = step + 1; @(posedge clk); #1 valid = 0; show; @(posedge clk); #1; end endtask
initial begin event_ = 0; @(posedge clk); #1 rst = 0; @(posedge clk); #1 show; {' '.join(f'send({numbers.index(s)});' for s in signals)} $finish(0); end endmodule
""")
    run(["iverilog", "-g2005", "-Wall", "-Wno-timescale", "-o", "run", f"{name}.v", "tb.v"], folder)
    return run(["vvp", "-n", "run"], folder)


def _shown(port):
    return port["text"].replace('"', "").replace("(LIMIT)", "(0)")


def vhdl(model, name, folder):
    m, signals = flat(machine(model), "vhdl"), events(model, name)
    save(generate(model, name, "vhdl"), folder)
    guards, ports = answers(model), m["ports"]
    numbers = [s["name"] for s in m["signals"]]
    ew, sw = max(1, (len(numbers) - 1).bit_length()), max(1, (len(m["states"]) - 1).bit_length())
    every = [p for k in ("guards", "calls") for p in ports[k]]
    show = "".join(f"if {p['name']} = '1' then write(l, string'(\"{_shown(p)} \")); end if;\n" for p in ports["calls"])
    states = "".join(f"when {i} => write(l, string'(\"{s['name']}\"));\n" for i, s in enumerate(m["states"]))
    (folder / "tb.vhd").write_text(f"""library ieee; use ieee.std_logic_1164.all; use ieee.numeric_std.all; use std.textio.all;
entity tb is end entity; architecture t of tb is
signal clk, valid, ready : std_logic := '0'; signal rst : std_logic := '1'; signal step : integer := 0;
signal event : std_logic_vector({ew - 1} downto 0) := (others => '0'); signal state : std_logic_vector({sw - 1} downto 0);
{''.join(f"signal {p['name']} : std_logic;" for p in every)}
type list is array (natural range <>) of integer; constant events : list := ({', '.join(str(numbers.index(s)) for s in signals)});
begin
{''.join(f"{p['name']} <= '1' when (step * 7 + {guards.index(p['text'].split('(')[0])} * 3) mod 5 < 2 else '0';" for p in ports['guards'])}
dut : entity work.{name} port map (clk => clk, rst => rst, valid => valid, event => event, ready => ready, state => state{''.join(f", {p['name']} => {p['name']}" for p in every)});
process
  procedure tick is begin clk <= '1'; wait for 5 ns; clk <= '0'; wait for 5 ns; end procedure;
  procedure show is variable l : line; begin
{show} case to_integer(unsigned(state)) is
{states} when others => null; end case; writeline(output, l); end procedure;
begin tick; rst <= '0'; wait for 1 ns; tick; show;
for i in events'range loop valid <= '1'; event <= std_logic_vector(to_unsigned(events(i), {ew})); step <= step + 1; wait for 1 ns; tick; valid <= '0'; show; wait for 1 ns; tick; end loop; wait; end process;
end architecture;
""")
    for step in (["-a", "--std=08", f"{name}.vhd", "tb.vhd"], ["-e", "--std=08", "tb"]):
        run(["ghdl", *step], folder)
    return run(["ghdl", "-r", "--std=08", "tb"], folder)


TOOLS = {c: "gcc", crf: "gcc", cpp: "g++", python: "python3", javascript: "node", typescript: "node", java: "javac", csharp: "dotnet", rust: "rustc", verilog: "iverilog", vhdl: "ghdl"}


@pytest.mark.parametrize("name", MODELS)
@pytest.mark.parametrize("language", TOOLS, ids=lambda f: f.__name__)
def test_same_as_the_simulation(language, name, tmp_path):
    if not shutil.which(TOOLS[language]):
        pytest.skip(f"{TOOLS[language]} is not installed")
    model = MODELS[name]
    want, got = simulated(model, name), language(model, name, tmp_path).splitlines()
    if language in (verilog, vhdl):
        want, got = pulses(want), pulses(got)
    assert got == want


def test_names_that_a_language_forbids():
    model = build({"final": ("", []), "match": ("", ["GO/ yield(self->def)"]), "*": ("", [])}, [("*", "final", ""), ("final", "match", "GO")], variables="int def = 0x10U;")
    assert "State.match" in generate(model, "x", "python")["x.py"] and "self.yield_(self.def_)" in generate(model, "x", "python")["x.py"]
    assert "State::match_" in generate(model, "x", "rust")["x.rs"] and "State.final_" in generate(model, "x", "java")["X.java"]


def test_a_function_that_chooses_the_state():
    model = build({"a": ("", []), "b": ("", []), "back()": ("", []), "*": ("", [])}, [("*", "a", ""), ("a", "b", "GO"), ("b", "back()", "GO")])
    for language, wanted in {"python": "self.state = self.back()", "rust": "self.state = self.actions.back(&mut self.variables)", "csharp": "this.CurrentState = this.back();",
                             "cpp": "state_ = back();", "verilog": "following = back;", "vhdl": "following <= back;"}.items():
        assert wanted in "".join(generate(model, "x", language).values()), language


@pytest.mark.skipif(not shutil.which("gcc"), reason="gcc is not installed")
def test_c_reports_where_it_is(tmp_path):
    """Traced C, an action with the name of a generated function, and what the editor reads out of it."""
    from chsm.live import Memory, moves, parse

    model = build({"off": ("", []), "on": ("", ["entry/ lamp_init()", "TICK/ count()"]), "*": ("", [])}, [("*", "off", ""), ("off", "on", "SWITCH"), ("on", "off", "SWITCH")])
    save(generate(model, "lamp", "c"), tmp_path)
    (tmp_path / "main.c").write_text("""#include "lamp.h"
lamp_t lamp;
int main(void) { lamp_machine_init(&lamp); lamp_machine_dispatch(&lamp, LAMP_SWITCH); lamp_machine_dispatch(&lamp, LAMP_TICK); lamp_machine_dispatch(&lamp, LAMP_SWITCH);
  return lamp_machine_command(&lamp, "@lamp SWITCH\\r") && !lamp_machine_command(&lamp, "@lamp SWITCHES") && !lamp_machine_command(&lamp, "@lam") ? 0 : 1; }
""")
    text = run(["gcc", "-std=c99", "-Wall", "-Wextra", "-Werror", "-DLAMP_TRACE", "-o", "lamp", "main.c", "lamp.c", "lamp_functions.c"], tmp_path) or run(["./lamp"], tmp_path)
    assert text.splitlines() == ["@lamp - - off", "@lamp off SWITCH on", "@lamp on TICK on", "@lamp on SWITCH off", "@lamp off SWITCH on"]
    known = moves(machine(model))
    assert known["numbers"] == ["off", "on"]
    assert [f"{m['from']} {m['signal']} {m['to']}" in known["moves"] for m in map(parse, text.splitlines())] == [False, True, False, True, True]
    place = Memory(str(tmp_path / "lamp"), "lamp")
    assert place.address and place.seen(1) == {"type": "value", "machine": "lamp", "value": 1} and place.seen(1) is None
    place.size = 4                                        # CRF: the value is the address of a function
    address = next(a for a, n in place.names.items() if n == "lamp_machine_dispatch")
    assert place.seen(address | 1)["name"] == "lamp_machine_dispatch"
    run(["gcc", "-std=c99", "-Wall", "-Wextra", "-Werror", "-c", "lamp.c"], tmp_path)      # and without tracing
