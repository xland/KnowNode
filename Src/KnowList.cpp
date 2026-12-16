#include "KnowList.h"

#include "Db/KnowList.h"

KnowList::KnowList()
{
    SetStyle(dui::Style()
        .FlexShrink(0.f)
        .FlexDirection(dui::FlexDirection::Column)
        .Background(0xFFFAFAFA));

    auto* head = AddChild<dui::Panel>(dui::Style()
        .Height(28.f).FlexShrink(0.f)
        .FlexDirection(dui::FlexDirection::Row).AlignItems(dui::Align::Center)
        .Padding(dui::Thickness(12.f, 0.f, 0.f, 0.f))   // 右侧不留白，加号贴 Title 最右
        .Background(0xFFF6F6F6));
    head->AddChild<dui::Text>(L"知识列表", dui::Style()
        .FontSize(13.f).Color(0xFF1F2329).FlexGrow(1.f));
    auto* addList = head->AddChild<dui::Panel>(dui::Style()
        .Width(22.f).Height(28.f)                       // 高度与 Title 区域相同
        .FlexShrink(0.f)
        .FlexDirection(dui::FlexDirection::Row)
        .JustifyContent(dui::Justify::Center).AlignItems(dui::Align::Center)
        .Cursor(dui::Cursor::Hand));                    // 无 padding / margin、无圆角
    addList->When(dui::State::Hover, dui::Style().Background(0xFFD6E5F5));
    auto* addIcon = addList->AddChild<dui::Icon>(dui::Style().Color(0xFF4B5563));
    addIcon->SetFontSize(14.f);
    addIcon->SetIcon(dui::IconName::Add);
    addList->OnClick([this](dui::PointerEvent&)
    {
        if (onAddRequest_) onAddRequest_();
    });

    auto* listScroller = AddChild<dui::Scroller>(dui::Style().FlexGrow(1.f));
    listBody_ = listScroller->AddChild<dui::Panel>(dui::Style()
        .FlexDirection(dui::FlexDirection::Column)
        .Padding(dui::Thickness(0.f, 0.f, 0.f, 4.f)));
}

void KnowList::Refresh()
{
    const auto items = db::KnowList::instance().all();
    while (rows_.size() < items.size())
    {
        Row row;
        row.panel = listBody_->AddChild<dui::Panel>(dui::Style()
            .Height(28.f).FlexShrink(0.f)
            .FlexDirection(dui::FlexDirection::Row).AlignItems(dui::Align::Center)
            .Padding(dui::Thickness(0.f, 12.f))
            .Cursor(dui::Cursor::Hand));
        row.panel->When(dui::State::Hover, dui::Style().Background(0xFFE8ECF4));
        row.panel->When(dui::State::Selected, dui::Style().Background(0xFFD3E3FD));
        row.text = row.panel->AddChild<dui::Text>(L"", dui::Style()
            .FontSize(13.f).Color(0xFF1F2329).FlexGrow(1.f)
            .TextOverflow(dui::TextOverflow::Ellipsis));
        row.text->When(dui::State::Selected, dui::Style().Color(0xFF0056B3));
        rows_.push_back(row);
    }

    for (size_t i = 0; i < rows_.size(); ++i)
    {
        Row& row = rows_[i];
        if (i >= items.size())
        {
            row.panel->Set(dui::Prop::Display, static_cast<uint32_t>(dui::Display::None));
            continue;
        }
        row.panel->Set(dui::Prop::Display, static_cast<uint32_t>(dui::Display::Flex));
        row.text->SetText(dui::Utf8ToWide(items[i].name.c_str()));
        const bool selected = items[i].id == selectedId_;
        row.panel->SetState(dui::State::Selected, selected);
        row.text->SetState(dui::State::Selected, selected);

        const int64_t id = items[i].id;
        row.panel->OnClick([this, id](dui::PointerEvent&) { Select(id); });
        row.panel->OnPointerUp([this, id](dui::PointerEvent& e)
        {
            if (e.button != dui::PointerButton::Right) return;
            dui::Menu menu;
            menu.Add(L"修改知识名称", [this, id]
            {
                if (onRenameRequest_) onRenameRequest_(id);
            });
            menu.Add(L"删除知识", [this, id] { Delete(id); });
            menuPopup_(menu, dui::LocalToClient(e.source, e.pos));
            e.handled = true;
        });
    }
}

void KnowList::Select(int64_t id)
{
    selectedId_ = id;
    Refresh();
    if (onSelect_) onSelect_(id);
}

void KnowList::Delete(int64_t id)
{
    db::KnowList::instance().remove(id);
    const auto rest = db::KnowList::instance().all();
    // 删空时不补默认知识：让 KnWindow 进入空白页，由用户点“新建知识”重新创建。
    Select(rest.empty() ? 0 : rest.front().id);
}
