# V1.5 · Sala: la app web del cliente (P172–P208)

**Entrega:** el cliente ve y elige su sesión en un kiosco, tablet o móvil.
**Lee antes:** `docs/ESPECIFICACION-FUNCIONAL.md` §C4; `./paso.sh seccion G` e `I`.
**Código:** `web/` (Vite + React + TypeScript estricto, sin scripts de terceros en
producción). Pruebas Vitest; `comprobar.sh web` corre lint, tipos y pruebas.

### P172 · 🙋 Acceso del cliente (Q3)
▶ Preguntar duración y si puede volver (recomendado: 7 días, 48 h tras enviar, revocable).
✔ Decisión anotada.

### P173 · Códigos de acceso
📁 `central/sql/004_access.sql`, `repo/Access.{h,cpp}`
▶ Código de 6 dígitos (solo hash), caducidad, revocado, intentos; token largo para puestos.
✔ Pruebas.

### P174 · Crear y revocar
📁 `central/routes/Access.cpp`
▶ `POST/DELETE /sessions/{sid}/access`; auditar.
✔ Pruebas de permisos.

### P175 · Entrar y salir de Sala
📁 `central/routes/Sala.{h,cpp}`
▶ RED-30: `enter` con límite de intentos y bloqueo; cookie limitada a esa sesión; `leave` la invalida; auditar.
✔ Fuerza bruta bloqueada; código caducado falla.

### P176 · Enviar y reabrir
📁 `routes/Sala.cpp`
▶ `submit` bloquea y acorta caducidad a 48 h; `reopen`.
✔ Pruebas.

### P177 · 🙋 Proyecto web
📁 `web/{package.json,vite.config.ts,tsconfig.json,index.html,src/main.tsx}`
▶ Pedir permiso para instalar dependencias (pnpm). React, Vite, Vitest, ESLint; versiones fijadas.
✔ `pnpm --dir web build` verde.

### P178 · comprobar.sh web
📁 `comprobar.sh`
▶ Subcomando `web`: lint, `tsc --noEmit`, `vitest run`.
✔ Sale 0.

### P179 · Tipos de la API
📁 `web/src/api/types.ts`, `schema.ts`
▶ Tipos y validación en tiempo de ejecución de cada respuesta (zod).
✔ Respuestas inválidas rechazadas.

### P180 · Cliente HTTP
📁 `web/src/api/client.ts`
▶ Sobre, errores con mensaje en español, CSRF, tiempos máximos.
✔ Pruebas con `fetch` falso.

### P181 · Estado de la sesión
📁 `web/src/state/session.ts`
▶ Estado inmutable: fotos y registros; aplicar cambios con la misma regla HLC que C++ (vectores de prueba compartidos en `tests/data/hlc-casos.json`).
✔ Mismos resultados en C++ y TS.

### P182 · En vivo
📁 `web/src/api/live.ts`
▶ WebSocket con reconexión y recuperación por `since`.
✔ Pruebas.

### P183 · Cola de cambios del cliente
📁 `web/src/state/outbox.ts`
▶ Optimista, reintenta sin red, vuelve atrás si 409.
✔ Pruebas.

### P184 · Tema desde el perfil
📁 `web/src/theme/*`
▶ Variables CSS (acento, fuentes OFL servidas por Central, logo).
✔ Cambia con el perfil.

### P185 · Pantalla del código
📁 `web/src/screens/Enter.tsx`
▶ Teclado numérico ≥ 48 px, bloqueo y errores claros; sin autocompletar.
✔ Pruebas.

### P186 · Hoja de contactos
📁 `web/src/screens/Gallery.tsx`, `components/Grid.tsx`
▶ Rejilla 3:2 virtualizada, foto entera, esquinas, número y marcas.
✔ 3000 fotos: solo se montan las visibles.

### P187 · Carga de imágenes
📁 `components/Thumb.tsx`
▶ 1024 en rejilla, 2048 en visor, cancelación y precarga vecinas.
✔ Pruebas.

### P188 · Filtros
📁 `components/Filters.tsx`
▶ Todas · Elegidas · ★1…★5 con recuentos y mensajes vacíos.
✔ Pruebas.

### P189 · Elegir y estrellas
📁 `components/Actions.tsx`
▶ Misma regla (misma estrella quita), capa cliente.
✔ Pruebas.

### P190 · Visor
📁 `screens/Viewer.tsx`
▶ Pantalla completa, flechas, deslizar, tira.
✔ Pruebas.

### P191 · Zoom táctil
📁 `components/Zoom.tsx`
▶ Pellizco, doble toque 2,5×, límites, hacia el punto.
✔ Pruebas de la matemática de zoom.

### P192 · Última en vivo
📁 `state/session.ts`, `screens/Viewer.tsx`
▶ Seguir la última si está activo, sin romper el zoom si no.
✔ Pruebas.

### P193 · Paquete y cuenta
📁 `components/DealPill.tsx`
▶ Cápsula con la misma cuenta (vectores compartidos con `Pricing`); sin precios si el perfil los oculta.
✔ Mismos totales que C++.

### P194 · Enviar selección
📁 `screens/Submit.tsx`
▶ Resumen, confirmar, bloquear y mensaje final.
✔ Pruebas.

### P195 · Teclado y accesibilidad
▶ Atajos de `01 §H` que apliquen, foco visible, contraste AA, «reducir movimiento».
✔ Pruebas y revisión.

### P196 · Kiosco: inactividad
📁 `web/src/kiosk/idle.ts`
▶ RED-33: 3 min → `leave`, borrar estado, volver al código.
✔ Pruebas con reloj falso.

### P197 · Kiosco: sin rastro
▶ `no-store`, sin service worker de fotos, sin clic derecho ni arrastre ni descarga; borrar historial interno.
✔ Prueba de cabeceras.

### P198 · Puesto de sala
📁 `screens/Room.tsx`
▶ Emparejar una vez, esperar «Enviar a Sala» y abrir solo.
✔ Prueba.

### P199 · Marca de agua
📁 `central/blobs/Previews.cpp`
▶ Opcional por perfil, aplicada en el servidor a las previas de sala.
✔ Prueba de píxeles.

### P200 · Servir la web
📁 `central/routes/Static.{h,cpp}`
▶ Archivos de `web/dist` con lista fija, CSP estricta sin `unsafe-inline`, SPA fallback, sin salir de la carpeta.
✔ Pruebas de rutas hostiles.

### P201 · Instalable
📁 `web/public/manifest.webmanifest`
▶ App instalable con iconos propios.
✔ Validado.

### P202 · 🙋 Pruebas de navegador
▶ Pedir permiso para descargar Playwright y navegadores.
✔ Instalado o bloqueo anotado.

### P203 · e2e del cliente
📁 `web/e2e/sala.spec.ts`
▶ Central temporal con datos demo: entrar, elegir, estrellas, enviar.
✔ Verde en Chromium y WebKit.

### P204 · e2e en vivo
📁 `web/e2e/live.spec.ts`
▶ Captura simulada sube y la Sala lo muestra en < 2 s; y al revés.
✔ Verde.

### P205 · Rendimiento con 3000
▶ Medir carga, memoria y desplazamiento.
✔ Sin tirones; cifras anotadas.

### P206 · 🙋 Dispositivos reales
▶ iPad (Safari), kiosco (Chrome/Edge) y móvil.
✔ Resultado por equipo.

### P207 · Revisión de cierre V1.5
▶ `ecc:security-reviewer`, `ecc:react-reviewer` y `ecc:a11y-architect`.
✔ `./comprobar.sh` y `./comprobar.sh web` verdes.

### P208 · ⛔ Puerta V1.5
📁 `docs/informes/V15.md`
▶ Paquetes y Central con la web; informe.
✔ El usuario aprueba seguir.
