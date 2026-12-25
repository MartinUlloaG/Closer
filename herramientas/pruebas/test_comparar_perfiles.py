import copy
import json
import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parent.parent))

import comparar_perfiles as cp


def perfil(puntos, autor="Ana", equipo="UMIK-1"):
    return {
        "id": "x", "nombre": "x",
        "curva": {"referencia": "otro", "puntos": puntos},
        "medicion": {"equipo": equipo, "metodo": "m"},
        "autores": [{"nombre": autor}],
    }


BASE = [[20, 0], [100, -3], [300, 0], [1000, 0], [3000, 2], [10000, -4], [20000, -10]]


def con_cambio(puntos, hz, delta):
    nuevos = copy.deepcopy(puntos)
    for p in nuevos:
        if p[0] == hz:
            p[1] += delta
    return nuevos


def test_mediciones_iguales_de_personas_distintas_verifican():
    r = cp.comparar(perfil(BASE, "Ana"), perfil(BASE, "Beto"))
    assert r.coinciden and r.independientes and r.verificable
    assert r.diferencia_maxima == pytest.approx(0.0, abs=1e-9)


def test_misma_persona_y_mismo_equipo_no_son_independientes():
    r = cp.comparar(perfil(BASE, "Ana", "UMIK-1"), perfil(BASE, "Ana", "UMIK-1"))
    assert r.coinciden and not r.independientes and not r.verificable


def test_misma_persona_con_otro_equipo_si_es_independiente():
    assert cp.comparar(perfil(BASE, "Ana", "UMIK-1"), perfil(BASE, "Ana", "ECM8000")).independientes


def test_una_diferencia_de_4_db_no_coincide_e_indica_donde():
    r = cp.comparar(perfil(BASE, "Ana"), perfil(con_cambio(BASE, 10000, 4.0), "Beto"))
    assert not r.coinciden
    assert r.diferencia_maxima == pytest.approx(4.0, abs=0.05)
    assert r.en_hz == pytest.approx(10000, rel=0.06)


def test_diferencias_fuera_del_rango_se_ignoran():
    r = cp.comparar(perfil(BASE, "Ana"), perfil(con_cambio(BASE, 20, 10.0), "Beto"))
    assert r.coinciden


def test_un_desfase_de_volumen_parejo_no_cuenta_como_diferencia():
    desplazado = [[f, db + 5.0] for f, db in BASE]
    assert cp.comparar(perfil(BASE, "Ana"), perfil(desplazado, "Beto")).coinciden


def test_linea_de_comandos_retorna_0_solo_si_todos_los_pares_verifican(tmp_path):
    a, b, c = tmp_path / "a.json", tmp_path / "b.json", tmp_path / "c.json"
    a.write_text(json.dumps(perfil(BASE, "Ana")), encoding="utf-8")
    b.write_text(json.dumps(perfil(BASE, "Beto")), encoding="utf-8")
    c.write_text(json.dumps(perfil(con_cambio(BASE, 3000, 6.0), "Carla")), encoding="utf-8")
    assert cp.main([str(a), str(b)]) == 0
    assert cp.main([str(a), str(b), str(c)]) == 1


def test_no_extrapola_mediciones_incompletas():
    with pytest.raises(ValueError, match="rango"):
        cp.comparar(perfil(BASE), perfil(BASE[2:], "Beto"))


def test_no_mezcla_referencias():
    b = perfil(BASE, "Beto")
    b["curva"]["referencia"] = "timpano"
    with pytest.raises(ValueError, match="referencias"):
        cp.comparar(perfil(BASE), b)
