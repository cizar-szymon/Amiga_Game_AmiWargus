-- Test of the screen palette in a second game (bug report of 29.11.2026: trees blue in one game, green in the
-- next). Plays the same saved game twice in one run; between the games a menu with its background picture
-- is shown for a few frames (it gives the 8-bit screen the palette of that picture, as the menus, the
-- briefing and the loading screen do). Each game ends 100 cycles after the load (a trigger added at the end
-- of the saved game; AMIW_BENCH would end the whole program).
-- The engine prints "AmiWargus: screen palette from the map tiles" when the map takes the tile palette.
-- Usage (Amiga): stratagus -d <data> -u <user> -W -c scripts/amiw_pal_test.lua -G "load=~save/<save>"
local ARGS = ...
local save = string.match(ARGS, "load=([^,]+)")

Load("scripts/stratagus.lua")
SetTitleScreens({})

CustomStartup = function()
  local origBriefing = Briefing
  local origSetActiveTriggers = SetActiveTriggers
  for i = 1, 2 do
    print("AMIWPAL game " .. i .. " starts")
    InitGameVariables()
    Briefing = function() end
    SetActiveTriggers = function(...)  -- the last line of the saved game
      origSetActiveTriggers(...)
      local endCycle = GameCycle + 100
      AddTrigger(function() return GameCycle >= endCycle end,
                 function() StopGame(GameNoResult); return false end)
    end
    StartSavedGame(save)
    Briefing = origBriefing
    SetActiveTriggers = origSetActiveTriggers
    print("AMIWPAL game " .. i .. " ended at cycle " .. GameCycle)
    local menu = WarMenu()
    local frames = 0
    menu:addLogicCallback(LuaActionListener(function()
      frames = frames + 1
      if frames > 5 then
        menu:stop()
      end
    end))
    menu:run()
    print("AMIWPAL menu shown")
  end
  Exit(0)
end
