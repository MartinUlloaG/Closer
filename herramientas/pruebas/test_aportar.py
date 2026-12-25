import copy
import json
import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parent.parent))

import aportar
import generar_indice
import modelos
import validar_perfiles as vp


def privado(tmp_path):
    datos = next(modelos.modelos())
    datos.update(id="local-d1", nombre="Privado", notas="Texto personal", autores=[{"nombre": "Local"}],
                 fuente={"tipo": "medicion-propia", "licencia": "LicenseRef-Privado"})
    archivo = tmp_path / "local-d1.json"
    archivo.write_text(json.dumps(datos), encoding="utf-8")
    return archivo


def preparar(archivo, tmp_path, identificador="celular-2020", aceptar=True):
    return aportar.preparar(archivo, identificador, "Celular", "M", "Mic 1", "Barrido a 1 m", tmp_path, aceptar)


def test_consentimiento(tmp_path):
    archivo = privado(tmp_path)
    with pytest.raises(ValueError, match="Confirma"):
        preparar(archivo, tmp_path, aceptar=False)
    assert not (tmp_path / "comunitarios").exists()


def test_aportar_copia_sin_datos_locales(tmp_path):
    archivo = privado(tmp_path)
    antes = archivo.read_bytes()
    ruta = preparar(archivo, tmp_path)
    assert archivo.read_bytes() == antes
    copia = json.loads(ruta.read_text(encoding="utf-8"))
    assert copia["fuente"]["licencia"] == "CC-BY-SA-4.0"
    assert "notas" not in copia and copia["autores"] == [{"nombre": "M"}]
    assert [p["id"] for p in generar_indice.construir(tmp_path)["perfiles"]] == ["celular-2020"]
    with pytest.raises(ValueError, match="en uso"):
        preparar(archivo, tmp_path)


def test_no_admite_una_ruta_como_id(tmp_path):
    with pytest.raises(ValueError):
        preparar(privado(tmp_path), tmp_path, "../fuera")
    assert not (tmp_path / "fuera.json").exists()


def test_locales_no_se_publican(tmp_path):
    archivo = privado(tmp_path)
    destino = tmp_path / "comunitarios" / archivo.name
    destino.parent.mkdir()
    archivo.rename(destino)
    assert vp.validar_archivos([destino], revisar_carpeta=True) != 0
    with pytest.raises(ValueError, match="privado"):
        generar_indice.construir(tmp_path)


def test_modelos_reproducibles():
    for datos in modelos.modelos():
        archivo = modelos.CARPETA / (datos["id"] + ".json")
        assert json.loads(archivo.read_text(encoding="utf-8")) == datos


def test_rechaza_variantes_repetidas_y_nan():
    perfil = next(p for p in modelos.modelos() if "variantes" in p)
    validador = vp.cargar_validador()
    perfil["variantes"].append(copy.deepcopy(perfil["variantes"][0]))
    assert any("repetido" in e for e in vp.validar_perfil(perfil, validador))
    perfil["curva"]["puntos"][1][1] = float("nan")
    assert any("finitos" in e for e in vp.validar_perfil(perfil, validador))
