# TetherStudio 1.0.0

La primera versión lista para trabajar en el estudio, en Mac y en Windows.

## Antes de instalar: haz una copia

Cierra TetherStudio y copia a un disco aparte:

- **Las sesiones:** la carpeta `Imágenes/TetherStudio` (o la que elegiste en
  Ajustes → Sesiones).
- **Los ajustes:**
  - Mac: `~/Library/Preferences/com.tetherstudio.TetherStudio.plist` y la carpeta
    `~/Library/Application Support/TetherStudio`.
  - Windows: las carpetas `%APPDATA%\TetherStudio` y `%LOCALAPPDATA%\TetherStudio` y, en el
    Editor del Registro, exporta `HKEY_CURRENT_USER\Software\TetherStudio`.

La versión nueva usa las mismas carpetas y no borra nada, pero con la copia no
arriesgas una sesión de un cliente.

## Novedades desde la 0.3

**Windows**
- Si conectas una Sony por USB sin el controlador correcto, la app lo detecta y te
  guía paso a paso para instalarlo con Zadig, que ya viene dentro del ZIP.
- Mandar una sesión a la papelera ya funciona en Windows.
- Enviar por Taildrop sin Tailscale instalado avisa enseguida en vez de quedarse en
  «enviando».
- El programa tiene su icono y admite carpetas con rutas largas.

**Mac**
- La app ya no depende de nada instalado aparte: funciona igual en cualquier Mac.

**Los dos**
- Los mensajes de libgphoto2 salen traducidos.
- Los paquetes traen las licencias y la lista de componentes de terceros.
- Probado con 500 y 3000 fotos en una sesión: la galería se desplaza fluida.

## Lo que falta

- **Linux:** el paquete AppImage todavía no se ha construido ni probado.
- **Windows:** falta medir el rendimiento en un puesto del estudio.
