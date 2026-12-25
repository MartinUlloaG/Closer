# Compartir una medición

Para probar un perfil en tu sesión basta con importarlo en Closer. Compartirlo es opcional.

## Del plugin al catálogo

1. Importa tu CSV o TXT en Closer. Comprueba el resultado con el dispositivo real y abre **Mis perfiles**.
2. Desde la carpeta del repositorio, instala las herramientas con Python 3.11 o superior.
3. Usa el archivo `local-….json` que acabas de crear. El comando prepara una copia bajo CC BY-SA 4.0 y deja intacto el original. Cambia los datos de ejemplo por los tuyos. El alias, el equipo y el método aparecerán en el archivo público.

```sh
python -m pip install -r herramientas/requirements.txt
python herramientas/aportar.py "ruta/local-1234.json" --id parlante-01 --nombre "Parlante 01" --autor "Alias" --equipo "Micrófono calibrado" --metodo "Barrido en eje a 1 m, volumen al 50 %" --acepto-cc-by-sa
python herramientas/validar_perfiles.py
python herramientas/generar_indice.py
python -m pytest -q herramientas/pruebas
```

Revisa el archivo de `perfiles/comunitarios/` y abre un pull request con ese JSON y `perfiles/indice.json`. Deja fuera el barrido, los archivos de sesión y los datos personales. Si preparaste el JSON con otra herramienta, comprueba los campos con `perfiles/esquema/plantilla.json`.

## Repetir la prueba

Anota el modelo, el volumen y la posición de medición. Para audífonos, indica también el acoplador y la curva objetivo. Para parlantes, incluye la distancia y la orientación del micrófono.

Los perfiles entran como **comunitarios**. Para pasar a **revisados** se comprueban la procedencia, el método y la curva. Para **verificados** se comparan al menos dos mediciones independientes del mismo dispositivo con una referencia compatible.

```sh
python herramientas/comparar_perfiles.py a.json b.json
```

El criterio es una diferencia máxima de 3 dB entre 100 Hz y 10 kHz tras igualar niveles en la banda de 300 Hz a 3 kHz. El cambio de categoría se revisa a mano.
