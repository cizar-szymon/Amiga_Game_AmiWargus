--  AmiWargus: the bug report window (the Help key in a game; port/amiga/src/amiga_bugreport.cpp).
--  The report goes only to the game server: the picture of the game and the words of the player, without a
--  saved game; nothing stays on the disk of the Amiga (user's decision 28.11.2026). Esc: not sent.

function AmiwBugReport()
  local n = AmiwBugSave()
  if (n == nil or n == 0) then
    return
  end
  SetGamePaused(true)
  local menu = WarGameMenu(panel(5))
  menu:resize(352, 352)
  menu:addLabel(string.format(_("Bug report %03d"), n), 176, 11)

  local function note(text, y, h)
    local l = MultiLineLabel(text)
    l:setFont(Fonts["game"])
    l:setAlignment(MultiLineLabel.LEFT)
    l:setLineWidth(320)
    l:setWidth(320)
    l:setHeight(h)
    menu:add(l, 16, y)
    return l
  end

  local function finish()
    AmiwBugDiscard()
    menu:stop()
  end

  if (AmiwBugNetwork() ~= 1) then
    note(_("No network (TCP/IP): the report cannot be sent."), 40, 60)
    menu:addFullButton("~!OK", "o", 64, 352 - 40, finish)
    menu:run(false)
    SetGamePaused(false)
    return
  end

  note(_("The picture of the game and your description go to the game server."), 36, 40)
  menu:addLabel(_("Your e-mail:"), 16, 76, Fonts["game"], false)
  local email = menu:addTextInputField(AmiwBugEmail(), 16, 94, 320)
  menu:addLabel(_("What happened (Enter: next line):"), 16, 124, Fonts["game"], false)
  -- several lines: a text box in a scrolled area (as the map editor of Wargus, lib/layouts.lua LTextBox)
  local text = TextBox("")
  text:setEditable(true)
  text:setFont(Fonts["game"])
  text:setBaseColor(clear)
  text:setForegroundColor(clear)
  text:setBackgroundColor(dark)
  text:setSize(316, 84)
  local scroll = ScrollArea()
  scroll:setContent(text)
  scroll:setBaseColor(clear)
  scroll:setForegroundColor(clear)
  scroll:setBackgroundColor(dark)
  scroll:setSize(320, 84)
  menu:add(scroll, 16, 142)
  local status = note("", 232, 36)

  local sending = false
  local send, close
  send = menu:addFullButton(_("~!Send"), "s", 64, 352 - 80, function()
    if sending then
      return
    end
    if (AmiwBugSend(email:getText(), text:getText()) == 1) then
      sending = true
      status:setCaption(_("Sending..."))
      send:setVisible(false)
    else
      status:setCaption(_("Not sent: a report is still being sent."))
    end
  end)
  close = menu:addFullButton(_("Cancel (~<Esc~>)"), "escape", 64, 352 - 40, function()
    if not sending then
      finish()
    end
  end)

  menu:addLogicCallback(LuaActionListener(function()
    if not sending then
      return
    end
    local done, ok, result = AmiwBugResult()
    if (done == 1) then
      sending = false
      if (ok == 1) then
        status:setCaption(string.format(_("Report no. %s sent. Thank you!"), result))
      else
        status:setCaption(string.format(_("Not sent: %s."), result))
      end
      close:setCaption("~!OK")
    end
  end))

  email:requestFocus()
  menu:run(false)
  SetGamePaused(false)
end
