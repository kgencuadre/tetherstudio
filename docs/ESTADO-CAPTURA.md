# Estado de los requisitos de captura (CAP)

Auditoría de P057 (5-dic-2026) contra la parte A de
[ESPECIFICACION-FUNCIONAL.md](ESPECIFICACION-FUNCIONAL.md). Reemplaza al resumen de
[ESTADO-PARTE-A.md](ESTADO-PARTE-A.md).

**Estados:** **Hecho** (con su prueba o comprobación), **Distinto** (decidido por el dueño
de otra forma) o **Pendiente**. Las pruebas son de `tests/`; «a mano» quiere decir
comprobado mirando la app, sin prueba automática.

## Resumen

| Estado | Requisitos |
|---|---|
| Hecho | 56 de 64 (CAP-05 con una parte decidida distinto; CAP-16 y CAP-73 sin probar en Windows) |
| Distinto | 1: CAP-06 |
| Pendiente | 7: CAP-44 (deslizar), CAP-49 (sin prueba), CAP-95–99 (Windows, F6) |

## A1. Inicio

| Req. | Estado | Prueba o comprobación |
|---|---|---|
| CAP-01 | Hecho | `tst_qml_usage`: `showsThePhotosOfOldSessionsOnHome`, `mosaicIsSharp`, `mosaicSpacingMarginAndCornersFollowTheSettings` |
| CAP-02 | Hecho | Cada 5 s (`Mosaic.qml`). `tst_qml_usage`: `mosaicTakesTurnsAndMoves`, `mosaicStandsStillWhenMotionIsOff`; `tst_mosaic`; `tst_session_store::listSummaryFeedsTheMosaic` |
| CAP-03 | Hecho | `tst_studio_profiles`; a mano (V0.3) |
| CAP-04 | Hecho | `tst_session_name` (`sanitize`, `isSafeFileName`) |
| CAP-05 | Hecho / Distinto | Hecho: buscar otra vez, por IP, recordadas, automática (`tst_known_cameras`, `tst_network_discovery`, `tst_app_camera`). Distinto: «Prueba» está en Ajustes y Inicio tiene una sola lista sin selector USB/Wi-Fi (decisiones del 29-nov) |
| CAP-06 | Distinto | Se puede empezar sin cámara (decisión del 4-dic). `tst_app_session::aSessionStartsWithoutACamera` |
| CAP-07 | Hecho | `tst_app_session::sessionWithPicksOpensOnPickedFilter` |

## A2. Galería

| Req. | Estado | Prueba o comprobación |
|---|---|---|
| CAP-10 | Hecho | `tst_qml_smoke`; capturas de V0.3 |
| CAP-11 | Hecho | `tst_app_session::firstPhotoOfANewSessionIsAnnouncedOnce`; a mano |
| CAP-12 | Hecho | `tst_qml_usage::followLatestStaysOnWhileBrowsing`; `tst_app_prefs::followLatestIsRemembered` |
| CAP-13 | Hecho | `tst_photo_model::numberComesFromTheFileName` |
| CAP-14 | Hecho | `PhotoCell.qml`; capturas de V0.3 |
| CAP-15 | Hecho | `tst_qml_usage::galleryClicksSelectLikeBefore` |
| CAP-16 | Hecho en Mac | `tst_thumbnailer::cacheDeliversAsyncAndThenFromMemory`; `--bench 500` en Mac: p95 17,3 ms ([RENDIMIENTO](f4/RENDIMIENTO.md)). Windows sin medir (BLOQUEOS, P051) |
| CAP-17 | Hecho | `tst_app_session::deleteEndAndTrashSession` |
| CAP-18 | Hecho | `tst_photo_model::starFiltersMatchTheExactNumber`; `tst_qml_usage::galleryButtonsWorkFromTheKeyboard` |
| CAP-19 | Hecho | `tst_photo_model`: `filterKeepsArrivalNumbersAndDropsUnmatched`, `leavingTheFilterSelectsTheNeighbourNotTheLast` |

## A3. Tamaño de las miniaturas

| Req. | Estado | Prueba o comprobación |
|---|---|---|
| CAP-20 | Hecho | `tst_qml_smoke` (deslizador de 140 a 560 px) |
| CAP-21 | Hecho | `tst_qml_usage::galleryShortcutsKeepWorking` |
| CAP-22 | Hecho | `tst_qml_smoke`; `tst_app_prefs::settingsPersistAndPinning` |

## A4. Selección múltiple

| Req. | Estado | Prueba o comprobación |
|---|---|---|
| CAP-30 | Hecho | `tst_qml_usage::galleryClicksSelectLikeBefore` |
| CAP-31 | Hecho | Capturas de V0.3 |
| CAP-32 | Hecho | `tst_photo_model::groupSelectionActions` |
| CAP-33 | Hecho | `tst_photo_model::groupSelectionActions`, `noticesSayWhatWasDoneAndTheTotal` |
| CAP-34 | Hecho | `tst_app_session::exportListPhotoAndGroupDelete` |
| CAP-35 | Hecho | `tst_qml_usage::galleryShortcutsKeepWorking` |
| CAP-36 | Hecho | `tst_photo_model` (nada invisible queda seleccionado) |

## A5. Panel de información

| Req. | Estado | Prueba o comprobación |
|---|---|---|
| CAP-50–53 | Hecho | `tst_qml_smoke`; `tst_app_session::exifCarriesTheCameraOfASessionPhoto`; a mano (V0.3) |

## A6. Visor

| Req. | Estado | Prueba o comprobación |
|---|---|---|
| CAP-40 | Hecho | `tst_qml_usage::viewerClosesWithEscapeAndSpaceInSessionModule` |
| CAP-41 | Hecho | `Main.qml`; a mano |
| CAP-42 | Hecho | `tst_qml_usage::followLatestStaysOnWhileBrowsing` |
| CAP-43 | Hecho | `ViewerActions.qml`; a mano en pantalla táctil (V0.3) |
| CAP-44 | **Pendiente en parte** | Flechas, teclas y tira funcionan. **Deslizar o arrastrar sin zoom no cambia de foto** (fallo anterior a V0.2, Qt 6.12: `translation` vale 0 al soltar). `tst_qml_usage::viewerZoomsDragsAndSwipes` lo marca con `QEXPECT_FAIL` |
| CAP-45 | Hecho | `tst_thumbnailer::rendersGridAndStripKeepingAspect`, `portraitUsesLongEdge` |
| CAP-46 | Hecho | `tst_qml_usage::viewerZoomsDragsAndSwipes` (doble clic a 2,5× en el punto, rueda, + − 0, tope 12×) |
| CAP-47 | Hecho | `tst_qml_usage::viewerZoomsDragsAndSwipes` (arrastre con zoom, `clampPan`) |
| CAP-48 | Hecho | `ViewerStage.qml`; capturas de V0.3 |
| CAP-49 | **Pendiente** | Sin prueba: cerrar el visor a mitad de un pellizco no se ha comprobado |

## A7. Elegir y calificar

| Req. | Estado | Prueba o comprobación |
|---|---|---|
| CAP-55 | Hecho | `tst_photo_model::sameStarAgainClearsIt` |
| CAP-56 | Hecho | `tst_app_session`: `ratingsAreSavedAfterAShortDelay`, `aBlockedSaveIsWarnedOnceWithWhatToCheck`, `aSaveThatWorksAgainClearsTheBlockedWarning` |
| CAP-57 | Hecho | Elegidas = cliente (decisión Q4); la marca del fotógrafo queda para más adelante, como dice el requisito |

## A8. Eliminar una foto

| Req. | Estado | Prueba o comprobación |
|---|---|---|
| CAP-60–62 | Hecho | `tst_app_session::exportListPhotoAndGroupDelete`; `tst_photo_model::removingKeepsArrivalOrderAndFilter`, `undoRestoresStarsAndPicksButNotDeletions` |

## A9. Exportar la selección

| Req. | Estado | Prueba o comprobación |
|---|---|---|
| CAP-70 | Hecho | `tst_selection_export`; `tst_qml_usage::exportSelectsAndClearsEveryCategory` |
| CAP-71 | Hecho | `tst_selection_export::extensionModes` |
| CAP-72 | Hecho | `tst_selection_export::commaSeparatedForLightroom`; `tst_atomic_file` |
| CAP-73 | Hecho | `tst_taildrop` (12 pruebas con un `tailscale` falso); `tst_app_prefs::taildropRemembersAValidDeviceAndReportsMissingTool`. En Windows sin probar (P055 saltado) |
| CAP-74 | Hecho | `tst_category_export` |
| CAP-75 | Hecho | `tst_app_session::exportListPhotoAndGroupDelete` |

## A10. Ajustes del estudio

| Req. | Estado | Prueba o comprobación |
|---|---|---|
| CAP-80 | Hecho | `tst_studio_profiles`; `tst_profile_file`; `tst_app_prefs::profileValueFromQmlKeepsThePackages` |
| CAP-81 | Hecho | `tst_qml_usage::mosaicSpacingMarginAndCornersFollowTheSettings`; capturas de V0.3 |
| CAP-82 | Hecho | `tst_known_cameras`; `tst_app_camera` (no reintenta tras cerrar a mitad de una conexión) |

## A11. Robustez y diagnóstico

| Req. | Estado | Prueba o comprobación |
|---|---|---|
| CAP-90 | Hecho | `tst_session_store`: `loadReportsMissingOrCorrupt`, `listShowsUnreadableSessionsInsteadOfHidingThem`, `damagedEntriesAreBackedUpOnceOnLoad`; `tst_session_manifest::rejectsNewerSchema` |
| CAP-91 | Hecho | `tst_crash_log`; `tst_log`; `tst_app_session::diagnosticsReportHasVersionsAndLog` |
| CAP-92 | Hecho | `tst_mock_backend`; `tst_robustness::demoPhotosWithoutSessionNeverReachTheInbox` |

## A12. Actualización automática (Windows)

| Req. | Estado | Prueba o comprobación |
|---|---|---|
| CAP-95–99 | **Pendiente** | Fuera de V1.0: va con la versión de Windows (F6). El repositorio que citan ya no existe y hay que elegir otro |

## Para decidir antes de la puerta

- **CAP-44:** deslizar en el visor es lo que más usa el cliente en la pantalla táctil.
  Arreglarlo es pequeño (leer el recorrido mientras se arrastra, no al soltar).
- **CAP-49:** añadir una prueba o comprobarlo a mano en la pantalla táctil.
