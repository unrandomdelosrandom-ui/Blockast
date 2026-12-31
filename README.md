# Blockast — editor y runtime nativos para Windows

Blockast es una reimplementación inicial en C++20/Win32. El editor nativo permite construir niveles, cargar plantillas de mapa (inicial, laberinto y arena), pintar texturas, definir diálogos y armas, editar sprites y dibujar una animación de efectos de energía. Incluye un diseñador de HUD retro con tres paletas y controles de visibilidad. El runtime añade movimiento sencillo de enemigos, colisiones de proyectiles de arcade, efectos de sonido sintetizados y paredes con patrones. El renderizado usa un búfer fuera de pantalla para evitar parpadeos.

## Compilar

Requisitos: Windows 10/11, Visual Studio 2022 con **Desktop development with C++**, y CMake 3.20 o posterior.

```powershell
cmake -S . -B build -A x64
cmake --build build --config Release
```

Se generan dos ejecutables:
- `build/Release/Blockast.exe`: editor de proyectos.
- `build/Release/BlockastGame.exe`: runtime que ejecuta un proyecto exportado.

## Exportar un juego desde el editor

Abre **Menús → Compilar juego a EXE** y elige una ruta. El editor genera dos archivos con el mismo nombre base: el ejecutable del juego (`.exe`) y los datos del nivel (`.blk`). Deben permanecer juntos en la misma carpeta.

## Controles del juego

- Ratón: entrada relativa Raw Input para mirar de forma continua; mantener clic izquierdo para disparar. `Esc` libera el ratón al pausar. El modo de prueba del editor también permite girar con el ratón.
- `W` / `S`: avanzar y retroceder.
- `A` / `D`: desplazarse lateralmente.
- Flechas izquierda/derecha: girar.
- Ratón: mirar usando el movimiento horizontal centrado; mantener clic izquierdo para disparar; `Esc`: pausar y liberar el cursor.
- `Espacio`: disparar; `R`: recargar; `Q`: cambiar de arma; `Esc`: pausar.
- Mando XInput (busca los cuatro slots habituales): stick izquierdo para moverse, stick derecho para mirar, gatillo derecho para disparar, `X` para recargar, `Y` para cambiar de arma, cruceta para girar y `B` para pausar. `A` o `Start` inicia desde el menú. El modo de prueba del editor también lee XInput.

## Herramientas del editor

- Mapa: pintar paredes, borrar celdas y colocar entidades en la posición pulsada: guardias, enemigos pesados, botiquines que recuperan salud y salidas que completan el nivel.
- Texturas: pintar una paleta de 12 colores sobre texturas.
- Diálogos y armas: editar elementos básicos del proyecto.
- Sprites: dibujar y animar fotogramas de personajes.
- Balas: dibujar sprites de proyectiles, crear/copiar/eliminar fotogramas y previsualizar la animación.
- Menús: cambiar título, alternar HUD y punto de mira, guardar y exportar el juego.
- Diseñador UI/HUD: vista previa renovada con temas retro clásico, morado o terminal verde; permite activar/desactivar el HUD, la mira, la vida, la munición y el blindaje, restablecer el diseño, guardar y exportar desde la misma pantalla.
- Audio: nueva pestaña **Audio** con secuenciador melódico de 16 pasos, BPM ajustable, tres formas de onda/instrumentos, volumen musical, editor de efecto (tono, forma, duración y volumen), previsualización y exportación de melodía a WAV. Los ajustes musicales y el efecto configurable se guardan en el `.blk` y se cargan en el runtime.
- Guardado/carga de proyectos `.blk`.

## Windows SmartScreen

Las compilaciones siguen sin firmar mientras el propietario no configure un certificado Authenticode de confianza. El workflow admite opcionalmente los secretos `WINDOWS_SIGNING_CERTIFICATE` (PFX en Base64) y `WINDOWS_SIGNING_PASSWORD`; deben configurarse directamente en los secretos del repositorio y nunca compartirse en el código ni en el chat. La firma permite identificar al editor y detectar modificaciones, pero no garantiza que SmartScreen deje de advertir de inmediato: la reputación del editor y la del hash de cada versión también influyen. No se desactiva SmartScreen ni se intenta ocultar su advertencia. La distribución mediante Microsoft Store es la vía más fiable para evitar el aviso.

## Estado

Esta versión mejora la base nativa y añade un runtime arcade y herramientas iniciales de autoría. No es todavía una conversión completa de todas las funciones del juego web original. La compilación de CI verifica que ambos ejecutables se generen, pero las pruebas de juego deben hacerse también en un equipo Windows. El tamaño del paquete se mantiene en función de código y recursos reales, no de datos de relleno.
