/***************************************************************************
 *   Copyright (C) 2006 by Massimiliano Torromeo                           *
 *   massimiliano.torromeo@gmail.com                                       *
 *                                                                         *
 *   This program is free software; you can redistribute it and/or modify  *
 *   it under the terms of the GNU General Public License as published by  *
 *   the Free Software Foundation; either version 2 of the License, or     *
 *   (at your option) any later version.                                   *
 *                                                                         *
 *   This program is distributed in the hope that it will be useful,       *
 *   but WITHOUT ANY WARRANTY; without even the implied warranty of        *
 *   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the         *
 *   GNU General Public License for more details.                          *
 *                                                                         *
 *   You should have received a copy of the GNU General Public License     *
 *   along with this program; if not, write to the                         *
 *   Free Software Foundation, Inc.,                                       *
 *   59 Temple Place - Suite 330, Boston, MA  02111-1307, USA.             *
 ***************************************************************************/

#include "debug.h"
#include "inputmanager.h"
#include "gmenu2x.h"
#include "utilities.h"
#include "powersaver.h"
#include "menu.h"

#include <iostream>
#include <fstream>

#ifdef PLATFORM_X8
#include <cerrno>
#include <cstdio>
#include <cstring>
#include <fcntl.h>
#include <linux/input.h>
#include <signal.h>
#include <unistd.h>
#include <dirent.h>
extern volatile sig_atomic_t gmenu2x_quitRequested;
#endif

using namespace std;

#ifdef PLATFORM_X8
static int openX8Input()
{
	/* Prefer the x8-input evdev node; fall back to event0. */
	for (int i = 0; i < 16; i++) {
		char namepath[64];
		snprintf(namepath, sizeof(namepath),
				"/sys/class/input/event%d/device/name", i);
		FILE *f = fopen(namepath, "r");
		if (!f)
			continue;
		char name[64] = {0};
		bool isX8 = fgets(name, sizeof(name), f)
				&& strstr(name, "x8-input") != NULL;
		fclose(f);
		if (!isX8)
			continue;
		char devpath[32];
		snprintf(devpath, sizeof(devpath), "/dev/input/event%d", i);
		int fd = open(devpath, O_RDONLY | O_NONBLOCK);
		if (fd >= 0)
			return fd;
	}
	return open("/dev/input/event0", O_RDONLY | O_NONBLOCK);
}
#endif

bool InputManager::init(Menu *menu)
{
	this->menu = menu;

	repeatRateChanged();

	for (int i = 0; i < BUTTON_TYPE_SIZE; i++) {
		buttonMap[i].js_mapped = false;
		buttonMap[i].kb_mapped = false;
	}

#ifdef PLATFORM_X8
	/* X8 buttons are decoded directly from the kernel evdev device below;
	 * do not load MiyooCFW input.conf (which targets /dev/miyoo_kbd). */
	return true;
#else
	/* If a user-specified input.conf file exists, we load it;
	 * otherwise, we load the default one. */
	string input_file = gmenu2x.getHome() + "/input.conf";
	DEBUG("Loading user-specific input.conf file: %s.\n", input_file.c_str());
	if (!readConfFile(input_file)) {
		input_file = GMENU2X_SYSTEM_DIR "/input.conf";
		DEBUG("Loading system input.conf file: %s.\n", input_file.c_str());
		if (!readConfFile(input_file)) {
			ERROR("InputManager: failed to open config file\n");
			return false;
		}
	}

	return true;
#endif
}

InputManager::InputManager(GMenu2X& gmenu2x, PowerSaver& powerSaver)
	: gmenu2x(gmenu2x)
	, powerSaver(powerSaver)
{
#ifdef PLATFORM_X8
	x8InputFd = openX8Input();
	if (x8InputFd < 0)
		WARNING("X8: unable to open evdev input device\n");
	else
		INFO("X8: opened evdev input fd %d\n", x8InputFd);
#endif
#ifndef SDL_JOYSTICK_DISABLED
	int i;

	if (SDL_InitSubSystem(SDL_INIT_JOYSTICK) < 0) {
		ERROR("Unable to init joystick subsystem\n");
		return;
	}

	for (i = 0; i < SDL_NumJoysticks(); i++) {
		struct Joystick joystick = {
			SDL_JoystickOpen(i), false, false, false, false,
			SDL_HAT_CENTERED, nullptr, this,
		};
		joysticks.push_back(joystick);
	}

	DEBUG("Opening %i joysticks\n", i);
#endif
}

InputManager::~InputManager()
{
#ifdef PLATFORM_X8
	if (x8InputFd >= 0)
		close(x8InputFd);
#endif
#ifndef SDL_JOYSTICK_DISABLED
	for (auto it : joysticks)
		SDL_JoystickClose(it.joystick);
#endif
}

bool InputManager::readConfFile(const string &conffile) {
	ifstream inf(conffile.c_str(), ios_base::in);
	if (inf.is_open()) {
		string line;
		while (getline(inf, line, '\n')) {
			string::size_type pos = line.find("=");
			string name = trim(line.substr(0,pos));
			line = trim(line.substr(pos+1,line.length()));

			Button button;
			if (name == "up")            button = UP;
			else if (name == "down")     button = DOWN;
			else if (name == "left")     button = LEFT;
			else if (name == "right")    button = RIGHT;
			else if (name == "accept")   button = ACCEPT;
			else if (name == "cancel")   button = CANCEL;
			else if (name == "altleft")  button = ALTLEFT;
			else if (name == "altright") button = ALTRIGHT;
			else if (name == "menu")     button = MENU;
			else if (name == "settings") button = SETTINGS;
			else {
				WARNING("InputManager: Ignoring unknown button name \"%s\"\n",
						name.c_str());
				continue;
			}

			pos = line.find(",");
			string sourceStr = trim(line.substr(0,pos));
			line = trim(line.substr(pos+1, line.length()));

			if (sourceStr == "keyboard") {
				buttonMap[button].kb_mapped = true;
				buttonMap[button].kb_code = atoi(line.c_str());
	#ifndef SDL_JOYSTICK_DISABLED
			} else if (sourceStr == "joystick") {
				buttonMap[button].js_mapped = true;
				buttonMap[button].js_code = atoi(line.c_str());
	#endif
			} else {
				WARNING("InputManager: Ignoring unknown button source \"%s\"\n",
						sourceStr.c_str());
				continue;
			}
		}

		inf.close();
		return true;
	} else {
		return false;
	}
}

#ifdef PLATFORM_X8
/* 32-bit ARM kernel struct input_event is always 16 bytes (two 32-bit
 * timeval fields). MiyooCFW's musl SDK uses 64-bit time_t, which makes the
 * libc struct input_event 24 bytes, so decode the kernel ABI explicitly. */
struct x8_raw_input_event {
	int32_t tv_sec;
	int32_t tv_usec;
	uint16_t type;
	uint16_t code;
	int32_t value;
} __attribute__((packed));

bool InputManager::pollX8Button(Button *button) {
	if (x8InputFd < 0)
		return false;

	struct x8_raw_input_event ev;
	while (read(x8InputFd, &ev, sizeof(ev)) == (ssize_t)sizeof(ev)) {
		if (ev.type != EV_KEY || (ev.value != 1 && ev.value != 2))
			continue;
		if (ev.value == 1
				&& (ev.code == KEY_VOLUMEUP || ev.code == KEY_VOLUMEDOWN)) {
			gmenu2x.adjustVolume(ev.code == KEY_VOLUMEUP ? 10 : -10);
			powerSaver.resetScreenTimer();
			INFO("X8: volume key %s -> %d\n",
					ev.code == KEY_VOLUMEUP ? "up" : "down",
					gmenu2x.confInt["globalVolume"]);
			continue;
		}
		Button mapped;
		switch (ev.code) {
			case KEY_UP:        mapped = UP; break;
			case KEY_DOWN:      mapped = DOWN; break;
			case KEY_LEFT:      mapped = LEFT; break;
			case KEY_RIGHT:     mapped = RIGHT; break;
			/* Miyoo-compatible keycodes emitted by x8-input */
			case KEY_LEFTALT:   mapped = ACCEPT; break;
			case KEY_LEFTCTRL:  mapped = CANCEL; break;
			case KEY_LEFTSHIFT: mapped = MENU; break;
			case KEY_SPACE:     mapped = SETTINGS; break;
			case KEY_TAB:       mapped = ALTLEFT; break;
			case KEY_BACKSPACE: mapped = ALTRIGHT; break;
			case KEY_PAGEUP:    mapped = ALTLEFT; break;
			case KEY_PAGEDOWN:  mapped = ALTRIGHT; break;
			case KEY_ESC:       mapped = MENU; break;
			case KEY_ENTER:     mapped = SETTINGS; break;
			case KEY_RIGHTCTRL: mapped = MENU; break;
			default: continue;
		}
		INFO("X8: evdev code %u -> button %d\n", ev.code, (int)mapped);
		*button = mapped;
		return true;
	}
	return false;
}
#endif

InputManager::Button InputManager::waitForPressedButton() {
	Button button;
	while (!getButton(&button, true));
	return button;
}

static int repeatRateMs(int repeatRate)
{
	return repeatRate == 0 ? 0 : 1000 / repeatRate;
}

void InputManager::repeatRateChanged() {
	int ms = repeatRateMs(gmenu2x.confInt["buttonRepeatRate"]);
	if (ms == 0) {
		SDL_EnableKeyRepeat(0, 0);
	} else {
		SDL_EnableKeyRepeat(INPUT_KEY_REPEAT_DELAY, ms);
	}
}

bool InputManager::pollButton(Button *button) {
	return getButton(button, false);
}

bool InputManager::getButton(Button *button, bool wait) {
#ifdef PLATFORM_X8
	if (gmenu2x_quitRequested) {
		if (wait) {
			*button = QUIT;
			return true;
		}
		return false;
	}
#endif
	//TODO: when an event is processed, program a new event
	//in some time, and when it occurs, do a key repeat

#ifndef SDL_JOYSTICK_DISABLED
	if (joysticks.size() > 0)
		SDL_JoystickUpdate();
#endif

#ifdef PLATFORM_X8
	if (pollX8Button(button)) {
		if (wait)
			powerSaver.resetScreenTimer();
		return true;
	}
#endif

	SDL_Event event;
#ifdef PLATFORM_X8
	if (wait) {
		while (!SDL_PollEvent(&event)) {
			if (pollX8Button(button)) {
				powerSaver.resetScreenTimer();
				return true;
			}
#ifdef PLATFORM_X8
			if (gmenu2x_quitRequested) {
				*button = QUIT;
				return true;
			}
#endif
			usleep(10000);
		}
	} else if (!SDL_PollEvent(&event)) {
		return false;
	}
#else
	if (wait)
		SDL_WaitEvent(&event);
	else if (!SDL_PollEvent(&event))
		return false;
#endif

#ifdef PLATFORM_X8
	/* X8: ignore SDL keyboard/joystick events. SDL reads the same
	 * x8-input evdev node as a keyboard, which would double D-pad moves. */
	switch (event.type) {
		case SDL_KEYDOWN:
		case SDL_KEYUP:
#ifndef SDL_JOYSTICK_DISABLED
		case SDL_JOYAXISMOTION:
		case SDL_JOYBUTTONDOWN:
		case SDL_JOYBUTTONUP:
		case SDL_JOYHATMOTION:
#endif
			return false;
		default:
			break;
	}
#endif

	bool is_kb = false, is_js = false;
	switch(event.type) {
		case SDL_KEYDOWN:
			is_kb = true;
			break;
#ifndef SDL_JOYSTICK_DISABLED
		case SDL_JOYHATMOTION: {
				Joystick *joystick = &joysticks[event.jaxis.which];
				joystick->hatState = event.jhat.value;

				switch (event.jhat.value) {
					case SDL_HAT_CENTERED:
						stopTimer(joystick);
						return false;
					case SDL_HAT_UP:
						*button = UP;
						break;
					case SDL_HAT_DOWN:
						*button = DOWN;
						break;
					case SDL_HAT_LEFT:
						*button = LEFT;
						break;
					case SDL_HAT_RIGHT:
						*button = RIGHT;
						break;
				}
				startTimer(joystick);
			}
		case SDL_JOYBUTTONDOWN:
			is_js = true;
			break;
		case SDL_JOYAXISMOTION: {
				is_js = true;

				unsigned int axis = event.jaxis.axis;
				/* We only handle the first joystick */
				if (axis > 1)
					return false;

				Joystick *joystick = &joysticks[event.jaxis.which];
				bool *axisState = joystick->axisState[axis];

				if (event.jaxis.value < -20000) {
					if (axisState[AXIS_STATE_NEGATIVE])
						return false;
					axisState[AXIS_STATE_NEGATIVE] = true;
					axisState[AXIS_STATE_POSITIVE] = false;
					*button = axis ? UP : LEFT;
				} else if (event.jaxis.value > 20000) {
					if (axisState[AXIS_STATE_POSITIVE])
						return false;
					axisState[AXIS_STATE_NEGATIVE] = false;
					axisState[AXIS_STATE_POSITIVE] = true;
					*button = axis ? DOWN : RIGHT;
				} else {
					bool *otherAxisState = joystick->axisState[!axis];
					if (!otherAxisState[AXIS_STATE_NEGATIVE] &&
								!otherAxisState[AXIS_STATE_POSITIVE] && (
									axisState[AXIS_STATE_NEGATIVE] ||
									axisState[AXIS_STATE_POSITIVE]))
						stopTimer(joystick);

					axisState[0] = axisState[1] = false;
					return false;
				}
				startTimer(joystick);
				break;
			}
#endif
		case SDL_USEREVENT:
			switch ((enum EventCode) event.user.code) {
#ifdef HAVE_LIBOPK
				case REMOVE_LINKS:
					menu->removePackageLink((const char *) event.user.data1);
					break;
				case OPEN_PACKAGE:
					menu->openPackage((const char *) event.user.data1);
					break;
				case OPEN_PACKAGES_FROM_DIR:
					menu->openPackagesFromDir(
								((string) (const char *) event.user.data1
								 + "/apps").c_str());
					break;
#endif /* HAVE_LIBOPK */
				case REPAINT_MENU:
				default:
					break;
			}

			if (event.user.data1)
				free(event.user.data1);
			*button = REPAINT;
			return true;

		case SDL_QUIT:
			*button = QUIT;
			return true;

		default:
			return false;
	}

	int i = 0;
	if (is_kb) {
		for (i = 0; i < BUTTON_TYPE_SIZE; i++) {
			if (buttonMap[i].kb_mapped
					&& (unsigned int)event.key.keysym.sym == buttonMap[i].kb_code) {
				*button = static_cast<Button>(i);
				break;
			}
		}
#ifndef SDL_JOYSTICK_DISABLED
	} else if (is_js && event.type == SDL_JOYBUTTONDOWN) {
		for (i = 0; i < BUTTON_TYPE_SIZE; i++) {
			if (buttonMap[i].js_mapped
					&& (unsigned int)event.jbutton.button == buttonMap[i].js_code) {
				*button = static_cast<Button>(i);
				break;
			}
		}
#endif
	}

	if (i == BUTTON_TYPE_SIZE)
		return false;

	if (wait) {
		powerSaver.resetScreenTimer();
	}

	return true;
}

Uint32 keyRepeatCallback(Uint32 timeout, void *d)
{
	struct Joystick *joystick = (struct Joystick *) d;
	return joystick->inputManager->joystickRepeatCallback(timeout, joystick);
}

void InputManager::startTimer(Joystick *joystick)
{
	if (joystick->timer)
		return;

	joystick->timer = SDL_AddTimer(INPUT_KEY_REPEAT_DELAY,
				keyRepeatCallback, joystick);
}

Uint32 InputManager::joystickRepeatCallback(Uint32 timeout __attribute__((unused)), struct Joystick *joystick)
{
	Uint8 hatState;

	if (joystick->axisState[1][AXIS_STATE_NEGATIVE])
		hatState = SDL_HAT_UP;
	else if (joystick->axisState[1][AXIS_STATE_POSITIVE])
		hatState = SDL_HAT_DOWN;
	else if (joystick->axisState[0][AXIS_STATE_NEGATIVE])
		hatState = SDL_HAT_LEFT;
	else if (joystick->axisState[0][AXIS_STATE_POSITIVE])
		hatState = SDL_HAT_RIGHT;
	else
		hatState = joystick->hatState;

	SDL_JoyHatEvent e = {
		.type = SDL_JOYHATMOTION,
		.which = (Uint8) SDL_JoystickIndex(joystick->joystick),
		.hat = 0,
		.value = hatState,
	};
	SDL_PushEvent((SDL_Event *) &e);

	return repeatRateMs(gmenu2x.confInt["buttonRepeatRate"]);
}

void InputManager::stopTimer(Joystick *joystick)
{
	if (joystick->timer) {
		SDL_RemoveTimer(joystick->timer);
		joystick->timer = nullptr;
	}
}
