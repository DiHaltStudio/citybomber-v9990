-- MAME 0.286. Dump the scoreboard and BCD awards during the user's input recording.
local m = manager.machine
local cpu = m.devices[":maincpu"]
local bus = cpu.spaces.program
local out = assert(io.open(assert(os.getenv("CITY_SCORE_OUT")), "w"))
dofile(assert(os.getenv("CITY_TIMER")))
local frame, last, last_phase = 0, nil, nil
out:write("frame,pc,address,data,mask,score,high,pending,tally,state,stage,scrollY,speed,playerState,ptr,caller,actor,type,flags,clock\n")
local function record(pc, off, value, mask)
    local sp = (cpu.state.USP or cpu.state.SP).value & 0xffffff
    local actor = cpu.state.A0.value & 0xffffff
    local object = actor >= 0x82000 and actor < 0x85000
    local caller = sp >= 0x80000 and sp < 0x88000 and bus:read_u32(sp) or 0
    out:write(("%d,%x,%x,%x,%x,%08x,%08x,%08x,%08x,%d,%d,%04x,%04x,%d,%06x,%06x,%06x,%02x,%02x,%08x\n"):format(
        frame,pc,off,value,mask,bus:read_u32(0x80482),bus:read_u32(0x8005c),
        bus:read_u32(0x800fe),bus:read_u32(0x82752),bus:read_u8(0x80005),
        bus:read_u8(0x8049a),bus:read_u16(0x80098),bus:read_u16(0x82580+34),
        bus:read_u8(0x82580+32),cpu.state.A6.value&0xffffff,caller&0xffffff,actor,
        object and bus:read_u8(actor+20) or 0, object and bus:read_u8(actor+31) or 0,bus:read_u32(0x80492)))
end
city_score_taps={
  bus:install_write_tap(0x80400,0x8043f,"score_queue",function(o,v,mask)
      if (v & 0xff00)==0x0900 and cpu.state.PC.value>=0xc98 and cpu.state.PC.value<0xcb0 then
          record(cpu.state.PC.value,o,v,mask)
      end end),
  bus:install_write_tap(0x80482,0x80485,"player_score",function(o,v,mask)
      record(cpu.state.PC.value,o,v,mask) end),
  bus:install_write_tap(0x800fe,0x80101,"result_add",function(o,v,mask)
      local pc=cpu.state.PC.value
      if pc>=0x1ae40 and pc<0x1ae60 then record(pc,o,v,mask) end end)
}
city_score_frame=emu.add_machine_frame_notifier(function()
    frame=frame+1
    local score=bus:read_u32(0x80482)
    local phase=bus:read_u8(0x80005)
    if score~=last or phase~=last_phase then record(0,0,0,0); last=score;last_phase=phase end
end)
city_score_stop=emu.add_machine_stop_notifier(function() out:close() end)
