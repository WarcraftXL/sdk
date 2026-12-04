-- SPDX-License-Identifier: GPL-3.0-or-later
-- Hook points: liquid.
-- Rows of the hook-point table, in its order; init.lua places this file and holds the rule for rows.

return {
  { section = "Liquid" },
  "Liquid::CMaterialWater::Render",
  "Liquid::CMaterialWaterNoSpec::Render",
  "Liquid::CMaterialBank::GetMaterial",
  "Liquid::CChunkGeomFactory::GetBuffers",
  "Liquid::CMeshGeomFactory::GetBuffers",
  "CMapChunkLiquidBuf::Alloc",
  "CChunkLiquid::BuildVertices",
  "Liquid::SetShaderConstants",
  "Liquid::CMaterialSettings::GetTexture",
  "CGxDevice::PoolCreate",
  "CGxDevice::BufCreate",
  "CGxDevice::BufSizeSet",
  "CMap::GetHeightTerrain",
}
