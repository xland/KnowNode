#include "IconFont.h"

const wchar_t* IconFont::Family()
{
    return dui::LoadFontFamilyFromResource(L"IDR_ICONFONT");
}

dui::Icon* IconFont::CreateIcon(dui::Panel* parent, wchar_t glyph, float fontSize,
                                const dui::Style& style)
{
    auto* icon = parent->AddChild<dui::Icon>(style);
    icon->SetFontSize(fontSize);
    icon->SetGlyph(glyph, Family());
    return icon;
}

void IconFont::SetGlyph(dui::Icon* icon, wchar_t glyph)
{
    icon->SetGlyph(glyph, Family());
}
