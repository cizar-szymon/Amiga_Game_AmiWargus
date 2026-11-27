"""Make scripts/amibench-fog.lua: upstream singleplayer.lua whose "machine against machine" game
keeps the fog of war and is seen through the eyes of the first AI player.

Upstream reveals the whole map in that mode and the local player is an observer without units, so
no fog is ever drawn; that hides the fog code paths and their cost. Here the map stays hidden, and
a trigger a few cycles into the game makes player 0 (an AI with a base) the local player and
centres the view on its first unit.
The file goes next to the other Wargus scripts (data/scripts) on the PC reference and on the Amigas.
Usage: python tools/make_bench_fog_lua.py [output file]
"""
import io
import os
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRC = os.path.join(ROOT, "upstream", "wargus", "scripts", "singleplayer.lua")
DST = sys.argv[1] if len(sys.argv) > 1 else os.path.join(ROOT, "build", "pc-ref", "data", "scripts", "amibench-fog.lua")

s = io.open(SRC, encoding="utf-8").read()
a = "        doReveal = true\n"
assert s.count(a) == 1
s = s.replace(a, "        -- AmiWargus benchmark: the map stays hidden (upstream: doReveal = true)\n")
anchor = "     if mapfile then\n        Load(mapfile)\n        RunMap(mapfile)\n"
assert s.count(anchor) == 1
hook = '''     -- AmiWargus benchmark: look through the eyes of AI player 0
     local amiwOldGameStarting = GameStarting
     GameStarting = function()
        if amiwOldGameStarting then amiwOldGameStarting() end
        AddTrigger(
           function() return GameCycle >= 5 end,
           function()
              SetThisPlayer(0)
              local units = GetUnits(0)
              if units and units[1] then
                 -- "PixelPos" is the centre of the unit in map pixels; a WC2 tile is 32x32 pixels
                 local pos = GetUnitVariable(units[1], "PixelPos")
                 local x, y = math.floor(pos.x / 32), math.floor(pos.y / 32)
                 print("amibench-fog: player 0, " .. table.getn(units) .. " units, view centred on tile " .. x .. "," .. y)
                 CenterMap(x, y)
              end
              return false
           end)
     end
'''
s = s.replace(anchor, hook + anchor)
io.open(DST, "w", encoding="utf-8", newline="\n").write(s)
print("written", DST)
