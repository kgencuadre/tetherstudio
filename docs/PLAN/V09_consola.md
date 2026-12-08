# V1.6 · Consola (P209–P227)

**Entrega:** administración y vista de todas las sesiones desde el navegador (RED-40, 41).
**Lee antes:** `docs/ESPECIFICACION-FUNCIONAL.md` §C5; `./paso.sh seccion I`.

### P209 · 🙋 Visibilidad y entrega (Q6, Q11)
▶ Preguntar: ¿cada fotógrafo ve solo lo suyo?, ¿cuentas o la estación es la identidad?, ¿Central entrega archivos al cliente en esta versión? Recomendar: cuentas, ve lo suyo, sin entrega.
✔ Decisión anotada; ajustar `Policy` con pruebas.

### P210 · Rutas de usuarios
📁 `central/routes/Users.{h,cpp}`
▶ Solo admin: listar, crear, desactivar, cambiar contraseña; no quitar el último admin.
✔ Pruebas.

### P211 · Rutas de equipos
📁 `routes/Devices.cpp`
▶ Listar con última conexión, renombrar, revocar.
✔ Revocado deja de poder subir.

### P212 · Auditoría
📁 `routes/Audit.{h,cpp}`
▶ Lista paginada, solo admin; sin códigos ni nombres de archivos.
✔ Pruebas.

### P213 · Estado del nodo
📁 `routes/Status.{h,cpp}`
▶ Disco, cola, versión, última copia.
✔ Pruebas.

### P214 · Entrada de la Consola
📁 `web/src/console/Login.tsx`, enrutado `/admin`
▶ Carga separada del código de la Sala.
✔ Pruebas.

### P215 · Guardia de roles en la web
📁 `web/src/console/Guard.tsx`
▶ Ocultar lo no permitido (el servidor sigue decidiendo).
✔ Pruebas.

### P216 · Lista de sesiones
📁 `console/Sessions.tsx`
▶ Filtros estación, fotógrafo y fecha; estado; paginado.
✔ Pruebas.

### P217 · Ver como el cliente
📁 `console/SessionView.tsx`
▶ Reutiliza la galería de Sala en solo lectura, con ambas capas visibles.
✔ Pruebas.

### P218 · Capa del fotógrafo
📁 `console/SessionView.tsx`
▶ Marcar `photographerPicked` y estrellas.
✔ Pruebas.

### P219 · Códigos y reapertura
📁 `console/Access.tsx`
▶ Crear, revocar, reabrir selección.
✔ Pruebas.

### P220 · Cambiar estado
📁 `console/Lifecycle.tsx`
▶ Entregada y archivada con confirmación.
✔ Pruebas.

### P221 · Lista para el fotógrafo
📁 `console/Export.tsx`, `routes/Export.cpp`
▶ Descargar lista de nombres (misma lógica que `CategoryExport`, en el servidor).
✔ Igual que en Captura.

### P222 · Equipos
📁 `console/Devices.tsx`
▶ Código de emparejamiento, revocar.
✔ Pruebas.

### P223 · Usuarios
📁 `console/Users.tsx`
▶ Alta y baja.
✔ Pruebas.

### P224 · Estado y auditoría
📁 `console/Status.tsx`
▶ Ambos nodos (uno hasta V1.7).
✔ Pruebas.

### P225 · e2e de Consola
📁 `web/e2e/consola.spec.ts`
▶ Crear fotógrafo, emparejar estación, ver sesión, reabrir.
✔ Verde.

### P226 · Revisión de cierre V1.6
▶ `ecc:security-reviewer` (autorización de cada ruta) y `ecc:react-reviewer`.
✔ Todo verde; tabla ruta × rol probada.

### P227 · ⛔ Puerta V1.6
📁 `docs/informes/V16.md`
▶ Informe y demostración.
✔ El usuario aprueba seguir.
