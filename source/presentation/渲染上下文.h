#ifndef 星屑弹幕_渲染上下文_H
#define 星屑弹幕_渲染上下文_H

#include "../foundation/前置头文件包含.h"
#include "../foundation/公共类型.h"

//SDL3 键位与鼠标键枚举（输入以渲染层的帧快照为准，键位编码与 SDL 扫描码一致）
#include <SDL3/SDL.h>

//引擎原生 UI 上下文（控件树由本模块逐帧构建，渲染层统一绘制）
#include "Engine/EngineRenderer/src/render/UI/用户界面.h"

/*
渲染上下文
全工程唯一的「渲染器」持有者与呈现层资源缓存

职责：
<1>创建 / 销毁 SilverEngine::Renderer（Vulkan + SDL3）
<2>原生界面：持有引擎 UI 上下文的访问入口，把旧的立即绘制辅助映射为每帧重建的 UI 节点
<3>输入：直接读取渲染层自持的帧输入快照（键鼠状态与按下沿）
<4>帧推进：计时、帧率上限、调用 Renderer::frame_render；原生 UI 在同一帧的 UI 阶段绘制
<5>资源缓存：程序化网格（立方体 / 球 / 圆柱 / 圆锥 / 八面体 / 圆盘 / 圆环 / 三角叶片 / 地面）
            与按颜色 + 混合档缓存的材质句柄
<6>变换矩阵工具：列主序 16 浮点（渲染层 mesh_draw 的入参口径）

线程与生命周期：单线程；init → frame × N → shutdown（shutdown 幂等）。
*/

namespace Stardust_Barrage::render_ctx
{
        //========================================================================
        // 一、生命周期与帧
        //========================================================================

        //初始化渲染器与原生 UI（读 config 的窗口设置；失败返回 false）
        bool init(void);
        //关闭（幂等；先等尽在途帧再销毁渲染器）
        void shutdown(void);
        //取渲染器（未初始化返回 nullptr）
        SilverEngine::Renderer* renderer(void);
        //推进一帧（内部完成输入锁存与原生 UI 交互），窗口关闭或渲染失败返回 false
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
        //运行期更新点光源位置（index 越界忽略；玩家 / 首领跟随光由渲染层每帧调用）
        void point_light_update(int index, float x, float y, float z);

        //========================================================================
        // 二、输入（读取渲染层的帧输入快照）
        //========================================================================

        //按键是否按住
        bool key_down(SDL_Scancode scancode);
        //按键是否在本帧按下
        bool key_pressed(SDL_Scancode scancode);
        //鼠标键是否按住
        bool mouse_down(uint8_t button);
        //鼠标键是否在本帧按下
        bool mouse_pressed(uint8_t button);
        //鼠标位置（窗口像素，左上原点）
        float mouse_x(void);
        float mouse_y(void);

        //========================================================================
        // 三、资源缓存
        //========================================================================

        //单位立方体（半边长 1）
        SilverEngine::Mesh_Handle mesh_cube(void);
        //单位球（半径 1）
        SilverEngine::Mesh_Handle mesh_sphere(void);
        //单位圆柱（半径 1、高 1，沿 Y 轴）
        SilverEngine::Mesh_Handle mesh_cylinder(void);
        //单位圆锥（半径 1、高 1，尖朝 +Y）
        SilverEngine::Mesh_Handle mesh_cone(void);
        //单位八面体（赤道半径 1，上下尖点 y = ±1）
        SilverEngine::Mesh_Handle mesh_octahedron(void);
        //单位圆盘（半径 1，位于 XZ 平面，法线 +Y）
        SilverEngine::Mesh_Handle mesh_disc(void);
        //单位圆环（主半径 1、次半径 0.08，位于 XZ 平面）
        SilverEngine::Mesh_Handle mesh_torus(void);
        //单位地面（1 × 1 的 XZ 细分网格，中心在原点）
        SilverEngine::Mesh_Handle mesh_ground(void);
        //单位叶片（底边沿 X 宽 1、高 1 的三角面，根部在原点，面向 +Z）
        SilverEngine::Mesh_Handle mesh_blade(void);
        //单位四边形（XY 平面，宽高 1，中心在原点，法线 +Z）
        SilverEngine::Mesh_Handle mesh_quad(void);

        //按颜色与混合档取材质（缓存；depth_write 关闭时只写颜色）
        //toon_override=true 时启用材质级卡通着色覆盖（仅影响当前材质）
        SilverEngine::Material_Handle material_get(const Color& color, bool additive = false,
                bool depth_write = true, float emissive = 0.0f, bool double_sided = false,
                bool toon_override = false, float toon_steps = 0.0f,
                float toon_rim = 0.0f, float toon_specular = 0.0f,
                const float toon_shadow_tint[3] = nullptr);

        //登记单个网格绘制（transform 为列主序 16 浮点，nullptr 表示单位矩阵）
        void draw(SilverEngine::Mesh_Handle mesh, SilverEngine::Material_Handle material, const float* transform);
        //登记实例化绘制（transforms 为 count × 16 浮点连续存储）
        void draw_instanced(SilverEngine::Mesh_Handle mesh, SilverEngine::Material_Handle material,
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
        // 五、原生界面
        //========================================================================

        //取原生 UI 上下文（未初始化返回 nullptr）
        SilverEngine::Ui_Context* ui_context(void);
        //设计单位换算为像素（按当前界面缩放）
        float ui_pixels(float design);
        /*
        按像素高度取字体句柄（内部按 2 像素量化并缓存；未初始化或加载失败返回 0）
        界面控件按此句柄设置 text_font，保证不同窗口尺寸下字号与像素一致。
        */
        uint64_t ui_font_pixel(float pixel_height);
        /*
        首帧界面分层预留：首次调用时返回真
        返回真时调用方应立即构建常驻交互层（设置 / 升级面板），随后调用 ui_layers_end。
        预留槽位保证常驻控件始终绘制在逐帧重建的 HUD 之上。
        */
        bool ui_layers_begin(void);
        //结束界面分层预留（释放预留槽位）
        void ui_layers_end(void);
        //开始一帧界面构建（销毁上一帧创建的 HUD 节点）
        void ui_frame_begin(void);

        //========================================================================
        // 六、界面绘制辅助（设计单位 → 像素；每帧重建为原生 UI 节点）
        //========================================================================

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
        //水平渐变矩形（左色 → 右色；按等宽条带近似）
        void ui_rect_gradient_h(float x, float y, float width, float height,
                const Color& left, const Color& right);
        //垂直渐变矩形（上色 → 下色；按等高条带近似）
        void ui_rect_gradient_v(float x, float y, float width, float height,
                const Color& top, const Color& bottom);
}

#endif
