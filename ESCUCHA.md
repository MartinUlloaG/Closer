# Qué escuchar

Elige un pasaje donde entren juntos el bajo, el bombo y la voz. Pasa también una canción que conozcas por el mismo perfil, a un volumen parecido. Si el bajo desaparece en ambas, ya sabes cuánto le puedes pedir a ese parlante.

## Auto

En el promedio de los tres equipos de fábrica hay un realce entre 80 y 125 Hz y un valle entre 250 y 400 Hz. Si el bombo tapa el ritmo del bajo, escucha dónde coinciden los golpes. Bajar todo el grave también puede llevarse el cuerpo de la mezcla.

Prueba **Asiento del conductor** con una voz al centro. El canal derecho llega 1,26 ms después y 1,65 dB más bajo. Si el centro se desplaza, vuelve a comparar con el asiento desactivado antes de tocar el paneo. **Ruido de ruta** sirve para comprobar si siguen presentes las colas de reverb, las dobles y los detalles más bajos.

La curva de cabina cubre de 80 Hz a 6,3 kHz. Más allá se conserva el valor del extremo. Para juzgar el subgrave del 808 conviene volver a la escucha directa.

## Celular

Los parlantes chicos pierden mucha energía en graves. La voz, la caja y los sintetizadores compiten en la zona de 2 a 6 kHz. A volumen alto también puede entrar el limitador del teléfono. Los perfiles de celular representan el balance tonal, sin modelar ese limitador.

- **Estéreo** conserva ambos canales. Con **Más presencia** se oye rápido si la caja se come las consonantes.
- **Mono** suma izquierda y derecha. Si se pierde una capa ancha, revisa la fase y prueba a dejar una parte al centro.
- **Parlante pequeño** recorta todavía más grave. Si cuesta seguir la melodía del 808, escucha qué armónicos quedan por encima de la fundamental.

## Audífonos

- En **De botón**, alterna entre el ajuste normal y **Ajuste suelto**. Un pequeño cambio de posición puede quitar mucho grave.
- En **In-ear**, prueba **Sello parcial**. Si el bajo solo funciona con buen sellado, revisa la relación entre su ataque y el bombo.
- En **Estudio cerrado**, compara el peso de los graves y el brillo de los platos con la señal directa. La forma del oído y el equipo de medición influyen mucho en los agudos.

## Monitores

**Campo cercano** sirve para escuchar cómo cambia el balance con un monitor compacto. Por debajo de unos 300 Hz, la sala y la posición de los parlantes pueden pesar más que el modelo. Al compensar monitores, Closer reduce la corrección entre 300 y 150 Hz hasta dejar el grave profundo sin compensar.

## Cómo se hizo el banco

Los siete perfiles de celular, audífonos y monitores son modelos genéricos. Sus filtros están definidos en `herramientas/modelos.py`. Los cortes y realces son ajustes de escucha aproximados.

El perfil de auto combina dos fuentes bajo CC BY 4.0.

- **CAVEMOVE v4**, SPL, FORTH-ICS, 2025. DOI 10.5281/zenodo.17404917. Respuesta media en dB del Volkswagen Golf 2011, Smart forfour 2019 y Honda CR-V 2009. Para el ruido de carretera se promediaron en energía los espectros de esos tres autos y un Alfa Romeo 146 a 100 km/h.
- **In-Car McVAMPIRE v1.0**, Kaspar Müller y Tobias Wolff, Cerence GmbH, 2024. DOI 10.5281/zenodo.12806684. El retardo y la atenuación del canal lejano se estimaron a partir de la posición del conductor en una Mercedes Clase V.

El resultado es una cabina genérica. El ruido de ruta se sintetiza en el plugin y su control de nivel es relativo.
