"""chsm: the editor and its tools on the command line."""
from __future__ import annotations

import argparse
import sys
import webbrowser
from pathlib import Path

from . import __version__, convert, drawing, newmodule, sequences
from .check import check
from .project import KINDS, TARGETS, Project, generate, kind, missing, save
from .service import ERRORS, Service


def _read(path: Path) -> dict:
    if path.suffix == ".qmodel":
        model, warnings = convert.from_qmodel(path.read_text(encoding="utf-8"))
        for warning in warnings:
            print(f"{path.name}: {warning}", file=sys.stderr)
        return model
    return Project(path).model() if path.suffix == ".h" else drawing.read(path)


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(prog="chsm", description="Hierarchical state machines: draw, check, simulate, generate code.")
    parser.add_argument("--version", action="version", version=__version__)
    commands = parser.add_subparsers(dest="command")
    edit = commands.add_parser("edit", help="open the editor in the browser (the default)")
    edit.add_argument("file", nargs="?", type=Path, help="a drawing (.html), a .qmodel, or a header with jobs in .chsm")
    edit.add_argument("--port", type=int, default=0)
    edit.add_argument("--no-browser", action="store_true")
    edit.add_argument("--root", type=Path, action="append", default=[], help="a folder whose drawings it may open, besides this one")
    run = commands.add_parser("run", help="run the jobs of .chsm/settings.json")
    run.add_argument("files", nargs="+", type=Path)
    code = commands.add_parser("generate", help="code without any setup")
    code.add_argument("file", type=Path)
    code.add_argument("-t", "--target", choices=[*TARGETS, "qmodel"], help="default: C of the kind that the drawing is, c (simple) or crf")
    code.add_argument("-o", "--output", type=Path, help="folder (default: beside the drawing)")
    code.add_argument("-n", "--name", help="name of the machine (default: of the file)")
    verify = commands.add_parser("check", help="report what is wrong with drawings")
    verify.add_argument("files", nargs="+", type=Path)
    tests = commands.add_parser("test", help="run the tests that are saved in drawings")
    tests.add_argument("files", nargs="+", type=Path)
    tests.add_argument("--junit", type=Path, metavar="FILE", help="write the results as JUnit XML")
    tests.add_argument("--transitions", type=int, default=0, metavar="PERCENT", help="fail when the tests take fewer of the transitions")
    turn = commands.add_parser("convert", help=".qmodel to a drawing, or a drawing to .qmodel")
    turn.add_argument("source", type=Path)
    turn.add_argument("target", type=Path)
    new = commands.add_parser("new", help="a new module with a drawing and a test")
    new.add_argument("name")
    new.add_argument("-k", "--kind", default="driver", choices=newmodule.KINDS, help="simple: plain C, no library; crf: a CRF-based machine; "
                     "driver (the default): a CRF module for a sensor on I2C, for languages/c/modules")
    new.add_argument("folder", nargs="?", type=Path, default=Path("."))
    arguments = list(sys.argv[1:] if argv is None else argv)
    if not arguments or (arguments[0] not in commands.choices and not arguments[0].startswith("-")):
        arguments.insert(0, "edit")
    args = parser.parse_args(arguments)
    try:
        return _COMMANDS[args.command](args)
    except ERRORS as error:
        print(f"chsm: {error}", file=sys.stderr)
        return 1


def _edit(args) -> int:
    from .server import make

    if args.file and not args.file.is_file():
        raise FileNotFoundError(f"{args.file} does not exist")
    service = Service([Path.cwd(), *args.root, *([args.file.resolve().parent] if args.file else [])], args.file)
    server = make(service, args.port)
    address = f"http://127.0.0.1:{server.server_port}/"
    print(f"CHSM {__version__}: {address}  (Ctrl+C ends it)", flush=True)
    if not args.no_browser:
        webbrowser.open(address)
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        pass
    finally:
        service.close()
        server.server_close()
    return 0


def _run(args) -> int:
    for file in args.files:
        for path in Project(file).run():
            print(path)
    return 0


def _generate(args) -> int:
    name, folder = args.name or args.file.stem, args.output or args.file.parent
    model = _read(args.file)
    target = args.target or KINDS[kind(model, Project(args.file).jobs)]["target"]
    if target == "qmodel":
        folder.mkdir(parents=True, exist_ok=True)
        path = folder / f"{name}.qmodel"
        path.write_text(convert.to_qmodel(model, name), encoding="utf-8")
        print(path)
        return 0
    files = generate(model, name, target)
    for path in save(files, folder, target, name):
        print(path)
    for file, names in missing(model, files, folder, target, name).items():
        print(f"{file} is yours and has no {', '.join(names)} yet", file=sys.stderr)
    return 0


def _check(args) -> int:
    wrong = False
    for file in args.files:
        for problem in check(_read(file)):
            wrong |= problem.level == "error"
            print(f"{file}: {problem.level}: {problem.message}" + (f"  ({problem.object})" if problem.object else ""))
    return int(wrong)


def _test(args) -> int:
    results, wrong = [], False
    for file in args.files:
        model = _read(file)
        result = sequences.run_all(model)
        results.append((file.stem, result))
        for test in result["tests"]:
            print(f"{file}: {'passed' if test['ok'] else 'FAILED'}: {test['name']}" + (f": {test['message']}" if test["message"] else ""))
        if not result["tests"]:
            print(f"{file}: no tests")
        states, arrows = result["states"], result["transitions"]
        taken = arrows["all"] - len(arrows["missing"])
        print(f"{file}: states {states['all'] - len(states['missing'])} of {states['all']}, transitions {taken} of {arrows['all']}")
        for key in arrows["missing"]:
            print(f"{file}: not taken: {sequences.label(model, key)}")
        wrong |= bool(result["failed"]) or 100 * taken < args.transitions * arrows["all"]
    if args.junit:
        args.junit.parent.mkdir(parents=True, exist_ok=True)
        args.junit.write_text(sequences.junit(results), encoding="utf-8")
    if not any(result["tests"] for _, result in results):
        print("chsm: there is no test in these drawings", file=sys.stderr)
        return 1
    return int(wrong)


def _convert(args) -> int:
    model = _read(args.source)
    if args.target.suffix == ".qmodel":
        args.target.write_text(convert.to_qmodel(model, args.target.stem), encoding="utf-8")
    else:
        drawing.write(args.target, model)
    return 0


def _new(args) -> int:
    print(newmodule.create(args.folder, args.name, args.kind))
    return 0


_COMMANDS = {"edit": _edit, "run": _run, "generate": _generate, "check": _check, "test": _test, "convert": _convert, "new": _new}

if __name__ == "__main__":
    sys.exit(main())
