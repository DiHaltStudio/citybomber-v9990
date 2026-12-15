-- Capture an offline guide for the keyboard integration test. The cartridge
-- never reads the guide. MAME's full World INP supplies one target per 8 px.
local root = assert(os.getenv("CITY_PROJECT"))
dofile(root.."/original/herramientas/tiempo_infinito.lua")
local bus = manager.machine.devices[":maincpu"].spaces.program
local out = assert(io.open(os.getenv("CITY_PILOT_LINE"), "w"))
local previous_stage, previous_step = -1, -1
emu.register_frame_done(function()
    if bus:read_u8(0x80005) ~= 4 or bus:read_u8(0x800e4) == 0 then return end
    local stage = bus:read_u8(0x8049a)
    if previous_stage == 4 and stage == 0 then out:close(); manager.machine:exit(); return end
    if stage ~= previous_stage then previous_step = -1; previous_stage = stage end
    local step = bus:read_u32(0x804ac) >> 11
    if step <= previous_step then return end
    local x = bus:read_u32(0x8258c) >> 8
    local buttons = bus:read_u8(0x80044)
    while previous_step < step do
        previous_step = previous_step + 1
        out:write(string.format("%d %d %d\n", stage, x, buttons))
    end
end, "pilot")
