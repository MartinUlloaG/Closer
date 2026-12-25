from __future__ import annotations

import json
import sys
from pathlib import Path

from jsonschema import Draft202012Validator

RAIZ = Path(__file__).resolve().parent.parent
CARPETA_PERFILES = RAIZ / "perfiles"
ESQUEMA = CARPETA_PERFILES / "esquema" / "perfil.schema.json"
NIVELES = ("verificados", "revisados", "comunitarios")
NIVEL_POR_CARPETA = {"verificados": "verificado", "revisados": "revisado", "comunitarios": "comunitario"}


def cargar_validador() -> Draft202012Validator:
    esquema = json.loads(ESQUEMA.read_text(encoding="utf-8"))
    Draft202012Validator.check_schema(esquema)
    return Draft202012Validator(esquema)


def _revisar_curva(curva: dict, donde: str) -> list[str]:
    frecuencias = [p[0] for p in curva.get("puntos", []) if isinstance(p, list) and p]
    if any(b <= a for a, b in zip(frecuencias, frecuencias[1:])):
        return [f"{donde}: las frecuencias deben ir en orden creciente y sin repetirse"]
    return []


def validar_perfil(perfil: dict, validador: Draft202012Validator, ruta: Path | None = None) -> list[str]:
    errores = []
    for e in sorted(validador.iter_errors(perfil), key=lambda e: list(e.path)):
        donde = "/".join(str(p) for p in e.path) or "(raíz)"
        errores.append(f"{donde}: {e.message}")
    if errores:
        return errores

    try:
        json.dumps(perfil, allow_nan=False)
    except ValueError:
        return ["valores numéricos no finitos"]
    errores += _revisar_curva(perfil["curva"], "curva")
    ruido = perfil.get("entorno", {}).get("ruido")
    if ruido:
        errores += _revisar_curva(ruido["curva"], "entorno/ruido/curva")
    variantes = set()
    for i, v in enumerate(perfil.get("variantes", [])):
        if v["id"] in variantes:
            errores.append(f"variantes/{i}: id repetido")
        variantes.add(v["id"])
        errores += _revisar_curva(v["curva"], f"variantes/{i}/curva")

    if ruta is not None:
        carpeta = ruta.parent.name
        esperado = NIVEL_POR_CARPETA.get(carpeta)
        licencia = perfil["fuente"]["licencia"].strip()
        if esperado and (not licencia or licencia.casefold().startswith("licenseref") or perfil["id"].startswith("local-")):
            errores.append("fuente: perfil de uso privado sin autorización para publicar")
        if esperado and ruta.exists() and (ruta.is_symlink() or ruta.stat().st_size > 4194304):
            errores.append("El archivo debe ser un JSON regular de hasta 4 MiB")
        if esperado and perfil["nivel"] != esperado:
            errores.append(f"nivel: dice '{perfil['nivel']}' pero el archivo está en '{carpeta}/'")
        if ruta.stem != perfil["id"]:
            errores.append(f"id: el archivo debe llamarse '{perfil['id']}.json'")
    return errores


def validar_archivos(rutas: list[Path], revisar_carpeta: bool) -> int:
    validador = cargar_validador()
    vistos: dict[str, Path] = {}
    total_errores = 0
    for ruta in rutas:
        try:
            perfil = json.loads(ruta.read_text(encoding="utf-8"))
        except (OSError, UnicodeError, json.JSONDecodeError) as e:
            print(f"ERROR {ruta}: JSON inválido ({e})")
            total_errores += 1
            continue
        errores = validar_perfil(perfil, validador, ruta if revisar_carpeta else None)
        pid = perfil.get("id") if isinstance(perfil, dict) else None
        if revisar_carpeta and isinstance(pid, str) and pid:
            if pid in vistos:
                errores.append(f"id: '{pid}' ya existe en {vistos[pid]}")
            vistos[pid] = ruta
        for err in errores:
            print(f"ERROR {ruta}: {err}")
        if not errores:
            print(f"ok    {ruta}")
        total_errores += len(errores)
    return total_errores


def main(argv: list[str]) -> int:
    if hasattr(sys.stdout, "reconfigure"):
        sys.stdout.reconfigure(encoding="utf-8")
    if argv:
        rutas = [Path(a) for a in argv]
        revisar_carpeta = False
    else:
        rutas = sorted(p for n in NIVELES for p in (CARPETA_PERFILES / n).glob("*.json"))
        revisar_carpeta = True
        if not rutas:
            print("No hay perfiles todavía.")
            return 0
    errores = validar_archivos(rutas, revisar_carpeta)
    print(f"\n{len(rutas)} archivo(s), {errores} error(es)")
    return 1 if errores else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
