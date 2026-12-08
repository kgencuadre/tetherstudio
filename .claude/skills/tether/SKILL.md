---
name: tether
description: Continúa el desarrollo de TetherStudio (carpeta TetherOpen) ejecutando el siguiente paso pendiente de su plan, leyendo solo lo necesario. Usar cuando el usuario escriba /tether, «tether», «continúa Tether», o «paso» / «siguiente paso» al trabajar en TetherOpen, también justo después de /clear. No es para Motor2D.
argument-hint: "[cantidad | version | ver | estado | P045]"
---

# Siguiente paso de TetherStudio

Argumento recibido: `$ARGUMENTS`

| Argumento | Qué hacer |
|---|---|
| (vacío) | Ejecutar **un** paso |
| un número, p. ej. `5` | Ejecutar hasta ese número de pasos, sin pasar del final de la versión |
| `version` | Ejecutar hasta la puerta de la versión en curso |
| `ver` | Solo explicar cuál es el siguiente paso. No cambiar nada |
| `estado` | Solo mostrar el avance (`paso.sh estado`). No cambiar nada |
| un paso, p. ej. `P045` | Ejecutar ese paso; si hay anteriores sin hacer de los que depende, avisar antes |

Proyecto: la carpeta que contiene esta skill (`${CLAUDE_SKILL_DIR}/../../..`,
siguiendo el enlace si lo es). Todas las órdenes se ejecutan desde esa carpeta.

## 1. Orientarse (sin leer el plan entero)

```bash
cd -P "${CLAUDE_SKILL_DIR}/../../.." && ./paso.sh && git status --short
```

La salida trae el avance, la cabecera de la versión, el bloque del paso y las interfaces
que cita. Con un id (`./paso.sh P045`) muestra ese paso.

- Leer las reglas de `CLAUDE.md` del proyecto si no están ya cargadas.
- Leer **solo** lo que pida «Lee antes» (`./paso.sh seccion X`) o el propio paso. No
  abrir otras versiones.
- Para ubicar código: `./paso.sh mapa <texto>`, antes de buscar a ciegas.
- Cambios sin commit suelen ser un paso a medias: revisarlos y terminarlos, **no
  descartarlos**. Si solo son archivos del plan, entran en P001.
- Mirar `docs/BLOQUEOS.md` si existe. Si bloquea este paso, explicarlo antes de seguir.

## 2. Ejecutar cada paso

1. Registrar el plan en la lista de tareas.
2. Comprobar que lo pedido no exista ya. Si existe y cumple el ✔, marcarlo («ya estaba»).
3. Si el paso produce código: escribir primero la prueba y verla fallar.
4. Implementar solo lo que pide ▶. Nada más.
5. Comprobar ✔ **ejecutándolo** (`./comprobar.sh` desde que exista; antes, `cmake --build
   build` y `ctest --test-dir build`). Tras un cambio visual, mirar la captura.
6. `./paso.sh hecho P045`.
7. Commit local en `main` con los archivos del paso y `PROGRESS.md`: `P045: mensaje corto`.
8. Para el siguiente, volver a ejecutar `./paso.sh`.

## 3. Cuándo detenerse

- Al completar lo que pide el argumento.
- En un paso 🙋: preguntar y esperar (decisión, cámara, permiso, cuenta). Antes de pedir
  disparos, confirmar que la escucha está activa.
- En una ⛔ puerta: enseñar el resultado y **esperar** al usuario.
- Ante un bloqueo: anotarlo en `docs/BLOQUEOS.md` y avisar. No marcar el paso ni debilitar
  la prueba.
- Si hay que cambiar una decisión cerrada (`./paso.sh seccion A`): preguntar.

## 4. Reglas fijas

- Hablar al usuario **en español**, incluidas preguntas, botones y listas de tareas.
- **Sala limpia**: no leer `../TetherStudio`, `../TetherSession-linux`,
  `~/Developer/ThirdParty/CrSDK*`, `/Volumes/WD` ni software de Sony.
- Nada se sube ni se publica sin orden expresa: sin push, CI, releases ni etiquetas.
- Pedir permiso antes de instalar o descargar algo.
- `../Tether` es el plan reemplazado: no usarlo.
- Revisores y subagentes solo en los pasos «Revisión de cierre».

## 5. Antes de terminar

- Si cambió código de la app: compilar **y empaquetar** Mac y Windows (`./empaquetar.sh`;
  mientras no exista, `packaging/macos/make-app.sh` y `packaging/windows/cross-zip.sh`).
- Informe breve: qué pasos quedaron hechos, cómo se comprobaron (con lo que falló o no se
  pudo probar, p. ej. solo en Mac), cuál es el siguiente, y recordar que puede usar
  `/clear` y escribir `/tether`.
