-- Snapshot type-7 records in the actor pool used by $EEBC. Keep camera and
-- screen position to match the native world coordinates to the P1 framing.
local bus=manager.machine.devices[":maincpu"].spaces.program
local dir=assert(os.getenv("CITY_ENEMY_DIR"))
local frame, file, stage, distance, previous = 0
local geometry, next_column
local function w(a) return bus:read_u16(a) end
local function l(a) return bus:read_u32(a) end
local function b(a) return bus:read_u8(a) end
-- The 68000 indexes the 512x256 ring in its own world axes, independent of
-- tile scroll registers and screen orientation. Capture a column when it is
-- 160 px ahead of the camera, once the game has populated the ring.
local function capture_curve(px)
    local column=(px//8)%64
    local row={}
    for tile=0,31 do
        local off=2*(tile*64+column)
        local front=w(0x86000+off)
        row[#row+1]=string.char(front>>13)
    end
    geometry:write(table.concat(row))
end
-- The two tyre points at $15E7C use the current chassis pose. Preserve the
-- native material ID at the centre and both tyres for comparisons with P1.
local function material(x, y)
    local px,py=(x>>8)&255,(y>>8)&511
    local off=2*((px//8)*64+py//8)
    local front=w(0x86000+off)
    local back=w(0x87000+off)
    local function opaque(code)
        local shape=((code>>4)&0x1f8)+(py&7)
        return b(0xe36c+shape)&(1<<(px&7))~=0
    end
    if opaque(front) then return ((front*2)&15)+((w(0x212000+off)>>3)&1) end
    if opaque(back) then return ((back*2)&15)+((w(0x213000+off)>>3)&1) end
    return (back>>3)&15
end
local function s8(x) return x<128 and x or x-256 end
local function tyre(p, x, y, bias)
    local dx,dy=s8(b(p))+bias,s8(b(p+1))
    return material(x+256*dx,y+256*dy)
end
emu.register_frame_done(function()
    frame=frame+1
    if frame==3200 or frame==9180 then
        stage=frame==3200 and 1 or 2
        file=assert(io.open(dir.."/actors"..stage..".csv","w"))
        file:write("frame,slot,distance,camX,playerY,playerX,screenLong,screenCross,posLong,posCross,angle,speed,target,base,accel,lane,steer,turn,ai,state,flags,sub,graphic,type,script,worldCamera,visibleLong,visibleCross,turnDistance,turnOrder,material,materialL,materialR\n")
        geometry=assert(io.open(dir.."/curvas"..stage..".raw","wb"))
        next_column=0
        distance,previous=0,nil
    end
    if not file then return end
    local ahead=w(0x80098)+160
    while next_column<=ahead do
        capture_curve(next_column)
        next_column=next_column+8
    end
    local scroll=(w(0x3004e0)&255)+256*(w(0x3006e0)&1)
    if previous then distance=distance+(scroll-previous)%512 end
    previous=scroll
    for i=0,39 do
        local a=0x82700+i*128
        if b(a)~=0 and (b(a+20)==7 or b(a+20)==16 or b(a+20)==17) then
            local record={frame,i,distance,w(0x300f00+48)&255,l(0x825b0),l(0x825b4),w(a+24),w(a+26),l(a+48),l(a+52),w(a+32),w(a+34),w(a+86),w(a+56),w(a+88),l(a+64),w(a+38),w(a+36),b(a+42),b(a+43),b(a),b(a+23),w(a+6),b(a+20),l(a+38)}
            local x,y=l(a+12),l(a+8)
            local pose=(w(a+86)~=0 or w(a+88)~=0) and 0 or b(a+43)&15
            local t=0x99f2+8*pose
            for _,value in ipairs({w(0x8009a),y,x,w(a+58),w(a+78),
                                    material(x,y),tyre(t,x,y,2),tyre(t+2,x,y,-2)}) do
                record[#record+1]=value
            end
            file:write(table.concat(record,","),"\n")
        end
    end
    if frame==8600 or frame==16596 then
        file:close();file=nil
        geometry:close()
        if frame==16596 then manager.machine:exit() end
    end
end,"enemies")
