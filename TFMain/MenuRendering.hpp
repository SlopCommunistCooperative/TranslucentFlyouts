#pragma once
#include "pch.h"
#include "MenuHandler.hpp"

namespace TranslucentFlyouts::MenuRendering
{
	void FillSurface(HDC dc, const RECT& rect);
	void DrawItemWithGdi(HDC dc, int part, int state, const RECT& rect);
	void RestoreItemSurface(const DRAWITEMSTRUCT& item);
	bool HandlePopupMenuNonClientBorderColors(HDC hdc, const RECT& paintRect);
	bool HandleCustomRendering(HDC hdc, int partId, int stateId, const RECT& clipRect, const RECT& paintRect);
	bool HandleMenuBitmap(HBITMAP& source, wil::unique_hbitmap& target);
	bool HandleDrawThemeBackground(
		HTHEME  hTheme,
		HDC     hdc,
		int     iPartId,
		int     iStateId,
		LPCRECT pRect,
		LPCRECT pClipRect
	);
}
