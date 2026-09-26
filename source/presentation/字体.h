#ifndef 星屑弹幕_字体_H
#define 星屑弹幕_字体_H

#include "../foundation/前置头文件包含.h"

/*
字体
界面字体的加载与"按设计字号绘制"的统一入口

设计要点：
<1>字体取自系统字体文件，不随工程分发字体资源
<2>调用方一律在 view::ui_camera() 之内绘制、一律按设计单位给坐标与字号，
   真实像素缩放由该相机矩阵承担；本模块不做任何额外的缩放乘法
   （纹理过滤为双线性，窗口放大时不会出现明显锯齿）
<3>所加载的码点集合由 foundation/界面文案.h 的 all_texts 现场收集，
   与绘制所用的文案同源，杜绝"文案改了但字形没加载"造成的空白字
*/

namespace Stardust_Barrage::ui_font
{
        //加载（必须在 InitWindow 之后调用）
        void load(void);
        //卸载
        void unload(void);

        //取字体句柄（供 raygui 的 GuiSetFont 使用）
        Font font(void);

        //测量文本宽度（design_size 为设计字号，返回设计单位宽度）
        float measure(const char* text, float design_size);

        //绘制：左上角对齐于 (x, y)，坐标与字号均为设计单位
        void draw(const char* text, float x, float y, float design_size, Color color);
        //绘制：水平居中于 center_x
        void draw_center(const char* text, float center_x, float y, float design_size, Color color);
        //绘制：右对齐于 right_x
        void draw_right(const char* text, float right_x, float y, float design_size, Color color);
}

#endif