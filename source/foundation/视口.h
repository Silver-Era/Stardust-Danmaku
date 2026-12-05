#ifndef 星屑弹幕_视口_H
#define 星屑弹幕_视口_H

#include "前置头文件包含.h"
#include "公共类型.h"
#include "常量表.h"

/*
视口
窗口尺寸、UI 缩放与跟随相机的唯一持有者

职责（渲染层迁移后）：
<1>窗口尺寸以渲染器交换链尺寸为准；界面缩放 = 屏幕高 / 设计高
<2>相机跟随：相机目标跟随玩家，并被钳制在地图内——当可视区边缘触及地图边界时
   相机停住，玩家随之离开屏幕中心，即"靠近边缘时取消视角锁定"
<3>相机位姿由本模块反解（俯仰角 / 视场角 / 视野缩放），每帧下发给渲染器
<4>为逻辑层提供"当前可视区"（世界单位半宽/半高，以及相机焦点），
   使刷怪投放贴着画面外沿进行
<5>鼠标世界点：经渲染器的屏幕反投影得到射线，与地面平面 y=0 求交

坐标映射：游戏世界 (x, y) → 3D (x, 0, y)，地面平面为 y=0，3D 的 y 轴为高度

无头模式（--self-test / --soak）不调用 init：
此时屏幕尺寸保持设计分辨率、缩放为 1，相机仅跟随而不受真实窗口影响
*/

namespace Stardust_Barrage::view
{
        //注入渲染器（应用层在渲染器初始化后调用；视口据此读取尺寸与下发相机）
        void bind_renderer(SilverEngine::Renderer* renderer);

        //初始化（必须在渲染器初始化之后调用）：应用窗口设置并同步相机
        void init(void);

        //按当前设置把窗口类设置作用于渲染器（全屏开关、分辨率档位）
        void apply_window(void);

        //刷新窗口尺寸（每帧调用，内部判定是否真的变化）
        void refresh(void);

        //相机跟随：focus 为玩家位置，相机在其与地图边界之间取可动范围
        void follow(const vec2& focus);

        //把当前相机位姿下发给渲染器
        void camera_apply(void);

        //屏幕像素宽
        int width(void);
        //屏幕像素高
        int height(void);

        //界面缩放系数 = 屏幕高 / 设计高
        float scale(void);

        //世界缩放系数 = 界面缩放 x 设置的视野缩放
        float world_scale(void);

        //布局宽（设计单位，随窗口纵横比变化）
        float layout_width(void);
        //布局高（设计单位，恒等于设计高）
        float layout_height(void);

        //可视区半宽（世界单位，地面平面上取保守大值）
        float visible_half_width(void);
        //可视区半高（世界单位，地面平面上取保守大值）
        float visible_half_height(void);

        //相机焦点（可视区中心，世界坐标）
        const vec2& focus(void);

        //登记鼠标窗口像素坐标（应用层每帧从渲染上下文取；无头模式不调用）
        void pointer_position_set(float pixel_x, float pixel_y);

        /*
        鼠标指向的世界地面点（游戏平面 y=0 上的坐标）
        由鼠标窗口坐标经渲染器相机反投影出射线，再与地面平面求交：
        <1>鼠标在画面内的任意位置都能得到对应的世界点，供武器做"鼠标方向校准"
        <2>鼠标指向地平线以上（射线与地面无正向交点）时退回相机焦点，保证方向始终合法
        <3>无头模式下不创建窗口，本函数不会被逻辑层调用
        */
        vec2 pointer_world(void);

        //相机离地高度（诊断用）
        float camera_height(void);
        //相机后退距离（诊断用）
        float camera_back(void);
}

#endif
