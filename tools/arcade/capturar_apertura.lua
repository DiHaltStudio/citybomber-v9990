-- After P1 START in the complete reference, before the first starting grid.
dofile(os.getenv("CITY_PROJECT").."/original/herramientas/tiempo_infinito.lua")
local file = assert(io.open(os.getenv("CITY_INTRO_RAW"), "wb"))
local frame = 0
emu.register_frame_done(function()
    frame=frame+1
    if frame>=805 and frame<1745 and (frame-805)%4==0 then
        local pixels,w,h=manager.machine.screens[":screen"]:pixels()
        assert(w==256 and h==224)
        file:write(pixels)
    end
    if frame==1745 then file:close(); manager.machine:exit() end
end,"apertura")
