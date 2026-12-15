-- City Bomber (World). The 68000 stores m:ss.fff in packed decimal at $80492.
-- Apply the same rule to recorded and replayed inputs at emulated frame boundaries.
local ram = manager.machine.devices[":maincpu"].spaces.program
citybomb_reloj = emu.add_machine_frame_notifier(function()
    if ram:read_u8(0x80005) == 4 and ram:read_u8(0x800e4) ~= 0 then
        if ram:read_u32(0x80492) < 0x00250000 then
            ram:write_u32(0x80492, 0x00550000)
        end
    end
end)
