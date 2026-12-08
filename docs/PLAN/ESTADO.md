# Estado de partida (30-nov-2026, commit `f555380`)

Comprobado ese día: compila sin avisos en la Mac y pasan las **35 de 35** pruebas de
`ctest`. No se volvió a compilar para Windows ni a probar con la cámara.

## Hecho (según el código y los informes; no se rehace)

| Área | Dónde se ve |
|---|---|
| Sesiones, `session.json` v2, `sync.json`, revisión y exportación | `src/core/{session,export}` |
| Cámara USB, carpeta, demostración, hilo, reconexión y cola de guardado | `src/core/camera`; informes f0, f1, f3 |
| Galería, visor, selección, comparar, deshacer, filtros | `src/app`; `docs/PARIDAD-WINDOWS.md` |
| Inicio, perfiles, Ajustes, paquetes, modo cliente, visor de cliente, Taildrop | `docs/ESTADO-PARTE-A.md` |
| Wi-Fi (SSDP y PTP/IP) y varias cámaras (M1, M2, M3) | informe f5; `docs/PLAN-MULTICAMARA.md` |
| Sesiones por perfil | `docs/PLAN-WINDOWS-Y-ESTUDIO.md`, parte 4 |
| Paquete de Mac y ZIP de Windows por compilación cruzada | `packaging/` |

## Falta (buscado en el código y no encontrado, o anotado como pendiente)

| Qué | Pasos del plan |
|---|---|
| Archivos muy largos: `AppController.cpp` 1264, `GalleryPage.qml` 719, `ViewerPage.qml` 546 | V0.2 |
| Guiones de comprobación y empaquetado; canal de desarrollo separado | V0.2 |
| Cámara de origen en cada foto y aviso de nombre repetido (M4) | V0.3 |
| Asignar perfil a sesiones antiguas; CAP-06 por decidir; aviso de CAP-56 | V0.3 |
| Nombres de Windows para tipo y maquillaje; `.tetherprofile` entre versiones | V0.3 |
| Probar recuperación tras corte y cortes por Wi-Fi | V0.3 |
| LGPL-3.0, guía y detección de WinUSB, icono y rutas largas en Windows | V1.0 |
| AppImage de Linux; pruebas reales en Windows y en el estudio (W1–W4, M6) | V1.0 |
| Equipos conectados por Tailscale (T1–T4) | V1.1 |
| Actualizador y paso desde la app anterior (CAP-95–99, MIG-01–07) | V1.2 |
| Central, subida, Sala web, Consola, AWS, copias y privacidad (RED-01–53) | V1.3 – V2.0 |

La sincronización automática de GitHub (`.github/workflows/ci.yml`) está solo en arranque
manual y no se usa.
