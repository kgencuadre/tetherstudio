# V1.2 · Actualización automática y paso desde la app anterior (Windows) (P088–P109)

**Entrega:** un puesto con la app anterior 0.6.x pasa a TetherStudio sin perder nada y
luego se actualiza solo.
**Lee antes:** `docs/ESPECIFICACION-FUNCIONAL.md` §A12, §B, anexos 1 y 2.
**Regla:** no se publica ningún release sin orden expresa del usuario.

### P088 · Versiones comparables
📁 `core/update/Version.{h,cpp}`, `tests/tst_update.cpp`
▶ Carpeta `src/core/update` en `tetherstudio_core`. Interpretar `v1.2.3`/`1.2` y comparar numéricamente.
✔ `1.10 > 1.9`, `v1.1 > 0.6.6`, texto inválido rechazado.

### P089 · Leer el último release
📁 `core/update/ReleaseInfo.{h,cpp}`
▶ Interpretar JSON de GitHub «latest»: ignorar borrador y prerelease; asset `*-win64.zip` sin rutas; huella de `digest` o del asset `.sha256`.
✔ Pruebas con JSON grabados (válido, borrador, sin huella → no instalable).

### P090 · Direcciones permitidas
📁 `core/update/UrlPolicy.{h,cpp}`
▶ Solo https hacia `api.github.com`, `github.com`/`objects.githubusercontent.com`/`release-assets.githubusercontent.com` para `kgencuadre/tethersession-releases`; validar también cada redirección.
✔ Pruebas de dominios parecidos y redirección externa.

### P091 · Comprobar actualizaciones
📁 `core/update/UpdateChecker.{h,cpp}`
▶ A los 10 s de abrir y cada 6 h; variable `TETHERSTUDIO_NO_UPDATE` lo apaga; solo Windows (en pruebas, forzable); sin datos del usuario en la petición.
✔ Con servidor local de prueba.

### P092 · Descargar con límite
📁 `core/update/Downloader.{h,cpp}`
▶ Progreso, máx. 500 MB, a `update/*.part`, verificar SHA-256 y renombrar.
✔ Huella falsa → borrado y error.

### P093 · Descomprimir con seguridad
📁 `core/update/Unzip.{h,cpp}`
▶ Listar con `System32\tar.exe -tf` (ruta absoluta); rechazar rutas absolutas o `..`; extraer; localizar `tetherstudio.exe` en la raíz o en una sola carpeta.
✔ Pruebas de lista hostil (en Mac con `/usr/bin/tar`).

### P094 · Plan de instalación
📁 `core/update/InstallPlan.{h,cpp}`
▶ CAP-98: carpeta no escribible o datos dentro de la app → solo abrir la página de descarga.
✔ Pruebas.

### P095 · Instalador: copia de seguridad
📁 `tools/tetherstudio-update/{main.cpp,installer.cpp}`
▶ Ejecutable aparte (se copia a `update/` antes de usarse): esperar a que cierre la app, volver a verificar SHA-256, copiar la carpeta a `update-backup/`, registrar en `logs/update.log`.
✔ Prueba de la lógica con carpetas temporales.

### P096 · Instalador: instalar y confirmar
📁 `installer.cpp`
▶ Copiar encima, abrir la nueva, esperar `update-launch-ok` 45 s; si no llega, restaurar la copia y abrir la anterior.
✔ Pruebas: éxito y restauración (con ejecutable falso).

### P097 · Confirmación de arranque
📁 `src/app/main.cpp`
▶ MIG-02: en Windows, 3 s después de abrir bien, crear vacío `%LOCALAPPDATA%\TetherStudio\update-launch-ok`.
✔ Prueba de la ruta y del retardo.

### P098 · Aviso «Actualizar a X»
📁 `src/app/UpdateController.{h,cpp}`, `HomePage.qml`
▶ Botón junto al engranaje; **nunca durante una sesión**; confirmación y progreso.
✔ Prueba: con sesión abierta no aparece.

### P099 · Empaquetar el instalador
📁 `packaging/windows/cross-zip.sh`
▶ Incluir `tetherstudio-update.exe`; generar `<zip>.sha256`; nombre `TetherStudio-<ver>-win64.zip`; exe llamado `tetherstudio.exe` en la raíz o carpeta única; contiene `Qt6Core.dll`.
✔ Guion `packaging/windows/check-zip.sh` verifica MIG-01.

### P100 · Archivos sobrantes
📁 `packaging/windows/{qt.conf,cross-zip.sh}`
▶ MIG-03: complementos y QML en carpetas propias (`tsplugins/`, `tsqml/`) para no cargar restos; en el primer arranque, avisar de sobrantes y ofrecer instalación limpia.
✔ Prueba: con una DLL vieja en `platforms/`, no se usa.

### P101 · 🙋 Muestras de la app anterior
▶ Pedir una carpeta de sesión de `Imágenes\TetherSession` (copia sin fotos privadas) y la exportación del registro `HKCU\Software\TetherStudio\TetherSession`.
✔ Muestras en `tests/data/legacy/` (sin datos personales).

### P102 · Leer sesiones antiguas
📁 `core/session/SessionStore.{h,cpp}`
▶ Admitir sesiones con fotos en la raíz de la carpeta (sin `photos/`); `photosDir` según el caso; conservar claves desconocidas.
✔ Las muestras abren con elegidas y estrellas intactas.

### P103 · Listar la carpeta antigua
📁 `AppControllerSession.cpp`, `AppControllerPrefs.cpp`
▶ MIG-04: además de la raíz propia, `<Imágenes>/TetherSession`; marcarlas como antiguas.
✔ Prueba con dos raíces.

### P104 · Importar perfiles antiguos
📁 `src/app/LegacyImport.{h,cpp}`
▶ MIG-06, anexo 2: leer `studio/profiles` (JSON), activo, fijadas y esquinas una sola vez; validar con `StudioProfile::fromMap`.
✔ Prueba con `.ini` equivalente.

### P105 · UUID v5 de Windows
📁 `SyncSidecar.cpp`
▶ 🙋 Si el usuario da el espacio de nombres (o un par sesión/id), calcular el mismo id; si no, mantener lo actual y anotar.
✔ Prueba o decisión.

### P106 · 🙋 Ensayo completo de migración
▶ En un PC de prueba: instalar 0.6.x, simular el release con servidor local o carpeta (sin publicar), actualizar y verificar sesiones y ajustes; probar la restauración.
✔ MIG-01 a MIG-05 comprobados.

### P107 · 🙋 Publicación
▶ Preparar notas (MIG-07) y preguntar **expresamente** si publicar en el repo de binarios. Si no, dejar listo y anotar.
✔ Decisión anotada.

### P108 · Revisión de cierre V1.2
▶ `ecc:security-reviewer` sobre descarga, descompresión e instalador.
✔ `./comprobar.sh` y `asan` verdes.

### P109 · ⛔ Puerta V1.2
📁 `docs/informes/V12.md`
▶ Versión 1.2.0, `./empaquetar.sh`, informe.
✔ El usuario aprueba seguir.
