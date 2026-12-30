#pragma once
#include "pch.h"
#include "WinUIMenuStyle.g.hpp"

namespace TranslucentFlyouts::MenuHandler { struct MenuContext; }

namespace TranslucentFlyouts::MenuAppearance
{
	constexpr DWORD lightMode_DisabledHotColor{ 0x00000000 };
	constexpr DWORD darkMode_DisabledHotColor{ 0x00000000 };

	constexpr DWORD lightMode_FocusingColor{ 0xFF000000 };
	constexpr DWORD darkMode_FocusingColor{ 0xFFFFFFFF };

	constexpr DWORD focusingWidth{ 1000 };
	constexpr DWORD cornerRadius{ 8 };
	constexpr DWORD separatorWidth{ 1000 };

	constexpr int systemOutlineSize{ 1 };
	constexpr int nonClientMarginStandardSize{ 3 };

	void Prepare(MenuHandler::MenuContext& menu, ULONG buildNumber);
}
