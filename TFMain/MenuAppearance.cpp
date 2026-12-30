#include "pch.h"
#include "EffectHelper.hpp"
#include "MenuAppearance.hpp"
#include "MenuHandler.hpp"
#include "Utils.hpp"
#include <cmath>

using namespace TranslucentFlyouts;

namespace
{
	using Effect = EffectHelper::EffectType;
	constexpr double normalContrast = 4.5;
	constexpr double enhancedContrast = 7.0;

	Effect SupportedEffect(Effect effect, ULONG build)
	{
		if (effect == Effect::Blur && build >= 22621)
			return Effect::ModernAcrylicBlur;
		if (build < 22621 && (effect == Effect::ModernAcrylicBlur || effect == Effect::Acrylic ||
			effect == Effect::MicaAlt || (effect == Effect::Mica && build <= 22000)))
			return Effect::AcrylicBlur;
		return effect;
	}

	// Relative luminance in linear sRGB. All colors here are straight ARGB.
	double Luminance(DWORD rgb)
	{
		auto linear = [](DWORD channel)
		{
			const double c = (channel & 0xff) / 255.;
			return c <= 0.04045 ? c / 12.92 : std::pow((c + 0.055) / 1.055, 2.4);
		};
		return 0.2126 * linear(rgb >> 16) + 0.7152 * linear(rgb >> 8) + 0.0722 * linear(rgb);
	}

	DWORD Composite(DWORD color, DWORD background, int alpha)
	{
		auto channel = [&](int shift)
		{
			const int fg = (color >> shift) & 0xff;
			const int bg = (background >> shift) & 0xff;
			return static_cast<BYTE>((fg * alpha + bg * (255 - alpha) + 127) / 255);
		};
		return Utils::MakeArgb(255, channel(16), channel(8), channel(0));
	}

	bool Readable(DWORD bg, DWORD hover, double fg, bool dark, double ratio)
	{
		const auto hot = Composite(hover, bg, Utils::GetAlphaFromARGB(hover));
		const auto level = dark ? (std::max)(Luminance(bg), Luminance(hot))
		                        : (std::min)(Luminance(bg), Luminance(hot));
		return dark ? fg + 0.05 >= ratio * (level + 0.05)
		            : level + 0.05 >= ratio * (fg + 0.05);
	}

	// Find the least additional tint needed over the worst possible desktop
	// (white behind light text, black behind dark text). Run once per popup.
	DWORD ReadableTint(DWORD tint, DWORD hover, double fg, bool dark, double ratio)
	{
		const DWORD worst = dark ? 0xffffff : 0;
		auto readable = [&](int alpha)
		{
			return Readable(Composite(tint, worst, alpha), hover, fg, dark, ratio);
		};

		int low = Utils::GetAlphaFromARGB(tint), high = 255;
		if (readable(low))
			return tint;
		if (!readable(high))
			tint = dark ? MenuAppearance::darkMode_SurfaceColor : MenuAppearance::lightMode_SurfaceColor;
		while (low < high)
		{
			const int mid = (high + low) / 2;
			if (readable(mid))
				high = mid;
			else
				low = mid + 1;
		}
		return (tint & 0xffffff) | (static_cast<DWORD>(low) << 24);
	}
}

void MenuAppearance::Prepare(MenuHandler::MenuContext& menu, ULONG buildNumber)
{
	const bool dark = menu.useDarkMode;
	const DWORD neutral = dark ? darkMode_HotColor : lightMode_HotColor;
	const DWORD surface = dark ? darkMode_SurfaceColor : lightMode_SurfaceColor;
	wil::unique_htheme theme{ OpenThemeData(nullptr, dark ? L"DarkMode::Menu" : L"Menu") };
	if (!theme || FAILED(GetThemeColor(theme.get(), MENU_POPUPITEM, MPI_NORMAL, TMT_TEXTCOLOR, &menu.textColor)))
		menu.textColor = Utils::MakeCOLORREF(neutral);
	const auto fg = Luminance(Utils::MakeArgb(255, GetRValue(menu.textColor), GetGValue(menu.textColor), GetBValue(menu.textColor)));
	auto& style = menu.customRendering;
	if (!style.enable || style.hot_disabled)
	{
		style.hot_color = neutral;
		style.hot_cornerRadius = dark ? darkMode_HotRadius : lightMode_HotRadius;
	}
	if (!style.enable || style.disabledHot_disabled)
		style.disabledHot_color = 0;

	// Keep at least one WinUI brush's worth of the original backdrop visible.
	// A strong custom color can also make the text unreadable even on the
	// solid fallback surface. Correct the brush before tuning the backdrop.
	const int maxAlpha = 255 - Utils::GetAlphaFromARGB(neutral);
	if (Utils::GetAlphaFromARGB(style.hot_color) > maxAlpha ||
		!Readable(surface, style.hot_color, fg, dark, enhancedContrast))
		style.hot_color = neutral;
	if (Utils::GetAlphaFromARGB(style.disabledHot_color) > maxAlpha ||
		!Readable(surface, style.disabledHot_color, fg, dark, normalContrast))
		style.disabledHot_color = dark ? darkMode_DisabledHotColor : lightMode_DisabledHotColor;

	auto& backdrop = menu.backdropEffect;
	auto effect = SupportedEffect(static_cast<Effect>(backdrop.effectType), buildNumber);
	menu.surfaceTint = 0;
	if (effect == Effect::None)
	{
		// There is no desktop behind a cleared, non-composited menu.
		// Supply a theme surface behind the transparent item layer.
		effect = Effect::Solid;
		backdrop.gradientColor = surface | 0xff000000;
	}
	else if (effect == Effect::Acrylic)
	{
		// DWMSBT_TRANSIENTWINDOW ignores the gradient. Tint its client surface
		// independently so the same hover brush still blends over the acrylic.
		menu.surfaceTint = ReadableTint(surface, style.hot_color, fg, dark, normalContrast);
	}
	else if (effect == Effect::ModernAcrylicBlur)
	{
		// Preserve DWM's own luminosity adjustment unless the requested tint
		// clashes with the text or turns off the acrylic recipe.
		if (!Utils::GetAlphaFromARGB(backdrop.gradientColor))
			backdrop.gradientColor = dark ? Api::WindowBackdropEffectContext::darkMode_GradientColor : lightMode_BrightBackdrop;
		if (!Readable(backdrop.gradientColor, style.hot_color, fg, dark, normalContrast))
			backdrop.gradientColor = (backdrop.gradientColor & 0xff000000) | surface;
	}
	else if (effect != Effect::Mica && effect != Effect::MicaAlt)
	{
		if (effect == Effect::Solid)
			backdrop.gradientColor |= 0xff000000;
		backdrop.gradientColor = ReadableTint(backdrop.gradientColor, style.hot_color, fg, dark, enhancedContrast);
	}
	backdrop.effectType = static_cast<DWORD>(effect);
}
