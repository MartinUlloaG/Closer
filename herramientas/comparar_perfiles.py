from __future__ import annotations

import itertools
import json
import sys
from dataclasses import dataclass
from pathlib import Path

import numpy as np

from compilador_perfiles import compilador as c


@dataclass
class Resultado:
    diferencia_maxima: float
    en_hz: float
    coinciden: bool
    independientes: bool

    @property
    def verificable(self) -> bool:
        return self.coinciden and self.independientes


def _curva_normalizada(perfil: dict, rejilla: np.ndarray) -> np.ndarray:
    puntos = np.array(perfil["curva"]["puntos"], dtype=float)
    completa = c.rejilla_log(20.0, 20000.0, 24)
    normalizada = c.normalizar(completa, c.interpolar_log(puntos[:, 0], puntos[:, 1], completa))
    return c.interpolar_log(completa, normalizada, rejilla)


def _firma(perfil: dict):
    autores = frozenset(a.get("nombre", "").strip().casefold() for a in perfil.get("autores", []))
    equipo = perfil.get("medicion", {}).get("equipo", "").strip().casefold()
    return autores, equipo


def comparar(a: dict, b: dict, tolerancia_db: float = 3.0, rango=(100.0, 10000.0)) -> Resultado:
    if a["curva"]["referencia"] != b["curva"]["referencia"] or a.get("categoria") != b.get("categoria"):
        raise ValueError("Las categorías y referencias deben coincidir")
    for perfil in (a, b):
        puntos = np.asarray(perfil["curva"]["puntos"], dtype=float)
        if puntos.ndim != 2 or puntos.shape[1] != 2 or not np.isfinite(puntos).all():
            raise ValueError("Se necesitan pares de frecuencia y nivel válidos")
        if np.any(np.diff(puntos[:, 0]) <= 0) or puntos[0, 0] <= 0:
            raise ValueError("Revisa el orden de las frecuencias")
        if puntos[0, 0] > rango[0] or puntos[-1, 0] < rango[1]:
            raise ValueError("La curva no cubre el rango de comparación")
    rejilla = c.rejilla_log(rango[0], rango[1], 24)
    if rejilla[-1] < rango[1]:
        rejilla = np.append(rejilla, rango[1])
    diferencia = np.abs(_curva_normalizada(a, rejilla) - _curva_normalizada(b, rejilla))
    i = int(np.argmax(diferencia))
    autores_a, equipo_a = _firma(a)
    autores_b, equipo_b = _firma(b)
    return Resultado(
        diferencia_maxima=float(diferencia[i]),
        en_hz=float(rejilla[i]),
        coinciden=bool(diferencia[i] <= tolerancia_db),
        independientes=(autores_a != autores_b) or (equipo_a != equipo_b),
    )


def main(argv=None) -> int:
    if hasattr(sys.stdout, "reconfigure"):
        sys.stdout.reconfigure(encoding="utf-8")
    rutas = [Path(x) for x in (argv if argv is not None else sys.argv[1:])]
    if len(rutas) < 2:
        print("python herramientas/comparar_perfiles.py a.json b.json [c.json ...]")
        return 2
    perfiles = {r: json.loads(r.read_text(encoding="utf-8")) for r in rutas}
    todo_bien = True
    for ra, rb in itertools.combinations(rutas, 2):
        try:
            r = comparar(perfiles[ra], perfiles[rb])
        except (ValueError, KeyError, TypeError) as e:
            print(f'{ra.name} y {rb.name} · {e}')
            todo_bien = False
            continue
        estado = "CUMPLE" if r.verificable else "NO CUMPLE"
        motivos = []
        if not r.coinciden:
            motivos.append(f"difieren {r.diferencia_maxima:.1f} dB en {r.en_hz:.0f} Hz")
        if not r.independientes:
            motivos.append("misma persona y mismo equipo")
        print(f"{estado:9}  {ra.name} vs {rb.name}: máx. {r.diferencia_maxima:.1f} dB en {r.en_hz:.0f} Hz"
              + (f"  ({'; '.join(motivos)})" if motivos else ""))
        todo_bien = todo_bien and r.verificable
    return 0 if todo_bien else 1


if __name__ == "__main__":
    sys.exit(main())
