#pragma once

/**
 * Engine notification toolkit (vector chrome + word-wrap shared helpers).
 *
 * Existing flash / queue / rolling feeds:
 *   - UIHUDAlert            instant overwrite strip + severity SFX
 *   - UIToastNotification   queued fade-in/hold/fade-out toasts
 *   - UIRollingNotification top-center rolling status feed
 *   - UIModalTimedNotification modal timed notice
 *
 * Shared building blocks:
 *   - UIVectorFrame         chamfered vector panel / brackets
 *   - UITextLayout          zero-allocation word-wrap
 *   - UIStatusBanner        sticky persistent HUD status (docking prompts, etc.)
 *
 * Prefer these over project-local one-off notification panels.
 */

#include "thengine/ui/UIHUDAlert.h"
#include "thengine/ui/UIModalTimedNotification.h"
#include "thengine/ui/UIRollingNotification.h"
#include "thengine/ui/UIStatusBanner.h"
#include "thengine/ui/UITextLayout.h"
#include "thengine/ui/UIToastNotification.h"
#include "thengine/ui/UIVectorFrame.h"
