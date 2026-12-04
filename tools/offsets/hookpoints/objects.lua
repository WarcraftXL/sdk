-- SPDX-License-Identifier: GPL-3.0-or-later
-- Hook points: objects and units, client data tables.
-- Rows of the hook-point table, in its order; init.lua places this file and holds the rule for rows.

return {
  { section = "Objects and units" },
  "ClntObjMgrObjectPtr",
  "ClntObjMgrEnumVisibleObjects",
  "ClntObjMgrGetActivePlayer",
  "CGUnit_C::UnitReaction_7251C0",
  "Packet_SMSG_UPDATE_OBJECT",
  "Packet_SMSG_DESTROY_OBJECT",
  "Script_TargetUnit",
  "InitObject",
  "GetUpdateObject",
  "ObjDelete",
  "DestroyRemovedObject",
  "CGUnit_C::OnDeath",
  "CGGameUI::UnitNameUpdate",
  "UnitCombatLogAttackRound",
  "UnitCombatLogEnvironment",
  "UnitCombatLogSpellDamage",
  "UnitCombatLogSplitDamage",
  "UnitCombatLogDamageShield",
  "CGChat::RecordChat",
  "CGUnit_C::PlaySpellVisualKit_PlayAnims",
  "CGObject_C::PlaySpellVisualKit",
  { section = "Client data tables" },
  "WowClientDB_Common_MapRec::Load",
  "WowClientDB_MapRec::LoadRecords",
  "ComponentGetSectionsRecord",
  "BuildComponentArray",
  "WowClientDB_RLE_ItemDisplayInfoRec::GetRecord",
}
