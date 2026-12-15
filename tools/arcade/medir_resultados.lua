-- Two finish lines from the complete World input recording.
dofile(assert(os.getenv("CITY_TIMER")))
local bus = manager.machine.devices[":maincpu"].spaces.program
local frame = 0
emu.register_frame_done(function()
    frame = frame + 1
    if (frame >= 6444 and frame <= 7067) or (frame >= 34980 and frame <= 35516) then
        print(("result,%d,%d,%d,%02x,%02x,%08x,%08x,%08x,%06x,%02x,%04x"):format(
            frame, bus:read_u8(0x8049a), bus:read_u8(0x8000b), bus:read_u16(0x82750),
            bus:read_u8(0x80031), bus:read_u32(0x80492), bus:read_u32(0x82752),
            bus:read_u32(0x80482), bus:read_u32(0x8016a) >> 8,
            bus:read_u8(0x800ed), bus:read_u16(0x800ee)))
    end
    if frame == 35517 then manager.machine:exit() end
end, "results")
