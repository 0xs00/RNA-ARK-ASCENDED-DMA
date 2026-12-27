#pragma once
#include <unordered_map>
#include <initializer_list>

#include "imgui/imgui.h"
#include "imgui/imgui_internal.h"
#include "imgui/IconsLucide.h"

namespace SigmaUI
{
	inline ImFont* TextFont  = nullptr;
	inline ImFont* TitleFont = nullptr;
	inline ImFont* IconFont  = nullptr;

	inline float Alpha = 1.0f;

	inline float CardW  = 278.0f;
	inline float Indent = 0.0f;

	constexpr float kRowH     = 28.0f;
	constexpr float kHeaderH  = 38.0f;
	constexpr float kPad      = 14.0f;
	constexpr float kTextSize = 13.0f;

	inline ImFont* Text()  { return TextFont  ? TextFont  : ImGui::GetFont(); }
	inline ImFont* Title() { return TitleFont ? TitleFont : ImGui::GetFont(); }
	inline ImFont* Icons() { return IconFont  ? IconFont  : ImGui::GetFont(); }

	inline const Structs::MenuThemeConfig& Th() { return config.Menu; }

	inline ImVec4 Mix(const ImVec4& a, const ImVec4& b, float t) { return ImLerp(a, b, ImClamp(t, 0.0f, 1.0f)); }
	inline ImVec4 Fade(ImVec4 v, float a) { v.w *= a; return v; }

	inline ImU32 C(const ImVec4& v)
	{
		return ImGui::ColorConvertFloat4ToU32(ImVec4(v.x, v.y, v.z, v.w * ImClamp(Alpha, 0.0f, 1.0f)));
	}
	inline ImU32 C(int r, int g, int b, int a = 255)
	{
		return C(ImVec4(r / 255.0f, g / 255.0f, b / 255.0f, a / 255.0f));
	}

	inline ImVec4 OnColor(const ImVec4& bg)
	{
		const float l = 0.299f * bg.x + 0.587f * bg.y + 0.114f * bg.z;
		return l > 0.55f ? ImVec4(0.05f, 0.05f, 0.06f, 1.0f) : ImVec4(1.0f, 1.0f, 1.0f, 1.0f);
	}

	inline float SmallRound() { return ImMin(Th().Rounding, 4.0f); }

	inline float Smooth(float t) { t = ImClamp(t, 0.0f, 1.0f); return t * t * (3.0f - 2.0f * t); }
	inline void  Approach(float& v, float target, float speed)
	{
		const float s = ImGui::GetIO().DeltaTime * speed;
		v += (target - v) * (s > 1.0f ? 1.0f : s);
	}

	struct Anim { float a = 0.0f, b = 0.0f; bool init = false; };
	inline Anim& AnimFor(ImGuiID id)
	{
		static std::unordered_map<ImGuiID, Anim> map;
		return map[id];
	}

	inline ImVec2 TextSize(ImFont* f, float size, const char* s) { return f->CalcTextSizeA(size, FLT_MAX, 0.0f, s); }

	inline void PushPopupStyle()
	{
		ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(6, 6));
		ImGui::PushStyleVar(ImGuiStyleVar_PopupRounding, SmallRound());
		ImGui::PushStyleVar(ImGuiStyleVar_PopupBorderSize, 1.0f);
		ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0, 2));
		ImGui::PushStyleColor(ImGuiCol_PopupBg, Mix(Th().Panel, Th().Control, 0.35f));
		ImGui::PushStyleColor(ImGuiCol_Border,  Th().Border);
	}
	inline void PopPopupStyle() { ImGui::PopStyleColor(2); ImGui::PopStyleVar(4); }

	struct CardState { ImVec2 min; float w; bool open; ImDrawListSplitter split; };
	inline CardState& Card() { static CardState s; return s; }

	inline bool BeginCard(const char* icon, const char* title, const char* badge = nullptr,
	                      bool collapsible = false, bool default_open = true)
	{
		ImGuiWindow* win = ImGui::GetCurrentWindow();
		CardState& st = Card();
		st.min = win->DC.CursorPos;
		st.w   = CardW;
		st.split.Split(win->DrawList, 2);
		st.split.SetCurrentChannel(win->DrawList, 1);

		ImGui::PushID(title);
		ImGui::BeginGroup();

		const ImGuiID id = win->GetID("##hdr");
		bool* open = ImGui::GetStateStorage()->GetBoolRef(id, default_open);
		if (!collapsible) *open = true;

		const ImRect hdr(st.min, ImVec2(st.min.x + st.w, st.min.y + kHeaderH));
		ImGui::ItemSize(hdr);
		bool hovered = false;
		if (collapsible && ImGui::ItemAdd(hdr, id))
		{
			bool held = false;
			if (ImGui::ButtonBehavior(hdr, id, &hovered, &held)) *open = !*open;
			if (hovered) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
		}

		const auto& t = Th();
		ImDrawList* dl = win->DrawList;
		const float cy = st.min.y + kHeaderH * 0.5f;
		float x = st.min.x + kPad;
		if (icon && *icon)
		{
			const ImVec2 isz = TextSize(Icons(), 14.0f, icon);
			dl->AddText(Icons(), 14.0f, ImVec2(x, cy - isz.y * 0.5f), C(t.Accent), icon);
			x += isz.x + 9.0f;
		}
		const ImVec2 tsz = TextSize(Title(), 13.0f, title);
		dl->AddText(Title(), 13.0f, ImVec2(x, cy - tsz.y * 0.5f), C(t.Text), title);

		float rx = st.min.x + st.w - kPad;
		if (collapsible)
		{
			const char* chev = *open ? ICON_LC_CHEVRON_DOWN : ICON_LC_CHEVRON_RIGHT;
			const ImVec2 csz = TextSize(Icons(), 13.0f, chev);
			rx -= csz.x;
			dl->AddText(Icons(), 13.0f, ImVec2(rx, cy - csz.y * 0.5f), C(hovered ? t.Text : t.TextDim), chev);
			rx -= 8.0f;
		}
		if (badge && *badge)
		{
			const ImVec2 bsz = TextSize(Text(), 12.0f, badge);
			dl->AddText(Text(), 12.0f, ImVec2(rx - bsz.x, cy - bsz.y * 0.5f), C(t.TextDim), badge);
		}

		st.open = *open;
		if (st.open)
		{
			dl->AddRectFilled(ImVec2(st.min.x + kPad, st.min.y + kHeaderH - 1.0f),
			                  ImVec2(st.min.x + st.w - kPad, st.min.y + kHeaderH), C(t.Border));
			ImGui::Dummy(ImVec2(st.w, 4.0f));
		}
		return st.open;
	}

	inline void EndCard()
	{
		ImGuiWindow* win = ImGui::GetCurrentWindow();
		CardState& st = Card();
		if (st.open) ImGui::Dummy(ImVec2(st.w, 6.0f));
		ImGui::EndGroup();
		ImGui::PopID();

		const ImVec2 max(st.min.x + st.w, ImGui::GetItemRectMax().y);
		ImDrawList* dl = win->DrawList;
		st.split.SetCurrentChannel(dl, 0);
		dl->AddRectFilled(st.min, max, C(Th().Panel), Th().Rounding);
		dl->AddRect(st.min, max, C(Th().Border), Th().Rounding, 0, 1.0f);
		st.split.Merge(dl);

		ImGui::Dummy(ImVec2(st.w, 12.0f));
	}

	struct ChildScope { float alpha; };
	inline ChildScope BeginChildren(bool master_on)
	{
		ChildScope s{ Alpha };
		Indent += 12.0f;
		if (!master_on) Alpha *= 0.4f;
		return s;
	}
	inline void EndChildren(const ChildScope& s) { Indent -= 12.0f; Alpha = s.alpha; }

	inline void SubHeader(const char* text)
	{
		ImGuiWindow* win = ImGui::GetCurrentWindow();
		if (win->SkipItems) return;
		const ImVec2 p = win->DC.CursorPos;
		const float H = 26.0f;
		ImGui::ItemSize(ImRect(p, ImVec2(p.x + CardW, p.y + H)));
		ImDrawList* dl = win->DrawList;
		const ImVec2 sz = TextSize(Title(), 10.5f, text);
		const float x = p.x + kPad + Indent, y = p.y + H - sz.y - 5.0f;
		dl->AddText(Title(), 10.5f, ImVec2(x, y), C(Th().TextDim), text);
		const float ly = y + sz.y * 0.5f;
		dl->AddRectFilled(ImVec2(x + sz.x + 8.0f, ly), ImVec2(p.x + CardW - kPad, ly + 1.0f), C(Th().Border));
	}

	inline void RowLabel(ImDrawList* dl, const ImVec2& p, float h, float max_x, const char* label, ImU32 col)
	{
		const ImVec2 sz = TextSize(Text(), kTextSize, label);
		dl->PushClipRect(ImVec2(p.x, p.y), ImVec2(max_x, p.y + h), true);
		dl->AddText(Text(), kTextSize, ImVec2(p.x + kPad + Indent, p.y + (h - sz.y) * 0.5f), col, label, ImGui::FindRenderedTextEnd(label));
		dl->PopClipRect();
	}

	inline void Swatch(ImDrawList* dl, const ImRect& r, const ImVec4& col, bool hovered)
	{
		dl->AddRectFilled(r.Min, r.Max, C(ImVec4(col.x, col.y, col.z, 1.0f)), SmallRound());
		dl->AddRect(r.Min, r.Max, C(hovered ? Th().Text : Th().Border), SmallRound(), 0, 1.0f);
	}

	inline void ColorPopup(const char* popup_id, ImVec4* col, const ImVec2& anchor)
	{
		ImGui::SetNextWindowPos(anchor, ImGuiCond_Appearing);
		PushPopupStyle();
		ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, SmallRound());
		ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(6, 4));
		if (ImGui::BeginPopup(popup_id))
		{
			ImGui::PushFont(Text(), kTextSize);
			ImGui::SetNextItemWidth(200.0f);
			ImGui::ColorPicker4("##picker", (float*)col,
				ImGuiColorEditFlags_AlphaBar | ImGuiColorEditFlags_NoSidePreview | ImGuiColorEditFlags_NoLabel |
				ImGuiColorEditFlags_DisplayHex | ImGuiColorEditFlags_PickerHueBar);
			ImGui::PopFont();
			ImGui::EndPopup();
		}
		ImGui::PopStyleVar(2);
		PopPopupStyle();
	}

	inline bool Toggle(const char* label, bool* v, ImVec4* color = nullptr)
	{
		ImGuiWindow* win = ImGui::GetCurrentWindow();
		if (win->SkipItems) return false;
		const ImGuiID id = win->GetID(label);
		const ImVec2 p = win->DC.CursorPos;
		const float W = CardW;
		const ImRect bb(p, ImVec2(p.x + W, p.y + kRowH));
		ImGui::ItemSize(bb);
		if (!ImGui::ItemAdd(bb, id)) return false;

		const ImVec2 tmax(p.x + W - kPad, p.y + (kRowH + 16.0f) * 0.5f);
		const ImVec2 tmin(tmax.x - 28.0f, tmax.y - 16.0f);
		const ImRect sw(ImVec2(tmin.x - 24.0f, p.y + 7.0f), ImVec2(tmin.x - 10.0f, p.y + 21.0f));
		const bool over_swatch = color && ImGui::IsMouseHoveringRect(ImVec2(sw.Min.x - 3, p.y), ImVec2(sw.Max.x + 3, p.y + kRowH));

		bool hovered, held;
		const bool pressed = ImGui::ButtonBehavior(bb, id, &hovered, &held);
		bool toggled = false;
		if (pressed)
		{
			if (over_swatch) { ImGui::PushID(label); ImGui::OpenPopup("##col"); ImGui::PopID(); }
			else { *v = !*v; toggled = true; ImGui::MarkItemEdited(id); }
		}
		if (hovered) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);

		Anim& an = AnimFor(id);
		if (!an.init) { an.a = *v ? 1.0f : 0.0f; an.init = true; }
		Approach(an.a, *v ? 1.0f : 0.0f, 12.0f);
		Approach(an.b, hovered && !over_swatch ? 1.0f : 0.0f, 14.0f);
		const float e = Smooth(an.a), h = Smooth(an.b);

		const auto& t = Th();
		ImDrawList* dl = win->DrawList;
		RowLabel(dl, p, kRowH, (color ? sw.Min.x : tmin.x) - 6.0f, label, C(Mix(t.TextDim, t.Text, ImMax(e, h * 0.6f))));

		const float r = (tmax.y - tmin.y) * 0.5f;
		dl->AddRectFilled(tmin, tmax, C(Mix(Mix(t.Control, t.Border, h * 0.6f), t.Accent, e)), r);
		dl->AddCircleFilled(ImVec2(tmin.x + r + (tmax.x - tmin.x - 2.0f * r) * e, tmin.y + r), r - 3.0f,
			C(Mix(t.TextDim, OnColor(t.Accent), e)), 20);

		if (color)
		{
			Swatch(dl, sw, *color, over_swatch);
			ImGui::PushID(label);
			ColorPopup("##col", color, ImVec2(sw.Max.x + 6.0f, sw.Min.y));
			ImGui::PopID();
		}
		return toggled;
	}

	inline void ColorRow(const char* label, ImVec4* color)
	{
		ImGuiWindow* win = ImGui::GetCurrentWindow();
		if (win->SkipItems) return;
		const ImGuiID id = win->GetID(label);
		const ImVec2 p = win->DC.CursorPos;
		const float W = CardW;
		const ImRect bb(p, ImVec2(p.x + W, p.y + kRowH));
		ImGui::ItemSize(bb);
		if (!ImGui::ItemAdd(bb, id)) return;

		bool hovered, held;
		const bool pressed = ImGui::ButtonBehavior(bb, id, &hovered, &held);
		if (hovered) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
		ImGui::PushID(label);
		if (pressed) ImGui::OpenPopup("##col");

		const auto& t = Th();
		ImDrawList* dl = win->DrawList;
		const ImRect sw(ImVec2(p.x + W - kPad - 28.0f, p.y + 7.0f), ImVec2(p.x + W - kPad, p.y + 21.0f));
		RowLabel(dl, p, kRowH, sw.Min.x - 6.0f, label, C(hovered ? t.Text : Mix(t.TextDim, t.Text, 0.45f)));
		Swatch(dl, sw, *color, hovered);
		ColorPopup("##col", color, ImVec2(sw.Max.x + 6.0f, sw.Min.y));
		ImGui::PopID();
	}

	inline bool SliderF(const char* label, float* v, float vmin, float vmax, const char* fmt = "%.0f")
	{
		ImGuiWindow* win = ImGui::GetCurrentWindow();
		if (win->SkipItems) return false;
		const ImGuiID id = win->GetID(label);
		const ImVec2 p = win->DC.CursorPos;
		const float W = CardW;
		const float H = 42.0f;
		const ImRect bb(p, ImVec2(p.x + W, p.y + H));
		ImGui::ItemSize(bb);
		if (!ImGui::ItemAdd(bb, id)) return false;

		const float x0 = p.x + kPad + Indent, x1 = p.x + W - kPad;
		const float ty = p.y + 29.0f;
		const ImRect hit(ImVec2(x0 - 4.0f, ty - 9.0f), ImVec2(x1 + 4.0f, ty + 12.0f));
		bool hovered, held;
		ImGui::ButtonBehavior(hit, id, &hovered, &held, ImGuiButtonFlags_PressedOnClick);
		if (hovered || held) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);

		bool changed = false;
		if (held && x1 > x0)
		{
			const float tt = ImClamp((ImGui::GetIO().MousePos.x - x0) / (x1 - x0), 0.0f, 1.0f);
			const float nv = vmin + tt * (vmax - vmin);
			if (nv != *v) { *v = nv; changed = true; ImGui::MarkItemEdited(id); }
		}

		const float target = vmax > vmin ? ImClamp((*v - vmin) / (vmax - vmin), 0.0f, 1.0f) : 0.0f;
		Anim& an = AnimFor(id);
		if (!an.init) { an.a = target; an.init = true; }
		Approach(an.a, target, 18.0f);
		Approach(an.b, (hovered || held) ? 1.0f : 0.0f, 12.0f);
		const float h = Smooth(an.b);

		const auto& t = Th();
		ImDrawList* dl = win->DrawList;
		char buf[32];
		ImFormatString(buf, IM_ARRAYSIZE(buf), fmt, *v);
		const ImVec2 vsz = TextSize(Text(), kTextSize, buf);
		dl->AddText(Text(), kTextSize, ImVec2(x0, p.y + 6.0f), C(Mix(t.TextDim, t.Text, 0.75f)), label, ImGui::FindRenderedTextEnd(label));
		dl->AddText(Text(), kTextSize, ImVec2(x1 - vsz.x, p.y + 6.0f), C(Mix(t.TextDim, t.Text, h)), buf);

		dl->AddRectFilled(ImVec2(x0, ty - 2.0f), ImVec2(x1, ty + 2.0f), C(t.Control), 2.0f);
		const float fx = x0 + (x1 - x0) * an.a;
		if (fx > x0 + 1.0f)
			dl->AddRectFilled(ImVec2(x0, ty - 2.0f), ImVec2(fx, ty + 2.0f), C(t.Accent), 2.0f);
		dl->AddCircleFilled(ImVec2(fx, ty), 5.5f + 1.0f * h, C(t.Accent), 20);
		dl->AddCircleFilled(ImVec2(fx, ty), 2.0f, C(OnColor(t.Accent)), 12);
		return changed;
	}

	inline bool SliderI(const char* label, int* v, int vmin, int vmax, const char* fmt = "%.0f")
	{
		float f = (float)*v;
		const bool changed = SliderF(label, &f, (float)vmin, (float)vmax, fmt);
		*v = (int)(f + 0.5f);
		return changed;
	}

	inline bool Combo(const char* label, int* cur, const char* const items[], int count)
	{
		ImGuiWindow* win = ImGui::GetCurrentWindow();
		if (win->SkipItems) return false;
		const ImGuiID id = win->GetID(label);
		const ImVec2 p = win->DC.CursorPos;
		const float W = CardW;
		const float H = kRowH + 4.0f;
		const ImRect bb(p, ImVec2(p.x + W, p.y + H));
		ImGui::ItemSize(bb);
		if (!ImGui::ItemAdd(bb, id)) return false;

		const ImRect box(ImVec2(p.x + W - kPad - 140.0f, p.y + 4.0f), ImVec2(p.x + W - kPad, p.y + H - 4.0f));
		bool hovered, held;
		const bool pressed = ImGui::ButtonBehavior(box, id, &hovered, &held);
		if (hovered) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
		ImGui::PushID(label);
		if (pressed) ImGui::OpenPopup("##combo");

		const auto& t = Th();
		ImDrawList* dl = win->DrawList;
		RowLabel(dl, p, H, box.Min.x - 6.0f, label, C(Mix(t.TextDim, t.Text, 0.75f)));
		dl->AddRectFilled(box.Min, box.Max, C(t.Control), SmallRound());
		dl->AddRect(box.Min, box.Max, C(hovered ? Mix(t.Border, t.Text, 0.25f) : t.Border), SmallRound(), 0, 1.0f);
		const char* value = (*cur >= 0 && *cur < count) ? items[*cur] : "";
		const ImVec2 vsz = TextSize(Text(), kTextSize, value);
		const ImVec2 asz = TextSize(Icons(), 12.0f, ICON_LC_CHEVRON_DOWN);
		dl->PushClipRect(box.Min, ImVec2(box.Max.x - asz.x - 12.0f, box.Max.y), true);
		dl->AddText(Text(), kTextSize, ImVec2(box.Min.x + 9.0f, box.Min.y + (box.GetHeight() - vsz.y) * 0.5f), C(t.Text), value);
		dl->PopClipRect();
		dl->AddText(Icons(), 12.0f, ImVec2(box.Max.x - 9.0f - asz.x, box.Min.y + (box.GetHeight() - asz.y) * 0.5f), C(t.TextDim), ICON_LC_CHEVRON_DOWN);

		bool changed = false;
		ImGui::SetNextWindowPos(ImVec2(box.Min.x, box.Max.y + 4.0f));
		ImGui::SetNextWindowSize(ImVec2(box.GetWidth(), 0.0f));
		PushPopupStyle();
		if (ImGui::BeginPopup("##combo"))
		{
			ImGui::PushStyleColor(ImGuiCol_Header,        Fade(t.Accent, 0.16f));
			ImGui::PushStyleColor(ImGuiCol_HeaderHovered, Fade(t.Text, 0.06f));
			ImGui::PushStyleColor(ImGuiCol_HeaderActive,  Fade(t.Accent, 0.28f));
			for (int i = 0; i < count; ++i)
			{
				const bool sel = i == *cur;
				ImGui::PushID(i);
				if (ImGui::Selectable("##it", sel, 0, ImVec2(0, 24.0f))) { *cur = i; changed = true; }
				const ImVec2 rmin = ImGui::GetItemRectMin();
				ImDrawList* pdl = ImGui::GetWindowDrawList();
				const ImVec2 isz = TextSize(Text(), kTextSize, items[i]);
				pdl->AddText(Text(), kTextSize, ImVec2(rmin.x + 8.0f, rmin.y + (24.0f - isz.y) * 0.5f),
					ImGui::ColorConvertFloat4ToU32(sel ? t.Text : t.TextDim), items[i]);
				if (sel)
				{
					const ImVec2 csz = TextSize(Icons(), 12.0f, ICON_LC_CHECK);
					pdl->AddText(Icons(), 12.0f, ImVec2(ImGui::GetItemRectMax().x - 8.0f - csz.x, rmin.y + (24.0f - csz.y) * 0.5f),
						ImGui::ColorConvertFloat4ToU32(t.Accent), ICON_LC_CHECK);
				}
				ImGui::PopID();
			}
			ImGui::PopStyleColor(3);
			ImGui::EndPopup();
		}
		PopPopupStyle();
		ImGui::PopID();
		return changed;
	}

	inline bool TextInput(const char* id, const char* hint, char* buf, size_t size)
	{
		ImGuiWindow* win = ImGui::GetCurrentWindow();
		if (win->SkipItems) return false;
		const auto& t = Th();
		const ImVec2 p = win->DC.CursorPos;
		const float W = CardW;
		ImGui::SetCursorScreenPos(ImVec2(p.x + kPad + Indent, p.y + 4.0f));
		ImGui::PushFont(Text(), kTextSize);
		ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, SmallRound());
		ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(9.0f, 6.5f));
		ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 1.0f);
		ImGui::PushStyleColor(ImGuiCol_FrameBg,        Fade(t.Control, Alpha));
		ImGui::PushStyleColor(ImGuiCol_FrameBgHovered, Fade(Mix(t.Control, t.Text, 0.04f), Alpha));
		ImGui::PushStyleColor(ImGuiCol_FrameBgActive,  Fade(Mix(t.Control, t.Text, 0.07f), Alpha));
		ImGui::PushStyleColor(ImGuiCol_Border,         Fade(t.Border, Alpha));
		ImGui::PushStyleColor(ImGuiCol_Text,           Fade(t.Text, Alpha));
		ImGui::PushStyleColor(ImGuiCol_TextDisabled,   Fade(t.TextDim, Alpha));
		ImGui::SetNextItemWidth(W - 2.0f * kPad - Indent);
		const bool changed = ImGui::InputTextWithHint(id, hint, buf, size);
		ImGui::PopStyleColor(6);
		ImGui::PopStyleVar(3);
		ImGui::PopFont();
		ImGui::SetCursorScreenPos(p);
		ImGui::Dummy(ImVec2(W, 38.0f));
		return changed;
	}

	inline int Buttons(const char* id, std::initializer_list<const char*> labels, bool enabled = true, bool primary = true)
	{
		ImGuiWindow* win = ImGui::GetCurrentWindow();
		if (win->SkipItems) return -1;
		const auto& t = Th();
		const ImVec2 p = win->DC.CursorPos;
		const float W = CardW;
		const ImRect bb(p, ImVec2(p.x + W, p.y + 36.0f));
		ImGui::ItemSize(bb);
		ImGui::PushID(id);
		const int n = (int)labels.size();
		const float gap = 6.0f;
		const float x0 = p.x + kPad + Indent, x1 = p.x + W - kPad;
		const float bw = (x1 - x0 - gap * (n - 1)) / n;
		int clicked = -1, i = 0;
		ImDrawList* dl = win->DrawList;
		for (const char* label : labels)
		{
			const ImGuiID bid = win->GetID(i);
			const ImRect r(ImVec2(x0 + i * (bw + gap), p.y + 4.0f), ImVec2(x0 + i * (bw + gap) + bw, p.y + 32.0f));
			if (ImGui::ItemAdd(r, bid))
			{
				bool hovered = false, held = false;
				if (enabled && ImGui::ButtonBehavior(r, bid, &hovered, &held)) clicked = i;
				if (hovered) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
				Anim& an = AnimFor(bid);
				Approach(an.b, hovered ? 1.0f : 0.0f, 10.0f);
				const float h = Smooth(an.b);
				ImVec4 fill, text;
				if (!enabled)    { fill = t.Control; text = t.TextDim; }
				else if (primary){ fill = Mix(t.Accent, t.Text, 0.15f * h); text = OnColor(t.Accent); }
				else             { fill = Mix(t.Control, t.Text, 0.07f * h); text = Mix(t.TextDim, t.Text, 0.5f + 0.5f * h); }
				dl->AddRectFilled(r.Min, r.Max, C(fill), SmallRound());
				const ImVec2 tsz = TextSize(Title(), 12.0f, label);
				dl->AddText(Title(), 12.0f, ImVec2(r.Min.x + (bw - tsz.x) * 0.5f, r.Min.y + (r.GetHeight() - tsz.y) * 0.5f), C(text), label);
			}
			++i;
		}
		ImGui::PopID();
		return clicked;
	}

	inline void InfoRow(const char* label, const char* value, ImU32 value_col)
	{
		ImGuiWindow* win = ImGui::GetCurrentWindow();
		if (win->SkipItems) return;
		const ImVec2 p = win->DC.CursorPos;
		const float W = CardW, H = 24.0f;
		ImGui::ItemSize(ImRect(p, ImVec2(p.x + W, p.y + H)));
		ImDrawList* dl = win->DrawList;
		RowLabel(dl, p, H, p.x + W, label, C(Th().TextDim));
		const ImVec2 vsz = TextSize(Text(), kTextSize, value);
		dl->AddText(Text(), kTextSize, ImVec2(p.x + W - kPad - vsz.x, p.y + (H - vsz.y) * 0.5f), value_col, value);
	}

	inline void Note(const char* text, ImU32 col = 0)
	{
		ImGuiWindow* win = ImGui::GetCurrentWindow();
		if (win->SkipItems) return;
		const ImVec2 p = win->DC.CursorPos;
		const float W = CardW;
		const float wrap = W - 2.0f * kPad - Indent;
		const ImVec2 sz = Text()->CalcTextSizeA(12.0f, FLT_MAX, wrap, text);
		ImGui::ItemSize(ImRect(p, ImVec2(p.x + W, p.y + sz.y + 10.0f)));
		win->DrawList->AddText(Text(), 12.0f, ImVec2(p.x + kPad + Indent, p.y + 5.0f), col ? col : C(Th().TextDim), text, nullptr, wrap);
	}

	inline bool ListItem(const char* text, bool selected, const ImVec4* dot = nullptr)
	{
		ImGuiWindow* win = ImGui::GetCurrentWindow();
		if (win->SkipItems) return false;
		const ImGuiID id = win->GetID(text);
		const ImVec2 p = win->DC.CursorPos;
		const float W = CardW, H = 28.0f;
		const ImRect bb(p, ImVec2(p.x + W, p.y + H));
		ImGui::ItemSize(bb);
		if (!ImGui::ItemAdd(bb, id)) return false;
		bool hovered, held;
		const bool pressed = ImGui::ButtonBehavior(bb, id, &hovered, &held);
		if (hovered) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);

		const auto& t = Th();
		ImDrawList* dl = win->DrawList;
		const ImRect r(ImVec2(p.x + 8.0f, p.y + 2.0f), ImVec2(p.x + W - 8.0f, p.y + H - 2.0f));
		if (selected || hovered)
			dl->AddRectFilled(r.Min, r.Max, C(selected ? Fade(t.Accent, 0.14f) : Fade(t.Text, 0.04f)), SmallRound());
		const ImU32 tc = C(selected ? t.Text : (hovered ? Mix(t.TextDim, t.Text, 0.6f) : t.TextDim));
		float x = p.x + kPad + Indent;
		if (dot)
		{
			dl->AddCircleFilled(ImVec2(x + 5.0f, p.y + H * 0.5f), 5.0f, C(ImVec4(dot->x, dot->y, dot->z, 1.0f)), 16);
			x += 18.0f;
		}
		const ImVec2 sz = TextSize(Text(), kTextSize, text);
		dl->AddText(Text(), kTextSize, ImVec2(x, p.y + (H - sz.y) * 0.5f), tc, text);
		if (selected)
		{
			const ImVec2 csz = TextSize(Icons(), 12.0f, ICON_LC_CHECK);
			dl->AddText(Icons(), 12.0f, ImVec2(r.Max.x - 8.0f - csz.x, p.y + (H - csz.y) * 0.5f), C(t.Accent), ICON_LC_CHECK);
		}
		return pressed;
	}

	inline void Spacer(float h) { ImGui::Dummy(ImVec2(CardW, h)); }
}
