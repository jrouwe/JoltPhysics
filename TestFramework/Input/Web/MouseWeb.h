// Jolt Physics Library (https://github.com/jrouwe/JoltPhysics)
// SPDX-FileCopyrightText: 2026 Jorrit Rouwe
// SPDX-License-Identifier: MIT

#pragma once

#include <Input/Mouse.h>

class ApplicationWindowWeb;
struct EmscriptenMouseEvent;

/// Mouse interface class, keeps track of the mouse button state and of the absolute and relative movements of the mouse.
class MouseWeb : public Mouse
{
public:
	/// Destructor
	virtual							~MouseWeb() override;

	/// Initialization / shutdown
	virtual bool					Initialize(ApplicationWindow *inWindow) override;
	virtual void					Shutdown() override;

	/// Update the mouse state
	virtual void					Poll() override;

	virtual int						GetX() const override				{ return mX; }
	virtual int						GetY() const override				{ return mY; }
	virtual int						GetDX() const override				{ return mDX; }
	virtual int						GetDY() const override				{ return mDY; }

	virtual bool					IsLeftPressed() const override		{ return mLeftPressed; }
	virtual bool					IsRightPressed() const override		{ return mRightPressed; }
	virtual bool					IsMiddlePressed() const override	{ return mMiddlePressed; }

	virtual void					HideCursor() override;
	virtual void					ShowCursor() override;

private:
	static bool						sOnMouseEvent(int inEventType, const EmscriptenMouseEvent *inEvent, void *inUserData);

	ApplicationWindowWeb *			mWindow = nullptr;

	// State as reported by the browser events
	double							mEventX = 0.0;
	double							mEventY = 0.0;
	double							mEventDX = 0.0;
	double							mEventDY = 0.0;
	unsigned short					mEventButtons = 0;
	unsigned short					mEventButtonsPressed = 0;

	// State as seen by the application
	int								mX = 0;
	int								mY = 0;
	int								mDX = 0;
	int								mDY = 0;
	bool							mLeftPressed = false;
	bool							mRightPressed = false;
	bool							mMiddlePressed = false;
};
