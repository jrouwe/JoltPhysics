// Jolt Physics Library (https://github.com/jrouwe/JoltPhysics)
// SPDX-FileCopyrightText: 2026 Jorrit Rouwe
// SPDX-License-Identifier: MIT

#include <TestFramework.h>

#include <Input/Web/MouseWeb.h>
#include <Window/ApplicationWindowWeb.h>

JPH_SUPPRESS_WARNINGS_STD_BEGIN
#include <emscripten/html5.h>
JPH_SUPPRESS_WARNINGS_STD_END

MouseWeb::~MouseWeb()
{
	Shutdown();
}

bool MouseWeb::Initialize(ApplicationWindow *inWindow)
{
	mWindow = static_cast<ApplicationWindowWeb *>(inWindow);

	// Track the mouse on the canvas, button releases are tracked on the whole page so that we don't miss them when the mouse leaves the canvas while dragging
	emscripten_set_mousedown_callback(mWindow->GetCanvasSelector(), this, true, sOnMouseEvent);
	emscripten_set_mousemove_callback(mWindow->GetCanvasSelector(), this, true, sOnMouseEvent);
	emscripten_set_mouseup_callback(EMSCRIPTEN_EVENT_TARGET_WINDOW, this, true, sOnMouseEvent);

	return true;
}

void MouseWeb::Shutdown()
{
	if (mWindow != nullptr)
	{
		emscripten_set_mousedown_callback(mWindow->GetCanvasSelector(), nullptr, true, nullptr);
		emscripten_set_mousemove_callback(mWindow->GetCanvasSelector(), nullptr, true, nullptr);
		emscripten_set_mouseup_callback(EMSCRIPTEN_EVENT_TARGET_WINDOW, nullptr, true, nullptr);
		mWindow = nullptr;
	}
}

bool MouseWeb::sOnMouseEvent(int inEventType, const EmscriptenMouseEvent *inEvent, void *inUserData)
{
	MouseWeb *mouse = static_cast<MouseWeb *>(inUserData);

	// Convert from CSS pixels to canvas pixels
	double ratio = mouse->mWindow->GetDevicePixelRatio();
	if (inEventType == EMSCRIPTEN_EVENT_MOUSEMOVE || inEventType == EMSCRIPTEN_EVENT_MOUSEDOWN)
	{
		// The target of these events is the canvas, so the position is relative to the canvas
		mouse->mEventX = inEvent->targetX * ratio;
		mouse->mEventY = inEvent->targetY * ratio;
	}
	if (inEventType == EMSCRIPTEN_EVENT_MOUSEMOVE)
	{
		mouse->mEventDX += inEvent->movementX * ratio;
		mouse->mEventDY += inEvent->movementY * ratio;
	}
	mouse->mEventButtons = inEvent->buttons;
	mouse->mEventButtonsPressed |= inEvent->buttons; // Remember buttons that were pressed so that we don't miss a click that is shorter than a frame

	// Don't let the browser handle mouse clicks on the canvas (e.g. selecting text)
	return inEventType == EMSCRIPTEN_EVENT_MOUSEDOWN;
}

void MouseWeb::Poll()
{
	mX = int(mEventX);
	mY = int(mEventY);
	mDX = int(mEventDX);
	mDY = int(mEventDY);
	mEventDX -= mDX;
	mEventDY -= mDY;
	unsigned short buttons = mEventButtons | mEventButtonsPressed;
	mEventButtonsPressed = 0;
	mLeftPressed = (buttons & 1) != 0;
	mRightPressed = (buttons & 2) != 0;
	mMiddlePressed = (buttons & 4) != 0;
}

void MouseWeb::HideCursor()
{
}

void MouseWeb::ShowCursor()
{
}
