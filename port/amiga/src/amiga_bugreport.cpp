// AmiWargus: bug reports from the game (the Help key; F10 is the game menu of Warcraft II).
//
// The Help key (interface.cpp, patch 0023) calls AmiwBugReportKey(): the frame is drawn again in full
// (after a scroll inside the card memory the frame buffer in Fast RAM does not hold every cell), then
// the Lua function AmiwBugReport() (scripts/amiw_report.lua) opens the window. It calls back here:
//   AmiwBugSave()              -> number N (0: failed): T:bugNNN-screen.png (the last frame, 8 bits
//                                 with the palette) and T:bugNNN.txt (version, Amiga, screen, map, cycle)
//   AmiwBugNetwork()           -> 1 when a TCP/IP stack runs (the report can go to the game server)
//   AmiwBugEmail()             -> the e-mail kept in <user>/wc2/report.ini
//   AmiwBugSend(email, text)   -> 1 when the sending started: the words of the player are added to
//                                 bugNNN.txt, a process of its own sends (amiga_report.c)
//   AmiwBugResult()            -> state (0 sending, 1 done), ok, text (the number of the report or why not)
//   AmiwBugDiscard()           -> the files in T: are deleted (the window closes)
// The report goes only to the game server, without a saved game, and nothing stays on the disk of the
// Amiga (user's decision 28.11.2026, an exception to PORTING_PLAN phase 5 "Uklad plikow zgloszenia");
// the number NNN counts on in report.ini ("last="), so the names of the files differ on the server.
// GAME_SERVER.md; the version on the server is "AmiWargus-<port/amiga/VERSION>".
#include <cstdio>
#include <cstring>
#include <ctime>
#include <string>

#include "stratagus.h"
#include "game.h"
#include "map.h"
#include "parameters.h"
#include "script.h"
#include "video.h"
#include "amiw_incr.h"

#include <SDL.h>
#include <SDL_image.h>

#include "amiga_report.h"

extern "C" int amiga_machine_info(char *buf, int size);  // amiga_machine.c
extern void UpdateDisplay();                              // mainloop.cpp

#ifndef AMIW_VERSION_STR
#define AMIW_VERSION_STR "0"
#endif

namespace
{
const char *const DefaultServer = "83.12.152.135:6810"; // the game server (GAME_SERVER.md)

int CurrentNumber = 0;
bool Registered = false;

std::string GameDir()
{
	std::string dir = Parameters::Instance.GetUserDirectory().string();
	if (!dir.empty() && dir.back() != ':' && dir.back() != '/') {
		dir += '/';
	}
	return GameName.empty() ? dir.substr(0, dir.size() - 1) : dir + GameName;
}

std::string BugName(int n)
{
	char b[16];
	snprintf(b, sizeof(b), "bug%03d", n);
	return b;
}

/// where the files of a report wait for the sending (T: is RAM:T on every Amiga)
std::string TempPath(int n, const char *suffix) { return std::string("T:") + BugName(n) + suffix; }

/// report.ini: "email=..." and "server=host:port"
std::string IniValue(const char *key, const char *fallback)
{
	FILE *f = fopen((GameDir() + "/report.ini").c_str(), "r");
	std::string value = fallback;
	if (!f) {
		return value;
	}
	char line[256];
	const size_t n = strlen(key);
	while (fgets(line, sizeof(line), f)) {
		if (strncmp(line, key, n) == 0 && line[n] == '=') {
			value = line + n + 1;
			while (!value.empty() && (value.back() == '\n' || value.back() == '\r')) {
				value.pop_back();
			}
		}
	}
	fclose(f);
	return value;
}

void WriteIni(const std::string &email, const std::string &server, int last)
{
	if (FILE *f = fopen((GameDir() + "/report.ini").c_str(), "w")) {
		fprintf(f, "email=%s\nserver=%s\nlast=%d\n", email.c_str(), server.c_str(), last);
		fclose(f);
	}
}

/// The server takes ASCII: the Polish letters (ISO-8859-2 and UTF-8) lose their marks, others become '?'
std::string Ascii(std::string_view in)
{
	static const char *const from2 = "\xb1\xe6\xea\xb3\xf1\xf3\xb6\xbc\xbf\xa1\xc6\xca\xa3\xd1\xd3\xa6\xac\xaf";
	static const char *const to = "acelnoszzACELNOSZZ";
	std::string out;
	for (size_t i = 0; i < in.size(); ++i) {
		const unsigned char c = static_cast<unsigned char>(in[i]);
		if (c < 0x80) {
			out += (c == '\r') ? '\n' : static_cast<char>(c);
			continue;
		}
		if ((c == 0xc4 || c == 0xc5 || c == 0xc3) && i + 1 < in.size()) { // UTF-8, two bytes
			const unsigned u = ((c & 0x1f) << 6) | (static_cast<unsigned char>(in[i + 1]) & 0x3f);
			static const unsigned codes[] = {0x105, 0x107, 0x119, 0x142, 0x144, 0xf3, 0x15b, 0x17a, 0x17c,
			                                 0x104, 0x106, 0x118, 0x141, 0x143, 0xd3, 0x15a, 0x179, 0x17b};
			char r = '?';
			for (int k = 0; k < 18; ++k) {
				if (codes[k] == u) {
					r = to[k];
				}
			}
			out += r;
			++i;
			continue;
		}
		const char *p = strchr(from2, static_cast<char>(c));
		out += p ? to[p - from2] : '?';
	}
	return out;
}

std::string Machine()
{
	char m[256];
	m[0] = 0;
	amiga_machine_info(m, sizeof(m));
	return m;
}

// ---- Lua ----------------------------------------------------------------------------------------

int CclAmiwBugSave(lua_State *l)
{
	const int n = atoi(IniValue("last", "0").c_str()) % 999 + 1;
	const std::string name = BugName(n);
	// the picture first: what the player sees (the frame was drawn again in full, AmiwBugReportKey)
	IMG_SavePNG(TheScreen, TempPath(n, "-screen.png").c_str());
	FILE *f = fopen(TempPath(n, ".txt").c_str(), "w");
	if (!f) {
		remove(TempPath(n, "-screen.png").c_str());
		lua_pushnumber(l, 0);
		return 1;
	}
	char date[64];
	const time_t now = time(nullptr);
	strftime(date, sizeof(date), "%d.%m.%Y %H:%M", localtime(&now));
	fprintf(f, "AmiWargus %s - bug report %s (%s)\n\n", AMIW_VERSION_STR, name.c_str(), date);
	fprintf(f, "Amiga: %s\n", Machine().c_str());
	fprintf(f, "Screen: %dx%d, %d bits\n", Video.Width, Video.Height, TheScreen ? TheScreen->format->BitsPerPixel : 0);
	fprintf(f, "Map: %s\n", Map.Info.Filename.c_str());
	fprintf(f, "Game cycle: %lu\n", GameCycle);
	fprintf(f, "Files: %s-screen.png, this file\n", name.c_str());
	fprintf(f, "\nWhat happened (the player):\n");
	fclose(f);
	CurrentNumber = n;
	lua_pushnumber(l, n);
	return 1;
}

int CclAmiwBugDiscard(lua_State *)
{
	if (CurrentNumber > 0) {
		remove(TempPath(CurrentNumber, "-screen.png").c_str());
		remove(TempPath(CurrentNumber, ".txt").c_str());
		CurrentNumber = 0;
	}
	return 0;
}

int CclAmiwBugNetwork(lua_State *l)
{
	lua_pushnumber(l, Report_Network() ? 1 : 0);
	return 1;
}

int CclAmiwBugEmail(lua_State *l)
{
	lua_pushstring(l, IniValue("email", "").c_str());
	return 1;
}

int CclAmiwBugSend(lua_State *l)
{
	LuaCheckArgs(l, 2);
	const std::string email = Ascii(LuaToString(l, 1));
	const std::string text = Ascii(LuaToString(l, 2));
	const int n = CurrentNumber;
	if (n <= 0) {
		lua_pushnumber(l, 0);
		return 1;
	}
	const std::string server = IniValue("server", DefaultServer);
	WriteIni(email, server, n);
	if (FILE *f = fopen(TempPath(n, ".txt").c_str(), "a")) {
		fprintf(f, "%s\n", text.c_str());
		fclose(f);
	}
	std::string host = server;
	int port = 6810;
	const size_t colon = server.rfind(':');
	if (colon != std::string::npos) {
		host = server.substr(0, colon);
		port = atoi(server.c_str() + colon + 1);
	}
	const std::string files[2] = {TempPath(n, ".txt"), TempPath(n, "-screen.png")};
	const char *list[2] = {files[0].c_str(), files[1].c_str()};
	const std::string version = std::string("AmiWargus-") + AMIW_VERSION_STR;
	const int started = Report_Send(host.c_str(), port, version.c_str(), "F10", email.c_str(), text.c_str(),
	                                Machine().c_str(), list, 2);
	lua_pushnumber(l, started ? 1 : 0);
	return 1;
}

int CclAmiwBugResult(lua_State *l)
{
	char text[64];
	int ok = 0;
	const int done = Report_Result(text, sizeof(text), &ok);
	lua_pushnumber(l, done ? 1 : 0);
	lua_pushnumber(l, ok);
	lua_pushstring(l, done ? text : "");
	return 3;
}

/// The release number of the port (port/amiga/VERSION), shown in the main menu (scripts)
int CclAmiwVersion(lua_State *l)
{
	lua_pushstring(l, AMIW_VERSION_STR);
	return 1;
}

void Register()
{
	if (Registered) {
		return;
	}
	Registered = true;
	lua_register(Lua, "AmiwVersion", CclAmiwVersion);
	lua_register(Lua, "AmiwBugSave", CclAmiwBugSave);
	lua_register(Lua, "AmiwBugNetwork", CclAmiwBugNetwork);
	lua_register(Lua, "AmiwBugEmail", CclAmiwBugEmail);
	lua_register(Lua, "AmiwBugSend", CclAmiwBugSend);
	lua_register(Lua, "AmiwBugResult", CclAmiwBugResult);
	lua_register(Lua, "AmiwBugDiscard", CclAmiwBugDiscard);
	static bool quitSet = false;
	if (!quitSet) {
		quitSet = true;
		atexit(Report_Quit);
	}
}
} // namespace

/// With the other Lua functions of the engine (game.cpp InitCcl..., patch 0024)
void AmiwCclRegister()
{
	Registered = false; // a new Lua state
	Register();
}

/// The Help key in a game (interface.cpp)
void AmiwBugReportKey()
{
	Register();
	// a full frame into TheScreen: the picture of the report is what the player sees
	amiwincr::InvalidateAll();
	UpdateDisplay();
	CclCommand("if AmiwBugReport then AmiwBugReport() end", false);
}
