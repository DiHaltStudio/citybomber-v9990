local machine = manager.machine
local cpu = machine.devices[":maincpu"]
local bus = cpu.spaces["program"]
local screen = machine.screens[":screen"]
local shots = {[660]="creditos",[5520]="urbano",[11880]="pasarelas",[14880]="bosque"}
local jump_capture = os.getenv("CITY_JUMP_CAPTURE") == "1"
if jump_capture then
    shots = {}
    for _,n in ipairs({3306,3308,3314,3415,3599,3700,3720,3954,3958,3965,3968,3972,3974,3977,3980,3983,3985,4240,4248,4256,4268,4282}) do
        shots[n] = tostring(n)
    end
end
local output = assert(os.getenv("CITY_DUMP_DIR"), "Falta CITY_DUMP_DIR")
local frame = 0
local stats = {}
local function dump(label, name, first, size)
    local file = assert(io.open(output .. "/" .. label .. "-" .. name .. ".bin", "wb"))
    local chunk = {}
    for addr=first,first+size-1,2 do
        chunk[#chunk+1] = string.pack(">I2",bus:read_u16(addr))
    end
    file:write(table.concat(chunk))
    file:close()
end
emu.register_frame_done(function()
    frame = frame + 1
    if frame % 7 == 0 and cpu.state["PC"] then
        local phase = frame < 2800 and "espera" or frame < 8770 and "clasificacion" or "carrera"
        local list = stats[phase] or {}
        stats[phase]=list
        local pc = cpu.state["PC"].value
        list[pc] = (list[pc] or 0) + 1
    end
    local name = shots[frame]
    if name then
        dump(name,"chars",0x200000,0x10000)
        dump(name,"tiles",0x210000,0x4000)
        dump(name,"scroll",0x300000,0x1000)
        dump(name,"sprites",0x310000,0x1000)
        dump(name,"palette",0x0e0000,0x2000)
        screen:snapshot(name .. ".png")
    end
    if jump_capture and frame == 4283 then machine:exit() end
    if frame == 17400 then
        for phase,list in pairs(stats) do
            for pc,n in pairs(list) do
                if n>3 then print(string.format("pc,%s,%06x,%d",phase,pc,n)) end
            end
        end
    end
end,"resources")
