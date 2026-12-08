# V2.0 · Copias, privacidad, seguridad y entrega final (100 %) (P247–P273)

**Entrega:** producto completo, con copias probadas, retención, avisos legales,
instaladores y documentación.
**Lee antes:** `docs/ESPECIFICACION-FUNCIONAL.md` §C6 y §D.

### P247 · Copia de la base
📁 `central/backup/Backup.{h,cpp}`
▶ Diaria con `VACUUM INTO`, 30 copias, verificar `integrity_check`.
✔ Pruebas.

### P248 · Espejo de fotos
📁 `backup/Backup.cpp`
▶ RED-50: espejo incremental a otra carpeta o disco; informe en estado.
✔ Pruebas.

### P249 · Restaurar
📁 `central/main.cpp`
▶ `--restore <copia> --data <vacía>`; nunca sobre datos existentes.
✔ Restaurar y comparar huellas.

### P250 · 🙋 Copias del sistema
▶ Time Machine en el iMac e instantáneas diarias en AWS (las activa el usuario).
✔ Confirmado y una restauración ensayada.

### P251 · 🙋 Datos personales (Q9)
▶ Preguntar responsable, plazos y texto de consentimiento (recomendar revisión legal; Leyes 19.628 y 21.719).
✔ Respuestas anotadas.

### P252 · Retención
📁 `central/retention/Retention.{h,cpp}`
▶ RED-51: por perfil, borrar JPG N días tras entregada (90); estado purgada; auditar cada borrado; códigos caducados; auditoría 1 año. Simulación `--dry-run`.
✔ Pruebas con reloj inyectado.

### P253 · Retención en la Consola
📁 `console/Retention.tsx`
▶ Ver plazos y próximos borrados; pausar una sesión.
✔ Pruebas.

### P254 · Retención replicada
📁 `replica/Apply.cpp`
▶ El borrado llega al otro nodo y no resucita.
✔ Pruebas con dos nodos.

### P255 · Aviso de privacidad
📁 `web/src/screens/Privacy.tsx`, `docs/PRIVACIDAD.md`
▶ RED-52: texto aprobado, incluye almacenamiento fuera de Chile; aceptación registrada.
✔ Visible antes de ver fotos.

### P256 · Registros limpios
📁 `tests/central/tst_logs.cpp`
▶ RED-53: ejecutar todos los flujos y buscar nombres, códigos y tokens en los registros.
✔ 0 apariciones.

### P257 · 🙋 Cifrado de discos
▶ FileVault en el iMac y volumen cifrado en AWS.
✔ Confirmado.

### P258 · Cabeceras y límites finales
▶ Revisar RED-42: cookies, CSRF, CSP, límites de tasa y tamaño en cada ruta.
✔ Prueba que recorre todas las rutas.

### P259 · Fuzz de entradas
📁 `tests/fuzz/`
▶ JSON de sesión, sync, perfil, API y TIFF con mutaciones (semilla fija, 100 000 casos) bajo ASan.
✔ Sin fallos.

### P260 · Dependencias
▶ `pnpm audit` y versiones de Qt, libgphoto2 y libexif revisadas.
✔ Sin críticas abiertas.

### P261 · Auditoría de seguridad
▶ `ecc:security-reviewer` sobre red, Central, web, actualizador y modo cliente; corregir CRÍTICO y ALTO.
✔ Informe en `docs/SEGURIDAD.md`.

### P262 · Licencias finales
📁 `THIRD_PARTY.md`
▶ Incluir dependencias web y de Central; avisos visibles en la app y la web.
✔ Completo.

### P263 · 🙋 Firma y notarización en Mac
▶ Requiere cuenta Apple Developer del usuario (credenciales en el llavero, nunca en el repo).
✔ `spctl -a` aceptado, o decisión de seguir sin firma.

### P264 · 🙋 Firma de releases en Windows
▶ CAP-99: elegir certificado o firma separada verificada por el actualizador; implementar con pasos `P…a` si se aprueba.
✔ Decisión anotada.

### P265 · Manual de uso
📁 `docs/MANUAL.md`
▶ Fotógrafo, cliente, administrador; en español y con capturas.
✔ El usuario lo revisa.

### P266 · Manual de operación
📁 `docs/OPERACION.md`
▶ Instalar, actualizar, copias, restaurar, caídas, revocar equipos.
✔ Ensayado un punto de cada sección.

### P267 · Carga
▶ 3 estaciones subiendo 3000 fotos y 2 salas a la vez contra el iMac.
✔ Sin errores; cifras anotadas.

### P268 · Regresión completa
▶ `./comprobar.sh`, `asan`, `web`, e2e, `--bench`, cobertura ≥ 80 %.
✔ Todo verde.

### P269 · Auditoría de requisitos
📁 `docs/ESTADO-FINAL.md`
▶ Tabla CAP, MIG, RED y decisiones Q con estado y prueba.
✔ Nada sin estado; pendientes aceptados por el usuario.

### P270 · Versión 2.0.0
📁 `CMakeLists.txt`, `web/package.json`, `docs/NOTAS-2.0.md`
▶ Una sola versión para todo el producto (Q15).
✔ Todos los componentes dicen 2.0.0.

### P271 · Paquetes finales
▶ `./empaquetar.sh`, paquete de Central (Mac y Linux) y web; SHA-256.
✔ Instalados desde cero y funcionando.

### P272 · 🙋 Prueba general en el estudio
▶ Un día de trabajo: dos puestos, cámaras, sala, consola, caída de un nodo.
✔ Resultado por caso.

### P273 · ⛔ Puerta final (100 %)
📁 `docs/informes/FINAL.md`
▶ Informe final. Publicar solo si el usuario lo pide.
✔ El usuario da el producto por terminado.
