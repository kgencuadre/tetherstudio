#pragma once

#include <QByteArray>
#include <QJsonDocument>
#include <QJsonObject>

#include "core/session/Session.h"
#include "core/util/Result.h"

namespace tetherstudio::SessionManifest {

/// Esquema común con la versión de Windows (v2):
/// { "schemaVersion": 2, "id", "name", "createdAt": "2026-11-27T04:47:48Z",
///   "photos": [ "DSC0001.JPG", … ]            // orden de llegada
///   "selected": [ … ], "ratings": { "DSC0001.JPG": 3 },
///   "deal": { "currency", "paid", "package": { "id", "name", "included", "price",
///             "extraBase", "tiers": [ { "from", "percent", "value" } ] } },
///   "photoInfo": { "DSC0001.JPG": { "arrivedAt", "renderable", "camera" } },   // solo Mac
///   "profileId": "…", "createdOn": { "stationId", "name" } }        // si se conocen
/// También lee el formato v1 de la Mac ("format": "tetherstudio.session" o
/// "tetheropen.session", con "photos" como objetos).
inline constexpr int kSchemaVersion = 2;
inline constexpr auto kLegacyFormat = "tetherstudio.session";
/// Sesiones guardadas cuando la app se llamaba TetherOpen (hasta el 28-nov-2026).
inline constexpr auto kOldNameFormat = "tetheropen.session";
inline constexpr auto kFileName = "session.json";

/// `base`: el contenido actual del archivo. Se conservan sus claves que esta app
/// no conoce (p. ej. las de la versión de Windows) y se reescriben las nuestras.
QByteArray toJson(const Session& session, const QJsonObject& base = {});

/// Lee un manifiesto. Las fotos con datos inválidos se saltan y se cuentan en
/// `skipped` si no es nulo; el formato o una versión más nueva se rechazan.
Result<Session> fromJson(const QByteArray& json, int* skipped = nullptr);

}  // namespace tetherstudio::SessionManifest
