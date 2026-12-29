-- A probe of the pinesy harness: writes the game's state twice a second.
-- GAME_MAP is the link map of the NEX, STATE_FILE the file to write.
-- STATE_POKE, "name offset value; ..." is written on every frame.
local pinesy = ...
local at = {}
for line in io.lines(os.getenv("GAME_MAP")) do
    local name, hex, section = line:match("^_([%w_]+)%s*= %$(%x+) ; addr, public, , ([%w_]+)")
    if name and section == "main" then at[name] = tonumber(hex, 16) end
end
local ram = {[2] = 10, [3] = 11, [4] = 4, [5] = 5, [6] = 0, [7] = 1}     -- the pages of main memory
local mem = manager.machine.devices[":maincpu"].spaces["program"]
local function where(name)
    local a = assert(at[name], "no " .. name .. " in the map")
    return 0x40000 + ram[a >> 13] * 0x2000 + (a & 0x1FFF)
end
local function read(name, n) return pinesy.ram_read(where(name), n or 1) end
local pokes = {}
for name, offset, value in (os.getenv("STATE_POKE") or ""):gmatch("([%w_]+) (%d+) (%d+)") do
    pokes[#pokes + 1] = {at[name] + tonumber(offset), tonumber(value)}
end
-- The place in the level script, in the rules' bank (pages 32 and 33).
local script
for line in io.lines(os.getenv("GAME_MAP")) do
    local hex = line:match("^_script%s*= %$(%x+) ; addr, local, , rules_c,")
    if hex then script = 0x40000 + 32 * 0x2000 + (tonumber(hex, 16) & 0x3FFF) end
end
local script_was = 0
-- STATE_JUMP, "time address stage": at the time, the level script goes on at the
-- address, with the stage before. An address of an F4 starts the next stage.
local jump_at, jump_to, jump_stage = (os.getenv("STATE_JUMP") or ""):match("([%d.]+) (%x+) (%d+)")
-- STATE_THEN, "passes address": so many passes after the jump's stage starts, the
-- script goes on at another address, such as a boss.
local then_at, then_to = (os.getenv("STATE_THEN") or ""):match("(%d+) (%x+)")
local then_from
local log = assert(io.open(os.getenv("STATE_FILE") .. ".script", "w"))
local out = assert(io.open(os.getenv("STATE_FILE"), "w"))
-- STATE_AIM, types such as "54 58": in a fight the player is always before the first
-- thing of these types that it finds, and cannot be hit.
local aims = {}
for t in (os.getenv("STATE_AIM") or ""):gmatch("%x+") do aims[#aims + 1] = tonumber(t, 16) end
local function aim()
    local t = read("things", 17 * 13)
    for _, want in ipairs(aims) do
        for i = 0, 12 do
            local kind, z, x = t:byte(i * 17 + 1, i * 17 + 3)
            local row = t:byte(i * 17 + 12)
            if kind == want and z > 4 and x > 16 and x < 112 then
                mem:write_u8(at.player_x, x // 4 - 1)
                mem:write_u8(at.player_row, math.max(4, math.min(60, (row - 8) & 252)))
                return
            end
        end
    end
end
local n = 0
state_notifier = emu.add_machine_frame_notifier(function()
    n = n + 1
    if jump_at and manager.machine.time:as_double() >= tonumber(jump_at) then
        local ram = emu.item(manager.machine.devices[":ram"].items["0/m_pointer"])
        ram:write(script, tonumber(jump_to, 16) & 255)
        ram:write(script + 1, tonumber(jump_to, 16) >> 8)
        mem:write_u8(at.stage, tonumber(jump_stage))
        jump_at = nil
    end
    if then_at and jump_stage and not jump_at and read("stage"):byte() == tonumber(jump_stage) + 1 then
        local pass = read("passes"):byte() + 256 * read("passes", 2):byte(2)
        then_from = then_from or pass
        if pass - then_from == tonumber(then_at) then
            local ram = emu.item(manager.machine.devices[":ram"].items["0/m_pointer"])
            ram:write(script, tonumber(then_to, 16) & 255)
            ram:write(script + 1, tonumber(then_to, 16) >> 8)
            then_at = nil
        end
    end
    if #aims > 0 and read("boss"):byte() & 1 == 1 then aim() end
    if n > 1000 then for _, p in ipairs(pokes) do mem:write_u8(p[1], p[2]) end end
    local lo, hi = pinesy.ram_read(script, 2):byte(1, 2)
    local points = 0
    for i = 1, 10 do points = points * 10 + read("score", 10):byte(i) end
    if lo + 256 * hi ~= script_was then
        script_was = lo + 256 * hi
        log:write(string.format("%d %04x speed %d horizon %02x\n", points, script_was, read("speed"):byte(), read("horizon"):byte())) log:flush()
    end
    if n % (tonumber(os.getenv("STATE_EVERY") or 25)) ~= 0 then return end
    local b = function(name) return read(name):byte() end
    local cpu = manager.machine.devices[":maincpu"].state
    local s = string.format("pc %04x sp %04x ", cpu.PC.value, cpu.SP.value) .. string.format("%.2f passes %d frames %d late %d missed %d sprites %d stage %d lives %d speed %d flags %02x x %d row %d horizon %02x boss %02x floor %d %d hits %d,%d score %s things",
        manager.machine.time:as_double(), read("passes"):byte() + 256 * read("passes", 2):byte(2), b("frames"), b("late"), b("missed"), b("view_sprites"), b("stage"), b("lives"), b("speed"), b("player_flags"),
        b("player_x"), b("player_row"), b("horizon"), b("boss"), b("floor_x"), b("floor_z"), b("hits"), read("hits", 2):byte(2),
        (read("score", 10):gsub(".", function(c) return tostring(c:byte()) end)))
    local t = read("things", 17 * 13)
    for i = 0, 12 do
        local a = {t:byte(i * 17 + 1, i * 17 + 17)}
        if a[1] ~= 0 then s = s .. string.format(" %02x:z%d,x%d,h%d,r%d,s%d,t%d,f%02x", a[1], a[2], a[3], a[4], a[12], a[5], a[6], a[7]) end
    end
    out:write(s, "\n") out:flush()
end)
