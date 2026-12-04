-- SPDX-License-Identifier: GPL-3.0-or-later
-- Hook points: the world scene, the world-map screen, weather.
-- Rows of the hook-point table, in its order; init.lua places this file and holds the rule for rows.

return {
  { section = "World scene" },
  "CMapObjDef::CullMapObjDefGroupFromExterior",
  "CWorldOcclusion::UpdateBuffer",
  "CWorldScene::ScaleFadeDist",
  "CWorldScene::LocateViewer3",
  "CWorldScene::Destroy",
  "CWorldScene::Initialize",
  "CWorldScene::Render",
  { section = "World-map screen" },
  "CGWorldMap::GetMapAreaFromPos",
  "CGWorldMap::SetMapToCurrentZone",
  "CGWorldMap::EnterWorld",
  "CGWorldMap::LeaveWorld",
  { section = "Weather" },
  "Weather::SetStormIntensity",
  "Weather::Render",
  "Weather::Clear",
  "Weather::Update",
}
