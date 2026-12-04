-- SPDX-License-Identifier: GPL-3.0-or-later
-- Short names for entries the atlas names twice (overloads): { at = <address>, name = <identifier> }.
return {
  renames = {
    { at = 0x00751150, name = "UnitCombatLogEnvironment" },
    { at = 0x007512B0, name = "UnitCombatLogAttackRound" },
    { at = 0x00684BA0, name = "LogArgs" },
    { at = 0x00684C20, name = "Log" },
    { at = 0x00684C40, name = "LogCaps" },
    { at = 0x00684D10, name = "LogFormat" },
  },
}
