// Jolt Physics Library (https://github.com/jrouwe/JoltPhysics)
// SPDX-FileCopyrightText: 2026 Jorrit Rouwe
// SPDX-License-Identifier: MIT

#pragma once

#include <Input/Keyboard.h>
#include <Jolt/Core/StaticArray.h>

struct EmscriptenKeyboardEvent;
struct EmscriptenFocusEvent;

/// Keyboard interface class which keeps track on the status of all keys and keeps track of the list of keys pressed.
class KeyboardWeb : public Keyboard
{
public:
	/// Destructor
	virtual							~KeyboardWeb() override;

	/// Initialization / shutdown
	virtual bool					Initialize(ApplicationWindow *inWindow) override;
	virtual void					Shutdown() override;

	/// Update the keyboard state
	virtual void					Poll() override;

	/// Checks if a key is pressed or not
	virtual bool					IsKeyPressed(EKey inKey) const override		{ return mKeysPressed[(int)inKey]; }

	/// Buffered keyboard input, returns EKey::Invalid for none
	virtual EKey					GetFirstKey() override;
	virtual EKey					GetNextKey() override;

private:
	static bool						sOnKeyDown(int inEventType, const EmscriptenKeyboardEvent *inEvent, void *inUserData);
	static bool						sOnKeyUp(int inEventType, const EmscriptenKeyboardEvent *inEvent, void *inUserData);
	static bool						sOnBlur(int inEventType, const EmscriptenFocusEvent *inEvent, void *inUserData);
	static EKey						sToKey(const char *inCode);

	bool							mInitialized = false;
	bool							mKeysPressed[(int)EKey::NumKeys] = { };		///< State of the keys as seen by the application (updated in Poll)
	bool							mKeysDown[(int)EKey::NumKeys] = { };		///< Current state of the keys as reported by the browser
	bool							mKeysDownSincePoll[(int)EKey::NumKeys] = { };	///< Keys that went down since the last Poll, so that we don't miss a key press that is shorter than a frame
	StaticArray<EKey, 128>			mPendingKeyBuffer;
	StaticArray<EKey, 128>			mKeyBuffer;
	uint							mCurrentKey = 0;
};
