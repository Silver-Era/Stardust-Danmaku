#include "视口.h"
#include "设置数据.h"

/*
视口实现

状态量只有四个：屏幕像素尺寸（宽/高）、相机焦点、两套相机。
派生量（缩放、布局尺寸、可视半宽/半高）一律由这四个量现算，不另存副本，
避免"改了尺寸忘了改派生量"的不一致

两套缩放的差别：
界面相机用 scale()（屏幕高 / 设计高），使 HUD 与菜单在任何窗口下都保持同一设计尺寸；
世界相机用 world_scale()（界面缩放 x 设置里的视野缩放），
故"视野缩放"只改变游玩画面能看到的范围，不会把 HUD 一起放大
*/

using namespace Stardust_Barrage;

namespace
{
        //屏幕像素宽（无头模式下保持设计宽）
        int screen_w = setting::design_width;
        //屏幕像素高（无头模式下保持设计高）
        int screen_h = setting::design_height;

        //相机焦点（可视区中心）
        vec2 cam_focus{ 0.0f, 0.0f };

        //世界相机：offset 为屏幕中心，target 为焦点，zoom 为缩放
        Camera2D world_cam{ { 0.0f, 0.0f }, { 0.0f, 0.0f }, 0.0f, 1.0f };
        //界面相机：offset 与 target 均为原点，把设计坐标直接映射到屏幕
        Camera2D ui_cam{ { 0.0f, 0.0f }, { 0.0f, 0.0f }, 0.0f, 1.0f };

        //把屏幕尺寸同步进两套相机
        void sync_camera(void)
        {
                //界面缩放取"屏幕高 / 设计高"：纵向恒定容纳设计高，
                //横向多出的部分自然变成更宽的可视区（超宽屏不会拉伸画面）
                float zoom = static_cast<float>(screen_h) / static_cast<float>(setting::design_height);

                //世界缩放再乘上设置里的视野缩放：world_scale 是"世界可见范围"的唯一口径
                float world_zoom = zoom * Stardust_Barrage::config::get().window.view_zoom;

                //世界相机：焦点落在屏幕正中
                world_cam.offset = { screen_w * 0.5f, screen_h * 0.5f };
                world_cam.zoom = world_zoom;

                //界面相机：设计坐标原点对齐屏幕左上角（不受视野缩放影响）
                ui_cam.zoom = zoom;
        }

        //按显示器比例算出"自动"档的窗口尺寸，并夹到下限
        void auto_window_size(int& out_w, int& out_h)
        {
                int mon_w = GetMonitorWidth(GetCurrentMonitor());
                int mon_h = GetMonitorHeight(GetCurrentMonitor());

                out_w = static_cast<int>(static_cast<float>(mon_w) * setting::window_screen_ratio);
                out_h = static_cast<int>(static_cast<float>(mon_h) * setting::window_screen_ratio);

                //低于下限则抬到下限（小屏 / 高缩放场景下仍保证可玩）
                if (out_w < setting::window_min_width)
                        out_w = setting::window_min_width;
                if (out_h < setting::window_min_height)
                        out_h = setting::window_min_height;
        }
}

//初始化
void view::init(void)
{
        //---------- 全屏开关：先按设置决定是否进全屏 ----------
        //（raylib 要求全屏须在窗口存在之后设置，故先设尺寸再切全屏顺序也可，
        //  此处先切全屏，再让非全屏分支设尺寸，全屏下尺寸由显示器决定）
        if (config::get().window.fullscreen)
        {
                if (!IsWindowFullscreen())
                        ToggleFullscreen();
        }
        else
        {
                //---------- 分辨率档位 ----------
                int want_w = 0;
                int want_h = 0;
                int index = config::get().window.resolution_index;

                //下标越界按"自动"处理（配置被手改成越界值时仍能启动）
                if (index < 0 || index >= config::resolution_count)
                        index = 0;

                const config::resolution_entry& entry = config::resolution_table[index];

                //0 号档为"自动"：按显示器四分之三取值
                if (entry.width == 0 || entry.height == 0)
                        auto_window_size(want_w, want_h);
                else
                {
                        want_w = entry.width;
                        want_h = entry.height;
                }

                int mon_w = GetMonitorWidth(GetCurrentMonitor());
                int mon_h = GetMonitorHeight(GetCurrentMonitor());

                //设尺寸并居中（SetWindowSize 会同步更新 raylib 记录的屏幕尺寸）
                SetWindowSize(want_w, want_h);
                SetWindowPosition((mon_w - want_w) / 2, (mon_h - want_h) / 2);
        }

        //以 raylib 实际记录值为准，避免 DPI 缩放导致的偏差
        screen_w = GetScreenWidth();
        screen_h = GetScreenHeight();

        sync_camera();

        //启动即打印一次实际窗口参数，便于用日志验证"四分之三屏幕 + 居中"是否生效
        cout << format("[view] 窗口 {}x{}（显示器 {}x{}，缩放 {:.3f}，视野缩放 {:.2f}）\n",
                screen_w, screen_h, GetMonitorWidth(GetCurrentMonitor()),
                GetMonitorHeight(GetCurrentMonitor()), scale(),
                config::get().window.view_zoom);
}

//按当前设置应用窗口类设置
void view::apply_window(void)
{
        const config::window_setting& win = config::get().window;

        //---------- 全屏状态对齐 ----------
        //raylib 只提供"切换"而非"设置"，故先判断当前态是否需要翻转
        bool now_fullscreen = IsWindowFullscreen();
        if (win.fullscreen != now_fullscreen)
                ToggleFullscreen();

        //---------- 非全屏时才设尺寸（全屏下尺寸由显示器接管）----------
        if (!win.fullscreen)
        {
                int index = win.resolution_index;
                if (index < 0 || index >= config::resolution_count)
                        index = 0;

                const config::resolution_entry& entry = config::resolution_table[index];

                int want_w = 0;
                int want_h = 0;
                if (entry.width == 0 || entry.height == 0)
                        auto_window_size(want_w, want_h);
                else
                {
                        want_w = entry.width;
                        want_h = entry.height;
                }

                int mon_w = GetMonitorWidth(GetCurrentMonitor());
                int mon_h = GetMonitorHeight(GetCurrentMonitor());

                SetWindowSize(want_w, want_h);
                SetWindowPosition((mon_w - want_w) / 2, (mon_h - want_h) / 2);
        }

        //立即读回实际尺寸并同步相机，使改动本帧即可见
        refresh();

        cout << format("[view] 应用窗口设置：{}，{}x{}（视野缩放 {:.2f}）\n",
                win.fullscreen ? "全屏" : "窗口",
                screen_w, screen_h, win.view_zoom);
}

//刷新窗口尺寸
void view::refresh(void)
{
        int w = GetScreenWidth();
        int h = GetScreenHeight();

        //尺寸未变则不动相机（IsWindowResized 在某些平台只在拖动中为真，读尺寸更可靠）
        //视野缩放变了也要重算相机，故一并作为同步条件
        static float last_view_zoom = config::get().window.view_zoom;
        float now_view_zoom = config::get().window.view_zoom;

        if (w == screen_w && h == screen_h && now_view_zoom == last_view_zoom)
                return;

        screen_w = w;
        screen_h = h;
        last_view_zoom = now_view_zoom;

        sync_camera();

        //尺寸变化即打印一行，便于用日志验证自适应机制（拖边 / 最大化）
        cout << format("[view] 窗口尺寸变为 {}x{}（缩放 {:.3f}）\n", screen_w, screen_h, scale());
}

//相机跟随
void view::follow(const vec2& target)
{
        //可视区半宽/半高（世界单位）
        float half_w = visible_half_width();
        float half_h = visible_half_height();

        //相机可动的最大偏移：可视区边缘恰好贴住地图边界
        float limit_x = setting::map_half_width - half_w;
        float limit_y = setting::map_half_height - half_h;

        //地图比可视区还小（超宽屏极端情况）时锁定地图中心，避免相机抖动
        if (limit_x < 0.0f)
                limit_x = 0.0f;
        if (limit_y < 0.0f)
                limit_y = 0.0f;

        //钳制焦点：玩家未靠近地图边缘时焦点即玩家本身（玩家保持屏幕中心），
        //靠近边缘时焦点被边界拦住，玩家于是离开屏幕中心——视角锁定就此取消
        cam_focus.x = clamp(target.x, -limit_x, limit_x);
        cam_focus.y = clamp(target.y, -limit_y, limit_y);

        world_cam.target = { cam_focus.x, cam_focus.y };
}

//屏幕像素宽
int view::width(void)
{
        return screen_w;
}

//屏幕像素高
int view::height(void)
{
        return screen_h;
}

//界面缩放系数
float view::scale(void)
{
        return static_cast<float>(screen_h) / static_cast<float>(setting::design_height);
}

//世界缩放系数
float view::world_scale(void)
{
        return scale() * config::get().window.view_zoom;
}

//布局宽
float view::layout_width(void)
{
        return static_cast<float>(screen_w) / scale();
}

//布局高
float view::layout_height(void)
{
        return static_cast<float>(screen_h) / scale();
}

//世界相机
const Camera2D& view::camera(void)
{
        return world_cam;
}

//界面相机
const Camera2D& view::ui_camera(void)
{
        return ui_cam;
}

//可视区半宽
float view::visible_half_width(void)
{
        //可见世界范围 = 屏幕像素尺寸 / 世界缩放（含视野缩放）的 2 倍
        return static_cast<float>(screen_w) * 0.5f / world_scale();
}

//可视区半高
float view::visible_half_height(void)
{
        return static_cast<float>(screen_h) * 0.5f / world_scale();
}

//相机焦点
const vec2& view::focus(void)
{
        return cam_focus;
}