-- snap.lua: snapshots at the frames in SHOTS ("300,600"), key presses from PRESSES ("frame:PORT:Field Name:len;...")
local n = 0
local shots = {}
for f in string.gmatch(os.getenv("SHOTS") or "", "%d+") do shots[tonumber(f)] = true end
local presses = {}
for fr, port, field, len in string.gmatch(os.getenv("PRESSES") or "", "(%d+):(:[^:;]+):([^:;]+):(%d+)") do
  table.insert(presses, {f = tonumber(fr), port = port, field = field, len = tonumber(len)})
end
local last = tonumber(os.getenv("FRAMES") or "0")
emu.register_frame_done(function()
  n = n + 1
  for _, p in ipairs(presses) do
    if n == p.f or n == p.f + p.len then
      local port = manager.machine.ioport.ports[p.port]
      local fld = port and port.fields[p.field]
      if fld then fld:set_value(n == p.f and 1 or 0) else print("no field " .. p.port .. " " .. p.field) end
    end
  end
  if shots[n] then manager.machine.video:snapshot() end
  if last > 0 and n >= last then manager.machine:exit() end
end)
