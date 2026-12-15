-- World complete INP. A single snapshot contains the pursuit car's poses,
-- the driver's dropped obstacle and the palette while both are visible.
local p = manager.machine.devices[":maincpu"].spaces.program
local root = assert(os.getenv("CITY_PROJECT"))
local out = assert(os.getenv("CITY_ACTOR07_DUMP"))
dofile(root.."/original/herramientas/tiempo_infinito.lua")
local frame = 0
emu.register_frame_done(function()
    frame = frame + 1
    if frame ~= 17616 then return end
    assert(p:read_u8(0x8049a) == 3, "Falta el volcán en el fotograma de referencia")
    local f = assert(io.open(out,"wb"))
    for _,region in ipairs({{0x200000,0x10000},{0x310000,0x1000},{0x0e0000,0x2000}}) do
        local words = {}
        for offset = 0,region[2]-1,2 do
            words[#words+1] = string.pack(">I2",p:read_u16(region[1]+offset))
        end
        f:write(table.concat(words))
    end
    f:close()
    manager.machine:exit()
end,"coche07")
