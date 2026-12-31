-- Copyright (C) 2026 Xyragen
-- Proprietary Software
-- All Rights Reserved.
--
-- Use of this software is permitted only as authorized
-- under an applicable license agreement.
--
-- Unauthorized copying, modification, or redistribution
-- of the source code is prohibited.

local indexPath = arg[1]
local packagePatchRoot = arg[2]
if not indexPath or not packagePatchRoot then
    io.stderr:write("usage: package-closure.lua <index.yml> <packagepatch-root> <package-id>...\n")
    os.exit(2)
end

package.path = packagePatchRoot .. "/src/?.lua;"
    .. packagePatchRoot .. "/src/?/init.lua;" .. package.path

local yaml = require("config.yaml")

local file, openErr = io.open(indexPath, "rb")
if not file then
    io.stderr:write("package-closure: " .. tostring(openErr) .. "\n")
    os.exit(1)
end
local content = file:read("*a")
file:close()

local ok, document = pcall(yaml.parse, content)
if not ok or not yaml.isMapping(document) or not yaml.isSequence(document.packages) then
    io.stderr:write("package-closure: invalid package index " .. indexPath .. "\n")
    os.exit(1)
end

local dependencies = {}
for _, entry in ipairs(document.packages) do
    local id = entry.category .. "/" .. entry.name
    local list = {}
    for _, field in ipairs({ "build_dependencies", "runtime_dependencies" }) do
        local items = entry[field]
        if items ~= nil then
            if not yaml.isSequence(items) then
                io.stderr:write("package-closure: invalid " .. field .. " for " .. id .. "\n")
                os.exit(1)
            end
            for _, dependency in ipairs(items) do
                list[#list + 1] = dependency
            end
        end
    end
    dependencies[id] = list
end

local seen = {}
local queue = {}
for i = 3, #arg do
    local id = arg[i]
    if id ~= "" then
        if not dependencies[id] then
            io.stderr:write("package-closure: unknown package: " .. id .. "\n")
            os.exit(1)
        end
        queue[#queue + 1] = id
    end
end

local index = 1
while index <= #queue do
    local id = queue[index]
    index = index + 1
    if not seen[id] then
        seen[id] = true
        table.sort(dependencies[id])
        for _, dependency in ipairs(dependencies[id]) do
            if not dependencies[dependency] then
                io.stderr:write("package-closure: unknown dependency " .. dependency
                    .. " of " .. id .. "\n")
                os.exit(1)
            end
            if not seen[dependency] then
                queue[#queue + 1] = dependency
            end
        end
    end
end

local result = {}
for id in pairs(seen) do
    result[#result + 1] = id
end
table.sort(result)
for _, id in ipairs(result) do
    io.write(id .. "\n")
end
