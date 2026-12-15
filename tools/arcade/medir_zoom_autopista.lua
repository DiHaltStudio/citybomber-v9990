-- World set, complete INP with the same clock rule used during recording.
local machine = manager.machine
local cpu = machine.devices[":maincpu"]
local bus = cpu.spaces.program
local directory = assert(os.getenv("CITY_COURSE_DIR"))
dofile(assert(os.getenv("CITY_PROJECT")) .. "/original/herramientas/tiempo_infinito.lua")
local goals = assert(io.open(directory .. "/zoom-tabla.csv", "w"))
local frames = assert(io.open(directory .. "/zoom-sat.csv", "w"))
goals:write("frame,actor,type,pc,x,y,material,index,before,target,logicYQ8,drawYQ8,logicXQ8,drawXQ8,tyreYQ8,tyreXQ8,pose,speedQ8\n")
frames:write("frame,actor,type,slot,camY,camX,worldX,worldY,zoom,state,code,palette,satZoom,satX,satY,logicYQ8,drawYQ8,logicXQ8,drawXQ8,renderCamYQ8,renderCamXQ8\n")
local frame, started = 0, false
local function active()
    return bus:read_u8(0x8049a) == 2 and bus:read_u8(0x80005) == 4 and bus:read_u8(0x800e4) ~= 0
end
local function tile_read(base, addr, value, player)
    if not started or not active() then return end
    local actor = cpu.state[player and "A1" or "A0"].value & 0xffffff
    local pc = cpu.state.PC.value
    -- Instruction prefetch may read the next table as well as an operand.
    if pc ~= 0x161ea and pc ~= 0x85c6 and pc ~= 0x85e6 then return end
    if not (actor == 0x82580 or actor >= 0x82700 and actor < 0x82c00) then return end
    local material = player and bus:read_u8(actor+42) or cpu.state.D4.value & 15
    local x = bus:read_u32(actor+52) >> 8 & 65535
    local y = bus:read_u32(actor+48) >> 8 & 65535
    -- At the enemy table read D6/D7 still contain the chosen tyre's Y/X
    -- from the exchange at $15F84. Player probes follow a separate path.
    local tyreY = not player and (cpu.state.D6.value & 0x7fffffff) or ""
    local tyreX = not player and (cpu.state.D7.value & 0x7fffffff) or ""
    local pose = not player and bus:read_u8(actor+43) & 15 or ""
    if not player and (bus:read_u16(actor+86) ~= 0 or bus:read_u16(actor+88) ~= 0) then pose = 0 end
    goals:write(("%d,%x,%d,%x,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%s,%s,%s,%d\n"):format(frame,actor,
        bus:read_u8(actor+20),pc,x,y,material,(addr-base)//2,bus:read_u16(actor+2),value,
        bus:read_u32(actor+48),bus:read_u32(actor+8),bus:read_u32(actor+52),bus:read_u32(actor+12),
        tyreY,tyreX,pose,bus:read_u16(actor+34)))
end
city_highway_reads = {
    bus:install_read_tap(0x16212,0x16221,"traffic_scale",function(a,v) tile_read(0x16212,a,v,false) end),
    bus:install_read_tap(0x85ee,0x85fd,"player_scale",function(a,v) tile_read(0x85ee,a,v,true) end)
}
local function actor_frame(actor)
    if bus:read_u8(actor) == 0 then return end
    local slot = 128 + bus:read_u8(actor+1)
    local sat = 0x310000 + slot*16
    local size, zoom, code, attr = bus:read_u16(sat+2), bus:read_u16(sat+4),
                                  bus:read_u16(sat+6), bus:read_u16(sat+8)
    if (zoom & 0xff00) ~= 0 or (code & 0xff00) == 0xff00 then code = code & 255 end
    local areas = {1024,512,512,4096,64,128,128,256}
    code = (code + ((attr & 0xc0) << 2))*128 // areas[((size >> 3) & 7)+1]
    frames:write(("%d,%x,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d\n"):format(frame,actor,
        bus:read_u8(actor+20),slot,bus:read_u16(0x80098),bus:read_u16(0x8009a),
        bus:read_u32(actor+52)>>8 & 65535,bus:read_u32(actor+48)>>8 & 65535,
        bus:read_u16(actor+2),bus:read_u8(actor+(actor==0x82580 and 32 or 56)),code,(attr>>1)&15,
        (zoom&255)+(size&192)*4,(bus:read_u16(sat+10)&255)-256*(attr&1),bus:read_u16(sat+12)&255,
        bus:read_u32(actor+48),bus:read_u32(actor+8),bus:read_u32(actor+52),bus:read_u32(actor+12),
        bus:read_u32(0x80088),bus:read_u32(0x80080)))
end
emu.register_frame_done(function()
    frame = frame+1
    if active() then
        started = true
        actor_frame(0x82580)
        for actor=0x82700,0x82b80,128 do actor_frame(actor) end
    elseif started and bus:read_u8(0x80005) ~= 4 then
        goals:close()
        frames:close()
        machine:exit()
    end
end,"highway_zoom")
