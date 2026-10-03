#include "视口.h"
#include "设置数据.h"

/*
视口实现

状态量只有四个：屏幕像素尺寸（宽/高）、相机焦点、两套相机。
派生量（缩放、布局尺寸、可视半宽/半高）一律由这四个量现算，不另存副本，
避免"改了尺寸忘了改派生量"的不一致

两套缩放的差别：
界面相机用 scale()（屏幕高 / 设计高），使 HUD 与菜单在任何窗口下都保持同一设计尺寸；
世界相机为 2.5D 透视倾斜相机，其离地高度与后退距离按"目标纵向可视半高
（设计高的一半 / 视野缩放）"反解，故"视野缩放"只改变游玩画面能看到的范围，
不会把 HUD 一起放大

坐标系映射：游戏世界 (x, y) → 3D (x, 0, y)，地面平面为 y=0，3D 的 y 轴为高度
*/

using namespace Stardust_Barrage;

namespace
{
        //角度制转弧度
        constexpr float deg_to_rad = 0.017453292f;
        //远边射线与水平面的最小夹角（弧度，护栏：防止反解发散）
        constexpr float far_angle_min = 5.0f * deg_to_rad;

        //屏幕像素宽（无头模式下保持设计宽）
        int screen_w = setting::design_width;
        //屏幕像素高（无头模式下保持设计高）
        int screen_h = setting::design_height;

        //相机焦点（可视区中心，世界坐标；地面平面取 y=0）
        vec2 cam_focus{ 0.0f, 0.0f };

        /*
        世界相机（2.5D 透视倾斜）
        位姿由 place_world_camera 每次按焦点重摆，初值仅用于构造完备
        */
        Camera3D world_cam{ { 0.0f, 900.0f, 700.0f }, { 0.0f, 0.0f, 0.0f },
                { 0.0f, 1.0f, 0.0f }, setting::camera_fov_deg, CAMERA_PERSPECTIVE };
        //界面相机：offset 与 target 均为原点，把设计坐标直接映射到屏幕
        Camera2D ui_cam{ { 0.0f, 0.0f }, { 0.0f, 0.0f }, 0.0f, 1.0f };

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
                float theta = setting::camera_pitch_deg * deg_to_rad;
                float half_fovy = setting::camera_fov_deg * 0.5f * deg_to_rad;

                //远边射线与水平面的夹角须留足余量，否则 1/tan 发散
                float far_angle = theta - half_fovy;
                if (far_angle < far_angle_min)
                        far_angle = far_angle_min;

                //目标纵向可视半高：与旧版 2D 口径一致（设计高的一半 / 视野缩放）
                float half_h = static_cast<float>(setting::design_height) * 0.5f
                        / config::get().window.view_zoom;

                //地面距离相对相机高度的倒数（1 / tan），用于线性反解
                float inv_far = 1.0f / tanf(far_angle);
                float inv_near = 1.0f / tanf(theta + half_fovy);

                //令"地面纵向跨度 = 2 * half_h"反解相机高度，再由俯仰角得后退距离
                cam_height = 2.0f * half_h / (inv_far - inv_near);
                cam_back = cam_height / tanf(theta);

                //远边与近边的地面距离（自相机地面投影起算）
                float far_dist = cam_height * inv_far;
                float near_dist = cam_height * inv_near;

                //足迹取保守大值：纵向取较远的一侧，横向取远边处（画面最宽处）
                float far_beyond = far_dist - cam_back;
                float near_front = cam_back - near_dist;
                vis_half_h = (far_beyond > near_front) ? far_beyond : near_front;

                float aspect = static_cast<float>(screen_w) / static_cast<float>(screen_h);
                vis_half_w = far_dist * tanf(half_fovy) * aspect;
        }

        //按当前焦点摆放世界相机
        void place_world_camera(void)
        {
                //相机在焦点后上方：y 为高度，z 为"后退"方向（游戏 y 映射到 3D 的 z）
                world_cam.position = Vector3{ cam_focus.x, cam_height, cam_focus.y + cam_back };
                world_cam.target = Vector3{ cam_focus.x, 0.0f, cam_focus.y };
                world_cam.up = Vector3{ 0.0f, 1.0f, 0.0f };
                world_cam.fovy = setting::camera_fov_deg;
                world_cam.projection = CAMERA_PERSPECTIVE;
        }

        //把屏幕尺寸与视野缩放同步进两套相机
        void sync_camera(void)
        {
                //界面缩放取"屏幕高 / 设计高"：纵向恒定容纳设计高，
                //横向多出的部分自然变成更宽的可视区（超宽屏不会拉伸画面）
                float zoom = static_cast<float>(screen_h) / static_cast<float>(setting::design_height);

                //界面相机：设计坐标原点对齐屏幕左上角（不受视野缩放影响）
                ui_cam.zoom = zoom;

                //世界相机：视野缩放通过"目标纵向可视半高"进入反解，从而改变可见范围
                solve_camera_geometry();
                place_world_camera();
        }

        //把窗口尺寸夹进"能完整落在显示器可用范围内"的区间
        //（下限是常量表的最小尺寸，上限是显示器尺寸减去四周余量）
        void fit_to_monitor(int& w, int& h)
        {
                int mon_w = GetMonitorWidth(GetCurrentMonitor());
                int mon_h = GetMonitorHeight(GetCurrentMonitor());

                int max_w = mon_w - setting::window_edge_margin * 2;
                int max_h = mon_h - setting::window_taskbar_margin - setting::window_edge_margin;

                //显示器比最小窗口还小时仍保底给最小尺寸，避免夹出非法值
                if (max_w < setting::window_min_width)
                        max_w = setting::window_min_width;
                if (max_h < setting::window_min_height)
                        max_h = setting::window_min_height;

                if (w < setting::window_min_width)
                        w = setting::window_min_width;
                if (h < setting::window_min_height)
                        h = setting::window_min_height;

                if (w > max_w)
                        w = max_w;
                if (h > max_h)
                        h = max_h;
        }

        //按显示器比例算出"自动"档的窗口尺寸，并夹到下限与显示器可用范围
        void auto_window_size(int& out_w, int& out_h)
        {
                int mon_w = GetMonitorWidth(GetCurrentMonitor());
                int mon_h = GetMonitorHeight(GetCurrentMonitor());

                out_w = static_cast<int>(static_cast<float>(mon_w) * setting::window_screen_ratio);
                out_h = static_cast<int>(static_cast<float>(mon_h) * setting::window_screen_ratio);

                fit_to_monitor(out_w, out_h);
        }

        //把窗口摆到显示器中央，并夹进可用范围
        //（直接按整屏高居中会把窗口底部推到任务栏之下，故纵向须预留任务栏余量）
        void place_window_centered(int want_w, int want_h)
        {
                int mon_w = GetMonitorWidth(GetCurrentMonitor());
                int mon_h = GetMonitorHeight(GetCurrentMonitor());

                int pos_x = (mon_w - want_w) / 2;
                int pos_y = (mon_h - want_h) / 2;

                //可用范围：横向留边距，纵向底部留任务栏
                int max_x = mon_w - want_w - setting::window_edge_margin;
                int max_y = mon_h - want_h - setting::window_taskbar_margin;

                if (max_x < 0)
                        max_x = 0;
                if (max_y < 0)
                        max_y = 0;

                if (pos_x < 0)
                        pos_x = 0;
                else if (pos_x > max_x)
                        pos_x = max_x;

                if (pos_y < 0)
                        pos_y = 0;
                else if (pos_y > max_y)
                        pos_y = max_y;

                SetWindowPosition(pos_x, pos_y);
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

                //显式档位同样夹进显示器可用范围（否则大档位在小屏上会顶到屏幕之外）
                fit_to_monitor(want_w, want_h);

                //设尺寸并居中（SetWindowSize 会同步更新 raylib 记录的屏幕尺寸）
                SetWindowSize(want_w, want_h);
                place_window_centered(want_w, want_h);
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

        //打印 2.5D 相机几何与地面足迹，便于用日志核对反解是否正确
        cout << format("[view] 2.5D 相机：俯仰 {:.1f} 度 / 视场 {:.1f} 度，离地 {:.1f}，后退 {:.1f}，"
                "足迹半宽 {:.1f} / 半高 {:.1f}\n",
                setting::camera_pitch_deg, setting::camera_fov_deg,
                cam_height, cam_back, vis_half_w, vis_half_h);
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

                //与 view::init 同一口径：先夹进可用范围，再摆到中央
                fit_to_monitor(want_w, want_h);

                SetWindowSize(want_w, want_h);
                place_window_centered(want_w, want_h);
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

        //焦点变化后按新焦点重摆相机位姿（height / back 不变，只平移）
        place_world_camera();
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

//世界相机（2.5D 透视倾斜）
const Camera3D& view::camera(void)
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
        //2.5D 下由相机足迹现算（solve_camera_geometry），取画面最宽处
        return vis_half_w;
}

//可视区半高
float view::visible_half_height(void)
{
        //2.5D 下由相机足迹现算（solve_camera_geometry），取焦点之外较远的一侧
        return vis_half_h;
}

//相机焦点
const vec2& view::focus(void)
{
        return cam_focus;
}

//鼠标指向的世界地面点
vec2 view::pointer_world(void)
{
        /*
        用 view 自己缓存的屏幕尺寸做反解（GetScreenToWorldRayEx 而非 GetScreenToWorldRay）：
        raylib 的取屏幕尺寸在无头模式下为 0，会算出非法射线；
        而本模块的 screen_w / screen_h 在无头下保持设计分辨率，两处口径统一
        */
        Ray ray = GetScreenToWorldRayEx(GetMousePosition(), world_cam, screen_w, screen_h);

        //射线方向几乎平行于地面时无交点（2.5D 相机俯角固定，正常不会发生）
        if (fabsf(ray.direction.y) < 1e-4f)
                return cam_focus;

        //与地面平面 y=0 求交：t 为射线参数
        float t = -ray.position.y / ray.direction.y;

        //交点在相机之后（鼠标指向地平线以上）时退回焦点，避免给出身后的非法方向
        if (t < 0.0f)
                return cam_focus;

        return vec2{ ray.position.x + ray.direction.x * t,
                ray.position.z + ray.direction.z * t };
}