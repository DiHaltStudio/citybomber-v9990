-- Use with -playback citybomber-partida.inp -autoboot_script ... .
local bus = manager.machine.devices[":maincpu"].spaces.program
local player = 0x82580
local frame = 0
local skid = tonumber(os.getenv("CITY_SKID_HIT"))
print("drive,frame,pad,state,substate,speed_8_8,cap_8_8,sprite_z,ground_z,target_z")
emu.register_frame_done(function()
    frame = frame + 1
    if skid and frame >= skid then
        if frame == skid then
            -- Mark the same pending oil contact as the original type-$17 actor.
            bus:write_u8(player+31, bus:read_u8(player+31) | 2)
        end
        local sat = 0x310000 + 16*139
        print(string.format("skid,%d,%d,%d,%d,%d,%d,%04X,%04X,%04X",
              frame, bus:read_u8(player+32), bus:read_u8(player+33),
              bus:read_u16(player+34), bus:read_u8(player+62), bus:read_u8(player+63),
              bus:read_u16(sat+2), bus:read_u16(sat+6), bus:read_u16(sat+8)))
        if frame == skid+72 then manager.machine:exit() end
    end
    if bus:read_u8(0x80480) ~= 0 then
        print(string.format("drive,%d,%d,%d,%d,%d,%d,%d,%d,%d",
            frame, bus:read_u8(0x80044), bus:read_u8(player + 0x20),
            bus:read_u8(player + 0x21), bus:read_u16(player + 0x22),
            bus:read_u16(player + 0x48), bus:read_u16(player + 0x02),
            bus:read_u16(player + 0x4a), bus:read_u16(player + 0x4c)))
    end
end, "drive")
