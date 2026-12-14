#pragma once
#include <core/render/d3d11_gl.h>

const POINT GetCenterOfNearestScreen(const POINT& windowSize);

void HandleOpenFileDialog(const HWND windowHandle);
void HandleModelDialog(const HWND windowHandle);

const HMONITOR GetNearestMonitorFromWindowHandle(const HWND hWND);
const HWND SetupWindow();
void* GetMainGLContext();
void ShutdownWindow();
