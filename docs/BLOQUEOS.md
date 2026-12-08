# Bloqueos

Lo que impide terminar un paso. El paso no se marca ni se debilita su prueba; la fila
se borra cuando queda resuelto.

| Paso | Qué falla | Probado | Opciones |
|---|---|---|---|
| P050 | El AppImage no se construyó ni se probó: no hay PC con Linux y la Mac no tiene espacio para una máquina virtual (5-dic). | `make-appimage.sh`, `--check-drivers` y la regla udev, sin correr. | Construirlo cuando haya un puesto Linux o espacio para una VM; antes de entregar paquetes de Linux. |
| P051 | Falta `--bench 500` en un puesto Windows (la Mac pasa: docs/f4/RENDIMIENTO.md). | Solo en la Mac. | El usuario corre `TetherStudio.exe --bench 500` en Windows y envía las tres líneas «bench:». |
| P054 | Saltado a pedido del usuario (5-dic): ahora no hay varias cámaras para probar. Marcado `- [-]` en PROGRESS.md. | Nada. | Hacerlo cuando estén la a7C por USB y 2-3 cámaras por Wi-Fi; luego `./paso.sh hecho P054`. |
| P055 | Saltado a pedido del usuario (5-dic): la prueba en el puesto Windows queda para después. Marcado `- [-]` en PROGRESS.md. | Nada en Windows; el zip `dist-windows/TetherStudio-1.0.0-windows-x64.zip` está listo. | Hacer W4 en el puesto Windows (Wi-Fi, USB, sesión, selección, Taildrop, modo cliente, visor táctil, comparación con la versión con SDK); luego `./paso.sh hecho P055`. |
