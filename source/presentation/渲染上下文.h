#ifndef 星屑弹幕_渲染上下文_H
#define 星屑弹幕_渲染上下文_H

#include "../foundation/前置头文件包含.h"
#include "../foundation/公共类型.h"

//SDL3 键位与鼠标键枚举（渲染层的事件泵以 SDL 事件转发给上层）
#include <SDL3/SDL.h>

//ImGui 绘制列表（界面层直接以设计单位描述、由本模块换算为像素）
#include "imgui.h"

/*
渲染上下文
全工程唯一的「渲染器 + Dear ImGui」持有者与呈现层资源缓存

职责：
<1>创建 / 销毁 engine::Renderer（Vulkan + SDL3）与 ImGui 上下文（SDL3 + Vulkan 后端）
<2>SDL 事件转发：ImGui 平台后端与本体输入状态（键鼠）都由这一条事件流驱动
<3>帧推进：计时、帧率上限、调用 Renderer::frame_render；UI 绘制回调在同一命令缓冲内执行
<4>资源缓存：程序化网格（立方体 / 球 / 圆柱 / 圆锥 / 八面体 / 圆盘 / 圆环 / 三角叶片 / 地面）
            与按颜色 + 混合档缓存的材质句柄
<5>变换矩阵工具：列主序 16 浮点（渲染层 mesh_draw 的入参口径）

线程与生命周期：单线程；init → frame × N → shutdown（shutdown 幂等）。
*/

namespace Stardust_Barrage::render_ctx
{
        //========================================================================
        // 一、生命周期与帧
        //========================================================================

        //初始化渲染器与 ImGui（读 config 的窗口设置；失败返回 false）
        bool init(void);
        //关闭（幂等；先等尽在途帧再销毁 UI 后端与渲染器）
        void shutdown(void);
        //取渲染器（未初始化返回 nullptr）
        engine::Renderer* renderer(void);
        //推进一帧（内部执行 UI 绘制回调），窗口关闭或渲染失败返回 false
        bool frame(void);
        //窗口是否请求退出
        bool close_requested(void);
        //上一帧间隔（秒；首帧为 0）
        float dt(void);
        //窗口客户区像素尺寸
        int width(void);
        int height(void);
        //界面缩放系数 = 屏幕高 / 设计高
        float scale(void);
        //按设置应用窗口类设置（全屏 / 分辨率）
        void apply_window(void);
        //注册每帧 UI 绘制回调（在渲染层场景 pass 结束后、呈现转换前调用）
        void ui_draw_set(std::function<void()> callback);
        //运行期更新点光源位置（index 越界忽略；玩家 / 首领跟随光由渲染层每帧调用）
        void point_light_update(int index, float x, float y, float z);

        //========================================================================
        // 二、输入（由渲染层 SDL 事件泵驱动）
        //========================================================================

        //按键是否按住
        bool key_down(SDL_Scancode scancode);
        //按键是否在本帧按下（消费型：读取后仍保留，直到 input_edges_clear）
        bool key_pressed(SDL_Scancode scancode);
        //鼠标键是否按住
        bool mouse_down(uint8_t button);
        //鼠标键是否在本帧按下
        bool mouse_pressed(uint8_t button);
        //鼠标位置（窗口像素，左上原点）
        float mouse_x(void);
        float mouse_y(void);
        //清空按键 / 鼠标按下沿（主循环消费完输入后调用）
        void input_edges_clear(void);

        //========================================================================
        // 三、资源缓存
        //========================================================================

        //单位立方体（半边长 1）
        engine::Mesh_Handle mesh_cube(void);
        //单位球（半径 1）
        engine::Mesh_Handle mesh_sphere(void);
        //单位圆柱（半径 1、高 1，沿 Y 轴）
        engine::Mesh_Handle mesh_cylinder(void);
        //单位圆锥（半径 1、高 1，尖朝 +Y）
        engine::Mesh_Handle mesh_cone(void);
        //单位八面体（赤道半径 1，上下尖点 y = ±1）
        engine::Mesh_Handle mesh_octahedron(void);
        //单位圆盘（半径 1，位于 XZ 平面，法线 +Y）
        engine::Mesh_Handle mesh_disc(void);
        //单位圆环（主半径 1、次半径 0.08，位于 XZ 平面）
        engine::Mesh_Handle mesh_torus(void);
        //单位地面（1 × 1 的 XZ 细分网格，中心在原点）
        engine::Mesh_Handle mesh_ground(void);
        //单位叶片（底边沿 X 宽 1、高 1 的三角面，根部在原点，面向 +Z）
        engine::Mesh_Handle mesh_blade(void);
        //单位四边形（XY 平面，宽高 1，中心在原点，法线 +Z）
        engine::Mesh_Handle mesh_quad(void);

        //按颜色与混合档取材质（缓存；depth_write 关闭时只写颜色）
        //toon_override=true 时启用材质级卡通着色覆盖（仅影响当前材质）
        engine::Material_Handle material_get(const Color& color, bool additive = false,
                bool depth_write = true, float emissive = 0.0f, bool double_sided = false,
                bool toon_override = false, float toon_steps = 0.0f,
                float toon_rim = 0.0f, float toon_specular = 0.0f,
                const float toon_shadow_tint[3] = nullptr);

        //登记单个网格绘制（transform 为列主序 16 浮点，nullptr 表示单位矩阵）
        void draw(engine::Mesh_Handle mesh, engine::Material_Handle material, const float* transform);
        //登记实例化绘制（transforms 为 count × 16 浮点连续存储）
        void draw_instanced(engine::Mesh_Handle mesh, engine::Material_Handle material,
                const float* transforms, uint32_t count);

        //========================================================================
        // 四、变换与投影
        //========================================================================

        //构造列主序变换矩阵：先缩放、再旋转（Y 偏航 → X 俯仰 → Z 滚转）、最后平移
        void transform_build(float out[16], const float position[3],
                float yaw, float pitch, float roll, const float scale[3]);
        //世界点投影到窗口像素坐标（成功返回 true）
        bool project_to_screen(const float world[3], float& pixel_x, float& pixel_y, float& depth);
        //当前帧统计（最近一帧主机耗时，毫秒）
        float frame_ms(void);

        //========================================================================
        // 五、界面绘制辅助（设计单位 → 像素；绘制到 ImGui 背景列表）
        //========================================================================

        //取界面绘制列表（位于三维画面之上、ImGui 窗口之下；须在 UI 绘制回调内调用）
        ImDrawList* ui_draw_list(void);
        //文本宽度（设计单位）
        float ui_text_width(const char* text, float design_size);
        //绘制文本（对齐：0 左 / 1 水平居中 / 2 右对齐；坐标为设计单位）
        void ui_text(const char* text, float design_x, float design_y, float design_size,
                const Color& color, int align = 0);
        //填充矩形（设计单位）
        void ui_rect(float x, float y, float width, float height, const Color& color);
        //圆角填充矩形（设计单位）
        void ui_rect_round(float x, float y, float width, float height, float rounding,
                const Color& color);
        //描边矩形（设计单位）
        void ui_rect_line(float x, float y, float width, float height, float thickness,
                const Color& color);
        //圆角描边矩形（设计单位）
        void ui_rect_round_line(float x, float y, float width, float height, float rounding,
                float thickness, const Color& color);
        //实心圆（设计单位）
        void ui_circle(float center_x, float center_y, float radius, const Color& color);
        //水平渐变矩形（左色 → 右色）
        void ui_rect_gradient_h(float x, float y, float width, float height,
                const Color& left, const Color& right);
        //垂直渐变矩形（上色 → 下色）
        void ui_rect_gradient_v(float x, float y, float width, float height,
                const Color& top, const Color& bottom);
}

#endif
