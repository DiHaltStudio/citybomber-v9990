-- MAME 0.286, City Bomber (World). Timestamps are VGM samples (1/44100 s).
-- CITY_CUE isolates a command by sending it to the original sound CPU.
local machine = manager.machine
local cpu = machine.devices[":audiocpu"]
local bus = cpu.spaces.program
local main = machine.devices[":maincpu"].spaces.program
local output = assert(os.getenv("CITY_AUDIO_OUT"))
local file = assert(io.open(output, "wb"))
local positions = assert(io.open(output .. ".tsv", "w"))
positions:write("sample\tframe\tcommand\tstate\tstage\tdistance\tx\texecutor\n")
local cue = tonumber(os.getenv("CITY_CUE"))
local length = tonumber(os.getenv("CITY_CUE_FRAMES")) or 600
local pending, frame, reg, last_stage, last_state = nil, 0, 0, -1, -1
local distance, prev_scroll = 0, 0
if not cue then dofile(assert(os.getenv("CITY_TIMER"))) end
local function now() return machine.time:as_ticks(44100) end
local function emit(kind, addr, val)
    file:write(string.pack("<I4BBI2", now(), kind, addr, val))
end
local function mark(cmd, pc)
    positions:write(("%d\t%d\t%d\t%d\t%d\t%d\t%d\t%d\n"):format(now(),frame,cmd,
        main:read_u8(0x80005),main:read_u8(0x8049a), distance, main:read_u16(0x804a8),pc))
end
citybomb_audio_taps = {
    bus:install_read_tap(0xd000,0xd000,"command",function(_,v)
        if cue then
            if pending == nil then return 0xff end
            v,pending = pending,nil
        end
        emit(5,0,v)
        mark(v, cpu.state.PC.value)
        if cue then return v end
    end),
    bus:install_write_tap(0x9800,0x98ff,"scc",function(o,v) emit(1,o-0x9800,v) end),
    bus:install_write_tap(0xa000,0xa001,"fm",function(o,v)
        if o==0xa000 then reg=v elseif reg~=4 and reg~=2 and reg~=3 then emit(0,reg,v) end
    end),
    bus:install_write_tap(0xb000,0xb00d,"pcm",function(o,v) emit(2,o-0xb000,v) end),
    bus:install_read_tap(0xb000,0xb00b,"start",function(o)
        if o==0xb005 or o==0xb00b then emit(3,o-0xb000,0) end
    end),
    bus:install_write_tap(0xc000,0xc000,"pcm_banks",function(_,v) emit(4,0,v) end)
}
citybomb_audio_frame = emu.add_machine_frame_notifier(function()
    frame = frame+1
    local state,stage = main:read_u8(0x80005),main:read_u8(0x8049a)
    local scroll = main:read_u16(0x3004e0) % 256 + (main:read_u16(0x3006e0) % 2)*256
    if state==4 and stage==last_stage and last_state==4 then
        local delta = (scroll-prev_scroll)%512
        if delta<=16 then distance=distance+delta end
    elseif state==4 then distance=0 end
    prev_scroll=scroll
    if state~=last_state or stage~=last_stage then mark(-1,0) end
    last_state,last_stage=state,stage
    if cue and (frame==90 or frame==120) then
        pending = frame==90 and 0 or cue
        main:write_u8(0xf8000,8)
    end
    if cue and frame==120+length then machine:exit() end
end)
citybomb_audio_stop = emu.add_machine_stop_notifier(function()
    emit(7,0,0)
    positions:close()
    file:close()
end)
