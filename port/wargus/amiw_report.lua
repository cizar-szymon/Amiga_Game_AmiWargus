--  AmiWargus: the bug report window (the Help key in a game; port/amiga/src/amiga_bugreport.cpp).
--  The report is saved first (<user>/wc2/bugNNN: picture, saved game, description); with a TCP/IP stack
--  the player can send it to the game server with an e-mail and a few words. Esc: only on the disk.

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

  note(string.format(_("Saved in user/wc2/bug%03d: picture, saved game, description."), n), 36, 40)

  if (AmiwBugNetwork() ~= 1) then
    note(_("No network (TCP/IP): the report stays on the disk."), 90, 40)
    menu:addHalfButton("~!OK", "o", 123, 352 - 40, function() menu:stop() end)
    menu:run(false)
    SetGamePaused(false)
    return
  end

  menu:addLabel(_("Your e-mail (optional):"), 16, 84, Fonts["game"], false)
  local email = menu:addTextInputField(AmiwBugEmail(), 16, 102, 320)
  menu:addLabel(_("What happened:"), 16, 134, Fonts["game"], false)
  local text = menu:addTextInputField("", 16, 152, 320)
  local status = note("", 186, 70)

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
  close = menu:addFullButton(_("Only save (~<Esc~>)"), "escape", 64, 352 - 40, function()
    if not sending then
      menu:stop()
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
        status:setCaption(string.format(_("Not sent: %s. The report stays on the disk."), result))
      end
      close:setCaption("~!OK")
    end
  end))

  email:requestFocus()
  menu:run(false)
  SetGamePaused(false)
end
