-- MAME 0.286. Frame numbers match capturar.lua, starting at one after boot.
local ram = manager.machine.devices[":maincpu"].spaces.program
local marks = {}
for _, f in ipairs({3171, 3172, 8564, 8565, 8628, 9140, 9184, 9185, 16515, 16516, 16517}) do
    marks[f] = true
end
local frame, last_bonus = 0, 0
emu.register_frame_done(function()
    frame = frame + 1
    if frame < 3100 or frame > 16517 then return end
    local bonus = ram:read_u32(0x800ec) & 0xffffff
    if marks[frame] or bonus ~= last_bonus then
        print(string.format("CLOCK %5d state=%02x stage=%02x enabled=%02x clock=%08x count_bonus=%06x",
            frame, ram:read_u8(0x80005), ram:read_u8(0x8049a), ram:read_u8(0x800e4),
            ram:read_u32(0x80492), bonus))
    end
    last_bonus = bonus
end, "reloj")
