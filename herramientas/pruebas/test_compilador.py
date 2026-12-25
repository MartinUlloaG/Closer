import sys
from pathlib import Path

import numpy as np
import pytest

sys.path.insert(0, str(Path(__file__).resolve().parent.parent))

import validar_perfiles as vp
from compilador_perfiles import compilador as c


def test_rejilla_logaritmica_de_20_hz_a_20_khz():
    r = c.rejilla_log(20, 20000, 12)
    assert r[0] == pytest.approx(20)
    assert r[-1] <= 20000 * 1.0001 and r[-1] > 20000 / 2 ** (1 / 12)
    assert np.all(np.diff(r) > 0)
    assert np.allclose(np.diff(np.log2(r)), 1 / 12)


def test_interpola_en_escala_logaritmica_y_mantiene_extremos():
    hz, db = np.array([100.0, 1000.0]), np.array([0.0, 10.0])
    v = c.interpolar_log(hz, db, np.array([50.0, np.sqrt(100 * 1000), 5000.0]))
    assert v == pytest.approx([0.0, 5.0, 10.0])


def test_suavizar_una_curva_plana_la_deja_plana():
    hz = c.rejilla_log(20, 20000, 48)
    _, s = c.suavizar(hz, np.full_like(hz, 3.0), 1 / 6)
    assert np.allclose(s, 3.0)


def test_suavizar_achata_un_pico_angosto():
    hz = c.rejilla_log(20, 20000, 96)
    db = np.zeros_like(hz)
    db[np.argmin(abs(hz - 8000))] = 12.0
    rejilla, s = c.suavizar(hz, db, 1 / 6)
    assert s.max() < 4.0


def test_una_medicion_igual_al_objetivo_no_tiene_desviacion():
    hz = c.rejilla_log(20, 20000, 24)
    db = np.sin(np.log(hz)) * 5
    r, d = c.desviacion(hz, db, hz, db)
    assert np.allclose(d, 0.0, atol=1e-9)


def test_normalizar_deja_en_cero_el_promedio_de_300_a_3000_hz():
    r = c.rejilla_log(20, 20000, 12)
    d = c.normalizar(r, np.linspace(-10, 10, len(r)))
    medio = (r >= 300) & (r <= 3000)
    assert d[medio].mean() == pytest.approx(0.0, abs=1e-9)


def test_atenuar_grave_no_corrige_bajo_la_zona_de_sala():
    r = c.rejilla_log(20, 20000, 12)
    d = c.atenuar_grave(r, np.full_like(r, 6.0), 300.0)
    assert np.all(d[r <= 150] == 0.0)
    assert np.all(d[r >= 300] == 6.0)
    entre = (r > 150) & (r < 300)
    assert np.all((d[entre] > 0) & (d[entre] < 6))


def test_lee_formato_autoeq_y_formato_propio(tmp_path):
    a = tmp_path / "a.csv"
    a.write_text("frequency,raw,error\n20,1.0,0\n1000,2.0,0\n", encoding="utf-8")
    b = tmp_path / "b.csv"
    b.write_text("frecuencia_hz,db\n20,3.0\n1000,4.0\n", encoding="utf-8")
    assert c.leer_medicion(a)[1].tolist() == [1.0, 2.0]
    assert c.leer_medicion(b)[0].tolist() == [20.0, 1000.0]


def test_rechaza_un_csv_sin_columnas_conocidas(tmp_path):
    x = tmp_path / "x.csv"
    x.write_text("foo,bar\n1,2\n", encoding="utf-8")
    with pytest.raises(ValueError):
        c.leer_medicion(x)


META = dict(
    id="prueba-audifono", nombre="Prueba", categoria="audifono", roles=["oyente"],
    equipo="HMS II.3", metodo="prueba", referencia="timpano",
    fuente_tipo="derivado", licencia="LicenseRef-uso-personal", autor="pruebas",
)


def test_el_perfil_compilado_cumple_el_esquema(tmp_path):
    med = tmp_path / "m.csv"
    filas = "\n".join(f"{f:.2f},{-10 + 5 * np.log10(f):.2f}" for f in c.rejilla_log(20, 20000, 24))
    med.write_text("frequency,raw\n" + filas + "\n", encoding="utf-8")
    perfil = c.compilar(med, None, **META)
    assert vp.validar_perfil(perfil, vp.cargar_validador()) == []
    assert 100 <= len(perfil["curva"]["puntos"]) <= 130


def test_caida_de_graves_respecto_a_objetivo(tmp_path):
    med = tmp_path / "medicion.csv"
    obj = tmp_path / "objetivo.csv"
    rejilla = c.rejilla_log(20, 20000, 24)
    med.write_text("frequency,raw\n" + "\n".join(f"{f:.3f},{70 - 15 / (1 + (f / 90)**4)}" for f in rejilla))
    obj.write_text("frequency,raw\n" + "\n".join(f"{f:.3f},70" for f in rejilla))
    perfil = c.compilar(med, obj, **META)
    puntos = dict(perfil["curva"]["puntos"])
    assert puntos[min(puntos, key=lambda f: abs(f - 30))] < -8
