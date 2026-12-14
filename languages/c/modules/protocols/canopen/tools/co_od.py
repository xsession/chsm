#!/usr/bin/env python3
"""Makes the object dictionary of a CHSM CANopen node from an EDS file (CiA 306).

    python tools/co_od.py device.eds --name pump --out src

writes pump_od.c and pump_od.h with

* pump_od_st, a structure with a variable for every object of the application,
* the services the EDS speaks of (PDOs, SYNC, EMCY, heartbeat consumers, SDO servers, TIME, LSS) with their defaults,
* pump_node_setup(node, node id), which adds them to a node.

Besides the standard keys, comments in the EDS are understood, which other tools ignore:

    ;Hook=function      called on every access (od_hook_tpft)
    ;Store=1            kept by "store parameters" (0x1010); communication parameters are, when they can be written
    ;Persistent=1       kept, and not reset by "restore parameters" (0x1011)
    ;Size=32            room for a string, when it is more than the default needs

Only Python's standard library is needed.
"""
from __future__ import annotations

import argparse
import re
import sys
from dataclasses import dataclass, field
from pathlib import Path

VAR, DOMAIN, ARRAY, RECORD = 7, 2, 8, 9
#       code: (C type, suffix, bytes)
TYPES = {0x01: ("uint8_t", "u8", 1), 0x02: ("int8_t", "s8", 1), 0x03: ("int16_t", "s16", 2), 0x04: ("int32_t", "s32", 4),
         0x05: ("uint8_t", "u8", 1), 0x06: ("uint16_t", "u16", 2), 0x07: ("uint32_t", "u32", 4), 0x08: ("float", "f32", 4),
         0x11: ("double", "f64", 8), 0x15: ("int64_t", "s64", 8), 0x1B: ("uint64_t", "u64", 8)}
TEXT = {0x09: "ac", 0x0A: "au8"}
SIGNED = {0x02, 0x03, 0x04}


class EdsError(ValueError):
    pass


@dataclass
class Entry:
    index: int
    sub: int
    name: str
    type: int
    access: str
    default: str
    mappable: bool
    low: str = ""
    high: str = ""
    extra: dict[str, str] = field(default_factory=dict)
    kind: int = VAR


@dataclass
class Obj:
    index: int
    name: str
    kind: int
    subs: dict[int, Entry]


def read(path: Path) -> tuple[dict[str, dict[str, str]], dict[int, Obj]]:
    sections: dict[str, dict[str, str]] = {}
    current: dict[str, str] = {}
    for line in path.read_text(encoding="utf-8-sig", errors="replace").splitlines():
        line = line.strip()
        if match := re.fullmatch(r"\[(.+)\]", line):
            current = sections.setdefault(match[1].lower(), {})
        elif match := re.fullmatch(r";?\s*(\w+)\s*=\s*(.*)", line):
            if not line.startswith(";") or match[1].lower() in ("hook", "store", "persistent", "size"):
                current[match[1].lower()] = match[2].strip()
    objects = {}
    for name, keys in sections.items():
        if not re.fullmatch(r"[0-9a-f]{4}", name):
            continue
        index, kind = int(name, 16), number(keys.get("objecttype", "7"))
        title = keys.get("parametername", f"object {name}")
        subs = {}
        if kind in (VAR, DOMAIN):
            subs[0] = entry(index, 0, title, keys, kind)
        elif count := number(keys.get("compactsubobj", "0")):
            subs[0] = Entry(index, 0, "count", 5, "ro", str(count), False)
            for sub in range(1, count + 1):
                subs[sub] = entry(index, sub, f"{title} {sub}", keys)
        else:
            for other, sub_keys in sections.items():
                if match := re.fullmatch(rf"{name}sub([0-9a-f]+)", other):
                    sub = int(match[1], 16)
                    subs[sub] = entry(index, sub, sub_keys.get("parametername", f"sub {sub}"), sub_keys)
            if not subs:
                raise EdsError(f"object {name} has no sub-indices")
        objects[index] = Obj(index, title, kind, dict(sorted(subs.items())))
    if not objects:
        raise EdsError(f"{path}: no objects")
    return sections, dict(sorted(objects.items()))


def entry(index: int, sub: int, title: str, keys: dict[str, str], kind: int = VAR) -> Entry:
    return Entry(index, sub, title, 0x0F if kind == DOMAIN else number(keys.get("datatype", "0x7")), keys.get("accesstype", "rw").lower(),
                 keys.get("defaultvalue", keys.get("parametervalue", "")), number(keys.get("pdomapping", "0")) == 1,
                 keys.get("lowlimit", ""), keys.get("highlimit", ""), {k: keys[k] for k in ("hook", "store", "persistent", "size") if k in keys}, kind)


def number(text: str) -> int:
    text = text.strip()
    try:
        return int(text, 8) if re.fullmatch(r"0[0-7]+", text) else int(text, 0)
    except ValueError as error:
        raise EdsError(f"{text!r} is not a number") from error


def cob(text: str) -> str:
    """A COB-ID, with $NODEID as the mark that the node adds its id."""
    match = re.fullmatch(r"(?i)\s*(?:\$NODEID\s*\+\s*([0-9a-fx]+)|([0-9a-fx]+)\s*\+\s*\$NODEID|([0-9a-fx]+))\s*", text or "0x80000000")
    if not match:
        raise EdsError(f"COB-ID {text!r}")
    value = number(match[1] or match[2] or match[3])
    return f"CO_COB(0x{value:X})" if not match[3] else f"0x{value:X}u"


def words(title: str) -> str:
    name = re.sub(r"\W+", "_", title).strip("_").lower() or "object"
    return f"n{name}" if name[0].isdigit() else name


def literal(e: Entry) -> str:
    text = e.default
    if e.type in (0x08, 0x11):
        if re.fullmatch(r"0x[0-9a-fA-F]+", text):
            import struct
            raw = int(text, 16)
            text = repr(struct.unpack(">f", raw.to_bytes(4, "big"))[0] if e.type == 8 else struct.unpack(">d", raw.to_bytes(8, "big"))[0])
        return f"{float(text or 0)!r}" + ("f" if e.type == 8 else "")
    if "$nodeid" in text.lower():
        raise EdsError(f"{e.index:04X}sub{e.sub}: $NODEID only works for communication objects")
    value = number(text or "0")
    bits = 8 * TYPES[e.type][2]
    if e.type in SIGNED | {0x15} and value >= 1 << (bits - 1):
        value -= 1 << bits
    if not -(1 << (bits - 1)) <= value < 1 << bits:
        raise EdsError(f"{e.index:04X}sub{e.sub}: {text} does not fit {TYPES[e.type][0]}")
    return f"{value}" + ("" if e.type in SIGNED else "u" if bits <= 32 else "ull" if e.type == 0x1B else "ll")


def octets(e: Entry) -> bytes:
    if e.type == 0x09:
        return e.default.encode("utf-8")
    return bytes(int(x, 16) for x in re.findall(r"[0-9A-Fa-f]{2}", e.default.replace("0x", "")))


class Writer:
    def __init__(self, sections: dict, objects: dict[int, Obj], name: str):
        self.sections, self.objects, self.name = sections, objects, name
        self.members: list[str] = []
        self.values: list[str] = []
        self.entries: list[str] = []
        self.statics: list[str] = []
        self.setup: list[str] = []
        self.public: list[str] = []
        self.externs: list[str] = []
        self.used: set[str] = set()

    # ---- small things
    def value(self, index: int, sub: int = 0, default: str = "0") -> str:
        o = self.objects.get(index)
        return o.subs[sub].default or default if o and sub in o.subs else default

    def num(self, index: int, sub: int = 0) -> int:
        return number(self.value(index, sub))

    def flags(self, e: Entry, store: bool = False) -> str:
        found = []
        if e.access != "wo":
            found.append("OD_ATTR_READ")
        if e.access not in ("ro", "const"):
            found.append("OD_ATTR_WRITE")
            if store or number(e.extra.get("store", "0")):
                found.append("OD_ATTR_STORE")
            if number(e.extra.get("persistent", "0")):
                found.append("OD_ATTR_PERSISTENT")
        if e.mappable:
            found.append("OD_ATTR_MAPPABLE")
        return " | ".join(found).replace("OD_ATTR_READ | OD_ATTR_WRITE", "OD_ATTR_RW") or "0"

    def add(self, e: Entry, place: str, hook: str = "", context: str = "NULL", store: bool = False) -> None:
        mlx = f"OD_MLX(0x{e.index:04X}, {e.sub})"
        if hook:
            self.entries.append(f"OD_NUMBER_HOOK({mlx}, {place}, {self.flags(e, store)}, {hook}, {context}),")
        else:
            self.entries.append(f"OD_NUMBER({mlx}, {place}, {self.flags(e, store)}),")

    def constant(self, e: Entry) -> None:
        """Something the node never changes and that is not a variable of it, like the number of sub-indices."""
        name = f"count{number(e.default or '0')}_cu8"
        line = f"static const uint8_t {name} = {number(e.default or '0')};"
        if line not in self.statics:
            self.statics.append(line)
        self.entries.append(f"OD_NUMBER(OD_MLX(0x{e.index:04X}, {e.sub}), {name}, OD_ATTR_READ),")

    # ---- objects of the services
    def service_objects(self) -> None:
        n, has, node = self.name, self.objects, "(*node_pst)"
        self.node = f"{n}_node_st"
        comm = f"{self.node}.comm_st"
        self.statics.append(f"static const co_comm_tst comm_cst = {{\n    .device_type_u32 = {self.value(0x1000)}, .guard_time_ms_u16 = {self.num(0x100C)}, "
                            f".life_time_factor_u8 = {self.num(0x100D)}, .heartbeat_ms_u16 = {self.num(0x1017)},\n    .identity_au32 = {{"
                            + ", ".join(f"0x{self.num(0x1018, s):X}u" for s in range(1, 5)) + f"}}, .error_behaviour_u8 = {self.num(0x1029, 1)},\n}};")
        self.setup += [f"{self.node}.config_st.defaults_pst = &comm_cst;", f"{self.node}.config_st.od_pst = &{n}_dictionary_st;"]
        self.part = {}

        if 0x1005 in has:
            producer = f"{cob(self.value(0x1005, default='0x80'))}, {self.num(0x1006)}u, {self.num(0x1007)}u, {self.num(0x1019)}"
            self.own("co_sync_tst", "sync_st", f"static const co_sync_par_tst sync_cst = {{{producer}}};", "co_sync_add({node}, &{it}, &sync_cst);")
        if 0x1014 in has or 0x1001 in has:
            consumers = [s for s in has[0x1028].subs if s] if 0x1028 in has else []
            if consumers:
                self.statics.append("static uint32_t emcy_consumers_au32[] = {" + ", ".join(cob(self.value(0x1028, s)) for s in consumers) + "};")
            self.own("co_emcy_tst", "emcy_st",
                     f"static const co_emcy_par_tst emcy_cst = {{{cob(self.value(0x1014, default='$NODEID+0x80'))}, {self.num(0x1015)}, "
                     + (f"emcy_consumers_au32, {len(consumers)}" if consumers else "NULL, 0") + ", false};", "co_emcy_add({node}, &{it}, &emcy_cst);")
        if 0x1012 in has:
            self.own("co_time_tst", "time_st", "", f"co_time_add({{node}}, &{{it}}, {cob(self.value(0x1012, default='0x100'))}, 0);")
        if 0x1016 in has:
            count = max(has[0x1016].subs)
            self.public.append(f"extern co_heartbeat_tst {n}_heartbeat_ast[{count}];")
            self.statics.append(f"co_heartbeat_tst {n}_heartbeat_ast[{count}];")
            self.setup += [f"co_heartbeat_add(&{self.node}, &{n}_heartbeat_ast[{s - 1}], {self.value(0x1016, s)});" for s in range(1, count + 1) if s in has[0x1016].subs]
        servers = [i for i in has if 0x1201 <= i <= 0x127F]
        if servers:
            self.public.append(f"extern sdo_tst {n}_sdo_servers_ast[{len(servers)}];")
            self.statics += [f"sdo_tst {n}_sdo_servers_ast[{len(servers)}];", f"static const sdo_par_tst sdo_servers_cast[{len(servers)}] = {{"
                             + ", ".join(f"{{{cob(self.value(i, 1))}, {cob(self.value(i, 2))}, {self.num(i, 3)}}}" for i in servers) + "};"]
            self.setup += [f"sdo_server_add(&{self.node}, &{n}_sdo_servers_ast[{k}], &sdo_servers_cast[{k}]);" for k in range(len(servers))]
        self.servers = servers
        if 0x1280 in has:
            self.own("co_sdo_client_tst", "sdo_client_st",
                     f"static const sdo_par_tst sdo_client_cst = {{{cob(self.value(0x1280, 1))}, {cob(self.value(0x1280, 2))}, {self.num(0x1280, 3)}}};",
                     "co_sdo_client_add({node}, &{it}, &sdo_client_cst, 500);")
        self.pdos = {}
        for receive, first in ((True, 0x1400), (False, 0x1800)):
            found = [i for i in has if first <= i < first + 0x200]
            word = "rpdo" if receive else "tpdo"
            if not found:
                continue
            rows = []
            for i in found:
                mapping = has.get(i + 0x200)
                if not mapping:
                    raise EdsError(f"PDO {i:04X} has no mapping object {i + 0x200:04X}")
                maps = [self.value(i + 0x200, s) for s in range(1, self.num(i + 0x200) + 1)]
                rows.append(f"    {{.number_u16 = {i - first + 1}, .cob_id_u32 = {cob(self.value(i, 1))}, .type_u8 = {self.num(i, 2)}, .inhibit_100us_u16 = {self.num(i, 3)}, "
                            f".event_ms_u16 = {self.num(i, 5)}, .sync_start_u8 = {self.num(i, 6)},\n     .map_count_u8 = {len(maps)}, .map_au32 = {{{', '.join(maps) or '0'}}}}},")
                self.pdos[i] = f"{n}_{word}_ast[{len(rows) - 1}]"
            self.public.append(f"extern co_pdo_tst {n}_{word}_ast[{len(found)}];")
            self.statics += [f"co_pdo_tst {n}_{word}_ast[{len(found)}];", f"static const co_pdo_par_tst {word}_cast[{len(found)}] = {{\n" + "\n".join(rows) + "\n};"]
            self.setup += [f"co_{word}_add(&{self.node}, &{n}_{word}_ast[{k}], &{word}_cast[{k}]);" for k in range(len(found))]
        info = self.sections.get("deviceinfo", {})
        if number(info.get("lss_supported", "0")):
            rates = [1000, 800, 500, 250, 125, 0, 50, 20, 10]
            mask = sum(1 << k for k, r in enumerate(rates) if r and number(info.get(f"baudrate_{r}", "0")))
            self.own("co_lss_slave_tst", "lss_st", "", f"co_lss_slave_add({{node}}, &{{it}}, 0x{mask:03X}, {n}_lss_store);")
            self.externs.append(f"bool {n}_lss_store(co_lss_slave_tst* self, uint8_t node_id_u8, uint16_t kbit_u16);")

        self.known = {
            0x1000: lambda e: self.add(e, f"{comm}.device_type_u32"),
            0x1001: lambda e: self.add(e, f"{n}_emcy_st.error_register_u8"),
            0x1003: self.history,
            0x1005: lambda e: self.add(e, f"{n}_sync_st.par_st.cob_id_u32", "co_sync_par_hook", f"&{n}_sync_st", True),
            0x1006: lambda e: self.add(e, f"{n}_sync_st.par_st.period_us_u32", "co_sync_par_hook", f"&{n}_sync_st", True),
            0x1007: lambda e: self.add(e, f"{n}_sync_st.par_st.window_us_u32", store=True),
            0x1019: lambda e: self.add(e, f"{n}_sync_st.par_st.overflow_u8", "co_sync_par_hook", f"&{n}_sync_st", True),
            0x100C: lambda e: self.add(e, f"{comm}.guard_time_ms_u16", store=True),
            0x100D: lambda e: self.add(e, f"{comm}.life_time_factor_u8", store=True),
            0x1010: lambda e: self.storage(e, "store_u32"),
            0x1011: lambda e: self.storage(e, "restore_u32"),
            0x1012: lambda e: self.add(e, f"{n}_time_st.cob_id_u32", "co_time_hook", store=True),
            0x1014: lambda e: self.add(e, f"{n}_emcy_st.par_st.cob_id_u32", "co_emcy_par_hook", f"&{n}_emcy_st", True),
            0x1015: lambda e: self.add(e, f"{n}_emcy_st.par_st.inhibit_100us_u16", store=True),
            0x1016: lambda e: self.add(e, f"{n}_heartbeat_ast[{e.sub - 1}].watch_u32", "co_heartbeat_hook", f"&{n}_heartbeat_ast[{e.sub - 1}]", True) if e.sub else self.constant(e),
            0x1017: lambda e: self.add(e, f"{comm}.heartbeat_ms_u16", store=True),
            0x1018: lambda e: self.add(e, f"{comm}.identity_au32[{e.sub - 1}]") if e.sub else self.constant(e),
            0x1028: lambda e: self.add(e, f"emcy_consumers_au32[{e.sub - 1}]", store=True) if e.sub else self.constant(e),
            0x1029: lambda e: (self.add(e, f"{comm}.error_behaviour_u8", store=True) if e.sub == 1 else self.constant(e)),
        }

    def own(self, kind: str, member: str, static: str, setup: str) -> None:
        it = f"{self.name}_{member}"
        self.public.append(f"extern {kind} {it};")
        self.statics += [f"{kind} {it};", *([static] if static else [])]
        self.setup.append(setup.replace("{node}", f"&{self.node}").replace("{it}", it))

    def history(self, e: Entry) -> None:
        place = f"history_au32[{e.sub - 1}]" if e.sub else "history_count_u8"
        if e.sub > 8:
            return
        self.add(e, f"{self.name}_emcy_st.{place}", "co_emcy_history_hook", f"&{self.name}_emcy_st")

    def storage(self, e: Entry, member: str) -> None:
        if not e.sub:
            self.constant(e)
        elif e.sub == 1:
            it = f"extern co_storage_tst {self.name}_storage_st;    // the application defines it: co_storage.h"
            if it not in self.externs:
                self.externs.append(it)
                self.setup.append(f"{self.node}.config_st.storage_pst = &{self.name}_storage_st;")
            self.add(e, f"{self.name}_storage_st.{member}", "co_storage_hook")
        else:
            raise EdsError(f"{e.index:04X}sub{e.sub}: only sub-index 1, all parameters, is supported")

    def communication(self, o: Obj) -> bool:
        n, i = self.name, o.index
        for e in o.subs.values():
            if i in self.known:
                self.known[i](e)
            elif i == 0x1200 or i in self.servers or i == 0x1280:
                place = f"{self.node}.sdo_st" if i == 0x1200 else f"{n}_sdo_client_st" if i == 0x1280 else f"{n}_sdo_servers_ast[{self.servers.index(i)}]"
                member = {1: "cob_client_u32", 2: "cob_server_u32", 3: "node_id_u8"}.get(e.sub)
                if member:
                    self.add(e, f"{place}.par_st.{member}", "sdo_par_hook")
                else:
                    self.constant(e)
            elif i in self.pdos or i - 0x200 in self.pdos:
                pdo = self.pdos[i if i in self.pdos else i - 0x200]
                if i in self.pdos:
                    member = {1: "cob_id_u32", 2: "type_u8", 3: "inhibit_100us_u16", 5: "event_ms_u16", 6: "sync_start_u8"}.get(e.sub)
                else:
                    member = f"map_au32[{e.sub - 1}]" if e.sub else "map_count_u8"
                    if e.sub > 8:
                        raise EdsError(f"{i:04X}: more than 8 mapped objects")
                if member:
                    self.add(e, f"{pdo}.par_st.{member}", "co_pdo_par_hook", f"&{pdo}", True)
                elif e.sub == 0:
                    self.constant(e)
            else:
                return False
        return True

    # ---- objects of the application
    def variable(self, o: Obj, e: Entry) -> None:
        base = words(o.name) if len(o.subs) == 1 else f"{words(o.name)}_{words(e.name)}"
        hook = e.extra.get("hook", "")
        if hook:
            line = f"uint32_t {hook}(od_access_tst* access_pst);"
            if line not in self.externs:
                self.externs.append(line)
        mlx = f"OD_MLX(0x{e.index:04X}, {e.sub})"
        if e.kind == DOMAIN or e.type == 0x0F:
            if not hook:
                raise EdsError(f"{e.index:04X}: a domain needs ;Hook=function")
            self.entries.append(f"OD_DOMAIN({mlx}, {self.flags(e)}, {hook}, NULL),")
            return
        if e.sub == 0 and o.kind != VAR:
            self.constant(e)
            return
        if e.type in TEXT:
            data, suffix = octets(e), TEXT[e.type]
            size = max(number(e.extra.get("size", "0")), len(data) + (e.type == 0x09), 1)
            member = self.unique(base, suffix)
            self.members.append(f"    {'char' if suffix == 'ac' else 'uint8_t':<24}{member}[{size}];    // 0x{e.index:04X}:{e.sub} {e.name}")
            shown = '"' + "".join(chr(b) if 32 <= b < 127 and chr(b) not in '"\\' else f"\\{b:03o}" for b in data) + '"' if suffix == "ac" else "{" + (", ".join(map(str, data)) or "0") + "}"
            self.values.append(f"    .{member} = {shown},")
            flags = self.flags(e) + (" | OD_ATTR_STRING" if suffix == "ac" else "")
            self.entries.append(f"OD_ENTRY_HOOK({mlx}, {self.name}_od_st.{member}, {flags}, {hook or 'NULL'}, NULL),")
            return
        if e.type not in TYPES:
            raise EdsError(f"{e.index:04X}sub{e.sub}: data type 0x{e.type:04X} is not supported")
        kind, suffix, size = TYPES[e.type]
        member = self.unique(base, suffix)
        self.members.append(f"    {kind:<24}{member};    // 0x{e.index:04X}:{e.sub} {e.name}")
        self.values.append(f"    .{member} = {literal(e)},")
        context = "NULL"
        if (e.low or e.high) and size <= 4 and e.type != 8:
            signed, bits = e.type in SIGNED, 8 * size
            low = number(e.low) if e.low else -(1 << (bits - 1)) if signed else 0
            high = number(e.high) if e.high else (1 << (bits - 1)) - 1 if signed else (1 << bits) - 1
            name = f"limits_{e.index:04x}_{e.sub}_cst"
            self.statics.append(f"static const od_limits_tst {name} = {{{str(signed).lower()}, (uint32_t){low}{'' if signed else 'u'}, (uint32_t){high}{'' if signed else 'u'}, {hook or 'NULL'}}};")
            hook, context = "od_limits_hook", f"(void *)&{name}"
        self.add(e, f"{self.name}_od_st.{member}", hook, context)

    def unique(self, base: str, suffix: str) -> str:
        name, k = f"{base}_{suffix}", 2
        while name in self.used:
            name, k = f"{base}{k}_{suffix}", k + 1
        self.used.add(name)
        return name

    def run(self, source: str) -> tuple[str, str]:
        self.service_objects()
        for o in self.objects.values():
            if not 0x1000 <= o.index < 0x2000 or not self.communication(o):
                for e in o.subs.values():
                    self.variable(o, e)
        n, guard = self.name, f"{self.name.upper()}_OD_H"
        note = f"/* Made by co_od.py from {source}; change that file, not this one. */\n"
        members = "\n".join(self.members) or "    uint8_t none_u8;"
        header = (f"#ifndef {guard}\n#define {guard}\n\n{note}\n" + "".join(f'#include "{x}.h"\n' for x in
                  ("canopen", "co_pdo", "co_sync", "co_emcy", "co_heartbeat", "co_time", "co_lss", "co_sdo_client", "co_storage"))
                  + f"\ntypedef struct {n}_od_tst\n{{\n{members}\n}} {n}_od_tst;\n\nextern {n}_od_tst {n}_od_st;\nextern co_node_tst {n}_node_st;\n"
                  + f"extern object_dictionary_tst {n}_dictionary_st;\n" + "\n".join(self.public) + "\n\n"
                  + ("/* from the application */\n" + "\n".join(self.externs) + "\n\n" if self.externs else "")
                  + f"/*\n * Configures {n}_node_st and adds its services. Call it after chsm_ctor and before chsm_init; services without objects\n"
                  f" * of their own (a master, LSS master) are added after it.\n */\nvoid {n}_node_setup(uint8_t node_id_u8);\n\n#endif\n")
        code = (f'#include "{n}_od.h"\n\n{note}\nco_node_tst {n}_node_st;\n\n{n}_od_tst {n}_od_st = {{\n' + ("\n".join(self.values) or "    0") + "\n};\n\n"
                + "\n".join(self.statics) + f"\n\nstatic const od_entry_tst entries_cast[] = {{\n" + "\n".join(f"    {x}" for x in self.entries)
                + f"\n    OD_ENTRY_TERMINATOR\n}};\n\nobject_dictionary_tst {n}_dictionary_st = {{.objects_ast = entries_cast}};\n\n"
                + f"void {n}_node_setup(uint8_t node_id_u8)\n{{\n    {self.node}.config_st.node_id_u8 = node_id_u8;\n    {self.node}.config_st.sdo_timeout_ms_u32 = 1000;\n"
                + f"    {self.node}.services_pst = NULL;\n" + "\n".join(f"    {x}" for x in self.setup) + "\n}\n")
        return header, code


def generate(eds: Path, name: str) -> tuple[str, str]:
    sections, objects = read(eds)
    for needed in (0x1000, 0x1001, 0x1018):
        if needed not in objects:
            raise EdsError(f"{eds}: object {needed:04X} is mandatory")
    return Writer(sections, objects, name).run(eds.name)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    parser.add_argument("eds", type=Path)
    parser.add_argument("--name", help="prefix of everything; default: the name of the file")
    parser.add_argument("--out", type=Path, default=Path("."))
    options = parser.parse_args()
    name = words(options.name or options.eds.stem)
    try:
        header, code = generate(options.eds, name)
    except (EdsError, OSError) as error:
        print(error, file=sys.stderr)
        return 1
    for suffix, text in ((".h", header), (".c", code)):
        (options.out / f"{name}_od{suffix}").write_text(text, encoding="utf-8")
        print(options.out / f"{name}_od{suffix}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
