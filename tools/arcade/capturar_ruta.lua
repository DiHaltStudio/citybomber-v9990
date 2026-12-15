-- Capture the leading 8-pixel strip as the original board scrolls.
local cpu = manager.machine.devices[":maincpu"].spaces["program"]
local function word(a) return cpu:read_u16(a) end
local f = assert(io.open(assert(os.getenv("CITY_ROUTE_OUT")), "wb"))
local function read_scroll(base)
    return (word(base + 224) & 255) + ((word(base + 736) & 1) << 8)
end
local function capture(frame, column, distance)
    local chars, banks = {}, {}
    local line = {string.pack(">I2I2", frame, distance)}
    line[#line+1] = string.char(word(0x300f00 + 48) & 255)
    for y = 0,255,8 do
        for plane = 2,1,-1 do
            local sx = (column + read_scroll(plane == 2 and 0x300400 or 0x300000)) % 512
            local offset = 2 * (y//8 * 64 + sx//8)
            local tile = word((plane == 2 and 0x211000 or 0x210000) + offset)
            local attr = word((plane == 2 and 0x213000 or 0x212000) + offset)
            local code = tile & 2047
            local bank = attr & 127
            if not chars[code] then
                local data = {}
                for i=0,30,2 do data[#data+1]=string.pack(">I2",word(0x200000+code*32+i)) end
                chars[code]=table.concat(data)
            end
            if not banks[bank] then
                local data = {}
                for i=0,15 do
                    local addr=0xe0000+(16*bank+i)*4
                    data[#data+1]=string.pack(">I2",((word(addr)&255)<<8)|(word(addr+2)&255))
                end
                banks[bank]=table.concat(data)
            end
            line[#line+1] = string.pack(">I2I2",tile,attr) .. chars[code] .. banks[bank]
        end
    end
    f:write(table.concat(line))
end
local start_frame = tonumber(os.getenv("CITY_ROUTE_START")) or 3200
local end_frame = tonumber(os.getenv("CITY_ROUTE_END")) or 8600
local frame, prev, travel, last = 0,0,0,0
emu.register_frame_done(function()
    frame=frame+1
    if frame==start_frame then
        prev=read_scroll(0x300400)
        last=0
        for k=0,31 do capture(frame, k*8-(prev%8), k) end
    elseif frame>start_frame and frame<=end_frame then
        local s=read_scroll(0x300400)
        local delta=(s-prev)%512
        assert(delta<=12, "Non-continuous scroll at frame "..frame)
        travel=travel+delta
        prev=s
        local n=travel//8
        -- Target the new map cell at the forward edge of the viewport.
        while last<n do
            last=last+1
            capture(frame,248-(s%8)-(n-last)*8,31+last)
        end
        if frame==end_frame then f:close(); manager.machine:exit() end
    end
end,"route")
