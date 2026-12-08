# V1.7 · Segundo nodo en AWS y réplica (P228–P246)

**Entrega:** todo funciona aunque el iMac esté apagado o el estudio sin internet
(RED-20 a RED-24).
**Lee antes:** `docs/ESPECIFICACION-FUNCIONAL.md` §C3.
**Regla:** crear cuentas, recursos con costo o claves lo hace el usuario; el agente
prepara guiones y pide confirmación.

### P228 · Identidad de nodo
📁 `central/Config.cpp`, `sql/005_replica.sql`
▶ `nodeId`, `peers(url,token,last_seq)`; `changes.node` de origen.
✔ Migración y pruebas.

### P229 · Autenticación entre nodos
📁 `central/routes/Replica.{h,cpp}`
▶ Rol `node` con token propio; solo rutas de réplica.
✔ Pruebas.

### P230 · Feed de réplica
📁 `routes/Replica.cpp`
▶ `GET /replica/feed?since=` con cambios de filas (usuarios, equipos, sesiones, fotos, registros, accesos) ordenados por secuencia.
✔ Pruebas.

### P231 · Registrar todo cambio replicable
📁 `central/repo/*`, `sql/006_feed.sql`
▶ Tabla `feed` alimentada en la misma transacción.
✔ Cada escritura aparece una vez.

### P232 · Aplicar el feed
📁 `central/replica/Apply.{h,cpp}`
▶ Idempotente; registros por HLC; resto «último gana» por marca; sin eco al origen.
✔ Orden aleatorio converge.

### P233 · Réplica de archivos
📁 `central/replica/Blobs.{h,cpp}`
▶ Pedir blobs ausentes por huella, reanudables, verificados.
✔ Corte y reanudación.

### P234 · Bucle de réplica
📁 `central/replica/Replicator.{h,cpp}`
▶ Continuo en ambos sentidos, espera creciente, límite de ancho de banda opcional (RED-22).
✔ Dos nodos locales convergen.

### P235 · Elección de nodo en Captura
📁 `core/network/NodeSelector.{h,cpp}`
▶ RED-21: iMac si `health` responde en 2 s; si no AWS; revisar cada 30 s sin perder cola ni `since` (por nodo).
✔ Pruebas apagando un nodo.

### P236 · Elección de nodo en la Sala
📁 `web/src/api/nodes.ts`
▶ Misma regla y CORS limitado a los dos orígenes; cookie por nodo.
✔ e2e con caída.

### P237 · Casos de caída
📁 `tests/central/tst_failover.cpp`
▶ RED-23: iMac apagado; sin internet; ambos caídos.
✔ Ningún cambio ni foto perdidos.

### P238 · Estado de ambos nodos
📁 `console/Status.tsx`
▶ Retraso de réplica y última sincronía.
✔ Pruebas.

### P239 · Compilar Central para Linux
📁 `packaging/central/{build-linux.sh,central.service}`
▶ Debian 13 ARM64 (Qt 6.8 con httpserver): dependencias, compilar `TETHERSTUDIO_CENTRAL` sin cámara, usuario sin privilegios, unidad systemd endurecida.
✔ `bash -n` y `systemd-analyze verify` en la máquina.

### P240 · 🙋 Cuenta de AWS
📁 `docs/aws/CUENTA.md`
▶ RED-24: guía para el usuario: cuenta independiente, MFA en raíz, usuario sin raíz, alerta de gasto, CloudTrail.
✔ El usuario confirma cada punto.

### P241 · Guion de infraestructura
📁 `packaging/aws/provision.sh`
▶ Región `sa-east-1`, `t4g.small`, disco cifrado 50 GB, grupo de seguridad **sin entrada**, sin claves en el repo; modo `--dry-run` por defecto.
✔ Revisión del plan con el usuario.

### P242 · 🙋 Crear el nodo
▶ Mostrar costo estimado y recursos; el usuario ejecuta o aprueba.
✔ Máquina en marcha y accesible solo por Tailscale.

### P243 · 🙋 Instalar Central en AWS
▶ Tailscale, compilar, `tailscale serve`, emparejar los dos nodos.
✔ `health` por HTTPS y réplica inicial completa.

### P244 · 🙋 Ensayo real de caídas
▶ Apagar el iMac en una sesión; cortar internet del estudio.
✔ Resultado por caso.

### P245 · Revisión de cierre V1.7
▶ `ecc:security-reviewer` (réplica, red, guiones).
✔ Todo verde.

### P246 · ⛔ Puerta V1.7
📁 `docs/informes/V17.md`
▶ Informe con costo real.
✔ El usuario aprueba seguir.
