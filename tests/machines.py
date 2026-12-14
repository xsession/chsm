"""Random drawings, and one that uses everything."""
import random

from chsm import drawing


def build(states, transitions, code=None, variables=""):
    """states: {name: (parent or "", [text])}, "*parent" keys are initial states; transitions: [(from, to, label)]."""
    model = drawing.empty()
    ids = {"": "__top__"}
    for i, (name, (parent, text)) in enumerate(states.items()):
        key = ids[name] = f"state_{i}"
        model["states"][key] = {"pos": [i * 20, 0], "size": [12, 8], "title": "" if name.startswith("*") else name, "text": list(text), "connectors": [],
                                "parent": ids[parent], "children": [], "type": "initial" if name.startswith("*") else "normal"}
        model["states"][ids[parent]]["children"].append(key)
    for i, (start, end, label) in enumerate(transitions):
        for side, name, way in (("a", start, "out"), ("b", end, "in")):
            model["connectors"][f"conn_{i}{side}"] = {"parent": ids[name], "offset": 1, "side": "left", "dir": way, "transition": f"trans_{i}"}
            model["states"][ids[name]]["connectors"].append(f"conn_{i}{side}")
        model["transitions"][f"trans_{i}"] = {"start": f"conn_{i}a", "end": f"conn_{i}b", "vertices": [[0, 0]] * 4, "label": label,
                                              "label_offset": [0, 0], "label_anchor": 0, "label_pos": [0, 0]}
    model["code"], model["variables"] = code or {}, variables
    return model


def anything(seed):
    """A random machine: states three deep, entry, exit, init, guards, internal and completion transitions, parameters."""
    r = random.Random(seed)
    names = ["s1", "s2", "s3", "s11", "s12", "s21", "s111", "s112"][:r.randint(3, 8)]
    parent = {n: (n[:-1] if len(n) > 2 else "") for n in names}
    composite = {p for p in parent.values() if p}
    signals = ["A", "B", "C_SIG", "dtick"]
    guards = ["[g0()]", "[g1()]", "[g2(3)]", "[g2(4)]", ""]
    calls = ["f0()", "f1()", "f2(7)", "{f0(); f2(8)}", '{f3("x, y"); f1()}', "f2(LIMIT)"]
    states, transitions = {}, []
    for n in names:
        text = [f"entry/ in_{n}()", f"exit/ out_{n}()"]
        if n in composite and r.random() < .5:
            text.append(f"init/ init_{n}()")
        for signal in r.sample(signals, r.randint(0, 2)):
            text.append(f"{signal} {r.choice(guards)}/ {r.choice(calls)}")
        if r.random() < .25:
            text.append(f"[{r.choice(['g0()', 'g2(5)'])}]/ {r.choice(calls)}")
        states[n] = (parent[n], text)
    for p in ["", *sorted(composite)]:
        states[f"*{p}"] = (p, [])
        transitions.append((f"*{p}", r.choice([n for n in names if parent[n] == p]), r.choice(["", "/ f1()"])))
    used = set()
    for _ in range(len(names) * 2):
        start, signal, guard = r.choice(names), r.choice([*signals, *signals, ""]), r.choice(guards)
        if (signal or guard) and (start, signal, guard) not in used:
            used.add((start, signal, guard))
            transitions.append((start, r.choice(names), f"{signal} {guard}" + r.choice(["", f"/ {r.choice(calls)}"])))
    order = [n for p in ("", *names) for n in states if states[n][0] == p]
    return build({n: states[n] for n in order}, transitions, variables="uint16_t count = 3;  // how many\nbool on;\nfloat level = 1.5F;")
