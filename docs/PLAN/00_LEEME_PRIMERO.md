# 00 · Léeme primero

Plan para llevar **la app que ya existe** hasta el 100 %: cerrar lo pendiente de captura,
dejarla probada en el estudio y construir lo que falta (equipos conectados, actualizador,
Central, Sala web, Consola y AWS). Lo que ya está hecho no se repite: ver
[ESTADO.md](ESTADO.md).

## 1. Cómo se usa

1. Abrir un chat nuevo o escribir `/clear`.
2. Escribir `/tether` (o `/tether 5`, `/tether version`, `/tether ver`, `/tether estado`).
3. Al terminar, repetir. El siguiente retoma solo.

El protocolo completo está en la skill `.claude/skills/tether/SKILL.md`.

El agente no necesita leer este archivo: `./paso.sh` imprime el paso, la cabecera de su
versión y las interfaces que cita.

| Orden | Para qué |
|---|---|
| `./paso.sh` | Siguiente paso pendiente |
| `./paso.sh P012` | Un paso concreto |
| `./paso.sh hecho P012` | Marcarlo y ver el siguiente |
| `./paso.sh estado` | Avance por versión |
| `./paso.sh seccion E` | Una sección de `01` |
| `./paso.sh mapa cámara` | Qué archivos hay, cuánto miden y para qué son |

## 2. Qué documento manda

1. Lo que pida el usuario en el chat.
2. `../../CLAUDE.md` y `01_TIPOS_Y_CONVENCIONES.md`.
3. El paso de la versión en curso.
4. `../ESPECIFICACION-FUNCIONAL.md` (requisitos CAP, MIG, RED).

## 3. Formato de un paso

```
### P012 · Título
📁 archivos que se crean o cambian
📄 interfaces existentes que conviene leer
▶ qué hacer
✔ cómo se comprueba
```

- `🙋` en el título: necesita al usuario (decisión, cámara, permiso, cuenta). Parar y
  preguntar.
- `⛔ Puerta`: fin de versión. No pasar a la siguiente sin su visto bueno.
- Un paso termina **solo** si su ✔ se cumplió ejecutándolo.
- Antes de crear algo, comprobar con `./paso.sh mapa` o una búsqueda que no exista ya. Si
  ya existe y cumple el ✔, marcarlo y anotar «ya estaba» en el commit.

## 4. Cambios al plan

- Los números no se reutilizan. Paso intermedio: `P012a` (añadirlo también a
  `PROGRESS.md`).
- Cambiar una decisión de `01 §A` requiere preguntar. Anotar en `../DECISIONES.md`.

## 5. Versiones

<!-- TABLA -->

| Archivo | Versión | Pasos | Avance al cerrar |
|---|---|---|---|
| `V01_orden.md` | V0.2 · Preparar y ordenar el código | P001–P019 (19) | 6 % |
| `V02_pendientes.md` | V0.3 · Pendientes de captura | P020–P038 (19) | 14 % |
| `V03_estudio.md` | V1.0 · Captura lista para el estudio | P039–P059 (21) | 21 % |
| `V04_equipos_tailscale.md` | V1.1 · Equipos del estudio conectados por Tailscale | P060–P087 (28) | 32 % |
| `V05_actualizar_migrar.md` | V1.2 · Actualización automática y paso desde la app anterior (Windows) | P088–P109 (22) | 39 % |
| `V06_central.md` | V1.3 · Central: el servidor del estudio | P110–P148 (39) | 52 % |
| `V07_subida_sync.md` | V1.4 · Subida desde Captura y sincronización | P149–P171 (23) | 60 % |
| `V08_sala_web.md` | V1.5 · Sala: la app web del cliente | P172–P208 (37) | 72 % |
| `V09_consola.md` | V1.6 · Consola | P209–P227 (19) | 78 % |
| `V10_nodo_aws.md` | V1.7 · Segundo nodo en AWS y réplica | P228–P246 (19) | 84 % |
| `V11_cierre.md` | V2.0 · Copias, privacidad, seguridad y entrega final (100 %) | P247–P273 (27) | 93 % |
| `V04b_telegram.md` | V1.1b · Sincronización por Telegram (en pausa, al final) | P274–P289 (20) | 100 % |
| `V12_mosaico_rostro.md` | V2.1 · Mosaico que respeta el rostro (después de la 2.0) | P290–P294 (5) | — |

Total: **294 pasos** (más los intermedios como `P035a`).
