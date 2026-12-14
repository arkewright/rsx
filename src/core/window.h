#pragma once
#include <core/render/d3d11_gl.h>

const POINT GetCenterOfNearestScreen(const POINT& windowSize);

void HandleOpenFileDialog(const RSXWindow windowHandle);
void HandleModelDialog(const RSXWindow windowHandle);

const HMONITOR GetNearestMonitorFromWindowHandle(const RSXWindow hWND);
const RSXWindow SetupWindow();
void* GetMainGLContext();
void ShutdownWindow();
