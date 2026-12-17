#include "Detail.h"

#include "Db/KnowDetail.h"
#include "RichDocStore.h"

namespace
{
    namespace rt = dui::richtext;

    constexpr float kSplitterWidth = 4.f;

    // Segoe MDL2 Assets 码位（DUI Icon 内置字体）
    constexpr wchar_t kBoldGlyph = 0xE8DD;
    constexpr wchar_t kItalicGlyph = 0xE8DB;
    constexpr wchar_t kUnderlineGlyph = 0xE8DC;
    constexpr wchar_t kBulletedListGlyph = 0xE8FD;

    // 图片图标 SVG（path 坐标整数化，内联以避免新增资源文件）
    constexpr char kImageSvg[] = R"SVG(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 1024 1024">
  <path fill="#6B7280" d="M341 467a35 35 0 0 1 49 2l187 175 124-115a36 36 0 0 1 48 0L896 696V128H128v568zM911 51c33 0 61 24 61 56v735c0 33-27 53-61 53H112C78 896 51 876 51 843V108c0-33 28-57 62-57zm-290 307a109 109 0 0 1 8-121A109 109 0 1 1 622 358"/>
</svg>)SVG";

    // 引用图标 SVG（同样整数化，内联）
    constexpr char kQuoteSvg[] = R"SVG(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 1024 1024">
  <path fill="#6B7280" d="M154 534a333 333 0 0 1 310-328l2 34C330 278 274 392 267 512H461c28 0 26 22 26 50v231c0 28-23 26-51 26h-256c-28 0-26-23-26-51zm410 0a333 333 0 0 1 310-328l2 34c-135 38-191 153-198 272H870c28 0 26 22 26 50v231c0 28-23 26-51 26h-256c-28 0-26-23-26-51z"/>
</svg>)SVG";

    // 分割线图标 SVG（整数化，内联）
    constexpr char kRuleSvg[] = R"SVG(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 1024 1024">
  <path fill="#6B7280" d="M102 461h819v102H102z"/>
</svg>)SVG";

    // 删除线图标 SVG（整数化，内联）
    constexpr char kStrikeSvg[] = R"SVG(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 1024 1024">
  <path fill="#6B7280" d="M358 840c-41-20-77-46-113-77a31 31 0 0 1-10-26l15-31h51c51 61 108 87 189 87 51 0 92-15 118-31 31-20 31-61 31-67 10-61-46-108-46-108h108c15 36 20 61 20 87v41l-31 61c-31 41-56 51-82 61a307 307 0 0 1-123 31c-51 0-92-15-128-31M348 461L307 425c-20-26-26-41-26-82 0-36 5-67 26-92 20-31 51-51 82-67a323 323 0 0 1 241 0 205 205 0 0 1 87 51l15 36c0 5 10 20-10 36-20 10-46 5-51 0a154 154 0 0 0-61-51c-20-10-51-15-102-20-36 0-72 10-102 31-41 31-51 41-51 77 0 41 26 51 61 77 31 20 56 36 97 51H348z"/>
  <path fill="#6B7280" d="M154 538V461h717v77z"/>
</svg>)SVG";
}

Detail::Detail()
{
    SetStyle(dui::Style()
        .FlexDirection(dui::FlexDirection::Row).FlexShrink(0.f));

    splitter_ = AddChild<Splitter>(dui::Style()
        .Width(kSplitterWidth).FlexShrink(0.f)
        .Background(0xFFEEEEEE)
        .Cursor(dui::Cursor::SizeWE)
        .When(dui::State::Hover, dui::Style().Background(0xFFdddddd)));
    splitter_->OnDragStart([this] { dragBase_ = width_; });
    splitter_->OnDrag([this](float dx) { width_ = dragBase_ - dx; if (onResize_) onResize_(); });
    splitter_->OnDragEnd([this] { if (onWidthCommitted_) onWidthCommitted_(); });

    panel_ = AddChild<dui::Panel>(dui::Style()
        .Width(width_).FlexShrink(0.f)
        .FlexDirection(dui::FlexDirection::Column)
        .Background(0xFFFFFFFF));

    auto* head = panel_->AddChild<dui::Panel>(dui::Style()
        .Height(36.f).FlexShrink(0.f)
        .FlexDirection(dui::FlexDirection::Row).AlignItems(dui::Align::Center)
        .Background(0xFFF6F6F6));
    title_ = head->AddChild<dui::TextBox>(dui::Style()
        .Height(36.f).FontSize(13.f).Color(0xFF1F2329).FlexGrow(1.f)
        .Margin(dui::Thickness(0.f)).Padding(dui::Thickness(0.f, 8.f))
        .BorderWidth(0.f).Background(0xFFFFFFFF));
    title_->OnSubmit([this] { CommitTitle(); });

    // 连线箭头方向栏：三个互斥单选（Radio 图标 + 文字），仅连线时显示。
    dirBar_ = panel_->AddChild<dui::Panel>(dui::Style()
        .Height(38.f).FlexShrink(0.f)
        .FlexDirection(dui::FlexDirection::Row).AlignItems(dui::Align::Center)
        .Padding(dui::Thickness(12.f, 0.f, 8.f, 0.f)).Gap(16.f)
        .Background(0xFFFFFFFF)
        .Display(dui::Display::None));
    const wchar_t* dirTexts[3] = { L"正向", L"反向", L"双向" };
    for (int i = 0; i < 3; ++i)
    {
        auto* opt = dirBar_->AddChild<dui::Panel>(dui::Style()
            .FlexDirection(dui::FlexDirection::Row).AlignItems(dui::Align::Center)
            .Gap(4.f).Cursor(dui::Cursor::Hand).FlexShrink(0.f));
        dirRadios_[i] = opt->AddChild<dui::Icon>(dui::Style()
            .Color(0xFF1677FF));
        dirRadios_[i]->SetFontSize(14.f);
        dirLabels_[i] = opt->AddChild<dui::Text>(dirTexts[i], dui::Style()
            .FontSize(12.f).Color(0xFF1F2329));
        opt->OnClick([this, i](dui::PointerEvent&) { SetDirection(i); });
    }

    auto* toolbar = panel_->AddChild<dui::Panel>(dui::Style()
        .FlexDirection(dui::FlexDirection::Row)
        .FlexWrap(true).Gap(0.f).Padding(dui::Thickness(0.f))
        .FlexShrink(0.f).Background(0xFFFAFAFA));   // 上下左右内边距全 0：高度 = 按钮高度，首钮贴左边

    // 工具按钮：无边框、无圆角、常态透明、紧密排列；hover 浅灰底，选中蓝底。
    auto boxButton = [toolbar]() -> dui::Panel*
    {
        auto* b = toolbar->AddChild<dui::Panel>(dui::Style()
            .Width(32.f).Height(30.f)
            .FlexDirection(dui::FlexDirection::Row)
            .JustifyContent(dui::Justify::Center).AlignItems(dui::Align::Center)
            .Cursor(dui::Cursor::Hand)
            .When(dui::State::Hover, dui::Style().Background(0xFFEFF1F6))
            .When(dui::State::Selected, dui::Style().Background(0xFFDCEAFF)));
        return b;
    };
    // DUI Icon 内置 MDL2 码位（默认字体族）
    auto iconToolBuiltin = [boxButton](wchar_t glyph, auto fn) -> dui::Panel*
    {
        auto* b = boxButton();
        auto* icon = b->AddChild<dui::Icon>(dui::Style()
            .Color(0xFF6B7280));
        icon->SetFontSize(16.f);
        icon->SetGlyph(glyph);
        b->OnClick([fn](dui::PointerEvent&) { fn(); });
        return b;
    };

    // 行内格式（对当前选区切换，需先选中文字才生效）
    auto idx = [](dui::richtext::InlineStyle style) { return static_cast<size_t>(style); };
    inlineStyleBtns_[idx(dui::richtext::InlineStyle::Bold)] =
        iconToolBuiltin(kBoldGlyph, [this] { if (editor_->ToggleBold()) MarkDirty(); });
    inlineStyleBtns_[idx(dui::richtext::InlineStyle::Italic)] =
        iconToolBuiltin(kItalicGlyph, [this] { if (editor_->ToggleItalic()) MarkDirty(); });
    inlineStyleBtns_[idx(dui::richtext::InlineStyle::Underline)] =
        iconToolBuiltin(kUnderlineGlyph, [this] { if (editor_->ToggleUnderline()) MarkDirty(); });
    // 删除线：内联 SVG。
    {
        auto* b = boxButton();
        auto* strike = b->AddChild<dui::Svg>(dui::Style()
            .Width(16.f).Height(16.f));
        strike->LoadSvgMemory(kStrikeSvg, static_cast<uint32_t>(sizeof(kStrikeSvg) - 1));
        b->OnClick([this](dui::PointerEvent&) { if (editor_->ToggleStrike()) MarkDirty(); });
        inlineStyleBtns_[idx(dui::richtext::InlineStyle::Strike)] = b;
    }
    // 块级：分割线 / 无序列表 / 引用 / 图片
    // 分割线：内联 SVG。
    {
        auto* b = boxButton();
        auto* rule = b->AddChild<dui::Svg>(dui::Style()
            .Width(16.f).Height(16.f));
        rule->LoadSvgMemory(kRuleSvg, static_cast<uint32_t>(sizeof(kRuleSvg) - 1));
        b->OnClick([this](dui::PointerEvent&) { AppendBlock(rt::BlockKind::Rule); });
    }
    iconToolBuiltin(kBulletedListGlyph, [this] { if (editor_->MakeList()) MarkDirty(); });
    // 引用：内联 SVG，尺寸对齐其他工具栏图标。
    {
        auto* b = boxButton();
        auto* quote = b->AddChild<dui::Svg>(dui::Style()
            .Width(16.f).Height(16.f));
        quote->LoadSvgMemory(kQuoteSvg, static_cast<uint32_t>(sizeof(kQuoteSvg) - 1));
        b->OnClick([this](dui::PointerEvent&) { AppendBlock(rt::BlockKind::Quote); });
    }
    // 图片：用内联 SVG 替代字体图标，尺寸对齐其他工具栏图标。
    {
        auto* b = boxButton();
        auto* img = b->AddChild<dui::Svg>(dui::Style()
            .Width(16.f).Height(16.f));
        img->LoadSvgMemory(kImageSvg, static_cast<uint32_t>(sizeof(kImageSvg) - 1));
        b->OnClick([this](dui::PointerEvent&) { InsertImageFile(); });
    }

    scroller_ = panel_->AddChild<dui::Scroller>(dui::Style().FlexGrow(1.f));
    editor_ = scroller_->AddChild<dui::RichEditor>(dui::Style()
        .FlexGrow(1.f).Padding(dui::Thickness(8.f)).Background(0xFFFFFFFF)
        .LineHeight(1.1f));
    editor_->OnKeyDown([this](dui::KeyEvent&) { MarkDirty(); });
    editor_->OnChar([this](dui::KeyEvent&) { MarkDirty(); });
    editor_->OnPointerUp([this](dui::PointerEvent&) { MarkDirty(); });
    editor_->OnDropFiles([this](dui::DropFilesEvent&) { MarkDirty(); });

    // 编辑光标 / 选区所在 run 的样式：对应格式按钮选中。
    editor_->OnActiveStylesChanged([this](const dui::richtext::InlineStyleState& s)
    {
        UpdateInlineStyleButtons(s);
    });

    ApplyLayout();
}

void Detail::Show(Kind kind, int64_t detailId, int64_t entityId, const dui::String& title)
{
    CommitTitle();   // 切换实体前先提交上一个标题，避免写到新实体上
    Flush();
    kind_ = kind;
    detailId_ = detailId;
    entityId_ = entityId;
    if (kind != Kind::Line)
    {
        dirLineId_ = 0;
        dirBar_->SetStyle(dui::Style().Display(dui::Display::None));
    }
    title_->SetText(title);
    lastTitle_ = title;
    LoadDoc(detailId);
    editor_->SetDoc(doc_);
    editor_->SetEditable(detailId != 0);
    lastSavedJson_ = RichDocStore::Save(doc_);
    dirty_ = false;
    ApplyLayout();
    // 面板随内容显隐、占位变化 → 外层三栏要重排。
    if (onResize_) onResize_();
}

void Detail::ShowDirection(int64_t lineId, int direction)
{
    if (kind_ != Kind::Line)
    {
        dirBar_->SetStyle(dui::Style().Display(dui::Display::None));
        dirLineId_ = 0;
        return;
    }

    dirLineId_ = lineId;
    direction_ = (direction >= 0 && direction <= 2) ? direction : 0;
    SetDirection(direction_, false);   // 仅刷新单选图标，不写库
    dirBar_->SetStyle(dui::Style()
        .Height(38.f).FlexShrink(0.f)
        .FlexDirection(dui::FlexDirection::Row).AlignItems(dui::Align::Center)
        .Padding(dui::Thickness(12.f, 0.f, 8.f, 0.f)).Gap(16.f)
        .Background(0xFFFFFFFF)
        .Display(dui::Display::Flex));
}

void Detail::SetDirection(int direction, bool notify)
{
    direction_ = direction;
    for (int i = 0; i < 3; ++i)
        dirRadios_[i]->SetIcon(i == direction ? dui::IconName::RadioChecked
                                              : dui::IconName::Radio);
    if (notify && dirLineId_ != 0 && onLineDirection_) onLineDirection_(dirLineId_, direction);
}

void Detail::Clear()
{
    if (kind_ == Kind::None) return;   // 已经是空状态，别重复清
    CommitTitle();
    Flush();
    kind_ = Kind::None;
    expanded_ = false;
    detailId_ = 0;
    entityId_ = 0;
    dirLineId_ = 0;
    title_->SetText(L"");
    lastTitle_.clear();
    dirBar_->SetStyle(dui::Style().Display(dui::Display::None));
    RichDocStore::Load(std::string(), doc_);   // 编辑器内容一并清空
    editor_->SetDoc(doc_);
    lastSavedJson_ = RichDocStore::Save(doc_);
    dirty_ = false;
    ApplyLayout();
    if (onResize_) onResize_();
}

void Detail::CommitTitle()
{
    if (entityId_ == 0 || (kind_ != Kind::Knowledge && kind_ != Kind::Node && kind_ != Kind::Line)) return;
    dui::String text = title_->GetText();
    if (text == lastTitle_) return;
    if (kind_ == Kind::Node && text.empty()) text = L"未命名";
    if (kind_ == Kind::Knowledge && text.empty()) text = L"未命名知识";
    lastTitle_ = text;
    title_->SetText(text);
    if (onTitleCommit_) onTitleCommit_(kind_, entityId_, text);
}

void Detail::SetTitle(const dui::String& title)
{
    title_->SetText(title);
    lastTitle_ = title;
}

void Detail::UpdateTitleIf(Kind kind, int64_t detailId, const dui::String& title)
{
    if (kind_ == kind && detailId_ == detailId)
    {
        title_->SetText(title);
        lastTitle_ = title;
    }
}

void Detail::LoadDoc(int64_t detailId)
{
    std::string json;
    if (detailId != 0) json = db::KnowDetail::instance().content(detailId);
    RichDocStore::Load(json, doc_);
}

void Detail::MarkDirty()
{
    dirty_ = true;
}

void Detail::UpdateInlineStyleButtons(const dui::richtext::InlineStyleState& state)
{
    using dui::richtext::InlineStyle;
    using dui::richtext::StyleState;
    auto set = [this](InlineStyle style, StyleState value)
    {
        dui::Panel* btn = inlineStyleBtns_[static_cast<size_t>(style)];
        if (btn != nullptr)
            btn->SetState(dui::State::Selected, value == StyleState::On);
    };
    set(InlineStyle::Bold, state.bold);
    set(InlineStyle::Italic, state.italic);
    set(InlineStyle::Underline, state.underline);
    set(InlineStyle::Strike, state.strike);
}

void Detail::Flush()
{
    if (!dirty_ || detailId_ == 0 || editor_ == nullptr) return;
    const dui::String json = RichDocStore::Save(editor_->Doc());
    if (json != lastSavedJson_)
    {
        db::KnowDetail::instance().save(detailId_, dui::WideToUtf8(json));
        lastSavedJson_ = json;
        doc_ = editor_->Doc();
    }
    dirty_ = false;
}

void Detail::AppendBlock(rt::BlockKind kind)
{
    if (detailId_ == 0) return;
    rt::RichDoc doc = editor_->Doc();
    rt::Block block;

    switch (kind)
    {
    case rt::BlockKind::Heading:
        block.kind = rt::BlockKind::Heading;
        block.level = 2;
        block.runs.push_back(rt::Run{ L"标题", {} });
        break;
    case rt::BlockKind::Quote:
        block.kind = rt::BlockKind::Quote;
        block.runs.push_back(rt::Run{ L"", {} });
        break;
    case rt::BlockKind::Rule:
        block.kind = rt::BlockKind::Rule;   // 水平分割线（框架已有类型，无行内内容）
        break;
    default:
        block.kind = rt::BlockKind::Paragraph;
        block.runs.push_back(rt::Run{ L"", {} });
        break;
    }

    doc.blocks.push_back(std::move(block));
    editor_->SetDoc(doc);
    doc_ = editor_->Doc();
    MarkDirty();
}

void Detail::InsertImageFile()
{
    if (detailId_ == 0) return;
    dui::String path;
    if (pickImage_ && pickImage_(path) && editor_->InsertImage(path)) MarkDirty();
}

void Detail::SetWidth(float width)
{
    width_ = width;
    ApplyLayout();
}

void Detail::SetExpanded(bool expanded)
{
    if (expanded_ == expanded) return;
    expanded_ = expanded;
    ApplyLayout();
    if (onResize_) onResize_();
}

void Detail::ApplyLayout()
{
    // 收起时 Detail 不占位（无白边）；悬浮按钮由 KnWindow 作为 body 的绝对定位子项维护，
    // 不受这里 0 宽度影响。
    const bool visible = expanded_ && HasContent();
    Set(dui::Prop::Width, visible ? kSplitterWidth + width_ : 0.f);
    splitter_->Set(dui::Prop::Width, visible ? kSplitterWidth : 0.f);
    splitter_->Set(dui::Prop::Visible, visible ? 1u : 0u);
    panel_->Set(dui::Prop::Width, visible ? width_ : 0.f);
    panel_->Set(dui::Prop::Visible, visible ? 1u : 0u);
}
