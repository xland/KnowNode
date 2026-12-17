#include "TitleBar.h"

namespace
{
    // 标题栏 logo SVG（path 整数化，内联；颜色改为主题蓝）
    constexpr char kLogoSvg[] = R"SVG(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 1024 1024">
  <path fill="#1677FF" d="M512 370c64 0 118-38 143-93a314 314 0 0 1 163 210a43 43 0 1 0 83-18c-28-126-117-230-235-280A156 156 0 0 0 512 57c-86 0-156 70-156 156S426 370 512 370z"/>
  <path fill="#1677FF" d="M352 647a157 157 0 0 0-152-77a314 314 0 0 1 101-246a43 43 0 0 0-58-63c-95 87-141 216-125 343a156 156 0 0 0-37 199c21 36 55 62 95 73a155 155 0 0 0 119-16a157 157 0 0 0 57-214z"/>
  <path fill="#1677FF" d="M959 685a156 156 0 0 0-73-95a157 157 0 0 0-214 57c-32 55-26 122 9 170a314 314 0 0 1-263 36a43 43 0 1 0-26 81a394 394 0 0 0 119 18a401 401 0 0 0 243-82c17 6 35 11 54 11c14 0 27-2 41-5c40-11 74-37 95-73s26-78 16-119z"/>
</svg>)SVG";
}

TitleBar::TitleBar()
{
    SetStyle(dui::Style()
        .Height(32.f).FlexShrink(0.f)
        .FlexDirection(dui::FlexDirection::Row).AlignItems(dui::Align::Start)
        .Background(0xFFFAFAFD)
        .BorderWidth(dui::Thickness(0.f, 0.f, 0.f, 1.f))
        .BorderColor(0xFFD3E3FD)
        .AppRegion(dui::AppRegion::Drag));

    auto* titleLabel = AddChild<dui::Panel>(dui::Style()
        .Height(32.f).FlexGrow(1.f)
        .FlexDirection(dui::FlexDirection::Row).AlignItems(dui::Align::Center)
        .Gap(8.f).Padding(dui::Thickness(12.f, 0.f, 0.f, 0.f))
        .AppRegion(dui::AppRegion::Drag));
    auto* logo = titleLabel->AddChild<dui::Svg>(dui::Style()
        .Width(17.f).Height(17.f).FlexShrink(0.f)
        .AppRegion(dui::AppRegion::Drag));
    logo->LoadSvgMemory(kLogoSvg, static_cast<uint32_t>(sizeof(kLogoSvg) - 1));
    titleLabel->AddChild<dui::Text>(L"KnowNode 知点", dui::Style()
        .FontSize(14.f).Color(0xFF606060)
        .TextOverflow(dui::TextOverflow::Ellipsis)
        .AppRegion(dui::AppRegion::Drag));

    // 高度 31 = 标题栏 32 − 底部边框 1：按钮贴顶排布，底边正好停在边框上缘，
    // hover 背景不会盖住标题栏底部那条 1px 边框。
    auto titleButtonStyle = [](dui::Color hoverBg, dui::Color hoverColor) {
        return dui::Style()
            .Width(36.f).Height(31.f).FlexShrink(0.f)
            .FlexDirection(dui::FlexDirection::Row)
            .JustifyContent(dui::Justify::Center).AlignItems(dui::Align::Center)
            .AppRegion(dui::AppRegion::NoDrag)
            .Color(0xFF999999)              // 图标不设本地色，继承按钮的颜色
            .When(dui::State::Hover, dui::Style()
                .Background(hoverBg).Color(hoverColor));
    };

    auto* minBtn = AddChild<dui::Panel>(titleButtonStyle(0xFFEEEEEE, 0xFF333333));
    auto* minIcon = minBtn->AddChild<dui::Icon>(dui::Style());
    minIcon->SetFontSize(12.f);
    minIcon->SetIcon(dui::IconName::Minimize);
    minBtn->OnClick([this](dui::PointerEvent&) { window_->Minimize(); });

    auto* maxBtn = AddChild<dui::Panel>(titleButtonStyle(0xFFEEEEEE, 0xFF333333));
    maxIcon_ = maxBtn->AddChild<dui::Icon>(dui::Style());
    maxIcon_->SetFontSize(12.f);
    maxBtn->OnClick([this](dui::PointerEvent&) { window_->MaximizeOrRestore(); });

    auto* closeBtn = AddChild<dui::Panel>(titleButtonStyle(0xFFE81123, 0xFFFFFFFF));
    auto* closeIcon = closeBtn->AddChild<dui::Icon>(dui::Style());
    closeIcon->SetFontSize(12.f);
    closeIcon->SetIcon(dui::IconName::Close);
    closeBtn->OnClick([this](dui::PointerEvent&) { window_->Close(); });
}

void TitleBar::Init(dui::Window* window)
{
    window_ = window;
    SyncMaximizeState();
}

void TitleBar::SyncMaximizeState()
{
    maxIcon_->SetIcon(window_->IsMaximized() ? dui::IconName::Restore : dui::IconName::Maximize);
}
