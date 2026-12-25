import copy
import json
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent))

import validar_perfiles as vp

PLANTILLA = json.loads((vp.CARPETA_PERFILES / "esquema" / "plantilla.json").read_text(encoding="utf-8"))


def errores_de(perfil, ruta=None):
    return vp.validar_perfil(perfil, vp.cargar_validador(), ruta)


def test_plantilla_es_valida():
    assert errores_de(PLANTILLA) == []


def test_falta_campo_obligatorio():
    perfil = copy.deepcopy(PLANTILLA)
    del perfil["fuente"]
    assert any("fuente" in e for e in errores_de(perfil))


def test_frecuencias_desordenadas():
    perfil = copy.deepcopy(PLANTILLA)
    perfil["curva"]["puntos"][2], perfil["curva"]["puntos"][3] = perfil["curva"]["puntos"][3], perfil["curva"]["puntos"][2]
    assert any("orden creciente" in e for e in errores_de(perfil))


def test_db_fuera_de_rango():
    perfil = copy.deepcopy(PLANTILLA)
    perfil["curva"]["puntos"][0] = [100, 90]
    assert errores_de(perfil) != []


def test_nivel_no_coincide_con_carpeta():
    ruta = vp.CARPETA_PERFILES / "verificados" / "plantilla-ejemplo.json"
    assert any("nivel" in e for e in errores_de(PLANTILLA, ruta))


def test_nombre_archivo_debe_ser_id():
    ruta = vp.CARPETA_PERFILES / "comunitarios" / "otro-nombre.json"
    assert any("id" in e for e in errores_de(PLANTILLA, ruta))


def test_categoria_invalida():
    perfil = copy.deepcopy(PLANTILLA)
    perfil["categoria"] = "radio"
    assert errores_de(perfil) != []


def perfil_auto():
    perfil = copy.deepcopy(PLANTILLA)
    perfil["categoria"] = "auto"
    perfil["curva"]["referencia"] = "posicion-conductor"
    perfil["entorno"] = {
        "lado_cercano": "izquierdo",
        "retardo_lado_lejano_ms": 1.26,
        "atenuacion_lado_lejano_db": 1.6,
        "ruido": {
            "velocidad_kmh": 100,
            "curva": {"referencia": "posicion-conductor", "puntos": [[f, 80 - f / 100] for f in range(100, 1100, 100)]},
        },
    }
    return perfil


def test_entorno_de_auto_es_valido():
    assert errores_de(perfil_auto()) == []


def test_entorno_con_lado_invalido():
    perfil = perfil_auto()
    perfil["entorno"]["lado_cercano"] = "centro"
    assert errores_de(perfil) != []


def test_entorno_con_retardo_imposible():
    perfil = perfil_auto()
    perfil["entorno"]["retardo_lado_lejano_ms"] = 50
    assert errores_de(perfil) != []


def test_curva_de_ruido_desordenada():
    perfil = perfil_auto()
    perfil["entorno"]["ruido"]["curva"]["puntos"].reverse()
    assert any("entorno/ruido" in e for e in errores_de(perfil))
