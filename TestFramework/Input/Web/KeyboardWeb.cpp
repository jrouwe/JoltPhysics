// Jolt Physics Library (https://github.com/jrouwe/JoltPhysics)
// SPDX-FileCopyrightText: 2026 Jorrit Rouwe
// SPDX-License-Identifier: MIT

#include <TestFramework.h>

#include <Input/Web/KeyboardWeb.h>

JPH_SUPPRESS_WARNINGS_STD_BEGIN
#include <emscripten/html5.h>
JPH_SUPPRESS_WARNINGS_STD_END

KeyboardWeb::~KeyboardWeb()
{
	Shutdown();
}

bool KeyboardWeb::Initialize(ApplicationWindow *inWindow)
{
	// Listen to key events on the whole page
	emscripten_set_keydown_callback(EMSCRIPTEN_EVENT_TARGET_WINDOW, this, true, sOnKeyDown);
	emscripten_set_keyup_callback(EMSCRIPTEN_EVENT_TARGET_WINDOW, this, true, sOnKeyUp);
	emscripten_set_blur_callback(EMSCRIPTEN_EVENT_TARGET_WINDOW, this, true, sOnBlur);
	mInitialized = true;

	return true;
}

void KeyboardWeb::Shutdown()
{
	if (mInitialized)
	{
		emscripten_set_keydown_callback(EMSCRIPTEN_EVENT_TARGET_WINDOW, nullptr, true, nullptr);
		emscripten_set_keyup_callback(EMSCRIPTEN_EVENT_TARGET_WINDOW, nullptr, true, nullptr);
		emscripten_set_blur_callback(EMSCRIPTEN_EVENT_TARGET_WINDOW, nullptr, true, nullptr);
		mInitialized = false;
	}
}

void KeyboardWeb::Poll()
{
	// Update key state
	for (int i = 0; i < (int)EKey::NumKeys; ++i)
	{
		mKeysPressed[i] = mKeysDown[i] || mKeysDownSincePoll[i];
		mKeysDownSincePoll[i] = false;
	}

	// Make the pending buffer the active buffer
	mKeyBuffer = mPendingKeyBuffer;
	mPendingKeyBuffer.clear();
}

EKey KeyboardWeb::GetFirstKey()
{
	mCurrentKey = 0;
	return GetNextKey();
}

EKey KeyboardWeb::GetNextKey()
{
	if (mCurrentKey < mKeyBuffer.size())
		return mKeyBuffer[mCurrentKey++];
	return EKey::Invalid;
}

bool KeyboardWeb::sOnKeyDown(int inEventType, const EmscriptenKeyboardEvent *inEvent, void *inUserData)
{
	KeyboardWeb *keyboard = static_cast<KeyboardWeb *>(inUserData);

	EKey key = sToKey(inEvent->code);
	if (key == EKey::Unknown)
		return false;

	// Buffer the key if it was not pressed before (ignore key repeats)
	if (!inEvent->repeat && keyboard->mPendingKeyBuffer.size() < keyboard->mPendingKeyBuffer.capacity())
		keyboard->mPendingKeyBuffer.push_back(key);
	keyboard->mKeysDown[(int)key] = true;
	keyboard->mKeysDownSincePoll[(int)key] = true;

	// Prevent the browser from scrolling the page with the space / arrow keys
	return key == EKey::Space || key == EKey::Left || key == EKey::Right || key == EKey::Up || key == EKey::Down;
}

bool KeyboardWeb::sOnKeyUp(int inEventType, const EmscriptenKeyboardEvent *inEvent, void *inUserData)
{
	KeyboardWeb *keyboard = static_cast<KeyboardWeb *>(inUserData);

	EKey key = sToKey(inEvent->code);
	if (key == EKey::Unknown)
		return false;

	keyboard->mKeysDown[(int)key] = false;
	return false;
}

bool KeyboardWeb::sOnBlur(int inEventType, const EmscriptenFocusEvent *inEvent, void *inUserData)
{
	// When the page loses focus we won't get key up events, so release all keys
	KeyboardWeb *keyboard = static_cast<KeyboardWeb *>(inUserData);
	memset(keyboard->mKeysDown, 0, sizeof(keyboard->mKeysDown));
	return false;
}

EKey KeyboardWeb::sToKey(const char *inCode)
{
	// Letters: KeyA - KeyZ
	if (strncmp(inCode, "Key", 3) == 0 && inCode[3] >= 'A' && inCode[3] <= 'Z' && inCode[4] == 0)
		return EKey(int(EKey::A) + (inCode[3] - 'A'));

	// Numbers: Digit0 - Digit9
	if (strncmp(inCode, "Digit", 5) == 0 && inCode[5] >= '0' && inCode[5] <= '9' && inCode[6] == 0)
		return EKey(int(EKey::Num0) + (inCode[5] - '0'));

	struct Mapping
	{
		const char *	mCode;
		EKey			mKey;
	};

	static constexpr Mapping cMappings[] = {
		{ "Space",			EKey::Space },
		{ "Comma",			EKey::Comma },
		{ "Period",			EKey::Period },
		{ "Escape",			EKey::Escape },
		{ "ShiftLeft",		EKey::LShift },
		{ "ShiftRight",		EKey::RShift },
		{ "ControlLeft",	EKey::LControl },
		{ "ControlRight",	EKey::RControl },
		{ "AltLeft",		EKey::LAlt },
		{ "AltRight",		EKey::RAlt },
		{ "ArrowLeft",		EKey::Left },
		{ "ArrowRight",		EKey::Right },
		{ "ArrowUp",		EKey::Up },
		{ "ArrowDown",		EKey::Down },
		{ "Enter",			EKey::Return },
		{ "NumpadEnter",	EKey::Return },
	};

	for (const Mapping &m : cMappings)
		if (strcmp(inCode, m.mCode) == 0)
			return m.mKey;

	return EKey::Unknown;
}
