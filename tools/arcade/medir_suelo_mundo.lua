-- Run with the complete World-set INP and CITY_COURSE_DIR naming the trace directory.
local directory = assert(os.getenv("CITY_COURSE_DIR"))
dofile(assert(os.getenv("CITY_PROJECT")) .. "/original/herramientas/tiempo_infinito.lua")
local cpu = manager.machine.devices[":maincpu"]
local bus = cpu.spaces.program
local ground = assert(io.open(directory .. "/material.csv", "w"))
local axes = assert(io.open(directory .. "/ejes.csv", "w"))
local frame = 0

-- $821A writes the returned direction to +$53 of the player. At this point
-- D4 still holds the material returned by $DFAA for the centre of the car.
city_material_tap = bus:install_write_tap(0x825d2, 0x825d3, "material", function(_, _, mask)
    if mask == 255 and cpu.state.PC.value == 0x821e and bus:read_u8(0x80005) == 4 then
        local x = (bus:read_u32(0x825b4) >> 8) & 65535
        local y = (bus:read_u32(0x825b0) >> 8) & 65535
        ground:write(table.concat({frame, bus:read_u8(0x8049a)+1, x, y, cpu.state.D4.value & 15}, ","), "\n")
    end
end)

local function scroll(base, index, longitudinal)
    local low = bus:read_u16(base + 2*index) & 255
    if longitudinal then return low | ((bus:read_u16(base + 512 + 2*index) & 1) << 8) end
    return low
end

emu.register_frame_done(function()
    frame = frame + 1
    if frame%16 ~= 0 or bus:read_u8(0x80005) ~= 4 or bus:read_u8(0x800e4) == 0 then return end
    local record = {frame, bus:read_u8(0x8049a)+1}
    for _, base in ipairs({0x300000, 0x300400, 0x300f00, 0x300f80}) do
        local longitudinal = base < 0x300800
        local first = scroll(base, 0, longitudinal)
        local different = 0
        for i = 1, (longitudinal and 255 or 63) do
            if scroll(base, i, longitudinal) ~= first then different = different + 1 end
        end
        record[#record+1] = first
        record[#record+1] = different
    end
    axes:write(table.concat(record, ","), "\n")
end, "course_axes")
