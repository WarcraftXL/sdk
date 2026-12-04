-- SPDX-License-Identifier: GPL-3.0-or-later
-- The hook points, in the core's table order: the files of this folder, read in this order, each a list
-- of names of functions in wxl/offsets and of { section = ... } rows that open a section.

-- A name is part of the ABI: rows are added at the end of their section, never renamed or dropped.
-- A file holds whole sections and opens with a section row; files are not reordered.
return {
  "engine",
  "graphics",
  "sound",
  "liquid",
  "world",
  "terrain",
  "objects",
  "m2",
  "wmo",
  "scene",
}
