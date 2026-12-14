# -*- mode: python ; coding: utf-8 -*-
"""
PyInstaller spec for CHSM backend.

Run from gui_react/:
    pyinstaller --noconfirm backend/chsm_backend.spec

Output goes to gui_react/dist_backend/
"""
import os, sys
from pathlib import Path
from PyInstaller.building.build_main import Analysis, PYZ, EXE, COLLECT

spec_dir   = os.path.dirname(os.path.abspath(SPECPATH)) if 'SPECPATH' in dir() else os.path.dirname(os.path.abspath(__file__))
gui_react  = Path(spec_dir).parent.resolve() if Path(spec_dir).name == 'backend' else Path(spec_dir).resolve()
backend    = gui_react / 'backend'
package    = gui_react.parent / 'chsm'
frontend   = gui_react / 'frontend'

datas = [
    (str(frontend / 'dist'), 'frontend/dist'),        # React build (served by FastAPI static mount)
    (str(package / 'templates'), 'chsm/templates'),
    (str(package / 'web'), 'chsm/web'),
    (str(package / 'module_template'), 'chsm/module_template'),
]

hidden_imports = [
    'uvicorn',
    'uvicorn.logging',
    'uvicorn.loops',
    'uvicorn.loops.auto',
    'uvicorn.protocols',
    'uvicorn.protocols.http',
    'uvicorn.protocols.http.auto',
    'uvicorn.protocols.websockets',
    'uvicorn.protocols.websockets.auto',
    'uvicorn.lifespan',
    'uvicorn.lifespan.on',
    'fastapi',
    'starlette',
    'starlette.routing',
    'starlette.middleware',
    'starlette.middleware.cors',
    'anyio',
    'anyio._backends',
    'anyio._backends._asyncio',
    'jinja2',
    'markupsafe',
    'websockets',
]

a = Analysis(
    [str(backend / 'server_entry.py')],
    pathex=[str(gui_react.parent), str(backend)],
    binaries=[],
    datas=datas,
    hiddenimports=hidden_imports,
    hookspath=[],
    hooksconfig={},
    runtime_hooks=[],
    excludes=['tkinter'],  # not needed — Electron provides native dialogs
    noarchive=False,
)

pyz = PYZ(a.pure)

exe = EXE(
    pyz,
    a.scripts,
    [],
    exclude_binaries=True,
    name='chsm_backend',
    debug=False,
    bootloader_ignore_signals=False,
    strip=False,
    upx=True,
    console=True,        # keep console for logging in dev; hide with --noconsole flag
)

coll = COLLECT(
    exe,
    a.binaries,
    a.datas,
    strip=False,
    upx=True,
    upx_exclude=[],
    name='chsm_backend',
)
