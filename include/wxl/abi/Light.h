// SPDX-License-Identifier: GPL-3.0-or-later
// The wxl.light service: the lighting the retail tables give a place and time, and the camera. The wxl-db2 extension
// publishes it; the table grows by appending members, so a consumer reads a member only when structSize covers it.

#ifndef WXL_LIGHT_API_H
#define WXL_LIGHT_API_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define WXL_LIGHT_API_NAME    "wxl.light"
#define WXL_LIGHT_API_VERSION 1

typedef struct WXL_LightRgb
{
    float r, g, b;
} WXL_LightRgb;

typedef struct WXL_LightState
{
    int      valid;
    uint32_t lightId;   ///< winning Light row
    uint32_t paramsId;  ///< its clear-weather LightParams set

    WXL_LightRgb direct, ambient;
    WXL_LightRgb skyTop, skyMiddle, skyBand1, skyBand2, skySmog, skyFog;
    WXL_LightRgb sunColor, cloudSunColor, cloudEmissive, cloudLayer1Ambient, cloudLayer2Ambient;
    WXL_LightRgb oceanClose, oceanFar, riverClose, riverFar;
    WXL_LightRgb horizonAmbient, groundAmbient;
    WXL_LightRgb endFogColor, sunFogColor, fogHeightColor, endFogHeightColor;

    float shadowOpacity;
    float fogEnd, fogScaler, fogDensity;
    float fogHeight, fogHeightScaler, fogHeightDensity;
    float fogZScalar, mainFogStartDist, mainFogEndDist;
    float sunFogAngle, sunFogStrength, cloudDensity;
    float endFogColorDistance, fogStartOffset;
    float fogHeightCoefficients[4];
    float mainFogCoefficients[4];
    float heightDensityFogCoeff[4];

    uint32_t colorGradingFdid, darkerColorGradingFdid;

    /// From LightParams.
    uint32_t lightSkyboxId, cloudTypeId, paramsFlags;
    float glow, highlightSky;
    float waterShallowAlpha, waterDeepAlpha;
    float oceanShallowAlpha, oceanDeepAlpha;
    float sunPolar, sunAzimuth;
    float sunAttenuationStart, sunAttenuationEnd;
    float overrideSunPosition[3];
    float overrideCelestialSphere[3];

    /// From LightSkybox.
    uint32_t skyboxFdid, celestialSkyboxFdid, skyboxFlags;
} WXL_LightState;

/// A zone light (a ZoneLight polygon) at or near a place.
typedef struct WXL_ZoneLightHit
{
    uint32_t zoneId;
    uint32_t lightId;   ///< the Light row it names
    uint32_t paramsId;  ///< that Light's clear-weather LightParams set
    float depth;        ///< yards inside the polygon's edge; negative outside
} WXL_ZoneLightHit;

/// A Light row as the retail table holds it: game coordinates and falloffs in yards (all three coordinates 0: the map's
/// global light), the eight LightParams sets (clear, clear underwater, storm, storm underwater, death, three more; 0 none).
typedef struct WXL_LightRow
{
    uint32_t id;
    int32_t  continentId;
    float    gameCoords[3];
    float    falloffStart, falloffEnd;
    uint32_t paramsIds[8];
} WXL_LightRow;

/// A LightParams row's columns besides its day curves; the integer columns raw.
typedef struct WXL_LightParamsRow
{
    uint32_t id;
    uint32_t highlightSky, lightSkyboxId, cloudTypeId, flags;
    float    glow;
    float    waterShallowAlpha, waterDeepAlpha, oceanShallowAlpha, oceanDeepAlpha;
} WXL_LightParamsRow;

/// A LightSkybox row; `name` is the table's string (valid for the process, "" when the row holds none), often a label
/// and not a path: the model is the one SkyboxFileDataID names.
typedef struct WXL_LightSkyboxRow
{
    uint32_t    id;
    const char* name;
    uint32_t    flags, skyboxFdid, celestialSkyboxFdid;
} WXL_LightSkyboxRow;

typedef struct WXL_LightApi
{
    uint32_t structSize;
    uint32_t apiVersion;

    /// 1 once light, lightdata and lightparams decoded (lightskybox is optional).
    int(__cdecl* StatusLoaded)(void);
    /// 1 once a required table refused to load.
    int(__cdecl* StatusFailed)(void);
    /// Why the load failed; "" otherwise.
    const char*(__cdecl* StatusError)(void);
    void(__cdecl* StatusCounts)(uint32_t* lights, uint32_t* data, uint32_t* params, uint32_t* skyboxes);

    /// The state at (map, world position, time in half-minutes 0..2880); the first call loads the
    /// tables. @return 0, out zeroed, when they hold nothing for the map.
    int(__cdecl* Evaluate)(int mapId, const float worldPos[3], float timeHalfMinutes, WXL_LightState* out);

    /// The state at the camera at the world's time of day, refreshed once a frame. @return 0 before
    /// the first frame in a world, or when Evaluate would.
    int(__cdecl* Current)(WXL_LightState* out);

    /// Current evaluates as this map id instead of the live one (negative, the default: the live map),
    /// for a custom map built on a retail map's terrain.
    void(__cdecl* SetMapOverride)(int mapId);
    int(__cdecl* MapOverride)(void);

    /// Current holds this time of day in half-minutes (negative, the default: the world clock).
    void(__cdecl* SetTimeOverride)(float timeHalfMinutes);
    float(__cdecl* TimeOverride)(void);

    /// The world's time of day in half-minutes.
    float(__cdecl* WorldTimeHalfMinutes)(void);

    /// The state of one LightParams set at a time of day in half-minutes (any value, wrapped into
    /// the day), whatever the place: no point light, no blend. The caller that selects its lights itself (the
    /// 3.3.5 client does) asks per set. @return 0, out zeroed, for a set the tables do not hold.
    int(__cdecl* EvaluateParams)(uint32_t paramsId, float timeHalfMinutes, WXL_LightState* out);

    /// The map's zone lights (ZoneLight, ZoneLightPoint) whose polygon holds (x, y) within `margin` yards (the
    /// client's own zone lights reach 50) and whose height range holds z: at most `max`, in file order, with the depth
    /// inside the edge. @return how many were written.
    uint32_t(__cdecl* ZoneLightsAt)(int mapId, const float worldPos[3], float margin, WXL_ZoneLightHit* out, uint32_t max);

    /// The Light ids the map's zone lights name, at most `max` written. @return how many the map has.
    uint32_t(__cdecl* ZoneLightIds)(int mapId, uint32_t* out, uint32_t max);

    /// The rows of Light, LightParams and LightSkybox in file order, copies and rows of id 0 included, at most `max`
    /// written (`out` may be NULL, to count). @return how many the table holds; 0 while the tables do not load, and for
    /// LightSkybox when the data holds none. The first call loads the tables.
    uint32_t(__cdecl* LightRows)(WXL_LightRow* out, uint32_t max);
    uint32_t(__cdecl* ParamsRows)(WXL_LightParamsRow* out, uint32_t max);
    uint32_t(__cdecl* SkyboxRows)(WXL_LightSkyboxRow* out, uint32_t max);
} WXL_LightApi;

#ifdef __cplusplus
}
#endif

#endif // WXL_LIGHT_API_H
