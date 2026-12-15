-- Capture the displayed World-set image and the physical scroll on that very frame.
-- Use the complete INP for "completa"/"centro", the two-course INP for "corta".
local root = assert(os.getenv("CITY_PROJECT"))
local mode = assert(os.getenv("CITY_ROAD_MODE"))
local targets = {
    completa = {[5230]="ciudad-oeste", [9936]="campo", [14877]="tunel", [18499]="volcan", [29170]="rancho"},
    centro = {[5090]="ciudad-desvio", [5578]="ciudad-centro"},
    corta = {[7350]="ciudad-curva"},
}
local plan = assert(targets[mode])
if mode~="corta" then dofile(root.."/original/herramientas/tiempo_infinito.lua") end
local machine = manager.machine
local bus = machine.devices[":maincpu"].spaces.program
local screen = machine.screens[":screen"]
local function word(a) return bus:read_u16(a) end
local frame, stage, previous, travel = 0, nil, 0, 0
emu.register_frame_done(function()
    frame = frame + 1
    if bus:read_u8(0x80005)~=4 or bus:read_u8(0x800e4)==0 then return end
    local current = bus:read_u8(0x8049a)+1
    local scroll = (word(0x3004e0)&255) + 256*(word(0x3006e0)&1)
    if current~=stage then stage, previous, travel = current, scroll, 0 end
    travel, previous = travel + (scroll-previous)%512, scroll
    local camera, hardware = word(0x8009a), word(0x300f30)&255
    if mode=="centro" and travel>=20900 and travel<25200 then
        -- Hold the camera in its legal central lane. The original renderer
        -- and the INP continue to supply all tiles, sprites and scroll timing.
        bus:write_u32(0x804a8,256<<8)
    end
    if plan[frame] then
        screen:snapshot(plan[frame]..".png")
        print(string.format("%s %d %d %d %d",plan[frame],stage,travel,frame,
                            camera + ((hardware-camera+128)%256)-128))
        plan[frame] = nil
        if not next(plan) then machine:exit() end
    end
end,"road_views")
