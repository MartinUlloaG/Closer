from __future__ import annotations

import argparse
import hashlib
import json
import sys
from pathlib import Path

RAIZ = Path(__file__).resolve().parent.parent
NIVELES = ("verificados", "revisados", "comunitarios")


def huella(ruta: Path) -> str:
    return hashlib.sha256(ruta.read_bytes().replace(b"\r\n", b"\n")).hexdigest()


def construir(carpeta: Path) -> dict:
    carpeta = Path(carpeta)
    perfiles = []
    for nivel in NIVELES:
        for archivo in sorted((carpeta / nivel).glob("*.json")):
            datos = json.loads(archivo.read_text(encoding="utf-8"))
            licencia = datos.get("fuente", {}).get("licencia", "")
            if datos["id"].startswith("local-") or licencia.strip().lower().startswith("licenseref"):
                raise ValueError(f"El perfil {archivo.name} es privado")
            perfiles.append({
                "id": datos["id"],
                "nivel": datos.get("nivel", ""),
                "ruta": f"{nivel}/{archivo.name}",
                "sha256": huella(archivo),
            })
    perfiles.sort(key=lambda p: p["id"])
    return {"formato": "1", "perfiles": perfiles}


def texto(indice: dict) -> str:
    return json.dumps(indice, ensure_ascii=False, indent=2) + "\n"


def main(argv=None) -> int:
    parser = argparse.ArgumentParser(description="Crea el índice de perfiles de Closer.")
    parser.add_argument("--carpeta", type=Path, default=RAIZ / "perfiles")
    parser.add_argument("--comprobar", action="store_true")
    args = parser.parse_args(argv)

    destino = args.carpeta / "indice.json"
    nuevo = texto(construir(args.carpeta))
    if args.comprobar:
        actual = destino.read_text(encoding="utf-8").replace("\r\n", "\n") if destino.exists() else ""
        if actual != nuevo:
            print("perfiles/indice.json no está al día: corre herramientas/generar_indice.py")
            return 1
        print("indice.json al día")
        return 0
    destino.write_text(nuevo, encoding="utf-8", newline="\n")
    print(f"{destino} ({len(json.loads(nuevo)['perfiles'])} perfiles)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
