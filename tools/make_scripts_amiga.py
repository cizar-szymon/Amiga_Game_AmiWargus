"""Scripts of the game changed for the Amiga: upstream/wargus/scripts -> build/scripts-amiga/scripts.

Only the changed and the new files are written; tools/make_data_zip.py lays them over the data.
- translate/pl_PL.po, translate/stratagus-pl.po: the Polish translation (port/wargus/pl_strings.py),
  and "Polski" in translate/translate.lua;
- menus/options.lua: no Video menu (the Amiga version has one screen mode, 640x480); the game
  speed slider ends at 30, no fog type and no split view; stratagus.lua: default game speed 25;
- guichan.lua: no Multi Player Game in the main menu (no network yet).
Usage: python tools/make_scripts_amiga.py
"""
import io
import os
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRC = os.path.join(ROOT, "upstream", "wargus", "scripts")
DST = os.path.join(ROOT, "build", "scripts-amiga", "scripts")
sys.path.insert(0, os.path.join(ROOT, "port", "wargus"))
sys.path.insert(0, os.path.join(ROOT, "tools"))

import pl_strings  # noqa: E402
import po_ids      # noqa: E402


def quote(text):
    return '"' + text.replace("\\", "\\\\").replace('"', '\\"').replace("\n", "\\n") + '"'


def write(rel, text):
    path = os.path.join(DST, rel)
    os.makedirs(os.path.dirname(path), exist_ok=True)
    io.open(path, "w", encoding="utf-8", newline="\n").write(text)
    print("written", rel)


# Texts that only the Amiga scripts use (not in the upstream translation files)
AMIGA_IDS = ["The new resolution is used when the game is started again.",
             # the bug report window (port/wargus/amiw_report.lua)
             "Bug report %03d", "The picture of the game and your description go to the game server.",
             "No network (TCP/IP): the report cannot be sent.", "Your e-mail:", "What happened (Enter: next line):",
             "~!Send", "Sending...", "Not sent: a report is still being sent.", "Cancel (~<Esc~>)",
             "Report no. %s sent. Thank you!", "Not sent: %s."]


def make_po(like, table, rel):
    ids = [e["id"] for e in po_ids.parse(os.path.join(SRC, "translate", like)) if e["id"]]
    if table is pl_strings.GAME:
        ids += [i for i in AMIGA_IDS if i not in ids]
    missing = [i for i in ids if i not in table]
    extra = [i for i in table if i not in ids]
    if missing or extra:
        sys.exit("%s: %d texts without a translation %r, %d unknown %r" % (rel, len(missing), missing[:5], len(extra), extra[:5]))
    for i in ids:
        for mark in ("%s", "%d", "%lu", "%02d", "~|"):
            if i.count(mark) != table[i].count(mark):
                sys.exit("%s: %r differs in %s" % (rel, i, mark))
        if i.endswith("\n") != table[i].endswith("\n"):
            sys.exit("%s: %r differs in the line end" % (rel, i))
    out = ['msgid ""', 'msgstr ""', '"MIME-Version: 1.0\\n"', '"Content-Type: text/plain; charset=UTF-8\\n"',
           '"Content-Transfer-Encoding: 8bit\\n"', '"Project-Id-Version: Wargus\\n"', '"Language: pl\\n"', ""]
    for i in ids:
        out += ["msgid " + quote(i), "msgstr " + quote(table[i]), ""]
    write(rel, "\n".join(out))
    return len(ids)


def edit(rel, pairs):
    s = io.open(os.path.join(SRC, rel), encoding="utf-8", newline="").read()
    crlf = "\r\n" in s
    for a, b in pairs:
        if crlf:
            a, b = a.replace("\n", "\r\n"), b.replace("\n", "\r\n")
        if s.count(a) != 1:
            sys.exit("%s: %r found %d times" % (rel, a[:50], s.count(a)))
        s = s.replace(a, b)
    write(rel, s)


n = make_po("de_DE.po", pl_strings.GAME, "translate/pl_PL.po")
m = make_po("stratagus-cz.po", pl_strings.ENGINE, "translate/stratagus-pl.po")
print("Polish: %d texts of the game, %d of the engine" % (n, m))

edit("translate/translate.lua", [
    ('\t"English", "", "",\n',
     '\t"English", "", "",\n\t"Polski", "scripts/translate/stratagus-pl.po", "scripts/translate/pl_PL.po",\n'),
])

VIDEO_MENU = '''function BuildVideoOptionsMenu()
   -- AmiWargus: two screen sizes; the choice is saved and used when the game is started again
   local menu = WarMenu()
   local offx = (Video.Width - 352) / 2
   local offy = (Video.Height - 352) / 2
   local videoModes = {{640, 480}, {800, 600}, {960, 540}}
   local vlist = {}
   local current = 0
   for i = 1, table.getn(videoModes) do
      vlist[i] = tostring(videoModes[i][1]) .. " x " .. tostring(videoModes[i][2])
      if wc2.preferences.VideoWidth == videoModes[i][1] and wc2.preferences.VideoHeight == videoModes[i][2] then
         current = i - 1
      end
   end

   menu:addLabel(wargus.Name .. " V" .. wargus.Version .. ", " .. wargus.Copyright, ((Video.Width - 640) / 2 + 320), (Video.Height - 90) + 18*4, Fonts["small"]) -- Copyright information.

   menu:addLabel(_("Video Options"), offx + 176, offy + 1 + 26*-2)
   menu:addLabel(_("Video Resolution"), offx + 16, offy + 34 , Fonts["game"], false)

   local videoList = menu:addImageListBox(offx + 16, offy + 50, 200, 3 * 26, vlist)
   videoList:setSelected(current)
   videoList:setActionCallback(function(s)
      local i = videoList:getSelected() + 1
      wc2.preferences.VideoWidth = videoModes[i][1]
      wc2.preferences.VideoHeight = videoModes[i][2]
      SavePreferences()
   end)

   local mes = MultiLineLabel(_("The new resolution is used when the game is started again."))
   mes:setFont(Fonts["game"])
   mes:setAlignment(MultiLineLabel.LEFT)
   mes:setLineWidth(320)
   mes:setWidth(320)
   mes:setHeight(60)
   menu:add(mes, offx + 16, offy + 50 + 3 * 26 + 20)

   menu:addHalfButton("~!OK", "o", offx + 123, offy + 55 + 26*11 + 14, function() menu:stop() end)

   return menu:run()
end

'''


def cut(rel, text, first, last, more=0):
    """Take out the lines from the first one holding `first` to the next one holding `last`, and `more` after it."""
    a = text.index(first)
    a = text.rfind(chr(10), 0, a) + 1
    b = text.index(last, a)
    for _ in range(more + 1):
        b = text.index(chr(10), b) + 1
    return text[:a] + text[b:]


# Bug report 28: saves made in the victory window by 0.71 and older (and by upstream Wargus) hold the victory
# trigger as removed. SetActiveTriggers is the last line of every saved game, after the units: a trigger saved
# as removed is kept when its action calls ActionVictory (the name is a constant in the dumped function) and its
# condition holds now, so the loaded mission ends with the victory window as it should have. Any other removed
# trigger, and a victory trigger whose condition does not hold, is removed as before.
VICTORY_RESCUE = '''-- AmiWargus: a saved victory that had lost its trigger (bug report 28)
local amiwSetActiveTriggers = SetActiveTriggers
function SetActiveTriggers(...)
  local n = select("#", ...)
  local active = {...}
  local t = _triggers_
  if t ~= nil then
    for j = 1, n do
      local cond, action = t[2 * j - 1], t[2 * j]
      if not active[j] and type(cond) == "function" and type(action) == "table" and type(action[1]) == "function" then
        local okDump, code = pcall(string.dump, action[1])
        if okDump and string.find(code, "ActionVictory", 1, true) then
          local okCond, holds = pcall(cond)
          if okCond and holds then
            print("AmiWargus: saved victory trigger " .. j .. " kept (condition holds)")
            active[j] = true
          end
        end
      end
    end
  end
  return amiwSetActiveTriggers(unpack(active, 1, n))
end

'''

# Settings that switch off the incremental drawing of the Amiga version and slow the game 4 to 9
# times and more (measured, docs/PORTING.md): other fog types than "fast", bilinear fog, split view.
# Out of the Preferences menu; whatever the preferences file holds, the fast ones are set.
edit("stratagus.lua", [
    # default game speed: 34 logic cycles a second (setting 30 gives 38; the slider goes up to 75, 60 at most)
    ('\tGameSpeed = 30,\n', '\tGameSpeed = 25, -- AmiWargus: 34 cycles a second\n'),
    # title screens: no black picture first, the title for 4 s (any key or click ends it); the two
    # intro films stay in the list for the day the engine can play them
    ('  {Image = "ui/black_title.png", Timeout = 1},\n', ''),
    ('wargus.music_extension, Timeout = 20}', 'wargus.music_extension, Timeout = 4}'),
    ('SetNewViewportMode(wc2.preferences.ViewportMode)\n', 'SetNewViewportMode(0) -- AmiWargus: one view only\n'),
    ('SetFogOfWarType(wc2.preferences.FogOfWarType)\nSetFogOfWarBilinear(wc2.preferences.FogOfWarBilinear)\n',
     'SetFogOfWarType("fast") -- AmiWargus: the only fog type the Amiga version draws fast\nSetFogOfWarBilinear(false)\n'),
    # Bug report 28 (0.71): a game saved with "Save Game" in the "You are victorious!" window could never be won
    # after loading. The window only opens there (run(false)) and the trigger action returned nil, so the engine
    # removed the victory trigger before the player pressed Save; the save held SetActiveTriggers(false, ...),
    # the loaded mission went on without an end and the campaign stayed at that mission. Returning true keeps
    # the trigger; the game ends with OldActionVictory anyway. A loaded save then opens the window again in its
    # first cycle. The game is paused while the window is open, so the trigger does not run again; if something
    # unpaused it (the PC benchmark switch does), a second window is not opened (amiwVictoryOpen, cleared when
    # the window ends the game and at the start of every game).
    ('OldActionVictory = ActionVictory\nfunction ActionVictory()\n',
     'OldActionVictory = ActionVictory\n'
     '-- AmiWargus: one victory window at a time (bug report 28)\n'
     'local amiwVictoryOpen = false\n'
     'local amiwEngineVictory = ActionVictory\n'
     'OldActionVictory = function() amiwVictoryOpen = false; amiwEngineVictory() end\n'
     'InitFuncs:add(function() amiwVictoryOpen = false end)\n'
     'function ActionVictory()\n'
     '  if amiwVictoryOpen then return true end\n'
     '  amiwVictoryOpen = true\n'),
    ('        confirm:stop()\n        OldActionVictory()\n    end)\n  SetGamePaused(true)\n  confirm:run(false)\nend\n\nfunction SinglePlayerTriggers()',
     '        confirm:stop()\n        OldActionVictory()\n    end)\n  SetGamePaused(true)\n  confirm:run(false)\n'
     '  return true -- AmiWargus: the victory trigger stays until the game ends (a save from this window wins again)\n'
     'end\n\n' + VICTORY_RESCUE + 'function SinglePlayerTriggers()'),
])

edit("menus/help.lua", [
    ('  {"Alt-V", _("- next view port")},\n  {"Ctrl-V", _("- previous view port")},\n', ''),
])
s = io.open(os.path.join(DST, "menus", "help.lua"), encoding="utf-8", newline="").read()
s = cut("menus/help.lua", s, '_("Use CTRL-V or ALT-V to cycle through the viewport configuration', 'viewport configuration')
write("menus/help.lua", s)

edit("menus/options.lua", [
    ('          wc2.preferences.FogOfWarType = fogOfWarTypes[fogOfWarType:getSelected() + 1]\n'
     '          wc2.preferences.FogOfWarBilinear = fowBilinear:isMarked()\n', ''),
    ('\t\t\t wc2.preferences.ViewportMode = viewportMode:getSelected()\n', ''),
    # (the game speed slider keeps the upstream range 15..75 again, user's request 28.11.2026; the Video
    # button stays: it chooses the screen size, below)
    # the screen size also from the options inside a game (upstream shows Video only before a game): the
    # choice is used at the next start anyway (user's request 28.11.2026); Debug moves one place down
    ('         function() RunDiplomacyMenu() end)\n'
     '      if IsDebugEnabled then\n'
     '         menu:addFullButton(_("~<D~>ebug"), "d", 16, 40 + 36*4,\n',
     '         function() RunDiplomacyMenu() end)\n'
     '      menu:addFullButton(_("Video Options"), "", 16, 40 + 36*4,\n'
     '         function() RunVideoOptionsMenu() end)\n'
     '      if IsDebugEnabled then\n'
     '         menu:addFullButton(_("~<D~>ebug"), "d", 16, 40 + 36*5,\n'),
])

s = io.open(os.path.join(DST, "menus", "options.lua"), encoding="utf-8", newline="").read()
# The Video menu of the Amiga version: 640x480, 800x600 or 960x540 (user's requests 28.11.2026). The Amiga opens one
# RTG screen for the whole run (every new screen loses memory on the Warp), so the choice is saved in the
# preferences and used at the next start.
a = s.index("function BuildVideoOptionsMenu()")
b = s.index("function RunConfirmRestart(menu)", a)
s = s[:a] + VIDEO_MENU + s[b:]
s = cut("menus/options.lua", s, "local viewportModeList = ", "viewportMode:setSize(120, 16)")
s = cut("menus/options.lua", s, 'local fogOfWarTypes    = {"tiled", "enhanced", "fast"}', "SetFogOfWarBilinear(fowBilinear:isMarked())", 1)
write("menus/options.lua", s)

# The main menu has no Multi Player Game: the network is not ported and the menu crashed the Amiga
# (jump through an empty pointer, 27.11.2026). The buttons below it move up.
import re  # noqa: E402

s = io.open(os.path.join(SRC, "guichan.lua"), encoding="utf-8", newline="").read()
a = s.index('  menu:addFullButton(_("~!Multi Player Game")')
b = s.index('  menu:addFullButton(_("~!Replay Game")', a)
c = s.index('function() menu:stop() end)', b)
s = s[:a] + re.sub(r"36\*(\d)", lambda m: "36*%d" % (int(m.group(1)) - 1), s[b:c]) + s[c:]
# the bug report window (the Help key, port/amiga/src/amiga_bugreport.cpp), loaded with the menus
# at the start: the end of guichan.lua runs the main menu loop, which returns only when the program ends
s = '-- AmiWargus: the bug report window (the Help key)\nLoad("scripts/amiw_report.lua")\n\n' + s
EXPANSION_FILTER = """  if not wargus.expansion then -- AmiWargus: no buttons for the expansion that is not there
    local only = {}
    for _, f in ipairs(campaignList) do
      if not string.find(f, "Dark Portal") then
        table.insert(only, f)
      end
    end
    campaignList = only
  end
"""
# The campaigns of the expansion (Beyond the Dark Portal) are listed only when it is installed: without it
# the buttons only said "Expansion is not installed" (user's report 28.11.2026)
a = s.index('  local campaignList = ListFilesInDirectory(path, true)')
a = s.index(chr(10), a) + 1
s = s[:a] + EXPANSION_FILTER + s[a:]
# The release number of the port in the main menu, above the Wargus copyright (PORTING_PLAN phase 5: the
# number visible in the game; the program gives it, AmiwVersion(), patch 0024)
MAIN_LABEL = ('  menu:addLabel(wargus.Name .. _(" V") .. wargus.Version .. ", " .. wargus.Copyright, '
              'offx + 320, (Video.Height - 90) + 18*4, Fonts["small"])')  # guichan.lua has CRLF line ends
a = s.index(MAIN_LABEL)
s = s[:a] + ('  if AmiwVersion then -- AmiWargus: the release of the Amiga port\n'
             '    menu:addLabel("AmiWargus " .. AmiwVersion() .. " (Amiga)", offx + 320, (Video.Height - 90) + 18*3, Fonts["small"])\n'
             '  end\n') + s[a:]
write("guichan.lua", s)
write("amiw_report.lua", io.open(os.path.join(ROOT, "port", "wargus", "amiw_report.lua"), encoding="utf-8").read())

# The info panel under the minimap: the labels of the unit values (Damage, Range, Sight, Speed, Carry...)
# end at x = 100 and the values follow; the Polish values ("2 drewna") ran over the right edge
# (user's report 28.11.2026). The point moves left to x = 84 for these lines.
s = io.open(os.path.join(SRC, "ui.lua"), encoding="utf-8", newline="").read()
a = s.index("-- Damage") if "-- Damage" in s else s.index('_("Damage~|: ")') - 200
b = s.index('{ Pos = {103, 148}, Condition = {Mana = "only"}', a)
part, n = re.subn(r"Pos = \{100,", "Pos = {84,", s[a:b])
print("ui.lua: %d value lines moved left" % n)
s = s[:a] + part + s[b:]
write("ui.lua", s)
