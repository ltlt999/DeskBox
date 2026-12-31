#pragma once

#include <windows.h>

#include <string>
#include <vector>

namespace hg {

enum class Tier { Front, Behind, Frozen, Hidden };

constexpr int kSmallScale = 6;

bool init(bool want);
void shutdown();

bool available();
bool wanted();

std::wstring info();

bool small_blur(std::vector<BYTE>& out, int w, int h, int sx, int sy);

Tier tier();

void note_hidden();

}
