-- The native ten drop slots, initialized by $163F4.
local cpu=manager.machine.devices[":maincpu"]
local bus=cpu.spaces.program
local file=assert(io.open(assert(os.getenv("CITY_DROP_TRACE")),"w"))
local frame=0
local function w(addr) return bus:read_u16(addr) end
local function u(addr) return bus:read_u8(addr) end
local function l(addr) return bus:read_u32(addr) end
file:write("frame,slot,type,flags,zoom,reverse,bounces,vx,vy,x,y,screenX,screenY,stage,cam,speed,gear,energy,energyfrac,ammo\n")
emu.register_frame_done(function()
 frame=frame+1
 for i=0,9 do
  local a=0x82c00+128*i
  if u(a)~=0 and u(a+20)==16 and u(a+21)~=0 and u(a+56)==2 then
   file:write(table.concat({frame,i,u(a+21),u(a),w(a+2),u(a+36),u(a+37),w(a+32),w(a+34),l(a+52),l(a+48),w(a+26),w(a+24),u(0x8049a),w(0x80098),w(0x825a2),u(0x804e2),u(0x804e4),u(0x804e5),u(0x804e6)},","),"\n")
  end
 end
 if frame==17000 then file:close();manager.machine:exit() end
end,"droptrace")
