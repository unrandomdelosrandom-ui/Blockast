# Blockast — reimplementación nativa para Windows

Reimplementación en C++20 con Win32/GDI. No contiene HTML, JavaScript, WebView ni dependencias gráficas externas.

## Compilar

Requisitos: Windows 10/11, Visual Studio 2022 con el componente **Desktop development with C++**, y CMake 3.20 o posterior.

```powershell
cmake -S . -B build -A x64
cmake --build build --config Release
.\build\Release\Blockast.exe
```

El workflow `.github/workflows/build-windows.yml` compila el ejecutable en GitHub Actions y publica `Blockast.exe` como artefacto.

## Controles

- `W` / `S`: avanzar y retroceder.
- `A` / `D` o flechas: girar.
- `Espacio`: disparar.
- `R`: recargar.
- `Q`: cambiar de arma.

## Estado

Esta es una reimplementación nativa inicial. Incluye motor raycasting, mapa editable, dibujo de texturas, diálogos, armas virtuales, pantallas, ajustes, animaciones y guardado/carga de proyectos `.blk`. Algunas herramientas de autoría son todavía más sencillas que las del editor web original.
