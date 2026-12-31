# Blockast — editor y runtime nativos para Windows

Blockast es una reimplementación inicial en C++20/Win32. El editor nativo permite construir niveles, pintar texturas, definir diálogos y armas, editar sprites y dibujar una animación de proyectiles. El renderizado usa un búfer fuera de pantalla para evitar parpadeos.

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

- `W` / `S`: avanzar y retroceder.
- `A` / `D` o flechas: girar.
- `Espacio`: disparar proyectiles visibles.
- `R`: recargar.
- `Q`: cambiar de arma.
- `Esc`: pausar.

## Herramientas del editor

- Mapa: pintar paredes, borrar celdas y colocar objetos.
- Texturas: pintar una paleta de 12 colores sobre texturas.
- Diálogos y armas: editar elementos básicos del proyecto.
- Sprites: dibujar y animar fotogramas de personajes.
- Balas: dibujar sprites de proyectiles, crear/copiar/eliminar fotogramas y previsualizar la animación.
- Menús: cambiar título, alternar HUD y punto de mira, guardar y exportar el juego.
- Guardado/carga de proyectos `.blk`.

## Windows SmartScreen

Las compilaciones de GitHub Actions no están firmadas con un certificado Authenticode de editor de confianza. Por eso Windows puede mostrar “Windows protegió su PC” al descargar el ejecutable. No se debe desactivar SmartScreen ni ocultar la advertencia. Para eliminarla legítimamente, el editor debe firmar las versiones distribuidas con un certificado de firma de código válido y mantener una reputación de editor reconocida por Windows.

## Estado

Esta versión mejora la base nativa y añade un runtime sencillo para exportación. No es todavía una conversión completa de todas las funciones del juego web original. La compilación de CI verifica que ambos ejecutables se generen, pero las pruebas de juego deben hacerse también en un equipo Windows.
