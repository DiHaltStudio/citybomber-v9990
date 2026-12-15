-- Trace the World-set camera and the hardware scroll used for the recorded picture.
local machine = manager.machine
local bus = machine.devices[":maincpu"].spaces.program
local trace = assert(io.open(assert(os.getenv("CITY_CAMERA_CSV")), "w"))
trace:write("frame,stage,distance,logic_y_q8,camera_x_q8,player_x_q8,window,mode,scroll_x\n")
local frame, distance, previous = 0, 0, 0
emu.register_frame_done(function()
    frame = frame + 1
    if frame < 3200 or (frame > 8600 and frame < 9180) then return end
    local scroll = (bus:read_u16(0x3004e0) & 255) + 256*(bus:read_u16(0x3006e0) & 1)
    if frame == 3200 or frame == 9180 then
        distance, previous = 0, scroll
    end
    distance = distance + (scroll - previous) % 512
    previous = scroll
    trace:write(table.concat({frame, frame < 9180 and 1 or 2, distance,
        bus:read_u32(0x804ac), bus:read_u32(0x804a8), bus:read_u32(0x8258c),
        bus:read_u32(0x800e0), bus:read_u16(0x800ba), bus:read_u16(0x300f30) & 255}, ","), "\n")
    if frame == 16596 then trace:close(); machine:exit() end
end, "measure_camera")
