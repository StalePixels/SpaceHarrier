-- The original, in MAME's `spectrum` from a .z80 of its menu: starts a game with
-- nobody at the keys, and writes every thing once in a pass, for compare.py.
-- ORIG_OUT is the file to write. ORIG_JUMP, "seconds address stage", is as
-- STATE_JUMP of state.lua, and ORIG_THEN, "passes address", as STATE_THEN. The player has 9 lives all the time.
local mem = manager.machine.devices[":maincpu"].spaces["program"]
local cpu = manager.machine.devices[":maincpu"].state
local out = assert(io.open(os.getenv("ORIG_OUT"), "w"))
local jump_at, jump_to, jump_stage = (os.getenv("ORIG_JUMP") or ""):match("([%d.]+) (%x+) (%d+)")
local then_at, then_to = (os.getenv("ORIG_THEN") or ""):match("(%d+) (%x+)")
local in_stage = 0
local function b(a) return mem:read_u8(a) end
local function key(on)
    for _, port in pairs(manager.machine.ioport.ports) do
        for name, field in pairs(port.fields) do
            if name:match("^s    S    NOT") then if on then field:set_value(1) else field:clear_value() end end
        end
    end
end
-- The loop sets 0xFD44 to 1 once in a pass, at 0xBA5B.
pass_tap = mem:install_write_tap(0xFD44, 0xFD44, "pass", function()
    local pc = cpu.PC.value
    if pc < 0xBA50 or pc > 0xBA60 then return end
    local s = string.format("%.3f stage %d speed %d horizon %02x boss %02x hits %d,%d script %02x%02x floor %d,%d things",
        manager.machine.time:as_double(), b(0xFD36), b(0xFD12), b(0x9709), b(0xFD20), b(0xFD42), b(0xFD43), b(0xFD38), b(0xFD37), b(0xFD07), b(0xFD08))
    local at, n = 0xE801, 0
    while at ~= 0xE800 + b(0xFD0C) and n < 20 do
        local i = 0xE800 + b(at)
        s = s .. string.format(" %02x:z%d,x%d,h%d,r%d,s%d,t%d,f%02x", b(i + 1), b(i + 3), b(i + 4), b(i + 5), b(i), b(i + 7), b(i + 8), b(i + 9))
        at, n = i - 1, n + 1
    end
    out:write(s, "\n")
    if jump_at and manager.machine.time:as_double() > tonumber(jump_at) then
        mem:write_u8(0xFD37, tonumber(jump_to, 16) & 255) mem:write_u8(0xFD38, tonumber(jump_to, 16) >> 8)
        mem:write_u8(0xFD36, tonumber(jump_stage))
        jump_at = nil
    end
    if jump_stage and not jump_at and b(0xFD36) == tonumber(jump_stage) + 1 then
        in_stage = in_stage + 1
        if then_at and in_stage == tonumber(then_at) then
            mem:write_u8(0xFD37, tonumber(then_to, 16) & 255) mem:write_u8(0xFD38, tonumber(then_to, 16) >> 8)
        end
    end
    mem:write_u8(0xFD5F, 9)
end)
local n = 0
frame_notifier = emu.add_machine_frame_notifier(function()
    n = n + 1
    if n == 120 then key(true) elseif n == 126 then key(false) end
end)
