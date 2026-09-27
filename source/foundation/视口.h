#ifndef 星屑弹幕_视口_H
#define 星屑弹幕_视口_H

#include "前置头文件包含.h"
#include "公共类型.h"
#include "常量表.h"

/*
视口
窗口尺寸、UI 缩放与跟随相机的唯一持有者

职责：
<1>窗口模式：按显示器四分之三设定初始窗口并居中；窗口尺寸变化时更新缓存
<2>相机跟随：相机目标跟随玩家，并被钳制在地图内——当可视区边缘触及地图边界时
   相机停住，玩家随之离开屏幕中心，即"靠近地图边缘时取消视角锁定"
<3>为逻辑层提供"当前可视区"（世界单位半宽/半高，以及相机焦点），
   使刷怪投放贴着画面外沿进行，而不再依赖固定的设计分辨率

两套相机：
<1>世界相机 camera()：游玩画面用，为 2.5D 的"透视倾斜相机"（Camera3D），
   地面取 y=0 平面、游戏 (x, y) 映射到 (x, 0, y)，3D 的 y 轴为高度；
   相机的离地高度与后退距离由"目标纵向可视半高"按常量表的俯仰角与视场角反解
<2>界面相机 ui_camera()：HUD 与菜单用（仍为 Camera2D），把"设计坐标系"整体映射到屏幕，
   故界面代码一律按 1280x720 的设计单位书写，无需逐处乘以缩放

无头模式（--self-test / --soak）不调用 init：
此时屏幕尺寸保持设计分辨率、缩放为 1，相机仅跟随而不受真实窗口影响，
故压测与窗口模式走同一份帧序、同一份投放逻辑
*/

namespace Stardust_Barrage::view
{
        //初始化（必须在 InitWindow 之后调用）：设定窗口尺寸与位置
        void init(void);

        //按当前设置把窗口类设置作用于操作系统窗口
        //（全屏开关、分辨率档位；"自动"档按显示器四分之三取值）
        //由设置界面在改动窗口类设置后立刻调用，使改动即时可见
        void apply_window(void);

        //刷新窗口尺寸（每帧调用，内部判定是否真的变化）
        void refresh(void);

        //相机跟随：focus 为玩家位置，相机在其与地图边界之间取可动范围
        void follow(const vec2& focus);

        //屏幕像素宽
        int width(void);
        //屏幕像素高
        int height(void);

        //界面缩放系数 = 屏幕高 / 设计高（HUD 与菜单据此把设计坐标映射到屏幕）
        float scale(void);

        //世界缩放系数 = 界面缩放 x 设置的视野缩放
        //（视野缩放只影响游玩画面看到的范围，不影响 HUD 与菜单尺寸；
        // 2.5D 下该系数仍是"表现层世界单位 <-> 屏幕像素"的唯一换算口径）
        float world_scale(void);

        //布局宽（设计单位，随窗口纵横比变化）
        float layout_width(void);
        //布局高（设计单位，恒等于设计高）
        float layout_height(void);

        //世界相机（2.5D 透视倾斜）
        const Camera3D& camera(void);
        //界面相机
        const Camera2D& ui_camera(void);

        //可视区半宽（世界单位，地面平面上取保守大值）
        float visible_half_width(void);
        //可视区半高（世界单位，地面平面上取保守大值）
        float visible_half_height(void);

        //相机焦点（可视区中心，世界坐标）
        const vec2& focus(void);
}

#endif