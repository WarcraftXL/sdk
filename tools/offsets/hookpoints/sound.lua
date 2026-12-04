-- SPDX-License-Identifier: GPL-3.0-or-later
-- Hook points: sound.
-- Rows of the hook-point table, in its order; init.lua places this file and holds the rule for rows.

return {
  { section = "Sound" },
  "SE2::SetMasterVolume",
  "Script_PlaySound",
  "SI2::PlaySoundKit",
}
