-- The first results screen of the full World recording. Slots 142..148 are
-- the red timer and 149..160 contain the blue BONUS counter.
dofile(os.getenv("CITY_PROJECT").."/original/herramientas/tiempo_infinito.lua")
local bus = manager.machine.devices[":maincpu"].spaces.program
local directory = assert(os.getenv("CITY_RESULTS_DIR"))
local frame = 0
local function save(name, address, size)
    local f = assert(io.open(directory.."/6742-"..name..".bin", "wb"))
    for i = 0, size-2, 2 do f:write(string.pack(">I2", bus:read_u16(address+i))) end
    f:close()
end
emu.register_frame_done(function()
    frame = frame + 1
    if frame ~= 6742 then return end
    assert(bus:read_u8(0x80005) == 5 and bus:read_u8(0x8049a) == 0)
    save("chars", 0x200000, 65536)
    save("palette", 0x0e0000, 8192)
    save("sprites", 0x310000, 4096)
    manager.machine:exit()
end, "panel")
