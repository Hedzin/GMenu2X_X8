#include "powersaver.h"
#include "debug.h"

#include <cassert>
#include <cerrno>
#include <cstdio>
#include <cstring>
#include <fcntl.h>
#include <unistd.h>

PowerSaver *PowerSaver::instance = nullptr;

Uint32 screenTimerCallback(Uint32 timeout, void *d) {
	unsigned int * old_ticks = (unsigned int *) d;
	unsigned int new_ticks = SDL_GetTicks();

	if (new_ticks > *old_ticks + timeout + 1000) {
		DEBUG("Suspend occured, restarting timer\n");
		*old_ticks = new_ticks;
		return timeout;
	}

	DEBUG("Disable Backlight Event\n");
	PowerSaver::instance->disableScreen();
	return 0;
}

PowerSaver::PowerSaver()
	: screenState(false)
	, screenTimeout(0)
	, savedBrightness(8)
	, screenTimer(nullptr)
{
	enableScreen();
	assert(!instance);
	instance = this;
}

PowerSaver::~PowerSaver() {
	removeScreenTimer();
	instance = nullptr;
	enableScreen();
}

void PowerSaver::setScreenTimeout(unsigned int seconds) {
	screenTimeout = seconds;
	resetScreenTimer();
}

void PowerSaver::resetScreenTimer() {
	removeScreenTimer();
	enableScreen();
	if (screenTimeout != 0) {
		addScreenTimer();
	}
}

void PowerSaver::addScreenTimer() {
	assert(!screenTimer);
	timeout_startms = SDL_GetTicks();
	screenTimer = SDL_AddTimer(
			screenTimeout * 1000, screenTimerCallback, &timeout_startms);
	if (!screenTimer) {
		ERROR("Could not initialize SDLTimer: %s\n", SDL_GetError());
	}
}

void PowerSaver::removeScreenTimer() {
	if (screenTimer) {
		SDL_RemoveTimer(screenTimer);
		screenTimer = nullptr;
	}
}

#ifdef PLATFORM_X8
static const char *X8_BRIGHTNESS_PATH =
	"/sys/class/backlight/backlight/brightness";

static int x8GetBrightness() {
	FILE *f = fopen(X8_BRIGHTNESS_PATH, "r");
	if (!f)
		return -1;
	int value = -1;
	if (fscanf(f, "%d", &value) != 1)
		value = -1;
	fclose(f);
	return value;
}

static void x8PutBrightness(int value) {
	FILE *f = fopen(X8_BRIGHTNESS_PATH, "w");
	if (!f) {
		WARNING("Failed to open '%s': %s\n", X8_BRIGHTNESS_PATH, strerror(errno));
		return;
	}
	if (fprintf(f, "%d\n", value) < 0)
		WARNING("Error writing '%s': %s\n", X8_BRIGHTNESS_PATH, strerror(errno));
	fclose(f);
}
#endif

#define SCREEN_BLANK_PATH "/sys/class/graphics/fb0/blank"
void PowerSaver::setScreenBlanking(bool state) {
#ifdef PLATFORM_X8
	if (!state) {
		int current = x8GetBrightness();
		if (current > 0)
			savedBrightness = current;
		x8PutBrightness(0);
	} else {
		int current = x8GetBrightness();
		if (current == 0)
			x8PutBrightness(savedBrightness ? savedBrightness : 8);
		else if (current > 0)
			savedBrightness = current;
	}
	screenState = state;
	return;
#else
	const char *path = SCREEN_BLANK_PATH;
	const char *blank = state
		? "0" /* FB_BLANK_UNBLANK */
		: "4" /* FB_BLANK_POWERDOWN */;

	int fd = open(path, O_RDWR);
	if (fd == -1) {
		WARNING("Failed to open '%s': %s\n", path, strerror(errno));
	} else {
		ssize_t written = write(fd, blank, strlen(blank));
		if (written == -1) {
			WARNING("Error writing '%s': %s\n", path, strerror(errno));
		}
		close(fd);
	}
	screenState = state;
#endif
}

void PowerSaver::enableScreen() {
	if (!screenState) {
		setScreenBlanking(true);
	}
}

void PowerSaver::disableScreen() {
	if (screenState) {
		setScreenBlanking(false);
	}
}
