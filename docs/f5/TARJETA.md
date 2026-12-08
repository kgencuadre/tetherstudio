# ¿Se ve la tarjeta de la cámara? (P035a)

Para importar desde la tarjeta las fotos que no llegaron (P035a–P035e) hace falta que
libgphoto2 vea la tarjeta. La sonda tiene `--files`: recorre las carpetas de la cámara
y guarda la lista en `files.txt`.

## 4-dic-2026 · a7R IV, «Destino guardar fotos: PC+cámara», con tarjeta

| Conexión | Modo de la cámara | ¿Se ve la tarjeta? | Detalle |
|---|---|---|---|
| Wi-Fi `ptpip:192.168.1.8` | PC Remote | **No** | Solo `/`, sin carpetas ni archivos. Las fotos llegan como objetos sueltos `capt_DSC….JPG` |
| USB | PC Remote | Sin probar con esta cámara | No había cable |

## 4-dic-2026 · a7C por USB, con tarjeta

| Conexión | Modo de la cámara | ¿Se ve la tarjeta? | Detalle |
|---|---|---|---|
| USB `usb:001,001` | PC Remote | **No** | libgphoto2 la ve como «Sony ILCE-7C (Control)»: solo `/`, 0 archivos |
| USB | Almacenamiento masivo | **Sí, como disco** | macOS la monta (`/Volumes/NO NAME`); libgphoto2 no ve la cámara. Archivos en `DCIM/100MSDCF/DSC09664.ARW` |
| USB | MTP | Sin probar | Se pidió MTP, pero la cámara entró como disco |

## Decisión

- La tarjeta **solo** se ve sacando la cámara de PC Remote, y en almacenamiento masivo
  la cámara no dispara conectada: no se puede recuperar en plena sesión. Por Wi-Fi no
  se ve nunca.
- Se lee como disco normal: `DCIM/1nnMSDCF/DSCnnnnn.{ARW,JPG}` (mismo nombre que llega
  por PC Remote sin el prefijo `capt_`). No hace falta libgphoto2 para leerla.
- Importar desde la tarjeta es, por tanto, un paso aparte al terminar (o en una pausa):
  cambiar la cámara a almacenamiento masivo, o meter la tarjeta en un lector. P035b
  (comparación pura) sirve igual; P035c–e deben leer una carpeta, no la cámara.


El usuario decidió **descartar** P035b–P035e (4-dic-2026): no se importa desde la tarjeta.
