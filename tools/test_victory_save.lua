-- Test of bug report 28 (victory window, save, load) on the PC reference. Copied into the data scripts by
-- tools/test_victory_save.sh. Options (-G, comma-separated):
--   base=<stratagus.lua to load>   upstream "scripts/stratagus.lua" or the fixed copy
--   load=<save>                    the saved game to load (~save/...)
--   manual                         no stubs: the window, results and campaign wait for the player
--   saveas=<name>                  when the victory window opens: save the game under this name (as the
--                                  "Save Game" button does, i.e. after the trigger action returned), then
--                                  press "Victory" (without saveas only "Victory")
-- Lines "AMIW28 ..." go to stdout; the game ends with Exit(0) after the campaign would go on, or at the cycle
-- AMIW_BENCH (patch 0001) without a victory.
local ARGS = ...
local base = string.match(ARGS, "base=([^,]+)") or "scripts/stratagus.lua"
local save = string.match(ARGS, "load=([^,]+)")
local saveas = string.match(ARGS, "saveas=([^,]+)")
local manual = string.match(ARGS, "(manual)")  -- the window, the results and the campaign as in the game (keys)

local say = print  -- (the Lua of the engine has no io library; Exit flushes stdout)

Load(base)
SetTitleScreens({})

local dialogVictory = ActionVictory  -- the window of stratagus.lua
ActionVictory = function()
  say("AMIW28 victory window at cycle " .. GameCycle)
  local origMenu = WarGameMenu
  if manual then
    local r = dialogVictory()
    say("AMIW28 trigger action returned " .. tostring(r))
    return r
  end
  -- the window presses its own button in its first frame: "Save Game" (with saveas) or "Victory"
  WarGameMenu = function(...)
    local menu = origMenu(...)
    local done = false
    menu:addLogicCallback(LuaActionListener(function()
      if done then return end
      done = true
      if saveas then
        say("AMIW28 saving " .. saveas .. " at cycle " .. GameCycle)
        SaveGame(saveas)
      end
      say("AMIW28 Victory pressed at cycle " .. GameCycle)
      menu:stop()
      OldActionVictory()
    end))
    return menu
  end
  local r = dialogVictory()
  WarGameMenu = origMenu
  say("AMIW28 trigger action returned " .. tostring(r))
  return r
end

CustomStartup = function()
  -- (guichan.lua loads the menus after this file: the stubs go in here)
  if manual then
    say("AMIW28 loading " .. tostring(save))
    LoadGame(save)
    return
  end
  RunResultsMenu = function() say("AMIW28 results menu, GameResult " .. tostring(GameResult)) end
  RunCampaign = function(c)
    say("AMIW28 campaign goes on: " .. tostring(c) .. " step " .. tostring(position))
    Exit(0)
  end
  say("AMIW28 loading " .. tostring(save))
  LoadGame(save)
  say("AMIW28 LoadGame returned, GameResult " .. tostring(GameResult))
  Exit(0)
end
