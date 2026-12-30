#include "pch.h"
#include "Utils.hpp"
#include "ThemeHelper.hpp"
#include "DXHelper.hpp"
#include "MenuRendering.hpp"
#include "MenuAppearance.hpp"

using namespace TranslucentFlyouts;

bool MenuRendering::HandlePopupMenuNonClientBorderColors(HDC hdc, const RECT& paintRect)
{
	// Border color is enabled.
	if (!MenuHandler::g_menuContext.border.colorUseNone)
	{
		if (MenuHandler::g_menuContext.border.colorUseDefault)
		{
			return false;
		}

		wil::unique_hbrush brush{ Utils::CreateSolidColorBrushWithAlpha(Utils::MakeCOLORREF(MenuHandler::g_menuContext.border.color), Utils::GetAlphaFromARGB(MenuHandler::g_menuContext.border.color)) };
		if (brush)
		{
			FrameRect(hdc, &paintRect, brush.get());
		}
	}
	else
	{
		FrameRect(hdc, &paintRect, GetStockBrush(BLACK_BRUSH));
	}

	return true;
}

void MenuRendering::FillSurface(HDC dc, const RECT& rect)
{
	const DWORD tint = MenuHandler::g_menuContext.surfaceTint;
	if (tint)
	{
		wil::unique_hbrush brush{ Utils::CreateSolidColorBrushWithAlpha(Utils::MakeCOLORREF(tint), Utils::GetAlphaFromARGB(tint)) };
		if (brush && FillRect(dc, &rect, brush.get()))
			return;
	}
	PatBlt(dc, rect.left, rect.top, wil::rect_width(rect), wil::rect_height(rect), BLACKNESS);
}

namespace
{
	struct ItemBrush
	{
		DWORD color;
		DWORD radius;
		bool focus;
	};

	ItemBrush GetItemBrush(int part, int state)
	{
		const auto& menu = MenuHandler::g_menuContext;
		const auto& style = menu.customRendering;
		if (state == MPI_DISABLEDHOT)
			return { style.disabledHot_color, style.disabledHot_cornerRadius, false };
		return { style.hot_color, style.hot_cornerRadius, part == MENU_POPUPITEMKBFOCUS };
	}

	DWORD FocusColor()
	{
		const auto& menu = MenuHandler::g_menuContext;
		if (menu.customRendering.enable)
			return menu.customRendering.focusing_color;
		return menu.useDarkMode ? MenuAppearance::darkMode_FocusingColor : MenuAppearance::lightMode_FocusingColor;
	}

	bool DrawWithD2D(HDC dc, int part, int state, const RECT& rect)
	{
		if (!DXHelper::LazyD2D::EnsureInitialized())
			return false;
		auto target = DXHelper::LazyD2D::GetInstance().GetRenderTarget();
		const auto& menu = MenuHandler::g_menuContext;
		const auto& style = menu.customRendering;
		const auto item = GetItemBrush(part, state);
		const bool separator = part == MENU_POPUPSEPARATOR;
		wil::com_ptr<ID2D1SolidColorBrush> brush;
		if (!target || FAILED(target->BindDC(dc, &rect)) ||
			FAILED(target->CreateSolidColorBrush(DXHelper::MakeColorF(separator ? style.separator_color : item.color), &brush)))
			return false;

		const auto width = static_cast<float>(wil::rect_width(rect));
		const auto height = static_cast<float>(wil::rect_height(rect));
		target->BeginDraw();
		// Repaint from the base every time, even if Windows sends repeated
		// hover and keyboard messages for the same item.
		target->Clear(DXHelper::MakeColorF(menu.surfaceTint));
		if (separator)
		{
			target->DrawLine({ 0.f, height / 2 }, { width, height / 2 }, brush.get(), style.separator_width / 1000.f);
		}
		else
		{
			const auto bounds = D2D1::RectF(0, 0, width, height);
			const auto radius = static_cast<float>(item.radius);
			target->FillRoundedRectangle(D2D1::RoundedRect(bounds, radius, radius), brush.get());
			if (item.focus && !style.focusing_disabled)
			{
				const auto r = style.enable ? static_cast<float>(style.focusing_cornerRadius) : radius;
				const DWORD stroke = style.enable ? style.focusing_width : MenuAppearance::focusingWidth;
				brush->SetColor(DXHelper::MakeColorF(FocusColor()));
				target->DrawRoundedRectangle(D2D1::RoundedRect(bounds, r, r), brush.get(), stroke / 1000.f);
			}
		}
		return SUCCEEDED(target->EndDraw());
	}
}

// If Direct2D is unavailable, compose a premultiplied pixel over the same
// surface. Calling DrawThemeBackground here would put back an opaque fill.
void MenuRendering::DrawItemWithGdi(HDC dc, int part, int state, const RECT& rect)
{
	FillSurface(dc, rect);
	const auto item = GetItemBrush(part, state);
	const auto alpha = Utils::GetAlphaFromARGB(item.color);
	if (alpha)
	{
		UCHAR* bits{};
		wil::unique_hdc source{ CreateCompatibleDC(dc) };
		wil::unique_hbitmap pixel{ Utils::CreateDIB(1, -1, &bits) };
		if (source && pixel && bits)
		{
			const auto [a, r, g, b] = Utils::FromARGB(item.color);
			*reinterpret_cast<RGBQUAD*>(bits) = { Utils::PremultiplyColor(b, a), Utils::PremultiplyColor(g, a), Utils::PremultiplyColor(r, a), a };
			auto restore = wil::SelectObject(source.get(), pixel.get());
			Utils::unique_ext_hdc clip{ dc };
			const int diameter = static_cast<int>(2 * item.radius);
			wil::unique_hrgn region{ CreateRoundRectRgn(rect.left, rect.top, rect.right + 1, rect.bottom + 1, diameter, diameter) };
			if (region)
				ExtSelectClipRgn(dc, region.get(), RGN_AND);
			GdiAlphaBlend(dc, rect.left, rect.top, wil::rect_width(rect), wil::rect_height(rect),
				source.get(), 0, 0, 1, 1, { AC_SRC_OVER, 0, 255, AC_SRC_ALPHA });
		}
	}
	if (item.focus && !MenuHandler::g_menuContext.customRendering.focusing_disabled)
	{
		const auto color = FocusColor();
		wil::unique_hbrush brush{ Utils::CreateSolidColorBrushWithAlpha(Utils::MakeCOLORREF(color), Utils::GetAlphaFromARGB(color)) };
		if (brush)
			FrameRect(dc, &rect, brush.get());
	}
}

bool MenuRendering::HandleCustomRendering(HDC hdc, int partId, int stateId, const RECT& clipRect, const RECT& paintRect)
{
	const auto& style = MenuHandler::g_menuContext.customRendering;
	const bool separator = partId == MENU_POPUPSEPARATOR;
	if (separator && (!style.enable || style.separator_disabled))
		return false;
	if (!separator && partId != MENU_POPUPITEMKBFOCUS &&
		!((partId == MENU_POPUPITEM || partId == MENU_POPUPITEMFOCUSABLE) &&
			(stateId == MPI_HOT || stateId == MPI_DISABLEDHOT)))
		return false;

	Utils::unique_ext_hdc dc{ hdc };
	if (IntersectClipRect(hdc, clipRect.left, clipRect.top, clipRect.right, clipRect.bottom) == NULLREGION)
		return true;
	if (DrawWithD2D(hdc, partId, stateId, paintRect))
		return true;
	if (separator)
		return false;
	DrawItemWithGdi(hdc, partId, stateId, paintRect);
	return true;
}

// Explorer can paint a flat, opaque row after all the theme calls. Only
// replace a majority fill. A premultiplied surface is already composited.
void MenuRendering::RestoreItemSurface(const DRAWITEMSTRUCT& item)
{
	const bool focused = (item.itemState & (ODS_FOCUS | ODS_NOFOCUSRECT)) == ODS_FOCUS;
	const bool selected = focused || (item.itemState & (ODS_SELECTED | ODS_HOTLIGHT));
#if !defined(_M_ARM64)
	if (!selected && !MenuHandler::g_menuContext.surfaceTint)
		return;
#endif
	const auto dc = item.hDC;
	const auto& rect = item.rcItem;
	const auto width = wil::rect_width(rect);
	const auto height = wil::rect_height(rect);
	if (!dc || width <= 0 || height <= 0 || width > 4096 || height > 4096)
		return;

	UCHAR* bits{};
	wil::unique_hdc memory{ CreateCompatibleDC(dc) };
	wil::unique_hbitmap bitmap{ Utils::CreateDIB(width, -height, &bits) };
	if (!memory || !bitmap || !bits)
		return;
	auto previous = SelectObject(memory.get(), bitmap.get());
	if (!previous)
		return;
	auto restore = wil::scope_exit([&] { SelectObject(memory.get(), previous); });
	if (!BitBlt(memory.get(), 0, 0, width, height, dc, rect.left, rect.top, SRCCOPY))
		return;
	GdiFlush();

	auto pixels = reinterpret_cast<DWORD*>(bits);
	const auto count = width * height;
	DWORD bg{};
	LONG votes{};
	for (LONG i = 0; i < count; ++i)
	{
		if (!votes)
			bg = pixels[i];
		votes += pixels[i] == bg ? 1 : -1;
	}
	// Plain GDI can also leave the alpha byte zero on non-black fills.
	const auto [a, r, g, b] = Utils::FromARGB(bg);
	if ((!bg && !selected && !MenuHandler::g_menuContext.surfaceTint) ||
		(a && a != 255) || (!selected && (r != g || g != b)) ||
		std::count(pixels, pixels + count, bg) <= count / 2)
		return;

	// Recover glyph coverage against the old surface, including an inverted
	// system selection. Retain colored icons and partially drawn pixels.
	const auto text = MenuHandler::g_menuContext.textColor;
	// An inset selection can leave the old unselected surface at the edges.
	// Only remove a neutral margin shared by all four corners.
	const auto [marginAlpha, mr, mg, mb] = Utils::FromARGB(pixels[0]);
	const DWORD margin = selected && mr == mg && mg == mb && (!marginAlpha || marginAlpha == 255) &&
		pixels[0] == pixels[width - 1] && pixels[0] == pixels[count - width] && pixels[0] == pixels[count - 1]
		? pixels[0] : bg;
	const int ink = (r + g + b) * 2 < 3 * 255 ? 255 : 0;
	const int strongest = ink ? (std::min)({ r, g, b }) : (std::max)({ r, g, b });
	for (LONG i = 0; i < count; ++i)
	{
		auto& pixel = pixels[i];
		if (pixel == bg || pixel == margin)
		{
			pixel = 0;
			continue;
		}
		if (!bg)
			continue;
		const auto [alpha, red, green, blue] = Utils::FromARGB(pixel);
		if (alpha && alpha != 255)
			continue;
		const int value = strongest == r ? red : strongest == g ? green : blue;
		const int coverage = (value - strongest) * 255 / (ink - strongest);
		auto matches = [&](int channel, int original)
		{
			return std::abs((channel - original) * 255 - (ink - original) * coverage) <= 255;
		};
		if (coverage >= 0 && matches(red, r) && matches(green, g) && matches(blue, b))
		{
			const auto opacity = static_cast<BYTE>(coverage);
			pixel = Utils::MakeArgb(opacity, Utils::PremultiplyColor(GetRValue(text), opacity),
				Utils::PremultiplyColor(GetGValue(text), opacity), Utils::PremultiplyColor(GetBValue(text), opacity));
		}
		else
			pixel |= 0xff000000;
	}

	if (selected)
	{
		const bool disabled = item.itemState & (ODS_DISABLED | ODS_GRAYED);
		HandleCustomRendering(dc, focused ? MENU_POPUPITEMKBFOCUS : MENU_POPUPITEM,
			disabled ? MPI_DISABLEDHOT : MPI_HOT, rect, rect);
	}
	else
		FillSurface(dc, rect);
	GdiAlphaBlend(dc, rect.left, rect.top, width, height, memory.get(), 0, 0, width, height,
		{ AC_SRC_OVER, 0, 255, AC_SRC_ALPHA });
}

bool MenuRendering::HandleMenuBitmap(HBITMAP& source, wil::unique_hbitmap& target)
{
	if (source && !ThemeHelper::IsOemBitmap(source))
	{
		target.reset(Utils::Promise32BPP(source));
		if (!target)
		{
			return false;
		}
		if (MenuHandler::g_menuContext.iconBackgroundColorRemoval.enable)
		{
			Utils::BitmapApplyEffect(
				target.get(),
				{
					std::make_shared<Utils::SpriteEffect>(
						MenuHandler::g_menuContext.iconBackgroundColorRemoval.colorTreatAsTransparent,
						MenuHandler::g_menuContext.iconBackgroundColorRemoval.colorTreatAsTransparentThreshold
					)
				}
			);
		}

		source = target.get();
		return true;
	}

	return false;
}

bool MenuRendering::HandleDrawThemeBackground(
	HTHEME  hTheme,
	HDC     hdc,
	int     iPartId,
	int     iStateId,
	LPCRECT pRect,
	LPCRECT pClipRect
)
{
	if (IsRectEmpty(pRect))
		return false;

	WCHAR themeClassName[MAX_PATH + 1]{};
	if (FAILED(ThemeHelper::GetThemeClass(hTheme, themeClassName, MAX_PATH)) || _wcsicmp(themeClassName, L"Menu"))
		return false;

	RECT clipRect{ *pRect };
	if (pClipRect && !IntersectRect(&clipRect, &clipRect, pClipRect))
		return true;
	if (HandleCustomRendering(hdc, iPartId, iStateId, clipRect, *pRect))
		return true;

	switch (iPartId)
	{
	case MENU_POPUPBACKGROUND:
	case MENU_POPUPBORDERS:
	case MENU_POPUPGUTTER:
	case MENU_POPUPITEM:
	case MENU_POPUPITEMFOCUSABLE:
		FillSurface(hdc, clipRect);
		return true;
	default:
		return false;
	}
}
