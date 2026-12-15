-- Read the collision map used by $DFAA at the centre of each 8x8 cell.
-- Sample the same advancing native X columns as capturar_ruta.lua.
local bus = manager.machine.devices[":maincpu"].spaces.program
local dir = assert(os.getenv("CITY_GROUND_DIR"))
local function word(a) return bus:read_u16(a) end
local function scroll(base)
    return (word(base+224)&255) + ((word(base+736)&1)<<8)
end
local masks = {}
for i=0,1023 do masks[i]=bus:read_u8(0xe36c+i) end
local detail
local out, stage, previous, travel, last
local function material(off)
    local front=word(0x86000+off)
    local back=word(0x87000+off)
    local attr=word(0x212000+off)
    if detail then detail:write(string.pack(">I2I2I2I2",front,back,attr,word(0x213000+off))) end
    local shape=((front>>4)&0x1f8)+4
    if masks[shape] & 16 ~=0 then
        local kind=((front<<1)&15) + ((attr>>3)&1)
        -- D6=$ff with the alternate shape inactive, or with flag bits 3..6 all zero.
        local side=masks[shape+512]&16==0 or (front&0x78)==0
        return kind + (side and 16 or 0)
    end
    shape=((back>>4)&0x1f8)+4
    if masks[shape]&16~=0 then
        return (((back<<1)&15)+((word(0x213000+off)>>3)&1)) + 32
    end
    return ((back>>3)&15)+64
end
local function row(column)
    local bytes={}
    local sx=(column+scroll(0x300400)) % 512
    for i=0,31 do
        local sy=i*8
        local off=2*(sy//8*64+sx//8)
        bytes[#bytes+1]=string.char(material(off))
    end
    out:write(table.concat(bytes))
end
local frame=0
emu.register_frame_done(function()
    frame=frame+1
    if frame==3200 or frame==9180 then
        stage=frame==3200 and 1 or 2
        out=assert(io.open(dir.."/terrain"..stage..".raw","wb"))
        if os.getenv("CITY_GROUND_DETAIL") then detail=assert(io.open(dir.."/masks"..stage..".raw","wb")) end
        previous,travel,last=scroll(0x300400),0,0
        for k=0,31 do row(k*8-(previous%8)) end
    elseif out then
        local s=scroll(0x300400)
        local d=(s-previous)%512
        assert(d<=12)
        previous,travel=s,travel+d
        while last<travel//8 do
            last=last+1
            row(248-(s%8)-(travel//8-last)*8)
        end
    end
    if frame==8600 or frame==16596 then
        out:close();out=nil
        if detail then detail:close();detail=nil end
        if frame==16596 then manager.machine:exit() end
    end
end,"terrain")
