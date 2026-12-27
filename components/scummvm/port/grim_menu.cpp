// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// The port's own keys and its menu, part of the engine plugin.
//
// The power button (or Start on a gamepad) opens the menu and closes it; the game and its
// sound stand still meanwhile. The look and the rules are those of
// ~/Projects/emulator-menu-design: rows Back to the game, Save, Load, Options, Leave; the save
// slot stands on the Save and Load rows and Left and Right choose another of the four; one
// line at the bottom with the keys of the device used last. Everything is drawn with
// port/port_screen.h into a picture of 800 x 480 that the backend shows in place of the
// game's (grim_port_cover()).
//
// Leave saves where the player is (grim00.gsv), and the next start asks to continue there.
// Beside each save lies a small text file (grim01.inf) with the set's name and the time, for
// the row. The options are kept in the [scummvm] part of scummvm.ini: the game runs with a
// settings part that is never written.
//
// The Remastered edition's own menu needs its overlay pictures, which the port leaves out;
// this menu takes its place.

#include "common/config-manager.h"
#include "common/events.h"
#include "common/savefile.h"
#include "common/system.h"
#include "engines/grim/grim.h"
#include "engines/grim/registry.h"
#include "engines/grim/set.h"
#include "engines/grim/lua/lua.h"
#include "engines/grim/textobject.h"

#include <stdio.h>
#include <stdlib.h>

#include "grim_menu.h"
#include "grim_port.h"
#include "port_screen.h"

namespace Grim {
extern const char *g_scoutNotice;     // a line over the game's picture (grim.cpp)
extern bool (*g_scoutMenu)();         // called at the top of every turn of the main loop (grim.cpp)
extern bool g_scoutNice;              // "Picture: nice" (gfx_tinygl.cpp, port/nice_mix.h)
int scoutWalkMode(int tank);          // 1 tank, 0 modern, -1 asks; answers what it is now
}

namespace {

using Grim::g_grim;

const char *const kApp = "Grim Fandango";

enum Page { kClosed, kMain, kOptions, kKeys, kStart };
enum Did { kNothing, kUp, kDown, kLeft, kRight, kChoose, kBack, kClose };
enum RowId {
	kRowBack, kRowSave, kRowLoad, kRowOptions, kRowLeave,
	kRowVolume, kRowTextSpeed, kRowSpeech, kRowWalking, kRowPicture, kRowKeys,
	kRowContinue, kRowNew, kRowNone
};

struct Row {
	const char *label;
	char value[48];
	bool change; // Left and Right change it: shows < >
	RowId id;
};

Page s_page = kClosed;
int s_at[5];          // the chosen row of each page
Row s_rows[14];
int s_count;
int s_valueCol;       // where the values start, in letters
bool s_list;          // small rows, nothing to choose: the page with keys
uint16_t *s_px;
bool s_dirty;
char s_foot[68];      // a line for the bottom that is not the keys: what went wrong, or what is busy
PauseToken s_pause;
int s_slot = 1;       // 1 to 4
bool s_started;
int s_stickY, s_stickX;      // -1, 0, 1: where the pad's stick is
uint32 s_stickNext;          // when a held stick moves again
int s_mouseX = -1, s_mouseY; // the pointer, in the picture's pixels; -1: none shown

// A save or a load in progress. From the menu: the menu's picture stays up with a line at
// the bottom while the card is busy, and the engine does the work at the top of its next
// turn. From F2 or F3: a line over the game's picture first, the work two turns later.
enum Busy { kIdle, kSaveSoon, kLoadSoon, kSaveAsked, kLoadAsked };
Busy s_busy = kIdle;
int s_busySlot;
int s_busyTurns;
bool s_busyMenu;   // asked from the menu
bool s_leaveAfter; // the save is the one of Leave
char s_busyInfo[48];

uint32 s_noticeUntil;
char s_notice[64];

void unpause() {
	if (s_pause.isActive())
		s_pause.clear();
}

Common::String slotFile(int slot, const char *ext) {
	return Common::String::format("grim%02d.%s", slot, ext);
}

bool slotUsed(int slot) {
	Common::InSaveFile *f = g_system->getSavefileManager()->openForLoading(slotFile(slot, "gsv"));
	const bool used = f != nullptr && f->size() > 0;
	delete f;
	return used;
}

// "27 Dec 14:32  Manny's Office", or what there is of it. Empty: no such file.
Common::String slotInfo(int slot) {
	Common::String text;
	Common::InSaveFile *f = g_system->getSavefileManager()->openForLoading(slotFile(slot, "inf"));
	if (f != nullptr) {
		text = f->readLine();
		delete f;
	}
	return text;
}

// The set's name as the game's scripts have it ("Manny's Office"), with the time when the
// badge knows it.
Common::String nowInfo() {
	using namespace Grim; // the Lua functions
	Common::String title;
	// with the inventory open the set is the inventory's: the scripts keep the real one
	g_grim->debugLua("scoutr = system.currentSet if inventory_save_set and scoutr and scoutr.setFile and "
	                 "strfind(scoutr.setFile, '_inv', 1, 1) then scoutr = inventory_save_set end scoutr = scoutr and scoutr.name");
	lua_beginblock();
	lua_Object r = lua_getglobal("scoutr");
	if (lua_isstring(r))
		title = lua_getstring(r);
	lua_pushnil();
	lua_setglobal("scoutr");
	lua_endblock();
	if (title.empty() && g_grim->getCurrSet() != nullptr)
		title = g_grim->getCurrSet()->getName();
	TimeDate t;
	g_system->getTimeAndDate(t);
	if (t.tm_year + 1900 < 2025) // no clock: the badge has not had the time since it was switched on
		return title;
	static const char *const kMonths[12] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
	return Common::String::format("%d %s %02d:%02d  %s", t.tm_mday, kMonths[t.tm_mon % 12], t.tm_hour, t.tm_min, title.c_str());
}

void writeInfo(int slot, const char *info) {
	Common::OutSaveFile *f = g_system->getSavefileManager()->openForSaving(slotFile(slot, "inf"), false);
	if (f != nullptr) {
		f->writeString(info);
		f->writeByte('\n');
		f->finalize();
		delete f;
	}
}

// An option goes to the [scummvm] part of scummvm.ini; the file is written when the menu closes.
bool s_optionsChanged;
void keepInt(const char *key, int value) {
	ConfMan.setInt(key, value, Common::ConfigManager::kApplicationDomain);
	s_optionsChanged = true;
}
void keepBool(const char *key, bool value) {
	ConfMan.setBool(key, value, Common::ConfigManager::kApplicationDomain);
	s_optionsChanged = true;
}

// Not during a film: the engine's save has no place for one. Everywhere else, a dialogue and
// the inventory too.
// Nor before the game has a set: between the films of the start the engine's save stopped the
// game (it writes the set's number).
bool canSave() {
	return g_grim->getMode() != Grim::GrimEngine::SmushMode && g_grim->getCurrSet() != nullptr;
}

const char *speechName(int mode) {
	return mode == Grim::GrimEngine::TextOnly ? "text only" : mode == Grim::GrimEngine::VoiceOnly ? "voice only" : "voice and text";
}

void slotValue(Row &row, int slot) {
	Common::String info = slotInfo(slot);
	if (info.empty())
		info = slotUsed(slot) ? "saved" : "(empty)";
	// "1  27 Dec 14:32  Manny's Office": what fits between the arrows
	const int room = (PORT_SCREEN_W - 8 - PORT_LEFT) / (PORT_BIG / 2) - s_valueCol - 2;
	Common::String text = Common::String::format("%d  %s", slot, info.c_str());
	if ((int)text.size() > room)
		text = text.substr(0, room - 2) + "..";
	snprintf(row.value, sizeof(row.value), "%s", text.c_str());
}

void addRow(const char *label, RowId id, bool change = false, const char *value = nullptr) {
	Row &row = s_rows[s_count++];
	row.label = label;
	row.id = id;
	row.change = change;
	snprintf(row.value, sizeof(row.value), "%s", value != nullptr ? value : "");
}

void addKeys(const char *what, const char *keys, const char *pad, const char *mouse) {
	Row &row = s_rows[s_count++];
	row.label = what;
	row.id = kRowNone;
	row.change = false;
	snprintf(row.value, sizeof(row.value), "%-13s%-18s%s", keys, pad, mouse);
}

const char *s_what; // the page's name in the top line
char s_whatText[48];

void makeRows() {
	s_count = 0;
	s_list = false;
	s_what = "";
	switch (s_page) {
	case kMain:
		s_valueCol = 8;
		s_what = s_whatText;
		addRow("Back to the game", kRowBack);
		if (canSave()) {
			addRow("Save", kRowSave, true);
			slotValue(s_rows[s_count - 1], s_slot);
			addRow("Load", kRowLoad, true);
			slotValue(s_rows[s_count - 1], s_slot);
		}
		addRow("Options", kRowOptions);
		addRow("Leave", kRowLeave);
		break;
	case kOptions: {
		s_valueCol = 14;
		s_what = "Options";
		char number[8];
		snprintf(number, sizeof(number), "%d", grim_port_volume(-1));
		addRow("Volume", kRowVolume, true, number);
		snprintf(number, sizeof(number), "%d", g_grim->getTextSpeed());
		addRow("Text speed", kRowTextSpeed, true, number);
		addRow("Speech", kRowSpeech, true, speechName(g_grim->getSpeechMode()));
		addRow("Walking", kRowWalking, true, Grim::scoutWalkMode(-1) ? "tank" : "modern");
		addRow("Picture", kRowPicture, true, Grim::g_scoutNice ? "nice" : "fast");
		addRow("Keys", kRowKeys);
		break;
	}
	case kKeys:
		s_valueCol = 15;
		s_what = "Keys";
		s_list = true;
		addKeys("", "Badge", "Gamepad", "Mouse");
		addKeys("Walk", "arrows", "D-pad, stick", "left: to there");
		addKeys("Run", "Shift", "stick far, L1, R1", "");
		addKeys("Use, talk", "Enter", "A", "left on a thing");
		addKeys("Look at", "E", "X", "right");
		addKeys("Pick up", "P", "B", "middle");
		addKeys("Inventory", "I", "Y", "wheel: next");
		addKeys("Skip a film", "Esc", "A or B", "right");
		addKeys("Skip a line", ".", "", "");
		addKeys("Menu", "Power", "Start", "");
		addKeys("Save, load", "F2, F3", "", "");
		addKeys("Walking", "Tab", "", "");
		addKeys("Volume", "volume keys", "", "");
		break;
	case kStart:
		s_valueCol = 10;
		addRow("Continue", kRowContinue);
		{
			Common::String info = slotInfo(0);
			snprintf(s_rows[0].value, sizeof(s_rows[0].value), "%.36s", info.c_str());
		}
		addRow("New game", kRowNew);
		break;
	default:
		break;
	}
	if (s_at[s_page] >= s_count)
		s_at[s_page] = s_count - 1;
}

const char *footKeys() {
	if (s_page == kKeys)
		return grim_port_device == 1 ? "B: back" : grim_port_device == 2 ? "Right click: back" : "Esc: back";
	switch (grim_port_device) {
	case 1:
		return "A: choose   B: back   Start: the game";
	case 2:
		return "Click: choose   Right click: back";
	default:
		return "Enter: choose   Esc: back   F1: keys";
	}
}

// A row's own line for the bottom, when it needs explaining.
const char *rowHelp(RowId id) {
	switch (id) {
	case kRowLeave:
		return canSave() ? "Saves where you are, then back to the launcher" : nullptr;
	case kRowWalking:
		return Grim::scoutWalkMode(-1) ? "Tank: Left and Right turn Manny, Up walks" : "Modern: Manny walks where the arrow points";
	case kRowPicture:
		return Grim::g_scoutNice ? "Nice: sharp backgrounds; slower in busy places" : "Fast: the whole picture at half size";
	case kRowTextSpeed:
		return "How long a line of text stays: 1 short, 10 long";
	default:
		return nullptr;
	}
}

void drawPointer(int x, int y) {
	static const char *const kArrow[] = {"X", "XX", "X.X", "X..X", "X...X", "X....X", "X.....X", "X......X", "X...XXXX",
	                                     "X.X..X", "XX X..X", "X  X..X", "    XX"};
	for (int j = 0; j < 13; j++)
		for (int i = 0; kArrow[j][i]; i++)
			if (kArrow[j][i] != ' ')
				port_rect(s_px, kArrow[j][i] == 'X' ? PORT_GROUND : PORT_WHITE, x + i * 2, y + j * 2, 2, 2);
}

int rowPitch() { return s_list ? PORT_SMALL_ROW : PORT_BIG_ROW; }

void draw() {
	if (s_px == nullptr)
		return;
	makeRows();
	port_screen_begin(s_px, kApp, s_what, nullptr);
	const int size = s_list ? PORT_SMALL : PORT_BIG, pitch = rowPitch(), cw = size / 2;
	int y = PORT_TOP;
	for (int i = 0; i < s_count; i++, y += pitch) {
		const Row &row = s_rows[i];
		const bool chosen = !s_list && i == s_at[s_page];
		if (chosen)
			port_rect(s_px, PORT_BAR, 0, y, PORT_SCREEN_W, pitch);
		const int ty = y + (pitch - size + 1) / 2, vx = PORT_LEFT + s_valueCol * cw;
		port_text(s_px, PORT_WHITE, size, PORT_LEFT, ty, row.label);
		if (row.value[0] == 0)
			continue;
		const int x = port_text(s_px, PORT_WHITE, size, vx, ty, row.value);
		if (chosen && row.change) {
			port_text(s_px, PORT_WHITE, size, vx - 2 * cw, ty, "<");
			port_text(s_px, PORT_WHITE, size, x + cw, ty, ">");
		}
	}
	const char *help = s_list ? nullptr : rowHelp(s_rows[s_at[s_page]].id);
	port_screen_foot(s_px, s_foot[0] ? s_foot : help != nullptr ? help : footKeys());
	if (s_mouseX >= 0 && grim_port_device == 2)
		drawPointer(s_mouseX, s_mouseY);
	grim_port_cover(s_px, PORT_SCREEN_W, PORT_SCREEN_H);
	g_system->updateScreen();
	s_dirty = false;
}

void openPage(Page page) {
	if (s_px == nullptr) {
		s_px = (uint16_t *)malloc(PORT_SCREEN_W * PORT_SCREEN_H * sizeof(uint16_t));
		if (s_px == nullptr)
			return;
	}
	if (s_page == kClosed) {
		s_pause = g_grim->pauseEngine();
		Common::String title = nowInfo();
		const size_t cut = title.find("  "); // the name only: the time is on the save rows
		snprintf(s_whatText, sizeof(s_whatText), "%.40s", cut == Common::String::npos ? title.c_str() : title.c_str() + cut + 2);
		s_at[kMain] = 0;
		s_stickX = s_stickY = 0;
	}
	s_page = page;
	s_foot[0] = 0;
	makeRows();
	s_dirty = true;
}

void closeMenu() {
	if (s_page == kClosed)
		return;
	s_page = kClosed;
	s_foot[0] = 0;
	grim_port_cover(nullptr, 0, 0);
	free(s_px);
	s_px = nullptr;
	unpause();
	if (s_optionsChanged) {
		ConfMan.flushToDisk();
		s_optionsChanged = false;
	}
}

void notice(const char *text, uint32 ms) {
	snprintf(s_notice, sizeof(s_notice), "%s", text);
	Grim::g_scoutNotice = s_notice;
	s_noticeUntil = g_system->getMillis() + ms;
}

void leaveNow(const char *how) {
	Grim::Set *set = g_grim->getCurrSet();
	grim_port_last(set != nullptr ? set->getName().c_str() : "none", how);
	grim_port_leave_soon(); // should the engine not come to its end
	g_grim->quitGame();
}

// Starts a save (slot 0: the one of Leave) or a load.
void begin(bool save, int slot, bool fromMenu) {
	if (s_busy != kIdle)
		return;
	s_busySlot = slot;
	s_busyMenu = fromMenu;
	if (save)
		snprintf(s_busyInfo, sizeof(s_busyInfo), "%.47s", nowInfo().c_str());
	if (fromMenu) {
		// The line shows while the card is busy; the engine works at the top of its next turn.
		if (slot == 0)
			snprintf(s_foot, sizeof(s_foot), save ? "Saving where you are..." : "Loading...");
		else
			snprintf(s_foot, sizeof(s_foot), save ? "Saving in slot %d..." : "Loading slot %d...", slot);
		draw();
		unpause();
		if (save)
			g_grim->saveGame(slotFile(slot, "gsv"));
		else
			g_grim->loadGame(slotFile(slot, "gsv"));
		s_busy = save ? kSaveAsked : kLoadAsked;
	} else {
		notice(save ? "Saving... a few seconds" : "Loading... a few seconds", 20000);
		s_busy = save ? kSaveSoon : kLoadSoon;
		s_busyTurns = 2;
	}
}

// Once a turn, before the menu: the engine has done what was asked a turn ago.
void busyTurn() {
	if (Grim::g_scoutNotice != nullptr && (int32)(g_system->getMillis() - s_noticeUntil) >= 0)
		Grim::g_scoutNotice = nullptr;
	char line[64];
	switch (s_busy) {
	case kSaveSoon:
	case kLoadSoon:
		if (--s_busyTurns > 0)
			break;
		snprintf(line, sizeof(line), "%s: %s", s_busy == kSaveSoon ? "save" : "load", slotFile(s_busySlot, "gsv").c_str());
		grim_port_log(line);
		if (s_busy == kSaveSoon)
			g_grim->saveGame(slotFile(s_busySlot, "gsv"));
		else
			g_grim->loadGame(slotFile(s_busySlot, "gsv"));
		s_busy = s_busy == kSaveSoon ? kSaveAsked : kLoadAsked;
		break;
	case kSaveAsked: {
		s_busy = kIdle;
		const bool done = slotUsed(s_busySlot);
		if (done)
			writeInfo(s_busySlot, s_busyInfo);
		if (s_leaveAfter) {
			closeMenu();
			leaveNow(done ? "left by the menu, saved" : "left by the menu, the save failed");
			break;
		}
		if (!done) {
			if (s_busyMenu && s_page != kClosed) {
				// the menu stays and says why
				s_pause = g_grim->pauseEngine();
				snprintf(s_foot, sizeof(s_foot), "Could not save: is the card full, or locked?");
				s_dirty = true;
			} else {
				notice("Could not save: is the card full?", 4000);
			}
			break;
		}
		closeMenu();
		snprintf(line, sizeof(line), "Saved in slot %d", s_busySlot);
		notice(line, 2500);
		break;
	}
	case kLoadAsked:
		s_busy = kIdle;
		closeMenu();
		if (s_busySlot != 0) {
			snprintf(line, sizeof(line), "Loaded slot %d", s_busySlot);
			notice(line, 1500);
		} else {
			Grim::g_scoutNotice = nullptr;
		}
		break;
	default:
		break;
	}
}

void step(int by) {
	s_at[s_page] = (s_at[s_page] + by + s_count) % s_count;
	s_foot[0] = 0;
	s_dirty = true;
}

void change(RowId id, int by) {
	switch (id) {
	case kRowSave:
	case kRowLoad:
		s_slot = (s_slot - 1 + by + 4) % 4 + 1;
		keepInt("port_slot", s_slot);
		break;
	case kRowVolume: {
		const int v = grim_port_volume(-1) + by * 5;
		keepInt("port_volume", grim_port_volume(v < 0 ? 0 : v > 100 ? 100 : v));
		break;
	}
	case kRowTextSpeed: {
		const int v = g_grim->getTextSpeed() + by;
		g_grim->setTextSpeed(v < 1 ? 1 : v > 10 ? 10 : v);
		Grim::g_registry->setInt("TextSpeed", g_grim->getTextSpeed()); // the scripts read it there
		// as the registry keeps it: Registry::convertTalkSpeedToGUI()
		keepInt("talkspeed", (g_grim->getTextSpeed() * 255 + 9) / 10);
		break;
	}
	case kRowSpeech: {
		static const Grim::GrimEngine::SpeechMode kOrder[3] = {Grim::GrimEngine::TextAndVoice, Grim::GrimEngine::VoiceOnly,
		                                                      Grim::GrimEngine::TextOnly};
		int at = 0;
		for (int i = 0; i < 3; i++)
			if (kOrder[i] == g_grim->getSpeechMode())
				at = i;
		const Grim::GrimEngine::SpeechMode mode = kOrder[(at + by + 3) % 3];
		g_grim->setSpeechMode(mode);
		Grim::g_registry->setInt("SpeechMode", mode);
		keepBool("subtitles", mode != Grim::GrimEngine::VoiceOnly);
		keepBool("speech_mute", mode == Grim::GrimEngine::TextOnly);
		break;
	}
	case kRowWalking:
		Grim::scoutWalkMode(Grim::scoutWalkMode(-1) ? 0 : 1);
		break;
	case kRowPicture:
		Grim::g_scoutNice = !Grim::g_scoutNice;
		keepBool("port_nice", Grim::g_scoutNice);
		break;
	default:
		return;
	}
	s_foot[0] = 0;
	s_dirty = true;
}

void choose(RowId id) {
	switch (id) {
	case kRowBack:
		closeMenu();
		break;
	case kRowSave:
		begin(true, s_slot, true);
		break;
	case kRowLoad:
		if (!slotUsed(s_slot)) {
			snprintf(s_foot, sizeof(s_foot), "Slot %d is empty", s_slot);
			s_dirty = true;
			break;
		}
		begin(false, s_slot, true);
		break;
	case kRowOptions:
		s_at[kOptions] = 0;
		openPage(kOptions);
		break;
	case kRowKeys:
		openPage(kKeys);
		break;
	case kRowLeave:
		if (canSave()) {
			s_leaveAfter = true;
			begin(true, 0, true);
		} else {
			closeMenu();
			leaveNow("left by the menu");
		}
		break;
	case kRowContinue:
		begin(false, 0, true);
		break;
	case kRowNew:
		closeMenu();
		break;
	default:
		change(id, 1); // a click or Enter on a value: the next one
		break;
	}
}

void back() {
	if (s_page == kKeys)
		openPage(kOptions);
	else if (s_page == kOptions)
		openPage(kMain);
	else if (s_page == kStart)
		return; // an answer is wanted
	else
		closeMenu();
}

void act(Did did) {
	if (s_page == kClosed || s_busy != kIdle)
		return;
	const RowId id = s_list ? kRowNone : s_rows[s_at[s_page]].id;
	switch (did) {
	case kUp:
	case kDown:
		if (!s_list)
			step(did == kUp ? -1 : 1);
		break;
	case kLeft:
	case kRight:
		if (!s_list && s_rows[s_at[s_page]].change)
			change(id, did == kLeft ? -1 : 1);
		break;
	case kChoose:
		if (s_list)
			back();
		else
			choose(id);
		break;
	case kBack:
		back();
		break;
	case kClose:
		if (s_page != kStart)
			closeMenu();
		break;
	default:
		break;
	}
}

// The row under the pointer, or -1.
int rowAt(int y) {
	if (s_list || y < PORT_TOP)
		return -1;
	const int row = (y - PORT_TOP) / rowPitch();
	return row < s_count ? row : -1;
}

Did fromEvent(const Common::Event &e) {
	switch (e.type) {
	case Common::EVENT_KEYDOWN:
		switch (e.kbd.keycode) {
		case Common::KEYCODE_UP: return kUp;
		case Common::KEYCODE_DOWN: return kDown;
		case Common::KEYCODE_LEFT: return kLeft;
		case Common::KEYCODE_RIGHT: return kRight;
		case Common::KEYCODE_RETURN:
		case Common::KEYCODE_KP_ENTER:
		case Common::KEYCODE_SPACE: return kChoose;
		case Common::KEYCODE_ESCAPE:
		case Common::KEYCODE_BACKSPACE: return kBack;
		default: return kNothing;
		}
	case Common::EVENT_JOYBUTTON_DOWN:
		// The port's own numbers (the bits of port/usb_mouse.h, the table in the engine's
		// handleJoyButton()): A is 0, not ScummVM's 1.
		switch (e.joystick.button) {
		case 11: return kUp;
		case 12: return kDown;
		case 13: return kLeft;
		case 14: return kRight;
		case 0: return kChoose; // A, the bottom button
		case 1: return kBack;   // B, the right one
		default: return kNothing;
		}
	case Common::EVENT_JOYAXIS_MOTION: {
		// The stick pushed past half is one step; held, it steps on (stickTurn()).
		const int dir = e.joystick.position > 16000 ? 1 : e.joystick.position < -16000 ? -1 : 0;
		int &was = e.joystick.axis == Common::JOYSTICK_AXIS_LEFT_STICK_Y ? s_stickY : s_stickX;
		if (e.joystick.axis != Common::JOYSTICK_AXIS_LEFT_STICK_Y && e.joystick.axis != Common::JOYSTICK_AXIS_LEFT_STICK_X)
			return kNothing;
		if (dir == was)
			return kNothing;
		was = dir;
		s_stickNext = g_system->getMillis() + 400;
		if (dir == 0)
			return kNothing;
		return e.joystick.axis == Common::JOYSTICK_AXIS_LEFT_STICK_Y ? (dir < 0 ? kUp : kDown) : (dir < 0 ? kLeft : kRight);
	}
	case Common::EVENT_MOUSEMOVE:
	case Common::EVENT_LBUTTONDOWN: {
		// The pointer's place comes in the game's pixels: the picture is as wide as the panel is high.
		const int gw = g_system->getWidth(), gh = g_system->getHeight();
		const int scale = PORT_SCREEN_H / (gh > 0 ? gh : PORT_SCREEN_H);
		const int x = (PORT_SCREEN_W - gw * scale) / 2 + e.mouse.x * scale, y = e.mouse.y * scale;
		const bool moved = x != s_mouseX || y != s_mouseY;
		s_mouseX = x;
		s_mouseY = y;
		const int row = rowAt(y);
		// The row under the pointer is the chosen one, when the pointer moves or clicks
		if (row >= 0 && row != s_at[s_page] && (moved || e.type == Common::EVENT_LBUTTONDOWN)) {
			s_at[s_page] = row;
			s_foot[0] = 0;
		}
		s_dirty = s_dirty || moved;
		if (e.type == Common::EVENT_LBUTTONDOWN)
			return s_list || row >= 0 ? kChoose : kNothing;
		return kNothing;
	}
	case Common::EVENT_RBUTTONDOWN: return kBack;
	case Common::EVENT_WHEELUP: return kUp;
	case Common::EVENT_WHEELDOWN: return kDown;
	default:
		return kNothing;
	}
}

void stickTurn() {
	if ((s_stickY == 0 && s_stickX == 0) || (int32)(g_system->getMillis() - s_stickNext) < 0)
		return;
	s_stickNext = g_system->getMillis() + 150;
	if (s_stickY != 0)
		act(s_stickY < 0 ? kUp : kDown);
	else
		act(s_stickX < 0 ? kLeft : kRight);
}

// The options that the game does not keep by itself, and the question at the start.
void startUp() {
	if (ConfMan.hasKey("port_slot")) {
		const int slot = ConfMan.getInt("port_slot");
		s_slot = slot >= 1 && slot <= 4 ? slot : 1;
	}
	if (ConfMan.hasKey("port_nice"))
		Grim::g_scoutNice = ConfMan.getBool("port_nice");
	if (ConfMan.hasKey("port_volume"))
		grim_port_volume(ConfMan.getInt("port_volume"));
	if (slotUsed(0) && getenv("GRIM_TEST") == nullptr && !ConfMan.hasKey("save_slot")) {
		s_at[kStart] = 0;
		openPage(kStart);
	}
}

// Once per turn of the engine's main loop, at its top. True: the menu is open, and the
// engine goes round without playing or drawing.
// The Remastered edition's own message boxes (query_menu:show_modal) are laid out for 1080
// lines with pictures this app leaves out: all one saw was the word "Warning" across the
// screen. The one box the game shows by itself is in the hallway, the first time: "This game
// does not automatically save." This port saves at Leave, so that box is not shown: its flag
// is set here, twice a second (a load brings the saved value back). Any other box is shown
// on the port's own screen: the texts the game put up, from top to bottom, in letters one
// can read. The game keeps the keys: Enter answers, Left and Right change the answer.
bool s_modal;

void modalTurn() {
	using namespace Grim;
	static uint32 next = 0;
	const uint32 now = g_system->getMillis();
	if ((int32)(now - next) < 0)
		return;
	next = now + 250;
	g_grim->debugLua("if ha then ha.has_shown_warning = TRUE end scoutr = query_menu and query_menu.active");
	lua_beginblock();
	const bool box = !lua_isnil(lua_getglobal("scoutr"));
	lua_pushnil();
	lua_setglobal("scoutr");
	lua_endblock();
	if (s_page != kClosed) {
		s_modal = false; // the port's menu has the screen, and frees it
		return;
	}
	if (!box) {
		if (s_modal) {
			s_modal = false;
			grim_port_cover(nullptr, 0, 0);
			free(s_px);
			s_px = nullptr;
		}
		return;
	}
	// The game's texts, in the order of their place on the screen.
	const TextObject *list[12];
	int count = 0;
	for (TextObject *t : TextObject::getPool()) {
		if (t->getNumLines() <= 0 || t->getLines() == nullptr)
			continue;
		int at = count < 12 ? count++ : 11;
		for (; at > 0 && list[at - 1]->getY() > t->getY(); at--)
			list[at] = list[at - 1];
		list[at] = t;
	}
	// A hash of what is shown: drawn again only when it changes (the chosen answer has
	// another colour).
	uint32 hash = count;
	for (int i = 0; i < count; i++) {
		hash = hash * 31 + list[i]->getFGColor().toEncodedValue();
		for (int l = 0; l < list[i]->getNumLines(); l++)
			hash = hash * 31 + list[i]->getLines()[l].hash();
	}
	static uint32 shown = 0;
	if (s_modal && hash == shown)
		return;
	shown = hash;
	if (s_px == nullptr)
		s_px = (uint16_t *)malloc(PORT_SCREEN_W * PORT_SCREEN_H * sizeof(uint16_t));
	if (s_px == nullptr)
		return;
	s_modal = true;
	// The colour most texts have is the plain one; a text in another colour is the answer
	// that Enter gives.
	uint32 plain = 0;
	int most = 0;
	for (int i = 1; i < count; i++) {
		int same = 0;
		for (int k = 1; k < count; k++)
			same += list[k]->getFGColor().toEncodedValue() == list[i]->getFGColor().toEncodedValue();
		if (same > most) {
			most = same;
			plain = list[i]->getFGColor().toEncodedValue();
		}
	}
	port_screen_begin(s_px, kApp, count > 0 ? list[0]->getLines()[0].c_str() : "Message", nullptr);
	int y = PORT_TOP + 6;
	for (int i = 1; i < count; i++) {
		const bool chosen = count > 3 && list[i]->getFGColor().toEncodedValue() != plain;
		{
			// one text again, folded at 60 letters: the game folded it for its own width
			Common::String text;
			for (int l = 0; l < list[i]->getNumLines(); l++)
				text += (l ? " " : "") + list[i]->getLines()[l];
			while (!text.empty() && y < PORT_FOOT - PORT_SMALL_ROW) {
				uint cut = text.size();
				if (cut > 60) {
					cut = 60;
					while (cut > 30 && text[cut] != ' ')
						cut--;
				}
				Common::String part(text.c_str(), cut);
				if (chosen)
					port_rect(s_px, PORT_BAR, 0, y - 4, PORT_SCREEN_W, PORT_SMALL_ROW);
				port_text(s_px, PORT_WHITE, PORT_SMALL, PORT_LEFT, y, part.c_str());
				y += PORT_SMALL_ROW;
				while (cut < text.size() && text[cut] == ' ')
					cut++;
				text = Common::String(text.c_str() + cut);
			}
		}
		y += PORT_SMALL_ROW / 2;
	}
	port_screen_foot(s_px, count > 3 ? "Left, Right: the other answer    Enter: choose" : "Enter: go on");
	grim_port_cover(s_px, PORT_SCREEN_W, PORT_SCREEN_H);
	g_system->updateScreen();
}

bool menuTurn() {
	if (g_grim == nullptr)
		return false;
	busyTurn();
	modalTurn();
	if (!s_started) {
		s_started = true;
		startUp();
	}
	if (s_page == kClosed)
		return false;
	Common::Event e;
	while (s_page != kClosed && g_system->getEventManager()->pollEvent(e))
		act(fromEvent(e));
	if (g_grim->shouldQuit()) {
		closeMenu();
		return false;
	}
	if (s_page == kClosed)
		return false;
	stickTurn();
	if (s_dirty && s_page != kClosed)
		draw();
	g_system->delayMillis(20);
	return s_page != kClosed;
}

struct Install {
	Install() { Grim::g_scoutMenu = menuTurn; }
} s_install;

} // namespace

namespace Grim {

void portNotice(const char *text, uint32 ms) {
	notice(text, ms);
}

bool portMenuOpen() {
	return s_page != kClosed;
}

void portLeave() {
	closeMenu();
	leaveNow("left by the test");
}

// The port's own keys: 1 = F1 or Select (the page with keys), 2 = F2 (save in the slot chosen
// last), 3 = F3 (load it), 4 = Tab (the other way of walking), 9 = the power button or Start
// (the menu).
void portKey(int key) {
	if (g_grim == nullptr || s_busy != kIdle || !s_started) // not before the main loop runs
		return;
	const bool film = g_grim->getMode() == GrimEngine::SmushMode;
	char line[64];
	switch (key) {
	case 9:
		if (s_page == kClosed)
			openPage(kMain);
		else
			act(kClose);
		break;
	case 1:
		if (s_page == kKeys)
			back();
		else if (s_page != kStart)
			openPage(kKeys);
		break;
	case 4:
		if (film || s_page != kClosed)
			break;
		notice(scoutWalkMode(scoutWalkMode(-1) ? 0 : 1) ? "Walking: tank (Tab changes)" : "Walking: modern (Tab changes)", 3000);
		break;
	case 2:
		if (s_page != kClosed)
			break;
		if (!canSave()) {
			notice(film ? "No saving in a film (Esc skips)" : "No saving yet", 2500);
			break;
		}
		begin(true, s_slot, false);
		break;
	case 3:
		if (s_page != kClosed)
			break;
		if (!canSave()) {
			notice(film ? "No loading in a film (Esc skips)" : "No loading yet", 2500);
			break;
		}
		if (!slotUsed(s_slot)) {
			snprintf(line, sizeof(line), "Slot %d is empty (F2 saves)", s_slot);
			notice(line, 2500);
			break;
		}
		begin(false, s_slot, false);
		break;
	default:
		break;
	}
}

} // namespace Grim
