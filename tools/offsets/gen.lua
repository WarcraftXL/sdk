#!/usr/bin/env luajit
-- SPDX-License-Identifier: GPL-3.0-or-later
-- Writes include/wxl/offsets/** and the hook-point tables from the atlas, under its own names.

local here = (arg and arg[0] or ""):match("^(.*)/[^/]*$") or "."
local root = here .. "/../.."
package.path = here .. "/?.lua;" .. package.path

local fail = require("gen.fail")

-- luajit tools/offsets/gen.lua [--atlas <dir, default ../atlas>] [--core <wxl-core, its HookPoints.def too>] [--check]:
-- --check writes nothing and exits 1 when a file is not what the atlas gives, 2 on a bad input.
-- A relative path is the caller's, from the working directory; the generated paths are this repository's.
local function absolute(path)
  if path:match("^/") or path:match("^%a:[/\\]") or path:match("^[/\\][/\\]") then return path end
  local cwd = os.getenv("PWD")
  if not cwd then
    local pipe = io.popen("cd")
    cwd = pipe:read("*l")
    pipe:close()
  end
  return cwd .. "/" .. path
end

local function parse_args()
  local opts = { atlas = root .. "/../atlas" }
  local i = 1
  while i <= #arg do
    local a = arg[i]
    if a == "--atlas" or a == "--core" then opts[a:sub(3)] = arg[i + 1]; i = i + 2
    elseif a == "--check" then opts.check = true; i = i + 1
    else fail(2, "unknown argument '%s'; see the head of tools/offsets/gen.lua", a) end
  end
  if opts.core then opts.core = absolute(opts.core) end
  return opts
end

-- The atlas model, from the atlas's own loader.
local function load_atlas(dir)
  package.path = dir .. "/lib/?.lua;" .. package.path
  local ok, load = pcall(require, "atlas.load")
  if not ok then fail(2, "no atlas at %s (pass --atlas <checkout>)", dir) end
  local model = load.load(dir .. "/data")
  if #model.problems > 0 then fail(2, "the atlas does not load:\n  %s", table.concat(model.problems, "\n  ")) end
  return model
end

-- A Lua data file of this folder (aliases.lua, hookpoints/*.lua), run with no globals; it returns a table.
local function read_table(path)
  local chunk, why = loadfile(path)
  if not chunk then fail(2, "%s", why) end
  setfenv(chunk, {})
  local ok, t = pcall(chunk)
  if not ok then fail(2, "%s", t) end
  if type(t) ~= "table" then fail(2, "%s returns no table", path) end
  return t
end

-- The hook-point rows: the files hookpoints/init.lua lists, joined in its order. A file name is listed
-- once, and a file opens with a { section = ... } row.
local function read_hookpoints(dir)
  local rows, listed = {}, {}
  for _, name in ipairs(read_table(dir .. "/init.lua")) do
    if type(name) ~= "string" or not name:match("^[%w_]+$") then
      fail(2, "hookpoints/init.lua: '%s' is not a file name of the folder", tostring(name))
    end
    if listed[name] then fail(2, "hookpoints/init.lua: '%s' is listed twice", name) end
    listed[name] = true
    local part = read_table(dir .. "/" .. name .. ".lua")
    if type(part[1]) ~= "table" then
      fail(2, "hookpoints/%s.lua: the first row is not a { section = ... } row", name)
    end
    for _, row in ipairs(part) do rows[#rows + 1] = row end
  end
  return rows
end

local opts = parse_args()
local model = load_atlas(opts.atlas)
local aliases = read_table(here .. "/aliases.lua")
local hookpoints = read_hookpoints(here .. "/hookpoints")

local entries = require("gen.entries")
local header_files = require("gen.header_files")
local hook_points = require("gen.hook_points")
local update_fields = require("gen.update_fields")
local output = require("gen.output")

-- Every generated file, by path: relative to this repository, or absolute for the core's.
local built = entries.build(model, aliases, fail)
local set = header_files.new()
require("gen.emit_symbols").emit(set, built.entries, entries.functions_by_address(model))
require("gen.emit_structs").emit(set, built.structs)
local out_files = {}
header_files.render_all(set, out_files)
out_files[update_fields.path] = update_fields.render(model)
local sdk_def, core_def = hook_points.render(hookpoints, built.entries, fail)
out_files[hook_points.sdk_path] = sdk_def
if opts.core then out_files[opts.core .. "/" .. hook_points.core_path] = core_def end

local paths, stale = output.plan(root, out_files)
if opts.check then
  if not output.check(root, out_files, paths, stale, opts.core) then os.exit(1) end
  print(string.format("gen.lua: %d generated file(s) are current", #paths))
  return
end
local written = output.write(root, out_files, paths, stale)
print(string.format("gen.lua: %d file(s), %d written, %d removed", #paths, written, #stale))
