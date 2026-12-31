#pragma once

#include <windows.h>

#include <string>

namespace i18n {

void set_lang(const std::wstring& code);
const std::wstring& lang();
bool english();

std::wstring tr(const std::wstring& zh);

BOOL menu_add(HMENU m, UINT flags, UINT_PTR id, LPCWSTR text);

}
