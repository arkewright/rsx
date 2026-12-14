#include <pch.h>
#include <core/input/input.h>
#include <core/render/dx.h>
#include <imgui.h>

#if !defined(BUILD_NOGUI)
#include <SDL3/SDL.h>
#endif

extern CDXParentHandler* g_dxHandler;

namespace
{
#if !defined(BUILD_NOGUI)
std::optional<CInput::KeyCode_t> MapSDLKeycode(SDL_Keycode key) noexcept
{
	if (key >= SDLK_0 and key <= SDLK_9)
		return static_cast<CInput::KeyCode_t>('0' + (key - SDLK_0));
	if (key >= SDLK_A and key <= SDLK_Z)
		return static_cast<CInput::KeyCode_t>('A' + (key - SDLK_A));

	switch (key)
	{
	case SDLK_LSHIFT: return CInput::KeyCode_t::KEY_LSHIFT;
	case SDLK_RSHIFT: return CInput::KeyCode_t::KEY_SHIFT;
	case SDLK_LCTRL:
	case SDLK_RCTRL:  return CInput::KeyCode_t::KEY_CONTROL;
	case SDLK_SPACE:  return CInput::KeyCode_t::KEY_SPACE;
	case SDLK_HOME:   return CInput::KeyCode_t::KEY_HOME;
	case SDLK_LGUI:
	case SDLK_RGUI:   return CInput::KeyCode_t::KEY_LWIN;
	default:          return std::nullopt;
	}
}
#endif
} // namespace

void CInput::ProcessSDLEvent(SDL_Event const& ev)
{
#if !defined(BUILD_NOGUI)
	switch (ev.type)
	{
	case SDL_EVENT_KEY_DOWN:
	case SDL_EVENT_KEY_UP:
	{
		if (auto const mapped = MapSDLKeycode(ev.key.key))
		{
			this->OnKeyStateChanged(*mapped, ev.type == SDL_EVENT_KEY_DOWN);
		}
		break;
	}
	case SDL_EVENT_MOUSE_MOTION:
	{
		this->mousedx += static_cast<int>(std::lround(ev.motion.xrel));
		this->mousedy += static_cast<int>(std::lround(ev.motion.yrel));
		break;
	}
	case SDL_EVENT_MOUSE_BUTTON_DOWN:
	case SDL_EVENT_MOUSE_BUTTON_UP:
	{
		bool const pressed = (ev.type == SDL_EVENT_MOUSE_BUTTON_DOWN);
		if (ev.button.button == SDL_BUTTON_LEFT)
			this->OnMouseStateChanged(MouseButton_t::LEFT, pressed);
		else if (ev.button.button == SDL_BUTTON_MIDDLE)
			this->OnMouseStateChanged(MouseButton_t::MIDDLE, pressed);
		else if (ev.button.button == SDL_BUTTON_RIGHT)
			this->OnMouseStateChanged(MouseButton_t::RIGHT, pressed);
		break;
	}
	case SDL_EVENT_WINDOW_FOCUS_LOST:
	{
		this->SetCursorVisible(true);
		ImGui::GetIO().ConfigFlags &= ~ImGuiConfigFlags_NoMouse;
		mouseCaptured = false;
		this->ClearKeyStates();
		break;
	}
	default:
		break;
	}
#else
	UNUSED(ev);
#endif
}

void CInput::Init(RSXWindow hwnd)
{
	windowHandle = hwnd;
}

void CInput::SetCursorVisible(bool state)
{
#if !defined(BUILD_NOGUI)
	if (state)
	{
		if (windowHandle != nullptr)
			SDL_SetWindowRelativeMouseMode(windowHandle, false);
		SDL_ShowCursor();
	}
	else
	{
		if (windowHandle != nullptr)
			SDL_SetWindowRelativeMouseMode(windowHandle, true);
		SDL_HideCursor();
	}
#else
	UNUSED(state);
#endif
}

void CInput::Frame(float dt)
{
	UNUSED(dt);

#if !(PREVIEW_FIRST_PERSON)
	const bool applyMouseRotation = applyMouseInput;
#else
	const bool applyMouseRotation = applyMouseInput && mouseCaptured;
#endif
	if (applyMouseRotation && g_dxHandler && g_dxHandler->GetCamera())
		g_dxHandler->GetCamera()->AddRotation(static_cast<float>(mousedx) * 0.005f, static_cast<float>(mousedy) * 0.005f, 0.f);

	mousedx = 0;
	mousedy = 0;
}

void CInput::OnKeyStateChanged(CInput::KeyCode_t key, bool state)
{
	if (GetKeyState(key) == state)
		return;

	if (ImGui::GetIO().WantCaptureKeyboard)
		return;

	keyStates[key] = state;
}

void CInput::OnMouseStateChanged(CInput::MouseButton_t button, bool state)
{
	if (GetMouseButtonState(button) == state)
		return;

	if (!applyMouseInput)
		return;

	if (button == MouseButton_t::RIGHT && state == true)
	{
		this->SetCursorVisible(mouseCaptured);

		if (mouseCaptured)
			ImGui::GetIO().ConfigFlags &= ~(ImGuiConfigFlags_NoKeyboard);
		else
			ImGui::GetIO().ConfigFlags |= (ImGuiConfigFlags_NoKeyboard);

		mouseCaptured = !mouseCaptured;
	}

	mouseStates[button] = state;
}

CInput* g_pInput = new CInput();
