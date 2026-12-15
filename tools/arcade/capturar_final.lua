-- Capture the automatic sequence in the complete World-set INP at one frame in four.
dofile(os.getenv("CITY_PROJECT").."/original/herramientas/tiempo_infinito.lua")
local bus = manager.machine.devices[":maincpu"].spaces.program
local file, elapsed
emu.register_frame_done(function()
    if not file then
        if bus:read_u8(0x8049a) ~= 4 or bus:read_u8(0x80005) ~= 5 then return end
        file = assert(io.open(os.getenv("CITY_ENDING_RAW"), "wb"))
        elapsed = 0
    end
    if elapsed % 4 == 0 then
        local pixels, width, height = manager.machine.screens[":screen"]:pixels()
        assert(width == 256 and height == 224)
        file:write(pixels)
    end
    elapsed = elapsed + 1
    if elapsed == 1560 then file:close(); manager.machine:exit() end
end, "final")
