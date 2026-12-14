#pragma once
#include <core/render/d3d11_gl.h>
#include <map>

union SDL_Event;

class CInput
{
public:
	enum class KeyCode_t : int
	{
		KEY_SHIFT = 0x10,
		KEY_CONTROL = 0x11,
		KEY_SPACE = 0x20,
		KEY_HOME = 0x24,

		KEY_0 = '0',
		KEY_1,
		KEY_2,
		KEY_3,
		KEY_4,
		KEY_5,
		KEY_6,
		KEY_7,
		KEY_8,
		KEY_9,

		KEY_A = 'A',
		KEY_B,
		KEY_C,
		KEY_D,
		KEY_E,
		KEY_F,
		KEY_G,
		KEY_H,
		KEY_I,
		KEY_J,
		KEY_K,
		KEY_L,
		KEY_M,
		KEY_N,
		KEY_O,
		KEY_P,
		KEY_Q,
		KEY_R,
		KEY_S,
		KEY_T,
		KEY_U,
		KEY_V,
		KEY_W,
		KEY_X,
		KEY_Y,
		KEY_Z,

		KEY_LWIN = 0x5B,
		KEY_LSHIFT = 0xA0,
	};

	enum class MouseButton_t
	{
		LEFT = 0,
		MIDDLE = 1,
		RIGHT = 2,
	};

	CInput() : mousedx(0), mousedy(0), keyboardCaptured(true), mouseCaptured(false), applyMouseInput(false), keyStates(), mouseStates() {}

	void ProcessSDLEvent(SDL_Event const& ev);
	void Init(RSXWindow hwnd);
	void Frame(float dt);

	void OnKeyStateChanged(KeyCode_t key, bool state);
	void OnMouseStateChanged(MouseButton_t button, bool state);

	inline bool GetKeyStateRaw(KeyCode_t key)
	{
		return keyStates[key];
	}

	inline bool GetKeyState(KeyCode_t key)
	{
		return keyboardCaptured && (!keyStates[KeyCode_t::KEY_LWIN] && keyStates[key]);
	}

	inline bool IsShiftPressed()
	{
		return GetKeyState(KeyCode_t::KEY_SHIFT) || GetKeyState(KeyCode_t::KEY_LSHIFT);
	}

	inline void ClearKeyStates()
	{
		if (!keyStates.empty())
			keyStates.clear();
	}

	inline bool GetMouseButtonState(MouseButton_t button)
	{
		return mouseStates[button];
	}

	void SetCursorVisible(bool state);

public:
	int mousedx;
	int mousedy;

	bool keyboardCaptured;
	bool mouseCaptured;
	bool applyMouseInput;

private:
	RSXWindow windowHandle{nullptr};
	std::map<KeyCode_t, bool> keyStates;
	std::map<MouseButton_t, bool> mouseStates;
};

extern CInput* g_pInput;
