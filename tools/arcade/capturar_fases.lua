-- Record entering map rows, collision words and camera windows from a complete INP.
-- CITY_COURSE_DIR contains transient dumps; the ROM uses the compressed resources.
local machine=manager.machine
local bus=machine.devices[":maincpu"].spaces.program
local dir=assert(os.getenv("CITY_COURSE_DIR"))
dofile(assert(os.getenv("CITY_PROJECT")).."/original/herramientas/tiempo_infinito.lua")
local function w(a) return bus:read_u16(a) end
local function b(a) return bus:read_u8(a) end
local function scroll(base) return (w(base+224)&255) | ((w(base+736)&1)<<8) end
local files={}
local seen={}
local first_stage=tonumber(os.getenv("CITY_FIRST_STAGE")) or 1
local function camera_column(number)
    local x=w(0x8009a)
    if number==3 then x=(x-0x4000+128)&0xffff end
    return x//8
end
local frame,stage,travel,prev,last,left=0,nil,0,0,0,0
local touched={}
local shapes={}
for i=0,1023 do shapes[i]=b(0xe36c+i) end
local function row(id, column)
    local chars,pals,route,terrain,detail={},{},{},{},{}
    route[1]=string.pack(">I2I2B",frame%65536,id,w(0x300f30)&255)
    local native={}
    for plane=1,2 do native[plane]=((column+scroll(plane==2 and 0x300400 or 0x300000))%512)//8 end
    for x=0,31 do
        local attrs={}
        for plane=2,1,-1 do
            local off=2*(x*64+native[plane])
            local tile=w(0x210000+(plane-1)*4096+off)
            local attr=w(0x212000+(plane-1)*4096+off)
            attrs[plane]=attr
            local code,bank=tile&2047,attr&127
            if not chars[code] then
                local c={}
                for j=0,30,2 do c[#c+1]=string.pack(">I2",w(0x200000+32*code+j)) end
                chars[code]=table.concat(c)
            end
            if not pals[bank] then
                local p={}
                for j=0,15 do
                    local a=0xe0000+(bank*16+j)*4
                    p[#p+1]=string.pack(">I2",((w(a)&255)<<8)|(w(a+2)&255))
                end
                pals[bank]=table.concat(p)
            end
            route[#route+1]=string.pack(">I2I2",tile,attr)..chars[code]..pals[bank]
        end
        local off=2*(x*64+native[2])
        local k,back=w(0x86000+off),w(0x87000+off)
        local primary=((k>>4)&0x1f8)+4
        local secondary=((back>>4)&0x1f8)+4
        local m=(back>>3)&15
        if shapes[primary]&16~=0 then m=((k*2)&15)+((attrs[1]>>3)&1)
        elseif shapes[secondary]&16~=0 then m=((back*2)&15)+((attrs[2]>>3)&1) end
        terrain[#terrain+1]=string.char(m)
        detail[#detail+1]=string.pack(">I2I2I2I2",k,back,attrs[1],attrs[2])
    end
    files.ruta:write(table.concat(route))
    files.terrain:write(table.concat(terrain))
    files.masks:write(table.concat(detail))
    files.origen:write(string.char(left&255))
    touched[id]={left,left+31}
end
local function close_stage()
    print(string.format("Fase %d: %d px, %d filas, último fotograma %d",stage,travel,last+32,frame))
    for _,f in pairs(files) do f:close() end
    files={}
    stage=nil
end
local function snapshot(distance)
    local name=string.format("stage%d-%05d-%05d", stage,distance,frame)
    machine.screens[":screen"]:snapshot(name..".png")
    local f=assert(io.open(dir.."/"..name..".bin","wb"))
    for _,region in ipairs({{0x200000,65536},{0x310000,4096},{0xe0000,8192}}) do
        local data={}
        for a=region[1],region[1]+region[2]-1,2 do data[#data+1]=string.pack(">I2",w(a)) end
        f:write(table.concat(data))
    end
    f:close()
end
emu.register_frame_done(function()
    frame=frame+1
    local active=b(0x80005)==4 and b(0x800e4)~=0
    local number=b(0x8049a)+1
    -- The final escape hands control to the arcade driver before the road ends.
    local ending_drive = stage==5 and b(0x80005)==5 and travel<w(0x3a60+8)
    if stage and (number~=stage or (b(0x80005)~=4 and not ending_drive)) then close_stage() end
    if not stage and active and not seen[number] and number>=first_stage then
        seen[number]=true
        stage=number
        for _,name in ipairs({"ruta","terrain","masks","origen","laterales"}) do
            files[name]=assert(io.open(dir.."/"..name..stage..".raw","wb"))
        end
        prev,travel,last,left=scroll(0x300400),0,0,camera_column(number)
        print(string.format("Fase %d inicio %d scroll %d izquierda %d",stage,frame,prev,left))
        touched={}
        for k=0,31 do row(k,k*8-(prev%8)) end
        snapshot(0)
    elseif stage then
        local s=scroll(0x300400)
        local delta=(s-prev)%512
        assert(delta<=16, "Salto de scroll en fotograma "..frame.." delta "..delta)
        local old=travel
        travel,prev=travel+delta,s
        local prev_left=left
        left=camera_column(number)
        local now=travel//8
        while last<now do
            last=last+1
            row(31+last,248-(s%8)-(now-last)*8)
        end
        if left~=prev_left and math.abs(left-prev_left)<32 then
            for y=now,now+31 do
                local bounds=touched[y]
                local function side(x)
                    local idx=2*((x%32)*64+(y%64))
                    files.laterales:write(string.pack(">I2BI2I2I2I2",y,x&255,w(0x211000+idx),w(0x213000+idx),w(0x210000+idx),w(0x212000+idx)))
                end
                for x=left,bounds[1]-1 do side(x) end
                for x=bounds[2]+1,left+31 do side(x) end
                bounds[1],bounds[2]=math.min(bounds[1],left),math.max(bounds[2],left+31)
            end
        end
        if old//1024~=travel//1024 then snapshot(travel) end
    end
end,"captura_circuitos")
