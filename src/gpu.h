#pragma once

#include <windows.h>

#include <string>

namespace gpu {

bool init(bool want);
void shutdown();

bool enabled();

DWORD window_ex_style();

bool attach(HWND hwnd);
void detach(HWND hwnd);

bool hosted(HWND hwnd);

bool present(HWND hwnd, const void* bits, int canvas_w, int tw, int th, BYTE global_alpha);

void tick();

std::wstring info();

}
