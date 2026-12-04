-- SPDX-License-Identifier: GPL-3.0-or-later
-- The host side of the settings tool: real paths, and the clang resource folder libclang parses with.

local M = {}

local windows = package.config:sub(1, 1) == "\\"

-- A path quoted for the shell io.popen runs: sh on POSIX systems, cmd.exe on Windows. nil for a path
-- cmd.exe cannot quote.
local function quote(path)
  if windows then
    if path:find('"', 1, true) then return nil end
    return '"' .. path .. '"'
  end
  return "'" .. path:gsub("'", "'\\''") .. "'"
end

-- The first line a command prints, without trailing blanks; nil when it prints nothing.
local function first_line(command)
  local h = io.popen(command)
  if not h then return nil end
  local line = h:read("*l")
  h:close()
  line = line and line:gsub("%s+$", "")
  return line ~= "" and line or nil
end

local function readable(path)
  local f = io.open(path, "rb")
  if f then f:close() end
  return f ~= nil
end

local function dirname(path) return path:match("^(.*)[/\\][^/\\]*$") end

--- The path with its symbolic links resolved; the path itself on Windows or when that fails.
function M.realpath(path)
  if windows then return path end
  return first_line("realpath " .. quote(path) .. " 2>/dev/null") or path
end

-- True when `dir` is a clang resource folder: it holds the builtin headers, stddef.h among them.
local function is_resource_dir(dir) return dir ~= nil and readable(dir .. "/include/stddef.h") end

-- The resource folder a clang binary reports (-print-resource-dir), when it is one and its major
-- version is `major` (the folder ends in the major version); `major` nil accepts any.
local function ask(clang, major)
  local q = quote(clang)
  if not q then return nil end
  local command = q .. " -print-resource-dir " .. (windows and "2>NUL" or "2>/dev/null")
  -- cmd.exe drops the outer pair of quotes of a command line that starts with one.
  if windows then command = '"' .. command .. '"' end
  local dir = first_line(command)
  if not is_resource_dir(dir) then return nil end
  if major and tonumber(dir:match("[/\\](%d+)[/\\]?$")) ~= major then return nil end
  return dir
end

--- The resource folder for the loaded libclang. `opts`: `given` (--resource-dir or
--- WXL_CLANG_RESOURCE_DIR), `libclang` (its path, or nil when unknown), `major` (its major version, or
--- nil). In order: the given folder; the folder a clang beside libclang reports; the folder a clang on
--- the PATH reports when its version is libclang's; <libclang folder>/clang/<major>. Returns the
--- folder, or nil and the reason.
function M.resource_dir(opts)
  if opts.given then
    if is_resource_dir(opts.given) then return opts.given end
    return nil, opts.given .. " is no clang resource folder (it has no include/stddef.h); fix --resource-dir"
  end
  local exe = windows and ".exe" or ""
  -- libclang's folder as given and with links resolved: a distribution links it from another folder.
  local dirs = {}
  if opts.libclang then
    for _, path in ipairs({ opts.libclang, M.realpath(opts.libclang) }) do
      local dir = dirname(path)
      if dir and dir ~= dirs[#dirs] then dirs[#dirs + 1] = dir end
    end
  end
  for _, dir in ipairs(dirs) do
    for _, clang in ipairs({ dir .. "/clang" .. exe, dir .. "/../bin/clang" .. exe }) do
      local found = readable(clang) and ask(clang, opts.major)
      if found then return found end
    end
  end
  local found = ask("clang", opts.major) or (opts.major and ask("clang-" .. opts.major, opts.major))
  if found then return found end
  if opts.major then
    for _, dir in ipairs(dirs) do
      local candidate = dir .. "/clang/" .. opts.major
      if is_resource_dir(candidate) then return candidate end
    end
  end
  local version = opts.major and tostring(opts.major) or "of unknown version"
  return nil, ("no clang resource folder for libclang %s%s: no clang of that version beside it or on the PATH; pass "
    .. "--resource-dir <dir> or set WXL_CLANG_RESOURCE_DIR, with the folder `clang -print-resource-dir` prints "
    .. "for that version"):format(version, opts.libclang and (" at " .. opts.libclang) or "")
end

return M
