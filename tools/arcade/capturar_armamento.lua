-- Capture the native character RAM, sprite palettes and evaluated sprite list.
local machine = manager.machine
local bus = machine.devices[":maincpu"].spaces.program
local directory = assert(os.getenv("CITY_WEAPON_ART_DIR"), "Falta CITY_WEAPON_ART_DIR")
local frames = {}
for _,f in ipairs({3700,3909,3910,3962,3971,3982,9836,9978,9982,9990,10008}) do
    frames[f] = true
end
local function save(frame, name, address, size)
    local file = assert(io.open(directory.."/"..frame.."-"..name..".bin", "wb"))
    local data = {}
    for offset = 0, size-2, 2 do
        data[#data+1] = string.pack(">I2",bus:read_u16(address+offset))
    end
    file:write(table.concat(data))
    file:close()
end
local frame = 0
emu.register_frame_done(function()
    frame = frame+1
    if frames[frame] then
        save(frame,"chars",0x200000,65536)
        save(frame,"palette",0x0e0000,8192)
        save(frame,"sprites",0x310000,4096)
    end
    if frame == 10009 then machine:exit() end
end,"weapon_art")
