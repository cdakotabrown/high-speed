-- Prints RAM (without the stack page) every STEP frames while playing PADS ("frame:hexbyte,..."); run by tools/check_core.py
local M, i, frame = emu.memType.nesInternalRam, 1, 0
local B = {"a","b","select","start","up","down","left","right"}
local at, cur = {}, 0
for f, v in string.gmatch(PADS, "(%d+):(%x+)") do at[tonumber(f)] = tonumber(v, 16) end
local HX = {} for k = 0, 255 do HX[k] = string.format("%02X", k) end
emu.addEventCallback(function()
  if at[frame] then cur = at[frame] end
  local t = {} for k = 0, 7 do if cur >> k & 1 == 1 then t[B[k + 1]] = true end end
  emu.setInput(t, 0, 0)
end, emu.eventType.inputPolled)
emu.addEventCallback(function()
  frame = frame + 1
  if frame % STEP == 0 then
    local t = {} for a = 0, 2047 do if a < 0x100 or a > 0x1FF then t[#t + 1] = HX[emu.read(a, M, false)] end end
    print("HS " .. frame .. " " .. table.concat(t))
  end
  if frame >= FRAMES then emu.stop(0) end
end, emu.eventType.endFrame)
