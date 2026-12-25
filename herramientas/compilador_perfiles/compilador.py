from __future__ import annotations

import csv
from pathlib import Path

import numpy as np

REJILLA_MIN_HZ = 20.0
REJILLA_MAX_HZ = 20000.0
PUNTOS_POR_OCTAVA = 12


def rejilla_log(f_min: float, f_max: float, por_octava: int) -> np.ndarray:
    n = int(np.floor(por_octava * np.log2(f_max / f_min) + 1e-9)) + 1
    return f_min * 2.0 ** (np.arange(n) / por_octava)


def interpolar_log(hz, db, destino) -> np.ndarray:
    hz, db = np.asarray(hz, float), np.asarray(db, float)
    orden = np.argsort(hz)
    return np.interp(np.log10(np.asarray(destino, float)), np.log10(hz[orden]), db[orden])


def suavizar(hz, db, fraccion_octava: float):
    hz = np.asarray(hz, float)
    fino = rejilla_log(max(hz.min(), 10.0), hz.max(), 96)
    valores = interpolar_log(hz, db, fino)
    ventana = max(1, int(round(96 * fraccion_octava)))
    if ventana > 1:
        izq, der = ventana // 2, ventana - 1 - ventana // 2
        relleno = np.concatenate([np.full(izq, valores[0]), valores, np.full(der, valores[-1])])
        valores = np.convolve(relleno, np.ones(ventana) / ventana, mode="valid")
    return fino, valores


def desviacion(med_hz, med_db, obj_hz, obj_db):
    rejilla = rejilla_log(REJILLA_MIN_HZ, REJILLA_MAX_HZ, PUNTOS_POR_OCTAVA)
    return rejilla, interpolar_log(med_hz, med_db, rejilla) - interpolar_log(obj_hz, obj_db, rejilla)


def normalizar(rejilla, db, rango=(300.0, 3000.0)) -> np.ndarray:
    rejilla, db = np.asarray(rejilla, float), np.asarray(db, float)
    medio = (rejilla >= rango[0]) & (rejilla <= rango[1])
    return db - db[medio].mean()


def atenuar_grave(rejilla, db, corte_hz: float) -> np.ndarray:
    rejilla, db = np.asarray(rejilla, float), np.asarray(db, float)
    peso = np.clip(np.log2(rejilla / (corte_hz / 2.0)), 0.0, 1.0)
    return db * peso


def leer_medicion(ruta):
    with open(ruta, encoding="utf-8-sig", newline="") as f:
        lector = csv.DictReader(f)
        columnas = lector.fieldnames or []
        if "frequency" in columnas and "raw" in columnas:
            col_hz, col_db = "frequency", "raw"
        elif "frecuencia_hz" in columnas and "db" in columnas:
            col_hz, col_db = "frecuencia_hz", "db"
        else:
            raise ValueError(f"{ruta}: se esperaban columnas 'frequency,raw' o 'frecuencia_hz,db', hay {columnas}")
        pares = []
        for fila in lector:
            try:
                hz, db = float(fila[col_hz]), float(fila[col_db])
            except (TypeError, ValueError):
                continue
            if hz > 0 and np.isfinite(db):
                pares.append((hz, db))
    if len(pares) < 2:
        raise ValueError(f"{ruta}: no hay suficientes puntos válidos")
    pares.sort()
    return np.array([p[0] for p in pares]), np.array([p[1] for p in pares])


def _redondear_hz(f: float):
    return int(round(f)) if f >= 100 else round(float(f), 1)


def compilar(medicion, objetivo, *, id, nombre, categoria, roles, equipo, metodo, referencia,
             fuente_tipo, licencia, autor, marca=None, subtipo=None, url=None, atribucion=None, notas=None,
             nivel="comunitario", corte_sala_hz=None, mono=None, corte_grave_hz=None,
             fraccion_octava=1 / 6) -> dict:
    med_hz, med_db = suavizar(*leer_medicion(medicion), fraccion_octava)
    if objetivo is not None:
        obj_hz, obj_db = suavizar(*leer_medicion(objetivo), fraccion_octava)
    else:
        obj_hz, obj_db = med_hz, np.zeros_like(med_db)

    rejilla, d = desviacion(med_hz, med_db, obj_hz, obj_db)
    d = normalizar(rejilla, d)
    if corte_sala_hz:
        d = atenuar_grave(rejilla, d, corte_sala_hz)
    d = np.clip(d, -60.0, 30.0)

    perfil = {
        "formato": "1",
        "id": id,
        "nombre": nombre,
        "categoria": categoria,
        "roles": list(roles),
        "nivel": nivel,
        "curva": {
            "referencia": referencia,
            "puntos": [[_redondear_hz(f), round(float(v), 2)] for f, v in zip(rejilla, d)],
        },
        "medicion": {"equipo": equipo, "metodo": metodo},
        "fuente": {"tipo": fuente_tipo, "licencia": licencia},
        "autores": [{"nombre": autor}],
    }
    if marca:
        perfil["marca"] = marca
    if subtipo:
        perfil["subtipo"] = subtipo
    if url:
        perfil["fuente"]["url"] = url
    if atribucion:
        perfil["fuente"]["atribucion"] = atribucion
    limites = {}
    if mono is not None:
        limites["mono"] = bool(mono)
    if corte_grave_hz:
        limites["corte_grave_hz"] = float(corte_grave_hz)
    if limites:
        perfil["limites"] = limites
    if notas:
        perfil["notas"] = notas
    return perfil


def guardar(perfil: dict, carpeta: Path) -> Path:
    import json

    carpeta.mkdir(parents=True, exist_ok=True)
    ruta = carpeta / f"{perfil['id']}.json"
    ruta.write_text(json.dumps(perfil, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
    return ruta
