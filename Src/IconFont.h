#pragma once

#include "DUI/DUI.h"

// 项目自带的 iconfont：码位定义在 iconfont.json，字体以 exe 资源嵌入。
// 用字体图标渲染时统一走这里——族名必须活到进程结束（Icon::SetGlyph 只存指针），
// 且图标字号要足够大，否则 PUA 字形会糊成一团。
class IconFont
{
public:
    // 图标码位（来自 iconfont.json）
    static constexpr wchar_t Center = 0xEB4E;       // 回到中心（取景框）
    static constexpr wchar_t Add = 0xE798;          // 新建知识
    static constexpr wchar_t Nodes = 0xE613;        // 节点（标题栏 logo）

    // 富文本工具栏（第二批）
    static constexpr wchar_t ListBullet = 0xE600;
    static constexpr wchar_t Code = 0xE601;
    static constexpr wchar_t Quote = 0xE602;
    static constexpr wchar_t Image = 0xE603;

    // 富文本工具栏（第三批：行内格式 + 分割线）
    static constexpr wchar_t Underline = 0xE604;
    static constexpr wchar_t Strike = 0xE605;
    static constexpr wchar_t Italic = 0xE606;
    static constexpr wchar_t HorizonLine = 0xE607;
    static constexpr wchar_t Bold = 0xE608;

    // 字体族名，进程级 static，活到进程结束。加载失败返回空串。
    static const wchar_t* Family();

    // 创建一个字体图标：字号即尺寸（DUI Icon 的自然尺寸 = 字号），无需再给 Width/Height。
    // style 只管颜色/对齐等；glyph 传上面的码位常量。
    static dui::Icon* CreateIcon(dui::Panel* parent, wchar_t glyph, float fontSize,
                                 const dui::Style& style);
    // 切换已有图标的码位
    static void SetGlyph(dui::Icon* icon, wchar_t glyph);
};
