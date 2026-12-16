#include "KnWindow.h"

#include <algorithm>
#include <cstdlib>

#include "Db/KnowLine.h"
#include "Db/KnowList.h"
#include "Db/KnowNode.h"
#include "Db/Setting.h"
#include "ImageAssetStore.h"

namespace
{
    constexpr float kListMin = 220.f;
    constexpr float kDetailMin = 300.f;
    constexpr float kCanvasMin = 300.f;      // 详情按设定宽度占位，画布是被挤压的一方
    constexpr float kSplitterWidth = 4.f;    // splitter 命中区宽度（同老项目 .splitter）
    constexpr float kToggleWidth = 18.f;     // 悬浮按钮宽度

    float LoadWidth(const char* key, float fallback, float minWidth)
    {
        const std::string v = db::Setting::instance().get(key);
        if (v.empty()) return fallback;
        const float w = std::strtof(v.c_str(), nullptr);
        return w >= minWidth ? w : fallback;
    }

}

void KnWindow::OnCreate()
{
    listWidth_ = LoadWidth("know_list.width", kListMin, kListMin);
    BuildUi();
    detail_->SetWidth(LoadWidth("know_detail.width", 600.f, kDetailMin));

    const auto lists = db::KnowList::instance().all();
    OpenList(lists.empty() ? 0 : lists.front().id);   // 无知识 → 空白页；有知识 → 选第一个
    category_->Refresh();
    ApplyPanelWidths();
}

bool KnWindow::OnClosing()
{
    detail_->Flush();
    if (newKnowledge_)
    {
        newKnowledge_->SetDone(nullptr);   // 断开业务回调，避免持有本窗口的悬空 this
        newKnowledge_->Close();            // closed 回调会在下一轮 PostUi 里释放对象
    }
    return true;
}

void KnWindow::OnStateChanged()
{
    titleBar_->SyncMaximizeState();
}

void KnWindow::OnDeactivated()
{
    canvas_->ClearGraphSelection();   // 切到别的应用/窗口后取消节点选中
}

void KnWindow::ApplyPanelWidths()
{
    // avail = 列表 + 画布 + 详情（splitter 已从窗口宽度中扣除）。
    const float bodyWidth = ClientSizeDip().x;
    const bool detailOpen = detail_->IsOpen();
    const float fixed = kSplitterWidth + (detailOpen ? kSplitterWidth : 0.f);
    const float avail = bodyWidth - fixed;
    const float detailNow = detailOpen ? detail_->Width() : 0.f;

    // 优先保列表与详情最小值；画布/空白页不足时按老项目规则牺牲它。
    listWidth_ = std::clamp(listWidth_, kListMin,
        std::max(kListMin, avail - kCanvasMin - detailNow));
    if (detailOpen)
    {
        detail_->SetWidth(std::clamp(detail_->Width(), kDetailMin,
            std::max(kDetailMin, avail - listWidth_ - kCanvasMin)));
    }

    category_->Set(dui::Prop::Width, listWidth_);
    ApplyToggleButton();
    Root()->InvalidateLayout();
}

void KnWindow::ApplyToggleButton()
{
    // 悬浮层保持 Visible(false)：自身全高不画不命中，否则会盖住详情 splitter。
    // 只让中间小按钮显式可见（隐藏父层下显式可见的子元素仍画仍命中）。
    const bool show = detail_->HasContent();
    toggle_->Set(dui::Prop::Visible, show ? 1u : 0u);
    if (!show) return;

    // 按钮始终在面板外侧：展开时右边缘贴面板内容区左缘（覆盖分隔条、不压面板），
    // 收起时面板宽 0，右边缘贴窗口右缘。
    const float right = detail_->IsOpen()
        ? detail_->Width()
        : 0.f;
    toggleLayer_->Set(dui::Prop::Right, right);
    toggleIcon_->SetIcon(detail_->IsOpen() ? dui::IconName::PageRight
                                           : dui::IconName::PageLeft);
}

void KnWindow::SavePanelWidths()
{
    db::Setting::instance().set("know_list.width", std::to_string(static_cast<int>(listWidth_ + 0.5f)));
    db::Setting::instance().set("know_detail.width", std::to_string(static_cast<int>(detail_->Width() + 0.5f)));
}

void KnWindow::BuildUi()
{
    Root()->SetStyle(dui::Style()
        .FlexDirection(dui::FlexDirection::Column)
        .Background(0xFFFFFFFF));

    titleBar_ = Root()->AddChild<TitleBar>();
    titleBar_->Init(this);

    body_ = Root()->AddChild<dui::Panel>(dui::Style()
        .FlexGrow(1.f).FlexDirection(dui::FlexDirection::Row)
        .Position(dui::Position::Relative));   // 悬浮按钮的包含块，保证命中测试有非零父宽度
    dui::Panel* body = body_;

    category_ = body->AddChild<KnowList>(dui::Style().Width(listWidth_));
    category_->OnSelect([this](int64_t id) { OpenList(id); });
    category_->OnAddRequest([this] { ShowNewKnowledgeWindow(); });
    category_->OnRenameRequest([this](int64_t id) { ShowRenameKnowledgeWindow(id); });
    category_->SetMenuPopup([this](const dui::Menu& menu, dui::Vec2 pos)
    {
        ShowMenu(menu, pos);
    });

    auto splitterStyle = [] {
        return dui::Style()
            .Width(kSplitterWidth).FlexShrink(0.f)
            .Background(0xFFEEEEEE)
            .Cursor(dui::Cursor::SizeWE);
    };
    // 列表在最左：右移 splitter → 列表变宽(+)；详情在最右：右移 → 详情变窄(−)。
    auto bindSplitter = [this](Splitter* splitter, float* width, float sign)
    {
        splitter->OnDragStart([this, width] { dragBase_ = *width; });
        splitter->OnDrag([this, width, sign](float dx)
        {
            *width = dragBase_ + sign * dx;
            ApplyPanelWidths();
        });
        splitter->OnDragEnd([this] { SavePanelWidths(); });
    };

    listSplitter_ = body->AddChild<Splitter>(splitterStyle());
    listSplitter_->When(dui::State::Hover, dui::Style().Background(0xFFdddddd));
    bindSplitter(listSplitter_, &listWidth_, 1.f);

    canvas_ = body->AddChild<Canvas>();
    canvas_->OnSelectItem([this](int64_t nodeId, int64_t lineId)
    {
        SelectGraphItem(nodeId, lineId);
    });
    canvas_->OnDetailTitle([this](int64_t detailId, const dui::String& text)
    {
        detail_->UpdateTitleIf(Detail::Kind::Node, detailId, text);
        if (selectedNodeDetailId_ != 0 && detailId == selectedNodeDetailId_)
            dui::Emit(kStatusSelectionEvent,
                      StatusSelectionEvent{ StatusSelectionKind::Node, text });   // 选中的节点改名 → 左下角同步
    });
    canvas_->OnLineDetailTitle([this](int64_t detailId, const dui::String& text)
    {
        detail_->UpdateTitleIf(Detail::Kind::Line, detailId, text);
        if (selectedLineDetailId_ != 0 && detailId == selectedLineDetailId_)
            dui::Emit(kStatusSelectionEvent,
                      StatusSelectionEvent{ StatusSelectionKind::Line, text });   // 选中的连线改名 → 左下角同步
    });
    canvas_->OnDeleted([this]
    {
        OpenList(currentListId_);   // Show 内部会落盘并切回整条知识详情
    });
    canvas_->OnNodeCount([this](size_t count)
    {
        statusBar_->SetNodeCount(count);
    });
    canvas_->SetMenuPopup([this](const dui::Menu& menu, dui::Vec2 pos)
    {
        ShowMenu(menu, pos);
    });

    detail_ = body->AddChild<Detail>();
    detail_->OnLineDirection([this](int64_t lineId, int direction)
    {
        canvas_->SetLineDirection(lineId, direction);
    });
    detail_->OnTitleCommit([this](Detail::Kind kind, int64_t entityId, const dui::String& text)
    {
        if (kind == Detail::Kind::Knowledge)
        {
            db::KnowList::instance().rename(entityId, dui::WideToUtf8(text.c_str()));
            category_->Refresh();
        }
        else if (kind == Detail::Kind::Node) canvas_->RenameNodeById(entityId, text);
        else if (kind == Detail::Kind::Line) canvas_->RenameLineById(entityId, text);
    });
    detail_->OnResize([this] { ApplyPanelWidths(); });
    detail_->OnWidthCommitted([this] { SavePanelWidths(); });
    detail_->SetPickImage([this](dui::String& path)
    {
        static const dui::FileTypeFilter filters[] = {
            { L"图片", L"*.png;*.jpg;*.jpeg;*.bmp;*.gif;*.tif;*.tiff;*.ico" }
        };
        dui::OpenFileOptions options;
        options.title = L"选择图片";
        options.filters = filters;
        const auto result = OpenFile(options);
        if (!result.IsOk() || result.Value().empty()) return false;
        path = result.Value().front();
        return true;
    });
    // 所有图片（选择 / 粘贴 / 拖放）统一落到数据目录 imgs，文档只保存 file:// URI。
    detail_->SetImageSrcMapper([](const dui::String& src)
    {
        return ImageAssetStore::Save(src);
    });

    // 展开/折叠按钮：作为 body 的绝对定位子项，避免收起时 Detail 宽 0 导致按钮命中不到。
    // 悬浮层自身隐藏（不画不命中），中间小按钮显式可见。
    toggleLayer_ = body->AddChild<dui::Panel>(dui::Style()
        .Position(dui::Position::Absolute)
        .Right(0.f).Top(0.f).Bottom(0.f).Width(kToggleWidth)
        .FlexDirection(dui::FlexDirection::Column)
        .JustifyContent(dui::Justify::Center).AlignItems(dui::Align::Center)
        .Visible(false).ZIndex(1));
    // 白底按钮 + 左/上/下 1 物理像素边框（右侧无）+ 左侧圆角。DUI 分边边框不画圆角，
    // 故用外层背景模拟边框、内层白底盖住中间；hover 时外层背景与图标同改主题蓝，
    // 内层白色与两层同心圆角始终不变。
    // 内层 Left/Top/Bottom 必须内缩"1 物理像素对应的 DIP"，这样发射期各边界 round
    // 后露出的边框恒为 1 像素；若写死 1 DIP，125% DPI 下 1.25px 会随小数相位变成
    // 1 或 2 像素（左右不均 / 右边冒出边框）。Right=0 使内外层右边界同坐标 → 右边框恒 0。
    const float borderDip = PxToDip(1.f);
    toggle_ = toggleLayer_->AddChild<dui::Panel>(dui::Style()
        .Width(kToggleWidth).Height(48.f).FlexShrink(0.f)
        .Visible(true).Position(dui::Position::Relative)
        .Background(0xFFEEEEEE)                 // 常态边框色 = splitter 色
        .CornerRadius(dui::CornerRadii(8.f, 0.f, 0.f, 8.f))
        .Cursor(dui::Cursor::Hand));
    toggle_->When(dui::State::Hover, dui::Style().Background(0xFF1677FFu));
    auto* toggleInner = toggle_->AddChild<dui::Panel>(dui::Style()
        .Position(dui::Position::Absolute)
        .Left(borderDip).Top(borderDip).Right(0.f).Bottom(borderDip)
        .Background(0xFFFFFFFF)
        .CornerRadius(dui::CornerRadii(8.f - borderDip, 0.f, 0.f, 8.f - borderDip))
        .FlexDirection(dui::FlexDirection::Row)
        .JustifyContent(dui::Justify::Center).AlignItems(dui::Align::Center));
    toggleIcon_ = toggleInner->AddChild<dui::Icon>(dui::Style().Color(0xFF6B7280));
    toggleIcon_->SetFontSize(12.f);
    toggleIcon_->SetIcon(dui::IconName::PageLeft);
    toggle_->OnPointerEnter([this](dui::PointerEvent&) { toggleIcon_->Set(dui::Prop::Color, 0xFF1677FFu); });
    toggle_->OnPointerLeave([this](dui::PointerEvent&) { toggleIcon_->Set(dui::Prop::Color, 0xFF6B7280u); });
    toggle_->OnClick([this](dui::PointerEvent&) { detail_->ToggleExpanded(); });

    // 未选中任何知识时的空白页：占满画布+详情区域。按钮仅在空白页时动态创建。
    blank_ = body->AddChild<dui::Panel>(dui::Style()
        .FlexGrow(1.f).FlexDirection(dui::FlexDirection::Column)
        .JustifyContent(dui::Justify::Center).AlignItems(dui::Align::Center)
        .Background(0xFFF7F8FA));

    statusBar_ = Root()->AddChild<StatusBar>();
}

void KnWindow::CreateNewKnowledgeButton()
{
    if (newKnowledgeBtn_ != nullptr) return;
    newKnowledgeBtn_ = blank_->AddChild<dui::Button>(L"新建知识", dui::Style()
        .Padding(dui::Thickness(12.f, 26.f))
        .FontSize(15.f).Color(0xFFFFFFFF).Background(0xFF1677FF)
        .CornerRadius(6.f).Cursor(dui::Cursor::Hand));
    newKnowledgeBtn_->When(dui::State::Hover, dui::Style().Background(0xFF4096FF));
    newKnowledgeBtn_->OnClick([this](dui::PointerEvent&) { ShowNewKnowledgeWindow(); });
}

void KnWindow::ShowNewKnowledgeWindow()
{
    ShowKnowledgeWindow(0, L"");
}

void KnWindow::ShowRenameKnowledgeWindow(int64_t listId)
{
    db::KnowListItem item;
    if (!db::KnowList::instance().get(listId, item)) return;
    ShowKnowledgeWindow(listId, dui::Utf8ToWide(item.name.c_str()));
}

void KnWindow::ShowKnowledgeWindow(int64_t listId, const dui::String& initial)
{
    if (newKnowledge_ != nullptr) return;   // 已打开，不重复创建
    dui::Lifetime life = category_->Lifetime();
    newKnowledge_ = std::make_unique<KnowNew>([this, life](int64_t id)
    {
        if (id != 0) OpenList(id);
    }, listId, initial);
    newKnowledge_->SetClosed([life, this]
    {
        dui::PostUi(life, [this] { newKnowledge_.reset(); });   // 脱离 OnClosing 栈后释放
    });
    App()->AddWindow(*newKnowledge_);
}

void KnWindow::OpenList(int64_t listId)
{
    const bool hasKnowledge = listId != 0;
    currentListId_ = listId;

    // 画布/详情与空白页互斥：用 Display 而非 Visible，空态下不占任何布局空间。
    canvas_->Set(dui::Prop::Display, static_cast<uint32_t>(hasKnowledge ? dui::Display::Flex : dui::Display::None));
    detail_->Set(dui::Prop::Display, static_cast<uint32_t>(hasKnowledge ? dui::Display::Flex : dui::Display::None));
    blank_->Set(dui::Prop::Display, static_cast<uint32_t>(hasKnowledge ? dui::Display::None : dui::Display::Flex));

    // 按钮只在空白页存在：进入知识时销毁，进入空白页时创建。
    if (hasKnowledge)
    {
        if (newKnowledgeBtn_ != nullptr)
        {
            blank_->RemoveChild(newKnowledgeBtn_);
            newKnowledgeBtn_ = nullptr;
        }
    }
    else
        CreateNewKnowledgeButton();

    selectedNodeDetailId_ = 0;
    selectedLineDetailId_ = 0;
    dui::Emit(kStatusSelectionEvent, StatusSelectionEvent{});   // 切换知识 / 进入空白页：清空选中态

    if (!hasKnowledge)
    {
        // 进入空白页：清掉当前详情，避免残留旧知识内容。
        detail_->Clear();
        category_->SetSelected(0);
        statusBar_->SetNodeCount(0);
        ApplyPanelWidths();
        return;
    }

    category_->SetSelected(listId);
    canvas_->SetList(listId);
    ShowKnowledgeDetail(listId);
}

void KnWindow::ShowKnowledgeDetail(int64_t listId)
{
    db::KnowListItem item;
    db::KnowList::instance().get(listId, item);
    const int64_t detailId = db::KnowList::instance().detailId(listId);
    detail_->Show(Detail::Kind::Knowledge, detailId, listId,
                  dui::Utf8ToWide(item.name.c_str()));
}

void KnWindow::SelectGraphItem(int64_t nodeId, int64_t lineId)
{
    if (nodeId != 0)
    {
        selectedLineDetailId_ = 0;
        db::KnowNodeItem item;
        if (db::KnowNode::instance().get(nodeId, item))
        {
            const dui::String title = dui::Utf8ToWide(item.title.c_str());
            detail_->Show(Detail::Kind::Node, item.detailId, nodeId, title);
            selectedNodeDetailId_ = item.detailId;
            dui::Emit(kStatusSelectionEvent,
                      StatusSelectionEvent{ StatusSelectionKind::Node, title });
        }
        return;
    }
    if (lineId != 0)
    {
        selectedLineDetailId_ = 0;
        db::KnowLineItem item;
        dui::String title;
        if (db::KnowLine::instance().get(lineId, item))
        {
            // 连线标题为空时回落「连线」，与中点标签「空则不显示」的语义区分开：
            // 详情面板总得有个标题。
            title = dui::Utf8ToWide(item.title.c_str());
            detail_->Show(Detail::Kind::Line, item.detailId, lineId,
                          title.empty() ? dui::String(L"连线") : title);

            detail_->ShowDirection(lineId, item.direction);
            selectedLineDetailId_ = item.detailId;
        }
        selectedNodeDetailId_ = 0;
        dui::Emit(kStatusSelectionEvent,
                  StatusSelectionEvent{ StatusSelectionKind::Line, title.empty() ? L"连线" : title });
        return;
    }

    // 点画布空白：切回整条知识详情；面板开合仍由左侧按钮控制。
    selectedNodeDetailId_ = 0;
    selectedLineDetailId_ = 0;
    dui::Emit(kStatusSelectionEvent, StatusSelectionEvent{});   // 点空白取消选中
    ShowKnowledgeDetail(currentListId_);
}

