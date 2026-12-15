-- Record the actual standing tree descriptors written to the 20 native slots.
local bus=manager.machine.devices[":maincpu"].spaces.program
local output=assert(io.open(os.getenv("CITY_TREE_CSV"),"w"))
dofile(assert(os.getenv("CITY_PROJECT")).."/original/herramientas/tiempo_infinito.lua")
output:write("frame,stage,distance,slot,y,x,pattern,flags,zoom\n")
local frame,stage=0,-1
local active={}
emu.register_frame_done(function()
    frame=frame+1
    local s=bus:read_u8(0x8049a)
    if bus:read_u8(0x80005)~=4 or (s~=1 and s~=4) then return end
    if s~=stage then active={};stage=s end
    for slot=0,19 do
        local a=0x83100+128*slot
        if bus:read_u8(a)==0 or bus:read_u8(a+20)~=4 then
            active[slot]=nil
        else
            local y=bus:read_u32(a+8)//256
            if active[slot]~=y and bus:read_u8(a+42)==0 then
                local x=bus:read_u32(a+12)//256
                output:write(string.format("%d,%d,%d,%d,%d,%d,%d,%d,%d\n", frame,s+1,
                    bus:read_u16(0x80098),slot,y,x,bus:read_u16(a+6),bus:read_u16(a+4),bus:read_u16(a+2)))
                active[slot]=y
            end
        end
    end
    if frame%256==0 then output:flush() end
end,"arboles")
emu.register_stop(function() output:close() end)
