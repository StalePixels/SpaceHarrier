-- A probe of the pinesy harness: saves 8K pages of the Next's RAM.
-- RAM_AT is the time, RAM_PAGES "first count", RAM_FILE the file to write.
local pinesy = ...
local at = tonumber(os.getenv("RAM_AT"))
local first, count = os.getenv("RAM_PAGES"):match("(%d+) (%d+)")
local done = false
ram_notifier = emu.add_machine_frame_notifier(function()
    if done or manager.machine.time:as_double() < at then return end
    done = true
    local f = assert(io.open(os.getenv("RAM_FILE"), "wb"))
    f:write(pinesy.ram_read(0x40000 + first * 0x2000, count * 0x2000))
    f:close()
    print("harness: expect ram saved MATCH")
end)
