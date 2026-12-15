-- Complete the existing leading rows where the 68000 pans laterally.
-- Each source row stores 32 consecutive 8px cells at RAM[$8009A] rounded down.
local bus = manager.machine.devices[":maincpu"].spaces.program
local out = assert(os.getenv("CITY_WORLD_DIR"))
local frame, stage, origins, sides, previous, distance, last_column = 0
local touched = {}
local function word(a) return bus:read_u16(a) end
local function scroll()
    return (word(0x3004e0) & 255) + ((word(0x3006e0) & 1) << 8)
end
local function first_row(row, left)
    origins:write(string.char(left))
    touched[row] = {left, left+31}
end
local function cell(x, y)
    local index = 2*((x%32)*64+y%64)
    sides:write(string.pack(">I2I1I2I2I2I2", y, x,
        word(0x211000+index), word(0x213000+index),
        word(0x210000+index), word(0x212000+index)))
end
emu.register_frame_done(function()
    frame = frame+1
    if frame==3200 or frame==9180 then
        stage = frame==3200 and 1 or 2
        origins = assert(io.open(out.."/origen"..stage..".raw","wb"))
        sides = assert(io.open(out.."/laterales"..stage..".raw","wb"))
        previous, distance, last_column = scroll(), 0, word(0x8009a)//8
        touched = {}
        for y=0,31 do first_row(y,last_column) end
    elseif origins then
        local s, left = scroll(), word(0x8009a)//8
        local old = distance//8
        distance = distance+(s-previous)%512
        previous = s
        local now = distance//8
        for y=old+32,now+31 do first_row(y,left) end
        if left~=last_column then
            for y=now,now+31 do
                local interval = touched[y]
                for x=left,interval[1]-1 do cell(x,y) end
                for x=interval[2]+1,left+31 do cell(x,y) end
                interval[1] = math.min(left,interval[1])
                interval[2] = math.max(left+31,interval[2])
            end
            last_column = left
        end
    end
    if frame==8600 or frame==16596 then
        origins:close()
        sides:close()
        origins = nil
        if frame==16596 then manager.machine:exit() end
    end
end, "world_rows")
