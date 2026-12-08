# Estado de la parte A de la especificación funcional

Comparación con [ESPECIFICACION-FUNCIONAL.md](ESPECIFICACION-FUNCIONAL.md). Última
actualización: 4-dic-2026.

## Hecho

| Prioridad | Requisitos |
|---|---|
| 1 | **Anexo 3**: atajos de teclado. **CAP-07**: abrir con elegidas filtra «Elegidas». **CAP-12** y **CAP-42**: «Última». **CAP-17**: terminar la sesión y mandarla a la papelera. **CAP-19**: «Ambas» = elegidas o valoradas, el cambio de filtro conserva la foto y hay mensajes cuando no hay fotos. **CAP-43** y **CAP-44**: visor táctil. **CAP-55**: la misma estrella la quita. **CAP-60–62**: eliminar una foto |
| 2 | **CAP-11**: «EN VIVO · N FOTOS». **CAP-13** y **CAP-14**: N.º del nombre del archivo, estrellas solo si tiene, insignia sobre la foto, marca de seleccionada. **CAP-18**: barra inferior. **CAP-20–22**: tamaño de las miniaturas con deslizador, Ctrl + rueda y Ctrl + / −. **CAP-30–36**: selección múltiple. **CAP-41**: pantalla completa o solo la ventana. **CAP-45**: tira con fotos enteras. **CAP-48**: pistas de zoom. **CAP-50–53**: panel ajustable. **CAP-70–72**, **CAP-74** y **CAP-75**: exportar. **CAP-05** y **CAP-82**: Wi-Fi (buscar otra vez, por IP, cámaras recordadas, conectar automáticamente) |
| 3 | **CAP-01–03**: Inicio en dos mitades, mosaico de una sesión con su nombre y fotos, lema con la tipografía del perfil, «TetherStudio by Kg.Encuadre» y engranaje; rotación cada 30 s sin interacción, con interruptor. **CAP-73**: «Enviar al iMac» por Taildrop (equipos conectados y Mac primero, equipo recordado, «Cambiar equipo», estados claros; aviso si Tailscale no está instalado o está desconectado). **CAP-80**: perfiles de estudio (acento de 5 colores, tipografías, tamaños y alineación, imagen de marca, 10 iconos, conectar automáticamente, rotar mosaico). **CAP-81**: redondeo de las esquinas. **CAP-91**: registro de fallos con pila y diagnóstico sin nombres de clientes. **CAP-92**: fotos verticales en la demostración |
| V0.3 | **CAP-56**: si la sesión no se puede guardar, se reintenta cada 2 s y se avisa una vez por sesión con la ruta de `session.json` y qué revisar. Sesiones de versiones anteriores: «Asignar al perfil…». Cámara de cada foto en el panel de información |

## Falta

Nada de la parte A, salvo lo de la sección siguiente.

## Decidido distinto o pendiente de decidir

- **CAP-05**: «Prueba» no está en Inicio. Es un interruptor en Ajustes, por decisión del dueño.
- **CAP-05** (29-nov-2026, decisión del dueño): Inicio tiene una sola lista de cámaras, sin selector USB/Wi-Fi. Salen las que contestan, las que se anuncian ahora en la red (las emparejadas lo dicen) y las pedidas a mano con «Conectar por USB» o «Conectar por IP». Una emparejada ausente no sale ni deja avisos en Inicio, aunque la automática se siga intentando por detrás; «+ Cámara» sigue la misma regla.
- **CAP-06** (4-dic-2026, decisión del dueño): se puede empezar una sesión sin cámara, como hasta ahora.
- **CAP-95–99**: actualización automática en Windows, cuando exista la versión de Windows (F6). El repositorio que menciona la especificación ya no existe.
