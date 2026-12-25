import argparse
import json
import sys
from pathlib import Path

import validar_perfiles as vp


def preparar(archivo, identificador, nombre, autor, equipo, metodo, destino, aceptar):
    if not aceptar:
        raise ValueError("Confirma que la medición es tuya y aceptas CC BY-SA 4.0 con --acepto-cc-by-sa")
    perfil = json.loads(archivo.read_text(encoding="utf-8-sig"))
    validador = vp.cargar_validador()
    errores = vp.validar_perfil(perfil, validador)
    if errores:
        raise ValueError("\n".join(errores))
    fuente = perfil["fuente"]
    if fuente["tipo"] != "medicion-propia" or fuente["licencia"] != "LicenseRef-Privado":
        raise ValueError("Elige una medición propia importada desde CSV o TXT con Closer")
    if not all(t.strip() for t in (nombre, autor, equipo, metodo)):
        raise ValueError("Completa los datos de la medición")
    publico = {k: perfil[k] for k in ("formato", "categoria", "roles", "curva")}
    publico.update(
        id=identificador, nombre=nombre.strip(), nivel="comunitario",
        autores=[{"nombre": autor.strip()}],
        medicion={"equipo": equipo.strip(), "metodo": metodo.strip()},
        limites={"mono": perfil.get("limites", {}).get("mono", False)},
        fuente={"tipo": "medicion-propia", "licencia": "CC-BY-SA-4.0"},
    )
    ruta = destino / "comunitarios" / f"{identificador}.json"
    errores = vp.validar_perfil(publico, validador, ruta)
    if errores:
        raise ValueError("\n".join(errores))
    if any((destino / nivel / ruta.name).exists() for nivel in vp.NIVELES):
        raise ValueError("Ese identificador ya está en uso")
    ruta.parent.mkdir(parents=True, exist_ok=True)
    with ruta.open("x", encoding="utf-8", newline="\n") as salida:
        json.dump(publico, salida, ensure_ascii=False, indent=2)
        salida.write("\n")
    return ruta


def main():
    parser = argparse.ArgumentParser(description="Prepara una copia pública de una medición propia sin subirla.")
    parser.add_argument("archivo", type=Path)
    for campo in ("id", "nombre", "autor", "equipo", "metodo"):
        parser.add_argument("--" + campo, required=True)
    parser.add_argument("--acepto-cc-by-sa", action="store_true")
    args = parser.parse_args()
    try:
        ruta = preparar(args.archivo, args.id, args.nombre, args.autor, args.equipo,
                        args.metodo, vp.CARPETA_PERFILES, args.acepto_cc_by_sa)
    except (OSError, ValueError) as error:
        parser.error(str(error))
    print(ruta)
    return 0


if __name__ == "__main__":
    sys.exit(main())
