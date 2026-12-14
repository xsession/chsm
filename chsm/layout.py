"""Places states and routes transitions, for machines that come from text or are edited in the linear view.

What was drawn by hand stays where it is: a new state goes to a free place, its surroundings grow around it, and only
transitions that lose their connection or would cross a state anew are routed again.
"""
from __future__ import annotations

import heapq
import math
from typing import Iterable

ROW, GAP, EDGE = 2, 6, 3                                  # text line, space between states, space inside of a state
LABEL = [0.5, -0.4]                                       # of a label, from its line
CHARACTER = 0.72                                          # width of a character of a label


def below(model: dict, state: str) -> list[str]:
    """The substates of a state, at every depth."""
    out = []
    for child in model["states"][state]["children"]:
        out += [child, *below(model, child)]
    return out


def above(model: dict, state: str) -> list[str]:
    """The states around a state, the nearest first, without the top."""
    out, at = [], model["states"][state]["parent"]
    while at and at != "__top__":
        out.append(at)
        at = model["states"][at]["parent"]
    return out


def box(state: dict) -> tuple[int, int, int, int]:
    (x, y), (w, h) = state["pos"], state["size"]
    return (x - 1, y - 1, x + 1, y + 1) if state["type"] == "initial" else (x, y, x + w, y + h)


def smallest(state: dict) -> list[int]:
    """The size that shows all of the text."""
    widest = max([len(state["title"]) + 2, *(len(row) for row in state["text"])], default=8)
    return [max(10, math.ceil(widest * 0.95) + 2), ROW * (len(state["text"]) + 2)]


def ends(model: dict, transition: dict) -> tuple[str, str]:
    return model["connectors"][transition["start"]]["parent"], model["connectors"][transition["end"]]["parent"]


# transitions ------------------------------------------------------------------------------------------
def anchor(model: dict, connector: str) -> list[int]:
    """Where a connector is."""
    c = model["connectors"][connector]
    s = model["states"][c["parent"]]
    (x, y), (w, h) = s["pos"], s["size"]
    return {"left": [x, y + c["offset"]], "right": [x + w, y + c["offset"]], "top": [x + c["offset"], y],
            "bottom": [x + c["offset"], y + h]}.get(c["side"], [x, y])


def follow(model: dict, key: str) -> None:
    """Keeps a transition at its connectors, the way the editor does it when a state is dragged."""
    t = model["transitions"][key]
    v = t["vertices"]
    for at, beside, connector in ((0, 1, t["start"]), (-1, -2, t["end"])):
        point, side = anchor(model, connector), model["connectors"][connector]["side"]
        if point != v[at]:
            v[at] = point
            v[beside] = [v[beside][0], point[1]] if side in ("left", "right") else [point[0], v[beside][1]] if side != "all" else list(point)
    if any(a[0] != b[0] and a[1] != b[1] for a, b in zip(v, v[1:])):
        route(model, key)
    else:
        label(t)


def label(t: dict) -> None:
    """Puts the label on the longest horizontal piece."""
    best, length = 0, -1
    for i, (a, b) in enumerate(zip(t["vertices"], t["vertices"][1:])):
        if a[1] == b[1] and abs(a[0] - b[0]) > length:
            best, length = i, abs(a[0] - b[0])
    a, b = t["vertices"][best], t["vertices"][best + 1]
    x = min(a[0], b[0]) + LABEL[0]
    t["label_anchor"], t["label_offset"] = best, [x - a[0], LABEL[1]]
    t["label_pos"] = [x, a[1] + LABEL[1]]


def connect(model: dict, transition: str, end: str, state: str, side: str) -> None:
    """Puts a connector to a side of a state, where there is room."""
    t = model["transitions"][transition]
    key = t[end]
    c, s = model["connectors"][key], model["states"][state]
    old = model["states"].get(c.get("parent") or "")
    if old and key in old["connectors"]:
        old["connectors"].remove(key)
    if s["type"] == "initial":
        side = "all"
    length = s["size"][1] if side in ("left", "right") else s["size"][0]
    taken = [model["connectors"][k]["offset"] for k in s["connectors"] if model["connectors"][k]["side"] == side]
    free = [o for o in range(1, length) if o not in taken]
    middle = length / 2
    offset = min(free, key=lambda o: (-min([abs(o - u) for u in taken] + [2]), abs(o - middle))) if free else int(middle)
    c.update(parent=state, side=side, offset=0 if side == "all" else offset)
    s["connectors"].append(key)


def _sides(model: dict, a: str, b: str) -> tuple[str, str]:
    """The sides that look at each other."""
    states = model["states"]
    ax1, ay1, ax2, ay2 = box(states[a])
    bx1, by1, bx2, by2 = box(states[b])
    if a == b:
        return "right", "right"
    if b in above(model, a) or a in above(model, b):      # one around the other: along the nearer inner border
        inner, outer = (a, b) if b in above(model, a) else (b, a)
        ix1, iy1, ix2, iy2 = box(states[inner])
        ox1, oy1, ox2, oy2 = box(states[outer])
        side = min((("right", ox2 - ix2), ("left", ix1 - ox1), ("bottom", oy2 - iy2)), key=lambda s: (s[1] < 2, s[1]))[0]
        return side, side
    right, left, down, up = bx1 - ax2, ax1 - bx2, by1 - ay2, ay1 - by2
    best = max((right, ("right", "left")), (left, ("left", "right")), (down, ("bottom", "top")), (up, ("top", "bottom")), key=lambda s: s[0])
    return best[1]


_STEPS = {"right": (1, 0), "left": (-1, 0), "bottom": (0, 1), "top": (0, -1)}


def route(model: dict, key: str) -> None:
    """A path of horizontal and vertical pieces around the other states."""
    t = model["transitions"][key]
    states = model["states"]
    a, b = ends(model, t)
    start, end = anchor(model, t["start"]), anchor(model, t["end"])
    sides = [model["connectors"][t[e]]["side"] for e in ("start", "end")]
    around = {*above(model, a), *above(model, b)}
    blocked, lines = set(), {}
    everything = [box(s) for k, s in states.items() if s["type"] != "top"]
    low = [min(*(e[i] for e in everything), start[i], end[i]) - GAP for i in (0, 1)]
    high = [max(*(e[i + 2] for e in everything), start[i], end[i]) + GAP for i in (0, 1)]
    for k, s in states.items():
        if s["type"] == "top":
            continue
        x1, y1, x2, y2 = box(s)
        if k in around or (k in (a, b) and (b in below(model, a) or a in below(model, b))):
            if k in around:                               # the text of a state around it is not crossed, its borders are no way
                for x in range(int(x1) + 1, int(x2)):
                    for y in range(int(y1), int(y1) + ROW * (1 + len(s["text"])) + 1):
                        blocked.add((x, y))
            for x in range(int(x1), int(x2) + 1):
                lines[x, int(y1)] = lines[x, int(y2)] = "h"
            for y in range(int(y1), int(y2) + 1):
                lines[int(x1), y] = lines[int(x2), y] = "v"
        elif not (k not in (a, b) and (a in above(model, k) or b in above(model, k)) and s["type"] == "initial"):
            blocked.update((x, y) for x in range(int(x1), int(x2) + 1) for y in range(int(y1), int(y2) + 1))
    for other, o in model["transitions"].items():
        if other != key:
            for (x, y), (x2, y2) in zip(o["vertices"], o["vertices"][1:]):
                for i in range(int(abs(x2 - x) + abs(y2 - y)) + 1):
                    sx, sy = (x2 > x) - (x2 < x), (y2 > y) - (y2 < y)
                    lines[x + sx * i, y + sy * i] = "h" if sx else "v"
    inner = b in below(model, a), a in below(model, b)
    out = _STEPS.get(sides[0])
    into = _STEPS.get(sides[1])
    if out and inner[0]:                                  # from the border to the inside
        out = (-out[0], -out[1])
    if into and inner[1]:
        into = (-into[0], -into[1])
    goal = (end[0] + into[0], end[1] + into[1]) if into else tuple(end)
    first = (start[0] + out[0], start[1] + out[1]) if out else tuple(start)
    blocked -= {first, goal, tuple(start), tuple(end)}
    came: dict = {}
    begin = (first, out)
    cost = {begin: 0.0}
    ahead = [(0.0, 0, begin)]
    count, done = 0, None
    while ahead:
        _, _, node = heapq.heappop(ahead)
        (x, y), way = node
        if (x, y) == goal:
            done = node
            break
        for step in _STEPS.values():
            if way and step == (-way[0], -way[1]):
                continue
            to = (x + step[0], y + step[1])
            if to in blocked or not (low[0] <= to[0] <= high[0] and low[1] <= to[1] <= high[1]):
                continue
            line = lines.get(to)
            near = 0 if not step[0] else sum(lines.get((to[0], to[1] + d)) == "h" for d in (-1, 1))      # room for the labels
            price = cost[node] + 1 + 0.8 * near + (4 if way and step != way else 0) + (0 if not line else 12 if line == ("h" if step[0] else "v") else 1.5)
            if to == goal and into and step == into:      # it would come from behind
                continue
            if to == goal and into and step != (-into[0], -into[1]):
                price += 4
            if price < cost.get((to, step), math.inf):
                cost[to, step] = price
                came[to, step] = node
                count += 1
                heapq.heappush(ahead, (price + abs(goal[0] - to[0]) + abs(goal[1] - to[1]), count, (to, step)))
    if done is None:
        middle = [(start[0] + end[0]) // 2, (start[1] + end[1]) // 2]
        flat = [sides[0] in ("left", "right"), sides[1] in ("left", "right")]
        path = [start, [middle[0], start[1]], [middle[0], end[1]], end] if all(flat) else [start, [start[0], middle[1]], [end[0], middle[1]], end] \
            if not any(flat) else [start, [end[0], start[1]], [end[0], start[1]], end] if flat[0] else [start, [start[0], end[1]], [start[0], end[1]], end]
    else:
        points = [list(end), list(done[0])]
        while done in came:
            done = came[done]
            points.append(list(done[0]))
        points.append(list(start))
        points = [p for i, p in enumerate(points) if not i or p != points[i - 1]][::-1]
        path = [p for i, p in enumerate(points) if i in (0, len(points) - 1)
                or not (points[i - 1][0] == p[0] == points[i + 1][0] or points[i - 1][1] == p[1] == points[i + 1][1])]
    while len(path) < 4:                                  # the editor wants a piece at each end and one between
        i = len(path) // 2
        path.insert(i, list(path[i]) if len(path) == 3 else [(path[0][0] + path[1][0]) // 2, (path[0][1] + path[1][1]) // 2])
    t["vertices"] = [list(p) for p in path]
    label(t)


def join(model: dict, key: str, start: str, end: str) -> None:
    """Connects a transition to two states and routes it."""
    a, b = _sides(model, start, end)
    connect(model, key, "start", start, a)
    connect(model, key, "end", end, b)
    route(model, key)


# states -----------------------------------------------------------------------------------------------
def moved(model: dict, states: Iterable[str], dx: int, dy: int) -> None:
    """Moves states with the transitions between them; those that lead elsewhere follow."""
    states = set(states)
    for key in states:
        x, y = model["states"][key]["pos"]
        model["states"][key]["pos"] = [x + dx, y + dy]
    for key, t in model["transitions"].items():
        a, b = (e in states for e in ends(model, t))
        if a and b:
            t["vertices"] = [[x + dx, y + dy] for x, y in t["vertices"]]
            t["label_pos"] = [t["label_pos"][0] + dx, t["label_pos"][1] + dy]
        elif a or b:
            follow(model, key)


def _overlap(a, b) -> bool:
    return a[0] < b[2] and b[0] < a[2] and a[1] < b[3] and b[1] < a[3]


def grow(model: dict, key: str) -> None:
    """Makes a state as large as its text and substates need, moves its neighbours out of the way, then the states around it."""
    states = model["states"]
    while key and key != "__top__":
        state = states[key]
        x, y, old_x2, old_y2 = box(state)
        need = smallest(state)
        for child in state["children"]:
            _, _, cx2, cy2 = box(states[child])
            need = [max(need[0], cx2 - x + EDGE), max(need[1], cy2 - y + EDGE)]
        size = [max(a, b) for a, b in zip(state["size"], need)]
        if size != list(state["size"]):
            state["size"] = size
            for other in states[state["parent"]]["children"]:
                if other != key and _overlap(grown := (x - 1, y - 1, x + size[0] + GAP - 1, y + size[1] + GAP - 1), box(states[other])):
                    ox1, oy1, *_ = box(states[other])
                    if not _overlap((x, y, old_x2, old_y2), box(states[other])):
                        aside = ox1 >= old_x2
                        moved(model, [other, *below(model, other)], int(grown[2] - ox1) if aside else 0, 0 if aside else int(grown[3] - oy1))
            for connector in state["connectors"]:
                follow(model, model["connectors"][connector]["transition"])
        _apart(model, state["parent"])
        key = state["parent"]


def _apart(model: dict, parent: str) -> None:
    """Moves substates that came to lie on each other."""
    states = model["states"]
    children = [c for c in states[parent]["children"] if states[c]["type"] != "initial"]
    for _ in range(len(children)):
        again = False
        for i, a in enumerate(children):
            for b in children[i + 1:]:
                if _overlap(box(states[a]), box(states[b])):
                    first, second = sorted((a, b), key=lambda s: (box(states[s])[1], box(states[s])[0]))
                    moved(model, [second, *below(model, second)], 0, int(box(states[first])[3] - box(states[second])[1]) + GAP)
                    again = True
        if not again:
            break


def place(model: dict, key: str) -> None:
    """A free place for a state in its parent: beside or below the others."""
    states = model["states"]
    state = states[key]
    parent = states[state["parent"]]
    others = [box(states[c]) for c in parent["children"] if c != key]
    w, h = (2, 2) if state["type"] == "initial" else state["size"]
    if state["parent"] == "__top__":
        left = min((o[0] for o in others), default=4)
        top = min((o[1] for o in others), default=4)
        right, bottom = max((o[2] for o in others), default=left) + 40, max((o[3] for o in others), default=top)
    else:
        left, top = parent["pos"][0] + EDGE, parent["pos"][1] + ROW * (1 + len(parent["text"])) + EDGE
        right, bottom = parent["pos"][0] + parent["size"][0] - EDGE, parent["pos"][1] + parent["size"][1]
    spot = None
    for y in range(int(top), int(bottom) + 1, 2):
        for x in range(int(left), int(right - w) + 1, 2):
            if not any(_overlap((x - GAP, y - EDGE, x + w + GAP, y + h + EDGE), o) for o in others):
                spot = [x, y]
                break
        if spot:
            break
    spot = spot or [int(left), int(max((o[3] for o in others), default=top - GAP)) + GAP]
    dx, dy = spot[0] - state["pos"][0], spot[1] - state["pos"][1]
    moved(model, [key, *below(model, key)], dx, dy)
    grow(model, state["parent"])


def arrange(model: dict) -> None:
    """Draws the whole machine anew."""
    states = model["states"]
    for t in model["transitions"].values():
        t["vertices"] = [[0, 0]] * 4
    for c in model["connectors"].values():
        c.update(side="right", offset=1)

    def order(parent: str) -> list[str]:
        """The substates by their distance from the initial one."""
        children = [c for c in states[parent]["children"] if states[c]["type"] != "initial"]
        owner = {d: c for c in children for d in [c, *below(model, c)]}
        links: dict[str, list[str]] = {c: [] for c in children}
        first = []
        for t in model["transitions"].values():
            a, b = ends(model, t)
            if states[a]["type"] == "initial" and states[a]["parent"] == parent and b in owner:
                first.append(owner[b])
            elif a in owner and b in owner and owner[a] != owner[b]:
                links[owner[a]].append(owner[b])
        out: list[str] = []
        ahead = first + children
        while ahead:
            at = ahead.pop(0)
            if at not in out:
                out.append(at)
                ahead = links[at] + ahead if len(ahead) > len(children) else ahead[:len(first)] + links[at] + ahead[len(first):]
        return out

    links: dict[str, int] = {}
    for t in model["transitions"].values():
        for e in ends(model, t):
            links[e] = links.get(e, 0) + 1

    def spread(parent: str) -> None:
        children = order(parent)
        for child in children:
            width, height = smallest(states[child])
            states[child]["size"] = [width, max(height, min(60, 2 * links.get(child, 0) + 2))]
            spread(child)
        inside = {d: c for c in children for d in [c, *below(model, c)]}
        texts = [len(t["label"]) for t in model["transitions"].values() if (e := ends(model, t))[0] in inside and inside.get(e[0]) != inside.get(e[1])]
        wide = max(GAP, min(36, math.ceil(max(texts, default=0) * CHARACTER) + 4))
        start = [c for c in states[parent]["children"] if states[c]["type"] == "initial"]
        x0, y0 = states[parent]["pos"] if parent != "__top__" else (0, 0)
        x0, y0 = x0 + EDGE + (3 if parent == "__top__" else 1), y0 + (ROW * (1 + len(states[parent]["text"])) if parent != "__top__" else 0) + EDGE + (4 if start else 1)
        columns = max(1, math.ceil(math.sqrt(len(children)))) if len(children) != 2 else 2
        x, y, deep = x0, y0, 0
        for i, child in enumerate(children):
            if i and not i % columns:
                x, y, deep = x0, y + deep + GAP + min(8, len(texts)), 0
            moved(model, [child, *below(model, child)], x - states[child]["pos"][0], y - states[child]["pos"][1])
            x += states[child]["size"][0] + wide
            deep = max(deep, states[child]["size"][1])
        for mark in start:
            states[mark]["pos"] = [x0 + 2, y0 - 4]
        if parent != "__top__":
            need = list(states[parent]["size"])
            for child in children:
                _, _, x2, y2 = box(states[child])
                need = [max(need[0], x2 - states[parent]["pos"][0] + EDGE + min(8, len(texts))), max(need[1], y2 - states[parent]["pos"][1] + EDGE + 2)]
            states[parent]["size"] = need

    for state in states.values():
        if state["type"] != "top":
            state["pos"] = [0, 0]
            state["connectors"] = []
    spread("__top__")
    for t in model["transitions"].values():               # nothing drawn yet that a route would have to avoid
        t["vertices"] = [[-10 ** 6, -10 ** 6]] * 4
    wanted = {key: ends(model, t) for key, t in model["transitions"].items()}
    for key in sorted(wanted, key=lambda k: (states[wanted[k][0]]["type"] != "initial", abs(states[wanted[k][0]]["pos"][0] - states[wanted[k][1]]["pos"][0])
                                             + abs(states[wanted[k][0]]["pos"][1] - states[wanted[k][1]]["pos"][1]))):
        join(model, key, *wanted[key])
    model["view"] = {"translate": [20, 20], "scale": 9}
