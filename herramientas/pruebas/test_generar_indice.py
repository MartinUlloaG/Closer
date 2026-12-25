import hashlib
import json
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent))

import generar_indice as gi


def crear(carpeta: Path, ruta: str, contenido: dict):
    f = carpeta / ruta
    f.parent.mkdir(parents=True, exist_ok=True)
    f.write_text(json.dumps(contenido), encoding="utf-8")
    return f


def test_lista_los_perfiles_de_cada_nivel_con_su_huella(tmp_path):
    a = crear(tmp_path, "verificados/earpods.json", {"id": "earpods", "nivel": "verificado"})
    crear(tmp_path, "comunitarios/auto.json", {"id": "auto", "nivel": "comunitario"})
    crear(tmp_path, "esquema/plantilla.json", {"id": "plantilla", "nivel": "comunitario"})

    indice = gi.construir(tmp_path)
    assert indice["formato"] == "1"
    por_id = {p["id"]: p for p in indice["perfiles"]}
    assert set(por_id) == {"earpods", "auto"}
    assert por_id["earpods"]["ruta"] == "verificados/earpods.json"
    assert por_id["earpods"]["nivel"] == "verificado"
    assert por_id["earpods"]["sha256"] == hashlib.sha256(a.read_bytes()).hexdigest()


def test_el_indice_es_estable_y_ordenado(tmp_path):
    crear(tmp_path, "comunitarios/b.json", {"id": "b", "nivel": "comunitario"})
    crear(tmp_path, "comunitarios/a.json", {"id": "a", "nivel": "comunitario"})
    assert [p["id"] for p in gi.construir(tmp_path)["perfiles"]] == ["a", "b"]
    assert gi.construir(tmp_path) == gi.construir(tmp_path)


def test_comprobar_detecta_un_indice_desactualizado(tmp_path):
    crear(tmp_path, "comunitarios/a.json", {"id": "a", "nivel": "comunitario"})
    assert gi.main(["--carpeta", str(tmp_path)]) == 0
    assert gi.main(["--carpeta", str(tmp_path), "--comprobar"]) == 0
    crear(tmp_path, "comunitarios/b.json", {"id": "b", "nivel": "comunitario"})
    assert gi.main(["--carpeta", str(tmp_path), "--comprobar"]) == 1
