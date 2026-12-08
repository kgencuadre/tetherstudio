# Especificación funcional · TetherStudio

> **Qué es este documento.** Describe **qué debe hacer** TetherStudio (antes
> TetherOpen): las funciones que hoy tiene la app anterior de Windows y que hay
> que traer, cómo pasar a los usuarios de esa app a esta, y cómo debe funcionar
> el «estudio en red» (servidor Central y Sala web). Es una especificación de
> comportamiento: **no contiene código**.
>
> **Sala limpia (ver [CLEAN-ROOM.md](CLEAN-ROOM.md)).** Se escribió mirando la
> app anterior desde fuera (pantallas, controles, resultados) y con las
> decisiones del dueño del estudio. No incluye nada del SDK de Sony ni de cómo
> la app anterior habla con la cámara. Quien implemente esto **no necesita ni
> debe** abrir los repositorios anteriores (`tetherstudio-sdk`,
> `tetherstudio-qt`): todo lo necesario está aquí. Las formas de los archivos
> del anexo (sesiones, ajustes, actualización) son formatos propios del
> estudio, no de Sony.
>
> Fecha: 28-nov-2026. Referencia visual: el recorrido con capturas de la app
> anterior que el dueño tiene en claude.ai («Recorrido TetherStudio Windows»).

**Cómo leer los requisitos.** Cada requisito tiene un código (`CAP-…`, `MIG-…`,
`RED-…`) y un criterio para darlo por cumplido. «Debe» es obligatorio,
«conviene» es recomendable. Parte de esto ya existe en TetherStudio; el primer
paso es comparar y marcar qué falta.

---

## Índice

- [A. Captura: funciones de escritorio](#a-captura-funciones-de-escritorio)
- [B. Paso desde la app anterior de Windows](#b-paso-desde-la-app-anterior-de-windows)
- [C. Estudio en red: Central, Sala y Consola](#c-estudio-en-red-central-sala-y-consola)
- [D. Decisiones del dueño y preguntas abiertas](#d-decisiones-del-dueño-y-preguntas-abiertas)
- [Anexo 1. Formato de sesión v1](#anexo-1-formato-de-sesión-v1)
- [Anexo 2. Ajustes de la app anterior](#anexo-2-ajustes-de-la-app-anterior)
- [Anexo 3. Atajos de teclado](#anexo-3-atajos-de-teclado)

---

## A. Captura: funciones de escritorio

La app de escritorio donde llegan las fotos. La usan dos personas a la vez: el
**fotógrafo** (dispara, gestiona) y el **cliente** (mira en grande, elige,
califica), a menudo en una pantalla táctil del estudio. Todo control que use el
cliente debe ser **cómodo con el dedo: 44 px de alto como mínimo**.

Términos que se usan en toda la especificación:

| Término | Significado |
|---|---|
| **Foto actual** | La que se ve en el panel y en el visor. Filete dorado en la hoja. |
| **Elegida** | Marca del **cliente**: «esta la quiero». Insignia dorada con check. |
| **Estrellas** | Calificación de 1 a 5 (0 = sin calificar). |
| **Seleccionada** | Marcada temporalmente para una acción en grupo (selección múltiple). No es «elegida» y no se guarda. Marca blanca. |
| **Última** | Modo en que cada foto nueva pasa a ser la actual sola. |

### A1. Inicio

| Código | Requisito | Cumplido cuando |
|---|---|---|
| CAP-01 | **Pantalla de dos mitades.** A la izquierda, un **mosaico vivo** de hasta 2 × 3 fotos de las sesiones anteriores (con menos fotos, las teselas crecen); arriba, el nombre de la sesión mostrada, cuántas fotos tiene y si son «con estrellas» o «elegidas». Encima del mosaico, el lema del estudio («Cada disparo, al instante.») y un subtítulo. A la derecha, el formulario. Ajustes permite apagar el **movimiento** o elegirlo (variado, acercar, recorrer, deslizar, girar) y ajustar el **espacio entre fotos** (0–40 px), el **margen con los bordes** (0–64 px) y las **esquinas redondas** (0–100 %), con los estilos Unido, Clásico, Abierto y Redondo. Valen para el equipo. | Sin sesiones, el mosaico muestra un fondo neutro y el lema. «Reducir movimiento» deja las fotos quietas. |
| CAP-02 | **Rotación del mosaico** cada 5 s, si está activada en Ajustes, cambiando de sesión mientras quede otra. Primero salen todas las fotos **con estrellas** (de más a menos) y después las **elegidas sin estrellas**; sin ninguna marca, una muestra de las sesiones recientes. Tocar o mover el ratón no la detiene; sí la ventana inactiva o tapada. | Con el ajuste desactivado, el mosaico no cambia de sesión. |
| CAP-03 | **Cabecera:** nombre del estudio (del perfil activo; sin perfil, «TetherStudio by Kg.Encuadre») y engranaje que abre Ajustes. | — |
| CAP-04 | **Paso 01 · Nombre del cliente.** Se usa como nombre de la carpeta de la sesión; los caracteres no válidos para un nombre de carpeta se sustituyen. | Un nombre con `/` o `:` crea una carpeta válida. |
| CAP-05 | **Paso 02 · Conexión:** selector de tres opciones: **USB**, **Wi-Fi** y **Prueba** (fotos generadas, sin cámara). Debajo, el estado de la cámara («Buscando cámaras…», «Conectada: modelo») y un botón para buscar otra vez. Para Wi-Fi: instrucciones breves de cómo preparar la cámara, emparejar la primera vez y conectar después, y un enlace «¿No aparece? Conectar por IP». Las cámaras ya emparejadas se recuerdan. | La interfaz nunca se congela mientras busca o conecta. |
| CAP-06 | **Paso 03 · Iniciar sesión:** botón principal, activo solo con nombre y conexión. Crea la carpeta y abre la galería. | — |
| CAP-07 | **Sesiones anteriores:** lista con miniatura, nombre, fecha y número de fotos. Una estrella fija una sesión arriba. Clic para abrirla. | Abrir una sesión con fotos elegidas muestra la galería filtrada por «Elegidas». |

### A2. Galería

| Código | Requisito | Cumplido cuando |
|---|---|---|
| CAP-10 | **Tres zonas:** cabecera, hoja de contactos con panel de información a la derecha, y barra inferior. | — |
| CAP-11 | **Cabecera** en dos filas, con el mismo alto en los dos módulos: al cambiar de módulo **nada se mueve**. Arriba, «EN VIVO · N FOTOS» con un punto que late mientras la foto actual es la última (con filtro: «N de M fotos»), el nombre de la sesión en grande y, a la derecha, las cámaras y **Sesión · Selección**. Abajo, en «Sesión»: **Última ↓** a la izquierda y tres botones redondos con icono a la derecha: **información**, **papelera** (sesión completa) y **✕** (terminar sesión). En «Selección»: el **panel de filtro** a la izquierda y la **cápsula del paquete** a la derecha, en dos líneas (nombre y elegidas de las incluidas; avance; lo que queda y lo que falta) para que se lea entera. El **candado** del modo cliente sale solo en «Selección», a la izquierda de las cámaras. | Con la ventana al mínimo, nada queda cortado. |
| CAP-12 | **Última** es un interruptor (dorado = activo; tecla `U`). Activo: cada foto nueva pasa a ser la actual, también con el visor abierto, para que el cliente vea cada disparo en grande. Desactivado: la foto actual no cambia y las nuevas solo se añaden a la hoja y a la tira del visor. Al activarlo salta a la última. Moverse a otra foto (en la hoja o en el visor) **no** lo apaga: solo el botón o `U`. Se recuerda. | Con el visor abierto y «Última» desactivado, una foto nueva no cambia lo que mira el cliente ni su zoom. |
| CAP-13 | **Celdas de la hoja de contactos:** marco 3:2 con fondo apenas distinto del de la página; **la foto entera dentro del marco**, centrada y sin recortar (las verticales quedan con bandas a los lados); esquinas redondeadas según Ajustes (CAP-81); debajo, «N.º 42 · 17:20» (número tomado del final del nombre del archivo, o la posición) y, si tiene, las estrellas pequeñas a la derecha. | Una foto vertical se ve completa, de la cabeza a los pies. |
| CAP-14 | **Marcas en la celda:** foto actual = filete dorado; elegida = insignia dorada con check en la esquina superior derecha **de la foto** (no del marco); seleccionada = círculo blanco con check arriba a la izquierda y filete blanco (CAP-31). Al pasar el ratón, filete tenue. | Las tres marcas se distinguen a la vez en una misma celda. |
| CAP-15 | **Clic** en una celda la hace actual. **Doble clic** abre el visor en esa foto. | — |
| CAP-16 | **Carga perezosa:** las miniaturas se decodifican en segundo plano y solo las que se ven; abrir una sesión de cientos de fotos no bloquea. | Abrir 500 fotos muestra la galería en menos de 1 s y se puede desplazar sin saltos. |
| CAP-17 | **Botón papelera** (cabecera): mueve la carpeta de la sesión completa a la papelera del sistema, con confirmación. **X**: termina la sesión (cierra la conexión con la cámara y vuelve al inicio), con confirmación; las fotos guardadas no se pierden. | — |
| CAP-18 | **Barra inferior.** A la izquierda, en «Selección»: estrellas de la foto actual y **Elegir / Elegida ✓**. A la derecha, en el mismo sitio en los dos módulos: **tamaño de miniaturas** (CAP-20), **Seleccionar varias** y un botón de ancho fijo: **Eliminar foto** en «Sesión» (solo con el panel cerrado) o **Exportar y enviar ↓** en «Selección». El visor se abre con Espacio o doble clic / doble toque. El texto de estado («Seleccionada 3 / 8 · 1 elegida · 2 valoradas») sale en ventanas anchas. | Con la ventana al mínimo, ningún botón queda cortado. |
| CAP-19 | **Filtro:** «Ambas» = elegidas **o** valoradas. Cambiar de filtro conserva la foto actual si sigue visible. Quitar la última marca de una foto con su filtro activo la saca de la vista. Con un filtro sin resultados, mensaje claro («No hay fotos elegidas») y pista de cambiar el filtro. | — |

### A3. Tamaño de las miniaturas

| Código | Requisito | Cumplido cuando |
|---|---|---|
| CAP-20 | **Deslizador** entre un icono de foto pequeño y uno grande: en la barra inferior, en el mismo sitio en los dos módulos. Fija el ancho deseado de celda (de 140 a 560 px; 250 por defecto). Las columnas se calculan con el espacio disponible y las celdas se estiran un poco para llenar la fila, sin hueco a la derecha. | — |
| CAP-21 | También con **Ctrl + rueda** sobre la hoja (un paso por «muesca» de rueda; un trackpad no salta al mínimo o al máximo) y **Ctrl + / Ctrl −**. | Un gesto de trackpad cambia el tamaño de forma gradual. |
| CAP-22 | Al cambiar de tamaño, la foto actual sigue a la vista. El tamaño se recuerda entre sesiones. | — |

### A4. Selección múltiple

| Código | Requisito | Cumplido cuando |
|---|---|---|
| CAP-30 | **Cómo se selecciona:** Ctrl + clic añade o quita una foto; Mayús + clic selecciona un rango desde la última tocada (o desde la actual); Ctrl + A, todas las visibles. Para el dedo: botón **Seleccionar varias** en la barra inferior; con él activo, cada toque marca o desmarca, y el doble toque no abre el visor. Un clic normal sin modificadores termina la selección y hace actual esa foto. | — |
| CAP-31 | **Aspecto:** en modo selección todas las celdas muestran un círculo vacío; las seleccionadas, círculo blanco relleno con check, velo claro y filete blanco. El dorado queda reservado para elegidas y foto actual. | — |
| CAP-32 | **Barra de acciones en grupo:** mientras hay fotos seleccionadas (o el modo está activo), la barra inferior se sustituye por: «N seleccionadas» (o «Toca las fotos para seleccionarlas»), **Todas**, **Elegir**, **Quitar elegida**, cinco estrellas, **Eliminar** y **Listo**. Las acciones se desactivan con 0 seleccionadas. | — |
| CAP-33 | **Estrellas en grupo:** pulsar N pone N a todas; si todas ya tenían N, se les quita. Las estrellas de la barra muestran el valor común, o vacías si difieren. | Seleccionar 4 fotos y pulsar 4★ guarda 4 en las 4. |
| CAP-34 | **Eliminar en grupo:** confirmación «¿Eliminar N fotos?» que dice que van a la papelera y se pueden recuperar. Si alguna no se puede mover (abierta en otro programa), se avisa con sus nombres y las demás sí se eliminan. | Eliminar 3 de 8 deja 5 en la sesión y 3 en la papelera. |
| CAP-35 | **Teclado con fotos seleccionadas:** 1–5, Intro (elegir todas, o quitar si ya lo estaban todas) y Supr actúan sobre el grupo; Esc termina. En modo selección sin ninguna seleccionada, esas teclas **no** actúan sobre la foto actual. | — |
| CAP-36 | **Solo lo visible:** una foto que el filtro oculta deja de estar seleccionada. Nunca se elimina ni se califica una foto que no se ve. Cambiar de sesión descarta la selección. | Con el filtro «Elegidas», quitar la elegida a todas no deja un contador de fotos invisibles. |

**Pantalla táctil:** todos los botones son cápsulas de al menos 44 px de alto; las opciones en línea van en un riel redondeado con la elegida resaltada; lo encendido («Última», «Elegida ✓») lleva borde y velo del color del perfil.

### A5. Panel de información

| Código | Requisito | Cumplido cuando |
|---|---|---|
| CAP-50 | **Contenido** (solo en «Sesión»): título «Información» con botón cerrar; miniatura de la foto actual (entera, con las esquinas de Ajustes); datos de la foto en filas separadas por líneas, con el valor a la derecha: exposición, apertura, ISO, distancia focal, lente, hora, dimensiones y tamaño del archivo («—» si falta). Sin estrellas ni elegidas: eso es de «Selección». | Funciona con JPG y con el JPEG incrustado de un RAW. |
| CAP-51 | **Botones** al pie, siempre a la vista, en cápsula con icono: **Mostrar en el Finder / explorador / carpeta** (según el sistema) y **Eliminar foto** (con confirmación). Exportar no está aquí: vive en **Exportar y enviar**. | — |
| CAP-52 | **Ancho ajustable:** se arrastra el borde izquierdo del panel (se ilumina con el color de acento al pasar). Entre 280 y 620 px. La miniatura crece con el panel; la hoja recalcula las columnas. El ancho se recuerda **exactamente** entre arranques. | Cerrar y abrir la app conserva el ancho elegido, sin que cambie poco a poco. |
| CAP-53 | **i**, la tecla I o la X del panel lo ocultan; oculto no lee datos de las fotos (no gasta tiempo). | — |

### A6. Visor

| Código | Requisito | Cumplido cuando |
|---|---|---|
| CAP-40 | **Visor:** doble clic, doble toque o Espacio muestran la foto actual ocupando **toda la ventana**, entera y sin deformar, sobre fondo negro. Los controles van **encima de la foto**, sobre velos translúcidos. Esc, Espacio o «Cerrar» lo cierran. | La foto usa todo el ancho o todo el alto disponible. |
| CAP-41 | **Dos modos**, con un botón **Pantalla completa** dentro del visor (arriba a la derecha, junto a «Cerrar»; tecla F): **pantalla completa** (ocupa toda la pantalla y tapa la barra de tareas o el Dock) o **solo la ventana** (cubre la app). Se cambia con el visor abierto, sin cerrarlo. Al cerrar desde pantalla completa la ventana vuelve exactamente a como estaba (maximizada o normal). Se recuerda. | Cambiar de modo con zoom activo mantiene la foto dentro de la vista. |
| CAP-42 | **Arriba**, sobre un velo translúcido y con letra de 15 px o más: «N.º 08 · nombre-del-archivo» a la izquierda; contador «8 / 8» a la izquierda del botón de modo, sin solaparse; «● SIGUIENDO LA ÚLTIMA · U» cuando «Última» está activo. | Se lee también sobre una foto clara. |
| CAP-43 | **Fila de acciones** centrada sobre la tira: **Elegir** (cápsula; dorada cuando está elegida y dice «Elegida»; tecla Intro), cinco **estrellas grandes** (pulsar la actual la quita) y **Eliminar**. El visor nunca decide por su cuenta: muestra lo que quedó guardado. | Quitar una estrella en el visor y volver a esa foto la muestra sin estrellas. |
| CAP-44 | **Cambiar de foto:** flechas grandes a los lados, teclas de flecha, clic en la tira, o **deslizar** con el dedo o arrastrar con el ratón (más de ~80 px en horizontal, sin zoom). | — |
| CAP-45 | **Tira de miniaturas** abajo: todas las fotos **enteras** (las verticales también), la actual con filete de acento, las elegidas con insignia; se centra en la actual; solo se decodifican las visibles. | — |
| CAP-46 | **Zoom** de 1× a 12×, **siempre hacia el punto señalado**: rueda del ratón (proporcional al giro, suave con trackpad), pellizco con dos dedos (pantalla táctil y trackpad), doble clic o doble toque (acerca a 2,5× en ese punto; otra vez, vuelve a ajustar) y teclas + − 0. | El punto de la foto bajo el cursor no se mueve al acercar. |
| CAP-47 | **Arrastre con zoom:** ratón o un dedo mueven la foto, **sin dejarla salir de la vista** (el borde de la foto se detiene en el borde del área). | — |
| CAP-48 | **Pistas en pantalla**, bajo la barra de arriba: al abrir, «Rueda, pellizco o doble clic para acercar» durante 4 s; con zoom, «3,0× · doble clic o 0 para ajustar». | — |
| CAP-49 | Cerrar el visor a mitad de un pellizco o arrastre no deja el siguiente visor bloqueado. | — |

### A7. Elegir y calificar (reglas comunes)

| Código | Requisito | Cumplido cuando |
|---|---|---|
| CAP-55 | **Un único punto de decisión:** todas las estrellas (barra, panel, visor, teclas 1–5) solo informan de qué estrella se pulsó; la regla es: pulsar la que ya tiene la quita (0), otra la pone. | — |
| CAP-56 | **Elegidas y estrellas se guardan juntas** en el archivo de la sesión, en cada cambio. Si el archivo está bloqueado un momento (antivirus, sincronización), se reintenta solo cada 2 s durante 30 s; a partir del segundo fallo se avisa **una vez por sesión** con la ruta y qué comprobar. Antes de cambiar de sesión se hace un último intento. | Quitar una calificación y reabrir la sesión la muestra quitada. |
| CAP-57 | **Elegidas = capa del cliente** (decisión Q4, sección D). El fotógrafo tendrá una marca propia separada más adelante. | — |

### A8. Eliminar una foto

| Código | Requisito | Cumplido cuando |
|---|---|---|
| CAP-60 | **Dónde:** botón **Eliminar foto** en la barra inferior, a la derecha de «Seleccionar varias»; **Eliminar** en el visor; tecla Supr o Retroceso. | — |
| CAP-61 | **Qué hace:** pide confirmación («¿Eliminar esta foto?» · «Mover a la papelera», Cancelar por defecto), mueve el archivo a la **papelera del sistema** (recuperable) y lo quita de la sesión junto con su elegida y sus estrellas. Si no se puede mover, avisa y no cambia nada. | — |
| CAP-62 | **Después:** la foto que ocupa su lugar pasa a ser la actual (la siguiente, o la anterior si era la última). Si mientras estaba abierta la confirmación llegó una foto nueva, se elimina la que se confirmó, no otra. Con el visor abierto, sigue abierto en la siguiente; si no quedan fotos, se cierra. | — |

### A9. Exportar la selección

Se exportan **nombres de archivo**, no archivos: la lista que el fotógrafo pega
en Lightroom o Capture One para encontrar las fotos.

| Código | Requisito | Cumplido cuando |
|---|---|---|
| CAP-70 | **Ventana «Exportar selección»** («N fotos de «Sesión»»): selector **Listar** Seleccionadas · Valoradas · Ambas; caja con los nombres, editable. | — |
| CAP-71 | **Añadir extensión** (casilla): RAW (.ARW), JPG o ambas; sin ella, nombres sin extensión. **Separar:** con comas (para pegar en Lightroom o Capture One) o una por línea; se recuerda. | — |
| CAP-72 | **Copiar** (botón principal) al portapapeles. **Guardar .txt…** en UTF-8: la primera vez propone la carpeta de la sesión, después la última carpeta usada (p. ej. una compartida con el iMac). **Enviar por correo:** abre el cliente de correo con asunto y la lista. **Cerrar.** | — |
| CAP-73 | **Enviar al iMac (Taildrop):** envía la lista como `.txt` a un equipo de la red Tailscale del estudio usando la herramienta de línea de comandos de Tailscale. La primera vez pregunta a qué equipo (lista de equipos de la red, conectados primero y Mac antes que el resto) y lo recuerda; **Cambiar equipo** elige otro. Estado claro: enviando, enviado, equipo apagado, Tailscale no instalado. El nombre del equipo se valida (solo letras, números, punto y guion). | Con Tailscale no instalado, el mensaje lo dice y no se cuelga. |
| CAP-74 | **Unificar estilo:** «Guardar .txt…», «Enviar por correo» y «Cerrar» como botones con el mismo estilo de cápsula (hoy son enlaces de texto). | — |
| CAP-75 | **Exportar la foto actual** (Ctrl/Cmd + E): copia el archivo a donde elija el usuario. Nunca pierde un archivo que ya existía en el destino si la copia falla; nunca se exporta una foto sobre sí misma. | — |

### A10. Ajustes del estudio

| Código | Requisito | Cumplido cuando |
|---|---|---|
| CAP-80 | **Perfiles de estudio:** varios; Nuevo perfil, Eliminar perfil, Sin perfil. Cada perfil guarda: nombre, color de acento (oro, cobre, oliva, azul, marfil), título (tipografía Serif o Inter, tamaño, alineación izquierda o centrada), bloque del mosaico (tipografía, tamaño, alineación), imagen de marca opcional, icono de la app (diez opciones; cambia el de la ventana y la barra de tareas o el Dock), conectar automáticamente y rotar el mosaico. Vistas previas en vivo. «Los ajustes se guardan en el perfil activo.» | Cambiar el acento cambia botones, filetes y estrellas en toda la app al momento. |
| CAP-81 | **Sección «Galería»:** **redondeo de las esquinas de las miniaturas** con un deslizador de «Rectas» (0) a 16 px y una muestra con una foto horizontal y una vertical. Vale para la hoja de contactos, la tira del visor y el panel. **Es del equipo, no del perfil** (funciona sin perfil); se dice en la propia sección. | — |
| CAP-82 | **Comportamiento:** conectar automáticamente a una cámara ya emparejada (si la app se cerró a mitad de una conexión, al volver a abrir no reintenta sola); rotar el mosaico. | — |

### A11. Robustez y diagnóstico

| Código | Requisito | Cumplido cuando |
|---|---|---|
| CAP-90 | Nunca se sobrescribe un archivo de sesión que no se pudo leer (se conserva y se avisa). | — |
| CAP-91 | Registro de la app y registro de fallos en la carpeta de datos del usuario (`logs/`). Sin nombres de clientes ni fotos en los informes que salen del equipo. | — |
| CAP-92 | Modo de prueba sin cámara (opción **Prueba** y sesión de demostración con fotos generadas, **incluidas fotos verticales**), y ganchos para capturas automáticas de cada pantalla, para probar la interfaz sin tocarla. | — |

### A12. Actualización automática (Windows)

| Código | Requisito | Cumplido cuando |
|---|---|---|
| CAP-95 | **Dónde busca:** el último release (no borrador ni prerelease) del repositorio público **solo de binarios** `kgencuadre/tethersession-releases`, por HTTPS. Al abrir (tras unos segundos) y cada 6 horas. Desactivable con una variable de entorno. | — |
| CAP-96 | **Aviso:** botón con acento **«Actualizar a X»** junto al engranaje del inicio. **Nunca durante una sesión.** | — |
| CAP-97 | **Instalar:** confirmación → descarga con progreso (límite de tamaño razonable) solo desde ese repositorio y los servidores de descarga de GitHub (también tras redirecciones) → comprobación **SHA-256** (la huella publicada por GitHub o un `.sha256` junto al ZIP), al descargar y otra vez antes de instalar → descomprimir → cerrar la app → **copia de seguridad** de la carpeta de la app → instalar encima → abrir la versión nueva → si no confirma que arrancó en **45 s**, **restaurar la anterior** sola. Registro en `logs/update.log`. Sesiones y ajustes no se tocan. | Una huella falsa no instala nada; una versión que no arranca deja la anterior funcionando. |
| CAP-98 | Si la app está en una carpeta sin permiso de escritura (p. ej. Archivos de programa), o la carpeta de datos estaría dentro de la de la app, solo ofrece abrir la página de descarga. | — |
| CAP-99 | **Pendiente:** firma digital de los releases (la huella prueba que el archivo llegó entero, no quién lo publicó). | — |

---

## B. Paso desde la app anterior de Windows

Objetivo: quien hoy usa la app anterior (0.6.x) en Windows pasa a TetherStudio
**sin reinstalar ni perder nada**, cuando exista la versión de Windows.

| Código | Requisito | Cumplido cuando |
|---|---|---|
| MIG-01 | **Llegar por la actualización automática de la 0.6.x.** Publicar la primera versión de Windows en `kgencuadre/tethersession-releases` con estas condiciones, que la 0.6.x exige: release no borrador ni prerelease; etiqueta con número de versión mayor que 0.6.6 (p. ej. `v1.1`); un asset ZIP cuyo nombre termine en `-win64.zip`, sin rutas (p. ej. `TetherStudio-1.1-win64.zip`) y opcionalmente `<zip>.sha256`; **dentro del ZIP, `tetherstudio.exe` en la raíz** (o en una única carpeta de primer nivel); la carpeta de la app instalada contiene `Qt6Core.dll` (la 0.6.x lo comprueba antes de tocar nada). | Una 0.6.6 instalada muestra «Actualizar a 1.1» y queda con la versión nueva. |
| MIG-02 | **Confirmar el arranque a la 0.6.x:** la app nueva, en Windows, debe crear el archivo vacío `%LOCALAPPDATA%\TetherStudio\update-launch-ok` unos 3 s después de arrancar bien. Si no aparece en 45 s, la 0.6.x restaura la versión anterior. | — |
| MIG-03 | **Archivos sobrantes:** la 0.6.x copia la versión nueva **encima** de la anterior sin borrar archivos viejos (quedarán bibliotecas de la app anterior en la carpeta). La app nueva debe funcionar con esos archivos ahí. Conviene que, en su primer arranque, avise u ofrezca una reinstalación limpia; **nunca** debe cargarlos. | — |
| MIG-04 | **Sesiones existentes:** las crea la app anterior en `Imágenes\TetherSession\<nombre de la sesión>\` (en Windows, la carpeta de Imágenes del usuario), cada una con sus fotos y un `session.json` v1 ([anexo 1](#anexo-1-formato-de-sesión-v1)). TetherStudio debe **listarlas y abrirlas** con sus fotos, elegidas y estrellas, sin perder nada. Si escribe en ellas, conserva las claves que no conoce. | Todas las sesiones de ejemplo de la app anterior abren con elegidas y estrellas intactas. |
| MIG-05 | **Datos de la app:** la app anterior usa `%LOCALAPPDATA%\TetherStudio\` (`logs\`, `update\`, `update-backup\`). Puede reutilizarse la misma carpeta. | — |
| MIG-06 | **Ajustes (conviene):** importar una vez los perfiles del estudio de la app anterior ([anexo 2](#anexo-2-ajustes-de-la-app-anterior)). | — |
| MIG-07 | **Lista de descargas:** el repositorio público sigue siendo solo de binarios; las notas de cada release explican los cambios en lenguaje de usuario. | — |

---

## C. Estudio en red: Central, Sala y Consola

Objetivo: varias estaciones de captura, un servidor del estudio y una app web
donde el cliente elige; todo privado. Esto **no depende de la cámara**.

### C1. Piezas

| Pieza | Qué es | Dónde corre |
|---|---|---|
| **Captura** | Esta app de escritorio (estación de captura). | Mac, Windows, Linux |
| **Central** | Servicio sin interfaz: recibe las fotos de todas las estaciones, guarda elegidas y estrellas, sirve la app web. | **iMac M1 del estudio** (nodo principal) y un **servidor en AWS** (nodo de respaldo, siempre encendido) |
| **Sala** | App web para el cliente: ver su sesión y elegir. | Cualquier navegador: kiosco o tablet del estudio, o el equipo del dueño |
| **Consola** | La misma app web con acceso de administrador o fotógrafo: todas las sesiones. | Cualquier navegador con acceso a la red privada |

### C2. Reglas generales

| Código | Requisito |
|---|---|
| RED-01 | **Todo privado:** todos los equipos están en una red privada **Tailscale** (sin dominio propio por ahora). Central no abre ningún puerto a internet, ni en el iMac ni en AWS. HTTPS con los certificados válidos que da Tailscale (`*.ts.net`), sin avisos en el navegador. |
| RED-02 | **Solo JPG:** los RAW **nunca** salen del equipo del fotógrafo. Central solo recibe JPG y rechaza cualquier otro archivo aunque se le cambie la extensión (se comprueba el contenido). Si una sesión solo tiene RAW, Captura sube la vista previa JPEG que trae incrustada. |
| RED-03 | **Disparar nunca espera a la red:** Captura funciona igual sin red; lo pendiente se sube solo al volver, con una cola que sobrevive a cierres y reintentos crecientes. Indicador junto a «EN VIVO»: «Sincronizado» · «Subiendo 12» · «Sin conexión · 37 pendientes». |
| RED-04 | **Subidas reanudables** por trozos, verificadas con SHA-256; una foto ya subida con la misma huella no se duplica. |
| RED-05 | **Una estación por sesión** (Q5): cada sesión pertenece a la estación que la creó; las demás la ven y eligen, pero no le suben fotos. |
| RED-06 | **Identidad:** cada estación, sesión y foto tiene un identificador único (las fotos de dos cámaras pueden llamarse igual). |
| RED-07 | **Cambios sin conflicto:** elegida (por capa) y estrellas de cada foto son registros independientes; gana el último cambio según un reloj lógico que tolera relojes desfasados y cambios sin red que llegan tarde; aplicar dos veces el mismo cambio no hace nada; mezclados en cualquier orden dan el mismo resultado en todos los equipos. |
| RED-08 | **Dos capas de selección** (Q4): elegidas del cliente y marcadas del fotógrafo, cada cambio con su autor; estrellas del fotógrafo. |
| RED-09 | **En vivo en ambos sentidos:** una elección hecha en la Sala aparece en Captura en menos de 2 s, y al revés. |
| RED-10 | **Ciclo de la sesión en Central:** capturando → subida → en selección (código activo) → selección enviada (bloqueada) → entregada → archivada → purgada. Con la selección enviada, los cambios de elegidas se rechazan hasta que el fotógrafo la reabra, y Captura lo muestra («Selección cerrada por el cliente»). |

### C3. Dos nodos: iMac + AWS

| Código | Requisito |
|---|---|
| RED-20 | El **iMac** es el Central del día a día (rápido en la red local). El nodo de **AWS** (región **São Paulo**, `sa-east-1`) existe para que nada dependa de que el iMac esté encendido. |
| RED-21 | Captura y la Sala conocen las dos direcciones y eligen solas: el iMac si responde; si no, AWS. Cambiar de nodo no pierde cambios. |
| RED-22 | Los dos nodos se replican continuamente en ambos sentidos (fotos JPG y cambios), con límite de ancho de banda opcional, y se reanudan tras cortes. |
| RED-23 | Casos: iMac apagado → todo contra AWS, y al encenderse el iMac recibe lo que falta; estudio sin internet → todo contra el iMac, y luego se replica a AWS; sin internet y con el iMac apagado → Captura sigue disparando y la cola espera. |
| RED-24 | **Costo** orientativo de AWS: ~27 USD/mes (servidor ARM pequeño + 50 GB de disco cifrado, sin almacenamiento de RAW), sin contar la transferencia de salida. La cuenta de AWS del estudio debe ser **independiente** (no dentro de una organización ajena) y tener MFA en la cuenta raíz, alertas de gasto y registro de actividad. |

### C4. Sala (cliente)

| Código | Requisito |
|---|---|
| RED-30 | **Acceso:** código de sesión de 6 dígitos (o enlace con un token largo para los equipos del estudio). Caduca (por defecto 7 días, o 48 h tras enviar la selección; configurable); el fotógrafo puede revocarlo; límite de intentos fallidos con bloqueo temporal; todo auditado. |
| RED-31 | **«Enviar a Sala»:** el fotógrafo elige un puesto del estudio («Sala 1») desde Captura y la sesión se abre allí sin teclear nada. |
| RED-32 | **Misma experiencia que Captura:** hoja de contactos, visor con tira, zoom y deslizar, «Última» en vivo, elegir, 1–5 estrellas, filtros, y el botón **Enviar selección**. Colores, tipografías y marca del perfil del estudio. |
| RED-33 | **Kiosco:** navegador en modo kiosco o app instalable; tras 3 min sin uso vuelve a la pantalla del código, cierra el acceso del cliente en el servidor y no deja nada de la sesión en la página ni en la caché; sin descargas ni clic derecho; controles táctiles ≥ 48 px. |
| RED-34 | El cliente **nunca** recibe originales: solo vistas previas (1024 y 2048 px). Marca de agua opcional. |
| RED-35 | Funciona en Chrome, Edge y Safari (escritorio, iPad y móvil), fluida con 3000 fotos. |

### C5. Consola (admin y fotógrafos)

| Código | Requisito |
|---|---|
| RED-40 | **Roles:** admin (todo), fotógrafo (sus sesiones; las de otros según Q6), estación de captura (emparejada con un código que muestra la Consola), puesto Sala (emparejado una vez). El primer admin se crea desde la línea de comandos del servidor. |
| RED-41 | **Funciones:** lista de sesiones de todas las estaciones con filtros (estación, fotógrafo, fecha); ver una sesión «como el cliente»; códigos de acceso; reabrir selecciones; dispositivos y usuarios; estado de los dos nodos. |
| RED-42 | **Seguridad web:** cookies seguras con protección anti-CSRF, política de contenido estricta sin scripts de terceros, contraseñas con derivación lenta y sal, tokens guardados como hash. |

### C6. Copias, retención y privacidad

| Código | Requisito |
|---|---|
| RED-50 | Copia diaria de la base de datos y espejo de las fotos; restauración probada. Cada nodo es copia del otro; además, Time Machine en el iMac e instantáneas diarias en AWS. |
| RED-51 | **Retención** por perfil: JPG originales borrados N días después de entregada la sesión (90 por defecto); códigos que caducan; auditoría de 1 año. Cada borrado queda registrado. |
| RED-52 | **Datos personales:** Chile, Ley 19.628 y Ley 21.719. Las fotos se guardan también **fuera de Chile** (AWS São Paulo): debe decirse en el aviso de privacidad. Definir responsable, plazos y texto de consentimiento (Q9). |
| RED-53 | Ni fotos ni códigos en los registros. Disco cifrado en el iMac (FileVault) y en AWS. |

### C7. Orden sugerido

1. **Cimientos (sin red):** formato de sesión con identificadores, archivo de sincronización aparte y conservación de claves desconocidas; reloj lógico y registro de cambios local; las funciones de la parte A que falten; pruebas automáticas en Mac, Linux y Windows.
2. **Central en el iMac + subida** de JPG desde Captura; Consola mínima.
3. **Sala web** y sincronización en vivo en ambos sentidos.
4. **Nodo AWS** y réplica entre nodos.
5. **Endurecimiento:** copias, retención, auditoría, revisión de seguridad, instaladores firmados.
6. **Versión de Windows** con la misma cámara de código abierto y paso de usuarios (parte B).

### C8. Selección en el móvil (Android)

La app **Selección** (Android, carpeta `../TetherSeleccion`) se conecta por Tailscale a un
puesto que anuncia `features: ["mobile"]` en `hello` para elegir y calificar desde el móvil. El RAW y los
originales **nunca** llegan al móvil.

| Código | Requisito |
|---|---|
| MOV-01 | **Vistas previas:** `GET /peer/v1/sessions/{id}/previews/{photoId}?size=1024\|2048` devuelve un JPEG derivado, también de un RAW (su JPEG incrustado), nunca el original. |
| MOV-02 | **Lista ligera:** `GET /peer/v1/sessions/{id}/photo-list` devuelve por foto `{name, photoId, order, width, height}`, sin huellas ni rutas. |
| MOV-03 | **Vecinos:** `GET /peer/v1/peers` devuelve los puestos que este ve en línea (`{name, host, address, color}`), para que el móvil cambie de puesto sin configurarlo. |
| MOV-04 | **QR «Conectar un móvil»:** el puesto muestra un QR con lo necesario para conectarse (dirección y clave del estudio); no se imprime ni se guarda en registros. |
| MOV-05 | **Cambios con dispositivo:** `POST …/changes` acepta además `device: {id, name, mode}`; el actor del HLC es el id del móvil y se mezclan como los de cualquier puesto. El puesto anuncia el protocolo 1, así que los puestos ya instalados lo siguen viendo. |
| MOV-06 | **Aviso en Captura:** cuando llegan cambios de un móvil, Captura lo avisa con el nombre del dispositivo («Ana marcó 3 desde su móvil»). |

---

## D. Decisiones del dueño y preguntas abiertas

| # | Decisión |
|---|---|
| Q1 | La Sala es una **app web**; el dueño también la abre desde su navegador. |
| Q2 | Central en el **iMac M1** + nodo en **AWS** para no depender de que el iMac esté encendido. |
| Q4 | **Dos capas de selección:** cliente y fotógrafo. El botón «Elegir» de Captura es del **cliente**; las elegidas de sesiones existentes pasan a esa capa. Estrellas del fotógrafo. |
| Q5 | **Una estación por sesión.** |
| Q7 | **Los RAW nunca suben** a ningún servidor; se quedan en los equipos de los fotógrafos. |
| Q8 | Todo sincroniza: todas las estaciones (Mac, Windows, Linux) son iguales ante Central. |
| Q12 | El producto se llama **TetherStudio** (Captura · Sala · Central · Consola). |
| Q13 | **Sin dominio** por ahora: Tailscale y todo privado. |
| Q15 | **Una sola versión** para todo el producto. |
| Q16 | Región de AWS: **São Paulo** (`sa-east-1`). |
| — | El producto usa una **biblioteca de cámara de código abierto** (sin SDK de Sony) en todas las plataformas; la app anterior con SDK se retira. Central y la web viven en este repositorio. |

| # | Pregunta abierta |
|---|---|
| Q3 | ¿Cuánto dura el acceso del cliente? ¿Puede volver otro día? |
| Q6 | ¿Cada fotógrafo ve solo sus sesiones o todas? ¿Cuentas de fotógrafo o la estación es la identidad? |
| Q9 | Responsable de los datos, plazos de conservación y texto de consentimiento. |
| Q10 | Lenguaje del servidor: C++/Qt como Captura (comparte EXIF, vistas previas y pruebas) u otro (Go). Decidir con una prueba corta. |
| Q11 | ¿La 1.0 termina en «la lista llega al fotógrafo» o Central también entrega archivos al cliente? |

---

## Anexo 1. Formato de sesión v1

Una sesión es una carpeta con sus fotos y un `session.json` en UTF-8:

```json
{
  "name": "Boda Ana y Luis",
  "createdAt": "2026-11-27T15:04:05Z",
  "photos": ["DSC00041.JPG", "DSC00042.JPG"],
  "selected": ["DSC00042.JPG"],
  "ratings": { "DSC00042.JPG": 4 }
}
```

- `name`: nombre visible; `createdAt`: fecha ISO 8601 en UTC.
- `photos`: nombres de archivo (sin rutas) en orden de llegada; un nombre que no
  existe en la carpeta se ignora al mostrar.
- `selected`: elegidas (capa del cliente). `ratings`: estrellas 1–5; sin clave = 0.
- Al abrir una sesión con elegidas, la galería empieza filtrada por «Elegidas».
- Se escribe de forma atómica (temporal y renombrar). Nunca se sobrescribe uno
  ilegible.
- **Evolución (v2):** añadir `"schemaVersion": 2` y `"id"`; **conservar
  cualquier clave desconocida** al reescribir; la identidad de sincronización
  va en un archivo aparte dentro de la sesión (p. ej. `.tetherstudio/`), para
  que las versiones antiguas sigan funcionando.

## Anexo 2. Ajustes de la app anterior

En Windows, la app anterior guarda sus ajustes en el registro, en
`HKEY_CURRENT_USER\Software\TetherStudio\TetherSession`, grupo `studio`:

| Clave | Contenido |
|---|---|
| `studio/profiles` | JSON (texto) con una lista de perfiles: `id`, `name`, `accentHex` (entero RGB), `autoConnect`, `rotateMosaic`, `titleFont` / `overlayFont` (serif o sans), `titleSize`, `overlaySize`, `titleAlignment` / `overlayAlignment`, `brandImagePath`, `appIcon` (1–10) |
| `studio/activeProfile` | `id` del perfil activo |
| `studio/pinned` | rutas de las sesiones fijadas |
| `studio/cornerRadius` | redondeo de esquinas (0–16) |

Las preferencias de la galería (tamaño de miniaturas, ancho del panel, modo del
visor, «Última») están en el mismo lugar, en los grupos `gallery` y `viewer`; no
hace falta importarlas.

## Anexo 3. Atajos de teclado

| Tecla | Galería | Visor |
|---|---|---|
| ← → ↑ ↓ | Foto anterior / siguiente | Foto anterior / siguiente |
| Fin · Ctrl/Cmd + ↓ | Última foto | — |
| Espacio | Abrir el visor | Cerrar el visor |
| 1–5 | Calificar (la misma otra vez la quita); con varias seleccionadas, a todas | Calificar |
| Intro | Elegir o quitar; con varias, a todas | Elegir o quitar |
| Supr / Retroceso | Eliminar la foto (o las seleccionadas) | Eliminar la foto |
| U | «Última» sí o no | «Última» sí o no |
| I | Mostrar u ocultar el panel | — |
| Esc | Terminar la selección múltiple, o cerrar el panel | Cerrar el visor |
| Ctrl/Cmd + A · Ctrl/Cmd o Mayús + clic | Seleccionar todas · una · un rango | — |
| Ctrl/Cmd + / − · Ctrl/Cmd + rueda | Tamaño de miniaturas | — |
| + / − / 0 | — | Acercar, alejar, ajustar |
| F | — | Pantalla completa o solo la ventana |
| Ctrl/Cmd + E | Exportar la foto actual (copia del archivo) | — |
| S · Mayús + flechas | Sin ratón: marcar la actual · extender la selección | Con zoom, Mayús + flechas mueven la foto |
| Tab · Mayús + Tab | Recorrer los controles; Intro o Espacio los pulsan; Esc vuelve a las fotos | Intro pulsa el control; Espacio y Esc cierran el visor |
