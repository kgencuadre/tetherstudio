#!/usr/bin/env python3
"""Copia junto al .exe las DLL de MSYS2 que necesitan los .exe y .dll de una carpeta.

Uso: collect-dlls.py <carpeta de la app> <carpeta bin de MSYS2> <objdump de MinGW>

Lee la tabla de importación de cada archivo (objdump -p, «DLL Name:») y copia
las que están en la carpeta bin de MSYS2. Repite con las copiadas hasta que no
falte ninguna. Las DLL de Windows (KERNEL32, USER32, api-ms-win-crt-*…) no están
en MSYS2 y se dejan: las pone el sistema.
"""
import pathlib
import re
import shutil
import subprocess
import sys

DLL_NAME = re.compile(r"^\s*DLL Name:\s*(\S+)", re.MULTILINE)


def imports(objdump: str, binary: pathlib.Path) -> list[str]:
    out = subprocess.run([objdump, "-p", str(binary)], capture_output=True, text=True, check=True)
    return DLL_NAME.findall(out.stdout)


def main() -> int:
    if len(sys.argv) != 4:
        print(__doc__, file=sys.stderr)
        return 2
    app, msys_bin, objdump = pathlib.Path(sys.argv[1]), pathlib.Path(sys.argv[2]), sys.argv[3]
    available = {p.name.lower(): p for p in msys_bin.glob("*.dll")}
    present = {p.name.lower() for p in app.glob("*.dll")}
    pending = [p for p in app.rglob("*") if p.suffix.lower() in (".exe", ".dll")]
    scanned = set()
    copied = []
    while pending:
        binary = pending.pop()
        if binary in scanned:
            continue
        scanned.add(binary)
        for name in imports(objdump, binary):
            key = name.lower()
            if key in present or key not in available:
                continue
            target = app / available[key].name
            shutil.copy2(available[key], target)
            present.add(key)
            copied.append(target.name)
            pending.append(target)
    for name in sorted(copied):
        print("   " + name)
    print(f"{len(copied)} bibliotecas copiadas")
    return 0


if __name__ == "__main__":
    sys.exit(main())
