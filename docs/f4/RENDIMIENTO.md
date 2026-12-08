# Rendimiento (P051, 5-dic)

`TetherStudio --bench N` (Release, MacBook Air M-series): N fotos de 1616×1080, la
galería se desplaza sin parar 12 s y se miden los fotogramas y la memoria.

**Criterio de P051:** p95 ≤ 20 ms y pico < 600 MB con 500 fotos. Hasta el 5-dic el
límite era 400 MB; la app creció con las funciones de V1.0 y el usuario lo subió.

## Mac

| Fotos | p95 | p99 | > 25 ms | Pico |
|---|---|---|---|---|
| 500 | 17,3 ms | 18,0 ms | 1 | 447 MB |
| 500 | 17,3 ms | 33,2 ms | 11 | 483 MB |
| 500 | 17,2 ms | 18,0 ms | 1 | 494 MB |
| 3000 | 18,0 ms | 19,1 ms | 0 | 513 MB |
| 3000 | 32,1 ms | 33,7 ms | 39 | 450 MB |

- Entre pasadas el pico varía unos ±50 MB y aparecen tirones de 33 ms (un fotograma
  perdido) en 1 de cada 3–4 pasadas.
- La versión del 27-nov (`0b6326c`) daba 352–405 MB en esta Mac. Los ~100 MB de más
  llegaron poco a poco; las reservas grandes son las de `PhotoImageProvider::rounded`
  en los hilos de decodificación.

## Windows

Sin medir: falta `TetherStudio.exe --bench 500` en un puesto.
