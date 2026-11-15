#include "视口.h"
#include "设置数据.h"

/*
视口实现

状态量只有四个：屏幕像素尺寸（宽/高）、相机焦点、相机几何参数。
派生量（缩放、布局尺寸、可视半宽/半高）一律由这四个量现算，不另存副本。

相机几何：
相机为 2.5D 透视倾斜相机，其离地高度与后退距离按"目标纵向可视半高
（设计高的一半 / 视野缩放）"反解；"视野缩放"只改变游玩画面能看到的范围。

坐标系映射：游戏世界 (x, y) → 3D (x, 0, y)，地面平面为 y=0，3D 的 y 轴为高度
*/

//SDL3 仅用于查询显示器可用范围与窗口摆放（窗口设置对话框的口径）
#include <SDL3/SDL.h>
//渲染层 UI 通道（取渲染层自建的 SDL 窗口，用于居中与夹取）
#include "Engine/EngineRenderer/src/render/Renderer/渲染器_UI通道.h"

using namespace Stardust_Barrage;

namespace
{
        //角度制转弧度
        constexpr float deg_to_rad = 0.017453292f;
        //远边射线与水平面的最小夹角（弧度，护栏：防止反解发散）
        constexpr float far_angle_min = 5.0f * deg_to_rad;

        //渲染器（由应用层注入；无头模式为空）
        engine::Renderer* renderer = nullptr;

        //屏幕像素宽（无头模式下保持设计宽）
        int screen_w = setting::design_width;
        //屏幕像素高（无头模式下保持设计高）
        int screen_h = setting::design_height;

        //相机焦点（可视区中心，世界坐标；地面平面取 y=0）
        vec2 cam_focus{ 0.0f, 0.0f };

        //鼠标位置（窗口像素，左上原点；由应用层每帧登记）
        float pointer_pixel_x = 0.0f;
        float pointer_pixel_y = 0.0f;

        //相机位置（世界坐标，3D 的 y 为高度）
        Vector3 cam_position{ 0.0f, 900.0f, 700.0f };
        //相机注视点
        Vector3 cam_target{ 0.0f, 0.0f, 0.0f };

        //相机离地高度
        float cam_height = 900.0f;
        //相机地面投影到焦点的水平距离
        float cam_back = 700.0f;
        //可视区足迹半宽（世界单位，地面平面）
        float vis_half_w = setting::design_width * 0.5f;
        //可视区足迹半高（世界单位，地面平面）
        float vis_half_h = setting::design_height * 0.5f;

        //由"目标纵向可视半高"反解相机几何参数（离地高度与后退距离）
        void solve_camera_geometry(void)
        {
                //俯仰角与纵向半视场角（弧度）
                const float theta = setting::camera_pitch_deg * deg_to_rad;
                const float half_fovy = setting::camera_fov_deg * 0.5f * deg_to_rad;

                //远边射线与水平面的夹角须留足余量，否则 1/tan 发散
                float far_angle = theta - half_fovy;
                if (far_angle < far_angle_min)
                        far_angle = far_angle_min;

                //目标纵向可视半高：设计高的一半 / 视野缩放
                const float half_h = static_cast<float>(setting::design_height) * 0.5f
                        / config::get().window.view_zoom;

                //地面距离相对相机高度的倒数（1 / tan），用于线性反解
                const float inv_far = 1.0f / std::tan(far_angle);
                const float inv_near = 1.0f / std::tan(theta + half_fovy);

                //令"地面纵向跨度 = 2 * half_h"反解相机高度，再由俯仰角得后退距离
                cam_height = 2.0f * half_h / (inv_far - inv_near);
                cam_back = cam_height / std::tan(theta);

                //远边与近边的地面距离（自相机地面投影起算）
                const float far_dist = cam_height * inv_far;
                const float near_dist = cam_height * inv_near;

                //足迹取保守大值：纵向取较远的一侧，横向取远边处（画面最宽处）
                const float far_beyond = far_dist - cam_back;
                const float near_front = cam_back - near_dist;
                vis_half_h = (far_beyond > near_front) ? far_beyond : near_front;

                const float aspect = static_cast<float>(screen_w) / static_cast<float>(screen_h);
                vis_half_w = far_dist * std::tan(half_fovy) * aspect;
        }

        //按当前焦点摆放相机
        void place_camera(void)
        {
                //相机在焦点后上方：y 为高度，z 为"后退"方向（游戏 y 映射到 3D 的 z）
                cam_position = Vector3{ cam_focus.x, cam_height, cam_focus.y + cam_back };
                cam_target = Vector3{ cam_focus.x, 0.0f, cam_focus.y };
        }

        //把屏幕尺寸与视野缩放同步进相机，并下发给渲染器
        void sync_camera(void)
        {
                //无头模式：保持设计分辨率与 1 倍缩放
                if (renderer == nullptr)
                {
                        screen_w = setting::design_width;
                        screen_h = setting::design_height;
                }
                else
                {
                        const uint32_t width = renderer->device().extent_width();
                        const uint32_t height = renderer->device().extent_height();
                        if (width > 0 && height > 0)
                        {
                                screen_w = static_cast<int>(width);
                                screen_h = static_cast<int>(height);
                        }
                }

                solve_camera_geometry();
                place_camera();
                view::camera_apply();
        }

        //按显示器可用范围估算"自动"档窗口尺寸
        void auto_window_size(uint32_t& out_width, uint32_t& out_height)
        {
                out_width = 1280;
                out_height = 720;

                SDL_DisplayID display = SDL_GetPrimaryDisplay();
                SDL_Rect usable{};
                if (SDL_GetDisplayUsableBounds(display, &usable))
                {
                        out_width = static_cast<uint32_t>(usable.w * 0.75f);
                        out_height = static_cast<uint32_t>(usable.h * 0.75f);
                }

                if (out_width < static_cast<uint32_t>(setting::window_min_width))
                        out_width = static_cast<uint32_t>(setting::window_min_width);
                if (out_height < static_cast<uint32_t>(setting::window_min_height))
                        out_height = static_cast<uint32_t>(setting::window_min_height);
        }

        //取渲染层自建的 SDL 窗口（未初始化或通道无效时返回空）
        SDL_Window* game_window(void)
        {
                if (renderer == nullptr)
                        return nullptr;
                engine::Ui_Channel_Context* channel = renderer->ui().ui_channel();
                if (channel == nullptr || !channel->valid())
                        return nullptr;
                return channel->info_get().window;
        }

        //把窗口客户区尺寸夹进显示器可用范围，并把窗口整体摆到中央
        void clamp_and_center_window(uint32_t& want_width, uint32_t& want_height)
        {
                SDL_Window* window = game_window();
                if (window == nullptr)
                        return;

                SDL_DisplayID display = SDL_GetDisplayForWindow(window);
                SDL_Rect usable{};
                if (!SDL_GetDisplayUsableBounds(display, &usable))
                        return;

                //预留边框余量：尺寸上限取可用范围减 32 像素
                const int max_w = usable.w - 32;
                const int max_h = usable.h - 32;
                if (max_w > 0 && static_cast<int>(want_width) > max_w)
                        want_width = static_cast<uint32_t>(max_w);
                if (max_h > 0 && static_cast<int>(want_height) > max_h)
                        want_height = static_cast<uint32_t>(max_h);

                //按客户区尺寸 + 边框计算外框尺寸，再整体居中
                int top = 0, left = 0, bottom = 0, right = 0;
                SDL_GetWindowBordersSize(window, &top, &left, &bottom, &right);

                const int outer_w = static_cast<int>(want_width) + left + right;
                const int outer_h = static_cast<int>(want_height) + top + bottom;

                int position_x = usable.x + (usable.w - outer_w) / 2;
                int position_y = usable.y + (usable.h - outer_h) / 2;
                if (position_x < usable.x)
                        position_x = usable.x;
                if (position_y < usable.y)
                        position_y = usable.y;

                SDL_SetWindowPosition(window, position_x, position_y);
        }
}

void view::bind_renderer(engine::Renderer* target)
{
        renderer = target;
}

void view::camera_apply(void)
{
        //无渲染器则只更新本地状态
        if (renderer == nullptr)
                return;

        renderer->scene().camera_position_set(cam_position.x, cam_position.y, cam_position.z);
        renderer->scene().camera_target_set(cam_target.x, cam_target.y, cam_target.z);
        renderer->scene().camera_fov_set(setting::camera_fov_deg * deg_to_rad);
        renderer->scene().camera_near_far_set(1.0f, static_cast<float>(setting::map_half_width) * 8.0f);
}

void view::init(void)
{
        //应用窗口类设置（全屏 / 分辨率）
        apply_window();

        //同步尺寸与相机
        sync_camera();

        //启动即打印一次实际窗口参数
        cout << format("[view] 窗口 {}x{}（缩放 {:.3f}，视野缩放 {:.2f}）\n",
                screen_w, screen_h, scale(), config::get().window.view_zoom);

        //打印 2.5D 相机几何与地面足迹
        cout << format("[view] 2.5D 相机：俯仰 {:.1f} 度 / 视场 {:.1f} 度，离地 {:.1f}，后退 {:.1f}，"
                "足迹半宽 {:.1f} / 半高 {:.1f}\n",
                setting::camera_pitch_deg, setting::camera_fov_deg,
                cam_height, cam_back, vis_half_w, vis_half_h);
}

void view::apply_window(void)
{
        //无渲染器则只记录设置
        if (renderer == nullptr)
                return;
        const config::window_setting& window = config::get().window;

        //全屏状态对齐
        renderer->device().window_fullscreen_set(window.fullscreen);

        //非全屏时才套用分辨率档位（全屏下尺寸由显示器接管）
        if (!window.fullscreen)
        {
                int index = window.resolution_index;
                if (index < 0 || index >= config::resolution_count)
                        index = 0;
                const config::resolution_entry& entry = config::resolution_table[index];

                uint32_t want_w = 1280;
                uint32_t want_h = 720;
                if (entry.width == 0 || entry.height == 0)
                        auto_window_size(want_w, want_h);
                else
                {
                        want_w = static_cast<uint32_t>(entry.width);
                        want_h = static_cast<uint32_t>(entry.height);
                }

                //夹进显示器可用范围并居中（避免窗口底部/右侧超出屏幕导致界面被裁）
                clamp_and_center_window(want_w, want_h);
                renderer->device().window_size_set(want_w, want_h);
                clamp_and_center_window(want_w, want_h);
        }

        //立即读回实际尺寸并同步相机
        refresh();

        cout << format("[view] 应用窗口设置：{}，{}x{}（视野缩放 {:.2f}）\n",
                window.fullscreen ? "全屏" : "窗口",
                screen_w, screen_h, window.view_zoom);
}

void view::refresh(void)
{
        //无渲染器则不刷新
        if (renderer == nullptr)
                return;

        const int width = static_cast<int>(renderer->device().extent_width());
        const int height = static_cast<int>(renderer->device().extent_height());

        //视野缩放变了也要重算相机，故一并作为同步条件
        static float last_view_zoom = config::get().window.view_zoom;
        const float now_view_zoom = config::get().window.view_zoom;

        if (width == screen_w && height == screen_h && now_view_zoom == last_view_zoom)
                return;

        //尺寸或视野缩放变化：重算相机
        screen_w = (width > 0) ? width : screen_w;
        screen_h = (height > 0) ? height : screen_h;
        last_view_zoom = now_view_zoom;

        solve_camera_geometry();
        place_camera();
        camera_apply();

        cout << format("[view] 窗口尺寸变为 {}x{}（缩放 {:.3f}）\n", screen_w, screen_h, scale());
}

void view::follow(const vec2& target)
{
        //可视区半宽/半高（世界单位）
        const float half_w = visible_half_width();
        const float half_h = visible_half_height();

        //相机可动的最大偏移：可视区边缘恰好贴住地图边界
        float limit_x = setting::map_half_width - half_w;
        float limit_y = setting::map_half_height - half_h;

        //地图比可视区还小（超宽屏极端情况）时锁定地图中心
        if (limit_x < 0.0f)
                limit_x = 0.0f;
        if (limit_y < 0.0f)
                limit_y = 0.0f;

        //钳制焦点
        cam_focus.x = std::clamp(target.x, -limit_x, limit_x);
        cam_focus.y = std::clamp(target.y, -limit_y, limit_y);

        //焦点变化后按新焦点重摆相机并下发
        place_camera();
        camera_apply();
}

int view::width(void)
{
        return screen_w;
}

int view::height(void)
{
        return screen_h;
}

float view::scale(void)
{
        return static_cast<float>(screen_h) / static_cast<float>(setting::design_height);
}

float view::world_scale(void)
{
        return scale() * config::get().window.view_zoom;
}

float view::layout_width(void)
{
        return static_cast<float>(screen_w) / scale();
}

float view::layout_height(void)
{
        return static_cast<float>(screen_h) / scale();
}

float view::visible_half_width(void)
{
        return vis_half_w;
}

float view::visible_half_height(void)
{
        return vis_half_h;
}

const vec2& view::focus(void)
{
        return cam_focus;
}

vec2 view::pointer_world(void)
{
        //无渲染器（无头模式）退回焦点
        if (renderer == nullptr)
                return cam_focus;

        //鼠标像素坐标 → 归一化视口坐标
        const float u = (screen_w > 0) ? pointer_pixel_x / static_cast<float>(screen_w) : 0.5f;
        const float v = (screen_h > 0) ? pointer_pixel_y / static_cast<float>(screen_h) : 0.5f;

        //近 / 远两个裁剪深度上的世界点构成射线
        float near_point[3] = {};
        float far_point[3] = {};
        if (!renderer->scene().camera_unproject(u, v, 0.0f, near_point)
                || !renderer->scene().camera_unproject(u, v, 1.0f, far_point))
                return cam_focus;

        //射线与地面平面（3D 的 y = 0）求交
        const float delta_y = far_point[1] - near_point[1];
        if (std::fabs(delta_y) < 1e-4f)
                return cam_focus;
        const float t = -near_point[1] / delta_y;

        //交点在相机之后（鼠标指向地平线以上）时退回焦点
        if (t < 0.0f || t > 1.0f)
                return cam_focus;

        //交点即游戏平面坐标（3D 的 z 对应游戏 y）
        return vec2{ near_point[0] + (far_point[0] - near_point[0]) * t,
                near_point[2] + (far_point[2] - near_point[2]) * t };
}

void view::pointer_position_set(float pixel_x, float pixel_y)
{
        pointer_pixel_x = pixel_x;
        pointer_pixel_y = pixel_y;
}

float view::camera_height(void)
{
        return cam_height;
}

float view::camera_back(void)
{
        return cam_back;
}
