// Test only this process's DCs. No DLL entry point, service or registry writes.
#include "pch.h"
#include "EffectHelper.hpp"
#include "MenuAppearance.hpp"
#include "MenuRendering.hpp"
#include "ThemeHelper.hpp"
#include "Utils.hpp"
#include <cmath>
#include <cstdio>

using namespace TranslucentFlyouts;
using Effect = EffectHelper::EffectType;
using Menu = MenuHandler::MenuContext;
constexpr const char* names[] = { "None", "Transparent", "Solid", "Blur", "AcrylicBlur",
	"ModernAcrylic", "SystemAcrylic", "Mica", "MicaAlt" };
constexpr int count = static_cast<int>(Effect::MicaAlt) + 1;
static_assert(count == std::size(names));
constexpr int width = 240, height = 124;
constexpr RECT bounds{ 0, 0, width, height };
constexpr RECT hotRow{ 4, 43, width - 4, 81 }, focusRow{ 4, 83, width - 4, 121 };
enum class Profile { Default, WinUI, Bright, Opaque };
constexpr const char* profileNames[] = { "default", "WinUI", "light-menu", "opaque" };

int failures{}, checks{};
const char* currentProfile{};
int currentEffect{};
void Check(bool ok, const char* expression, int line)
{
	++checks;
	if (!ok)
	{
		++failures;
		printf("FAIL %s %s %s line %d: %s\n", currentProfile,
			MenuHandler::g_menuContext.useDarkMode ? "dark" : "light", names[currentEffect], line, expression);
	}
}
#define CHECK(test) Check((test), #test, __LINE__)

struct Sample
{
	wil::unique_hdc dc{ CreateCompatibleDC(nullptr) };
	UCHAR* bytes{};
	wil::unique_hbitmap bitmap{ Utils::CreateDIB(width, -height, &bytes) };
	HGDIOBJ old{ SelectObject(dc.get(), bitmap.get()) };
	~Sample() { SelectObject(dc.get(), old); }

	DWORD& Pixel(int x, int y)
	{
		GdiFlush();
		return reinterpret_cast<DWORD*>(bytes)[y * width + x];
	}
};

void Configure(bool dark, Profile profile, int effect)
{
	auto& menu = MenuHandler::g_menuContext;
	menu = {};
	menu.useDarkMode = dark;
	menu.border.colorUseDefault = true;
	menu.border.cornerType = DWMWCP_ROUNDSMALL;
	menu.backdropEffect.effectType = effect;
	menu.backdropEffect.gradientColor = dark ? Api::WindowBackdropEffectContext::darkMode_GradientColor :
		profile == Profile::Bright ? MenuAppearance::lightMode_BrightBackdrop : Api::WindowBackdropEffectContext::lightMode_GradientColor;
	auto& style = menu.customRendering;
	style.enable = profile != Profile::Default;
	if (style.enable)
	{
		style.hot_color = dark ? MenuAppearance::darkMode_HotColor : MenuAppearance::lightMode_HotColor;
		style.hot_cornerRadius = dark ? MenuAppearance::darkMode_HotRadius : MenuAppearance::lightMode_HotRadius;
		style.focusing_color = dark ? MenuAppearance::darkMode_FocusingColor : MenuAppearance::lightMode_FocusingColor;
		style.focusing_width = MenuAppearance::focusingWidth;
		style.focusing_cornerRadius = MenuAppearance::cornerRadius;
		style.separator_color = dark ? MenuAppearance::darkMode_SeparatorColor : MenuAppearance::lightMode_SeparatorColor;
		style.separator_width = MenuAppearance::separatorWidth;
	}
	if (profile == Profile::Opaque)
	{
		style.hot_color |= 0xff000000;
		style.disabledHot_color |= 0xff000000;
	}
	currentEffect = effect;
	currentProfile = profileNames[static_cast<int>(profile)];
	MenuAppearance::Prepare(menu, SystemHelper::g_buildNumber);
}

void TestOwnerDraw(Sample& sample, DWORD hot, DWORD base)
{
	const auto& menu = MenuHandler::g_menuContext;
	DRAWITEMSTRUCT item{};
	item.CtlType = ODT_MENU;
	item.hDC = sample.dc.get();
	item.rcItem = hotRow;
	auto pixels = reinterpret_cast<DWORD*>(sample.bytes);
	const DWORD surface = menu.useDarkMode ? MenuAppearance::darkMode_SurfaceColor : MenuAppearance::lightMode_SurfaceColor;
	const auto accent = GetSysColor(COLOR_HIGHLIGHT);
	const DWORD system = Utils::MakeArgb(255, GetRValue(accent), GetGValue(accent), GetBValue(accent));
	constexpr DWORD icon = 0xff296fc1;
	const DWORD text = Utils::MakeArgb(255, GetRValue(menu.textColor), GetGValue(menu.textColor), GetBValue(menu.textColor));
	for (DWORD background : { surface, surface | 0xff000000, system })
	{
		for (UINT state : { ODS_SELECTED, ODS_HOTLIGHT, ODS_FOCUS, ODS_SELECTED | ODS_DISABLED })
		{
			GdiFlush();
			std::fill_n(pixels, width * height, background);
			if (background == system)
			{
				for (int y : { hotRow.top, hotRow.bottom - 1 })
					std::fill_n(pixels + y * width + hotRow.left, hotRow.right - hotRow.left, surface | 0xff000000);
			}
			const auto [a, r, g, b] = Utils::FromARGB(background);
			const DWORD glyph = (r + g + b) * 2 < 3 * 255 ? 0xffffffff : 0xff000000;
			pixels[62 * width + 65] = glyph;
			pixels[62 * width + 66] = ((glyph & 0xfefefe) + (background & 0xfefefe)) / 2 | 0xff000000;
			pixels[62 * width + 70] = icon;
			item.itemState = state;
			MenuRendering::RestoreItemSurface(item);
			const auto expected = state & ODS_DISABLED ? base : hot;
			CHECK(sample.Pixel(120, 62) == expected);
			CHECK(sample.Pixel(65, 62) == text);
			CHECK((sample.Pixel(66, 62) >> 24) > (expected >> 24) && (sample.Pixel(66, 62) >> 24) < 255);
			CHECK(sample.Pixel(70, 62) == icon);
			if (state == ODS_SELECTED)
				CHECK(sample.Pixel(hotRow.left, hotRow.top) == base);
			CHECK(sample.Pixel(120, 21) == background);
			MenuRendering::RestoreItemSurface(item);
			CHECK(sample.Pixel(120, 62) == expected);
		}
	}
}

void TestOverrides(Sample& sample, int effect)
{
	auto& menu = MenuHandler::g_menuContext;
	const auto dark = menu.useDarkMode;
	const auto neutral = dark ? MenuAppearance::darkMode_HotColor : MenuAppearance::lightMode_HotColor;
	const auto surface = dark ? MenuAppearance::darkMode_SurfaceColor : MenuAppearance::lightMode_SurfaceColor;
	for (const DWORD alpha : { 1u, 64u, 127u, 128u, 254u, 255u })
	{
		// Use the text color as a worst-case overlay, including a fully
		// inverted custom backdrop. Test an actual draw after sanitization.
		Configure(dark, Profile::WinUI, effect);
		menu.backdropEffect.effectType = effect;
		menu.backdropEffect.gradientColor = (neutral & 0xffffff) | 0x40000000;
		menu.customRendering.hot_color = (neutral & 0xffffff) | (alpha << 24);
		MenuAppearance::Prepare(menu, SystemHelper::g_buildNumber);
		const auto hot = menu.customRendering.hot_color;
		CHECK((hot >> 24) > 0 && (hot >> 24) < 255);
		if (alpha == 1)
			CHECK((hot >> 24) == alpha);
		if (alpha >= 254)
			CHECK(hot == neutral);
		CHECK(MenuRendering::HandleCustomRendering(sample.dc.get(), MENU_POPUPITEM, MPI_HOT, hotRow, hotRow));
		CHECK((sample.Pixel(120, 62) >> 24) < 255);
	}

	// Explicitly opting out of a custom hot brush must not restore an
	// opaque native selection. No extra fill for disabled items.
	menu.customRendering.hot_disabled = true;
	menu.customRendering.disabledHot_disabled = true;
	menu.customRendering.hot_color = surface | 0xff000000;
	MenuAppearance::Prepare(menu, SystemHelper::g_buildNumber);
	CHECK(menu.customRendering.hot_color == neutral);
	CHECK(menu.customRendering.disabledHot_color == 0);
}

void TestBuildFallbacks()
{
	auto menu = MenuHandler::g_menuContext;
	auto check = [&](ULONG build, Effect input, Effect expected)
	{
		menu.backdropEffect.effectType = static_cast<DWORD>(input);
		MenuAppearance::Prepare(menu, build);
		CHECK(menu.backdropEffect.effectType == static_cast<DWORD>(expected));
	};
	check(19045, Effect::Blur, Effect::Blur);
	check(19045, Effect::ModernAcrylicBlur, Effect::AcrylicBlur);
	check(19045, Effect::Mica, Effect::AcrylicBlur);
	check(22000, Effect::Acrylic, Effect::AcrylicBlur);
	check(22000, Effect::MicaAlt, Effect::AcrylicBlur);
	check(22621, Effect::Blur, Effect::ModernAcrylicBlur);
	check(22621, Effect::Acrylic, Effect::Acrylic);
	check(22621, Effect::Mica, Effect::Mica);
	check(22621, Effect::MicaAlt, Effect::MicaAlt);
}

void TestRows(Sample& sample, HTHEME theme)
{
	const auto& menu = MenuHandler::g_menuContext;
	const auto& style = menu.customRendering;
	const auto alpha = style.hot_color >> 24;
	const auto dc = sample.dc.get();
	CHECK(alpha > 0 && alpha < 255);
	CHECK(alpha == ((menu.useDarkMode ? MenuAppearance::darkMode_HotColor : MenuAppearance::lightMode_HotColor) >> 24));
	MenuRendering::FillSurface(dc, bounds);
	const auto base = sample.Pixel(120, 62);
	CHECK((base >> 24) == (menu.surfaceTint >> 24));
	CHECK(MenuRendering::HandleCustomRendering(dc, MENU_POPUPITEM, MPI_HOT, hotRow, hotRow));
	const auto hot = sample.Pixel(120, 62);
	CHECK((hot >> 24) > (base >> 24) && (hot >> 24) < 255);
	CHECK(sample.Pixel(120, 21) == base);
	CHECK(MenuRendering::HandleCustomRendering(dc, MENU_POPUPITEMFOCUSABLE, MPI_HOT, hotRow, hotRow));
	CHECK(sample.Pixel(120, 62) == hot);
	CHECK(MenuRendering::HandleCustomRendering(dc, MENU_POPUPITEMKBFOCUS, MPI_HOT, focusRow, focusRow));
	CHECK(sample.Pixel(120, 102) == hot);
	CHECK(sample.Pixel(120, focusRow.top) != hot);
	CHECK(MenuRendering::HandleCustomRendering(dc, MENU_POPUPITEM, MPI_DISABLEDHOT, hotRow, hotRow));
	CHECK(sample.Pixel(120, 62) == base);
	const RECT leftHalf{ 0, 0, width / 2, height };
	CHECK(MenuRendering::HandleCustomRendering(dc, MENU_POPUPITEM, MPI_HOT, leftHalf, hotRow));
	CHECK(sample.Pixel(60, 62) == hot && sample.Pixel(180, 62) == base);
	if (theme)
	{
		CHECK(MenuRendering::HandleDrawThemeBackground(theme, dc, MENU_POPUPITEM, MPI_HOT, &hotRow, nullptr));
		CHECK(sample.Pixel(120, 62) == hot);
		CHECK(MenuRendering::HandleDrawThemeBackground(theme, dc, MENU_POPUPITEM, MPI_NORMAL, &hotRow, nullptr));
		CHECK(sample.Pixel(120, 62) == base);
	}
	for (int part : { MENU_POPUPITEM, MENU_POPUPITEMKBFOCUS })
	{
		MenuRendering::DrawItemWithGdi(dc, part, MPI_HOT, hotRow);
		const auto gdi = sample.Pixel(120, 62);
		CHECK((gdi >> 24) > (base >> 24) && (gdi >> 24) < 255);
		for (int shift : { 0, 8, 16, 24 })
			CHECK(std::abs(int((gdi >> shift) & 255) - int((hot >> shift) & 255)) <= 1);
	}
	TestOwnerDraw(sample, hot, base);
}

double Luminance(COLORREF color)
{
	auto linear = [](BYTE b)
	{
		const double channel = b / 255.;
		return channel <= 0.04045 ? channel / 12.92 : pow((channel + 0.055) / 1.055, 2.4);
	};
	return 0.2126 * linear(GetRValue(color)) + 0.7152 * linear(GetGValue(color)) + 0.0722 * linear(GetBValue(color));
}

double Contrast(COLORREF text, COLORREF background)
{
	const double a = Luminance(text), b = Luminance(background);
	return ((std::max)(a, b) + 0.05) / ((std::min)(a, b) + 0.05);
}

LRESULT CALLBACK PaintFixture(HWND window, UINT msg, WPARAM wp, LPARAM lp)
{
	if (msg != WM_PAINT)
		return DefWindowProcW(window, msg, wp, lp);

	PAINTSTRUCT paint{};
	HDC target = BeginPaint(window, &paint);
	auto sample = reinterpret_cast<Sample*>(GetWindowLongPtrW(window, GWLP_USERDATA));
	if (sample)
		BitBlt(target, 0, 0, width, height, sample->dc.get(), 0, 0, SRCCOPY);
	else
	{
		RECT rect{};
		GetClientRect(window, &rect);
		FillRect(target, &rect, GetStockBrush(WHITE_BRUSH));
		rect.right /= 2;
		FillRect(target, &rect, GetStockBrush(BLACK_BRUSH));
	}
	EndPaint(window, &paint);
	return 0;
}

void Pump(DWORD ms)
{
	const ULONGLONG until = GetTickCount64() + ms;
	while (GetTickCount64() < until)
	{
		MSG msg{};
		while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE))
		{
			TranslateMessage(&msg);
			DispatchMessageW(&msg);
		}
		Sleep(10);
	}
	DwmFlush();
}

constexpr DWORD flags = WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE | WS_EX_TOPMOST;
constexpr wchar_t className[] = L"TFMenuStyleTest";
constexpr RECT normalRow{ 4, 3, width - 4, 41 };

void MeasureWindow(Sample& sample, HTHEME theme, HWND base, int left, int top)
{
	const auto& menu = MenuHandler::g_menuContext;
	wil::unique_hwnd window{ CreateWindowExW(flags, className, L"", WS_POPUP, left, top, width, height,
		base, nullptr, GetModuleHandleW(nullptr), nullptr) };
	CHECK(window && theme);
	if (!window || !theme)
		return;

	SetWindowLongPtrW(window.get(), GWLP_USERDATA, reinterpret_cast<LONG_PTR>(&sample));
	Api::ApplyEffect(window.get(), menu.useDarkMode, menu.backdropEffect, menu.border);
	const auto dc = sample.dc.get();
	CHECK(MenuRendering::HandleDrawThemeBackground(theme, dc, MENU_POPUPBACKGROUND, 0, &bounds, nullptr));
	CHECK(MenuRendering::HandleDrawThemeBackground(theme, dc, MENU_POPUPITEM, MPI_HOT, &hotRow, nullptr));
	CHECK(MenuRendering::HandleDrawThemeBackground(theme, dc, MENU_POPUPITEMKBFOCUS, MPI_HOT, &focusRow, nullptr));

	// Locate the most opaque glyph pixels on both halves of each row.
	// Measure the rendered text itself, including the app's alpha text path.
	NONCLIENTMETRICSW metrics{ sizeof(metrics) };
	CHECK(SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, sizeof(metrics), &metrics, 0));
	wil::unique_hfont font{ CreateFontIndirectW(&metrics.lfMenuFont) };
	auto restore = wil::SelectObject(dc, font.get());
	const RECT rows[] = { normalRow, hotRow, focusRow };
	const wchar_t* labels[] = { L"Open", L"Copy", L"Paste" };
	POINT ink[3][2]{};
	for (int row = 0; row < 3; ++row)
	{
		COLORREF color{};
		CHECK(SUCCEEDED(GetThemeColor(theme, MENU_POPUPITEM, row ? MPI_HOT : MPI_NORMAL, TMT_TEXTCOLOR, &color)));
		SetTextColor(dc, color);
		auto rect = rows[row];
		rect.left = width / 4 + 2;
		rect.right = width - rect.left;
		int result{};
		CHECK(SUCCEEDED(ThemeHelper::DrawTextWithAlpha(dc, labels[row], -1, &rect,
			DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX, result)));
		GdiFlush();
		auto pixels = reinterpret_cast<DWORD*>(sample.bytes);
		DWORD peak[2]{};
		for (int y = rows[row].top + 2; y < rows[row].bottom - 2; ++y)
		{
			for (int x = rect.left; x < rect.right; ++x)
			{
				const int half = x >= width / 2;
				const DWORD alpha = pixels[y * width + x] >> 24;
				if (alpha > peak[half])
				{
					peak[half] = alpha;
					ink[row][half] = { x, y };
				}
			}
		}
		CHECK(peak[0] > (menu.surfaceTint >> 24) && peak[1] > (menu.surfaceTint >> 24));
	}

	ShowWindow(window.get(), SW_SHOWNOACTIVATE);
	RedrawWindow(window.get(), nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW | RDW_ERASE);
	Pump(350);
	DWM_SYSTEMBACKDROP_TYPE actual{};
	const auto hr = DwmGetWindowAttribute(window.get(), DWMWA_SYSTEMBACKDROP_TYPE, &actual, sizeof(actual));
	if (SystemHelper::g_buildNumber >= 22621)
	{
		const auto effect = static_cast<Effect>(menu.backdropEffect.effectType);
		const auto expected = effect == Effect::Acrylic ? DWMSBT_TRANSIENTWINDOW : effect == Effect::Mica ? DWMSBT_MAINWINDOW :
			effect == Effect::MicaAlt ? DWMSBT_TABBEDWINDOW : DWMSBT_NONE;
		CHECK(SUCCEEDED(hr) && actual == expected);
	}

	auto read = [&](POINT pt) -> COLORREF
	{
		if (!ClientToScreen(window.get(), &pt))
			return CLR_INVALID;
		// DWM can invalidate a screen DC between samples. Never read a
		// covering window, and never treat CLR_INVALID as a white pixel.
		for (int attempt = 0; attempt < 8; ++attempt)
		{
			if (WindowFromPoint(pt) == window.get())
			{
				auto screen = wil::GetDC(nullptr);
				const auto color = GetPixel(screen.get(), pt.x, pt.y);
				if (color != CLR_INVALID && WindowFromPoint(pt) == window.get())
					return color;
			}
			Pump(100);
		}
		return CLR_INVALID;
	};
	printf("%s %s %d %-14s effective=%lu dwm=%d alpha=%lu", currentProfile, menu.useDarkMode ? "dark" : "light",
		currentEffect, names[currentEffect], menu.backdropEffect.effectType, SUCCEEDED(hr) ? int(actual) : -1,
		menu.customRendering.hot_color >> 24);
	double minimum = 21.;
	for (int half = 0; half < 2; ++half)
	{
		COLORREF normal{};
		for (int row = 0; row < 3; ++row)
		{
			const auto background = read({ width / 4 + half * width / 2, (rows[row].top + rows[row].bottom) / 2 });
			const auto text = read(ink[row][half]);
			if (background == CLR_INVALID || text == CLR_INVALID)
			{
				printf(" unavailable (row %d, half %d)\n", row, half);
				CHECK(background != CLR_INVALID && text != CLR_INVALID);
				return;
			}
			CHECK(Contrast(text, background) >= 4.5);
			if (!row)
				normal = background;
			else
				CHECK(background != normal);
			const double ratio = Contrast(text, background);
			minimum = (std::min)(ratio, minimum);
			printf(" %02X%02X%02X:%.2f", GetRValue(background), GetGValue(background), GetBValue(background), ratio);
		}
	}
	printf(" min=%.2f\n", minimum);
}

int main(int argc, char** argv)
{
	setvbuf(stdout, nullptr, _IONBF, 0);
	SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
	if (FAILED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED)))
		return 2;
	Sample sample;
	if (!sample.dc || !sample.bitmap || !sample.bytes || !sample.old)
		return 3;
	const bool desktop = argc == 2 && !strcmp(argv[1], "--desktop");
	wil::unique_hwnd base;
	RECT work{};
	int left{}, top{};
	if (desktop)
	{
		WNDCLASSW wc{};
		wc.hInstance = GetModuleHandleW(nullptr);
		wc.lpszClassName = className;
		wc.lpfnWndProc = PaintFixture;
		if (!RegisterClassW(&wc) || !SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0))
			return 4;
		left = work.left + 44;
		top = work.bottom - height - 44;
		base.reset(CreateWindowExW(flags, className, L"", WS_POPUP, left - 20, top - 20,
			width + 40, height + 40, nullptr, nullptr, wc.hInstance, nullptr));
		if (!base)
			return 5;
		ShowWindow(base.get(), SW_SHOWNOACTIVATE);
		UpdateWindow(base.get());
		Pump(75);
	}
	for (bool dark : { false, true })
	{
		wil::unique_htheme theme{ OpenThemeData(nullptr, dark ? L"DarkMode::Menu" : L"Menu") };
		for (Profile profile : { Profile::Default, Profile::WinUI, Profile::Bright, Profile::Opaque })
		{
			for (int effect = 0; effect < count; ++effect)
			{
				Configure(dark, profile, effect);
				TestRows(sample, theme.get());
				if (profile == Profile::Opaque)
					TestOverrides(sample, effect);
				// WinUI uses the default backdrop, and the bright preset only
				// changes the light gradient. Measure each distinct backdrop once.
				if (desktop && (profile == Profile::Default || profile == Profile::Bright))
					MeasureWindow(sample, theme.get(), base.get(), left, top);
			}
		}
		TestBuildFallbacks();
	}
	printf("%d checks, %d failed\n", checks, failures);
	CoUninitialize();
	return failures ? 1 : 0;
}
