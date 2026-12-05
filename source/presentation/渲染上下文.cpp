#include "渲染上下文.h"
#include "配色.h"
#include "../foundation/设置数据.h"
#include "../foundation/界面文案.h"

//Vulkan / SDL3 只在本实现文件内出现
#include <SDL3/SDL.h>
#include <filesystem>
//渲染层输入聚合器（帧快照的读取入口）
#include "Engine/EngineRenderer/src/render/Input/输入聚合.h"

/*
渲染上下文实现
<1>渲染器是进程内唯一实例，故以文件级静态状态持有
<2>界面层统一走引擎原生 UI：每帧重建 HUD 节点，常驻交互层只构建一次
<3>输入直接读取渲染层自持的帧输入快照，键位编码与 SDL 扫描码一致
*/

using namespace Stardust_Barrage;
using namespace Stardust_Barrage::render_ctx;

namespace
{
        //渲染器实例（构造不创建 GPU 资源）
        SilverEngine::Renderer g_renderer;
        //是否已初始化
        bool g_ready = false;

        //上一帧间隔（秒）
        float g_dt = 0.0f;
        //最近一帧主机耗时（毫秒）
        float g_frame_ms = 0.0f;
        //上一帧时刻
        std::chrono::steady_clock::time_point g_last_time{};

        //本帧创建的 HUD 节点（下一帧开始时统一销毁）
        std::vector<SilverEngine::Ui_Handle> g_hud_nodes;
        //界面分层预留节点（首次构建常驻交互层时临时占用低位槽）
        std::vector<SilverEngine::Ui_Handle> g_layer_reserve;
        //常驻交互层是否已完成预留
        bool g_layers_reserved = false;
        //HUD 层预留槽位数（须覆盖单帧 HUD 节点峰值）
        constexpr std::size_t hud_layer_capacity = 3072;

        //像素高度 → 字体句柄（字号按 2 像素量化，避免连续字号撑爆图集）
        std::unordered_map<int, uint64_t> g_font_handles;

        //收集候选中文字体路径
        std::vector<std::string> font_candidates(void)
        {
                std::vector<std::string> candidates;
                std::string directory;
                if (const char* windir = std::getenv("WINDIR"))
                        directory = std::string(windir) + "/Fonts/";
                else
                        directory = "C:/Windows/Fonts/";

                candidates.push_back(directory + "msyh.ttc");    //微软雅黑
                candidates.push_back(directory + "msyhbd.ttc");  //微软雅黑 Bold
                candidates.push_back(directory + "Deng.ttf");    //等线
                candidates.push_back(directory + "simhei.ttf");  //黑体
                candidates.push_back(directory + "simsun.ttc");  //宋体
                return candidates;
        }

        //业务颜色转原生 UI 颜色
        SilverEngine::Ui_Color ui_color_of(const Color& color)
        {
                SilverEngine::Ui_Color out{};
                out.r = static_cast<float>(color.r) / 255.0f;
                out.g = static_cast<float>(color.g) / 255.0f;
                out.b = static_cast<float>(color.b) / 255.0f;
                out.a = static_cast<float>(color.a) / 255.0f;
                return out;
        }

        //字号量化（钳到 [8, 96] 并取 2 的倍数）
        int font_pixel_quantize(float pixel_height)
        {
                //非正值视为无效字号
                if (!(pixel_height > 0.0f))
                        return 0;
                int pixel = static_cast<int>(pixel_height + 0.5f);
                //下限与上限
                if (pixel < 8)
                        pixel = 8;
                if (pixel > 96)
                        pixel = 96;
                //量化到 2 的倍数
                pixel = (pixel + 1) / 2 * 2;
                return pixel;
        }

        //按像素高度取字体句柄（惰性加载并缓存；失败缓存 0 避免反复尝试）
        uint64_t font_pixel_get(float pixel_height)
        {
                const int pixel = font_pixel_quantize(pixel_height);
                //无效字号直接返回
                if (pixel <= 0)
                        return 0;
                //命中缓存
                const auto found = g_font_handles.find(pixel);
                if (found != g_font_handles.end())
                        return found->second;

                uint64_t handle = 0;
                for (const std::string& path : font_candidates())
                {
                        std::error_code error;
                        //若字体文件不存在则试下一个
                        if (!std::filesystem::is_regular_file(std::filesystem::path(path), error))
                                continue;
                        //加载成功即采用
                        if (g_renderer.ui().font_load_file(handle, path,
                                static_cast<uint32_t>(pixel)) && handle != 0)
                                break;
                        handle = 0;
                }
                g_font_handles.emplace(pixel, handle);
                return handle;
        }

        //追加一个 HUD 面板（像素矩形；不参与命中测试）
        SilverEngine::Ui_Handle hud_panel_add(float x, float y, float width, float height,
                float radius, float border, const Color& fill, const Color* line)
        {
                SilverEngine::Ui_Context* ui = render_ctx::ui_context();
                //未初始化或尺寸非正则忽略
                if (ui == nullptr || !(width > 0.0f) || !(height > 0.0f))
                        return 0;
                const SilverEngine::Ui_Handle handle = ui->panel_create(ui->root_get(),
                        SilverEngine::Ui_Rect{ x, y, width, height }, ui_color_of(fill));
                if (handle == 0)
                        return 0;
                //HUD 面板只做视觉，不参与命中
                ui->enabled_set(handle, false);
                //圆角
                if (radius > 0.0f)
                        ui->corner_radius_set(handle, radius);
                //描边
                if (border > 0.0f && line != nullptr)
                        ui->border_set(handle, border, ui_color_of(*line));
                g_hud_nodes.push_back(handle);
                return handle;
        }

        //追加一个纯色矩形（像素）
        void hud_rect_add(float x, float y, float width, float height, const Color& color)
        {
                //完全透明不产生节点
                if (color.a == 0)
                        return;
                hud_panel_add(x, y, width, height, 0.0f, 0.0f, color, nullptr);
        }

        //追加一个文本标签（像素位置；width 为标签矩形宽，height 为可用行高）
        void hud_label_add(const char* text, float x, float y, float width, float pixel_height,
                const Color& color, SilverEngine::Ui_Align align)
        {
                SilverEngine::Ui_Context* ui = render_ctx::ui_context();
                //未初始化或空文本忽略
                if (ui == nullptr || text == nullptr || text[0] == '\0')
                        return;
                const SilverEngine::Ui_Handle handle = ui->label_create(ui->root_get(),
                        SilverEngine::Ui_Rect{ x, y, width + 2.0f, pixel_height + 6.0f },
                        text, ui_color_of(color));
                if (handle == 0)
                        return;
                //控件专用字体、顶端对齐与水平对齐
                ui->text_font_set(handle, font_pixel_get(pixel_height));
                ui->text_layout_set(handle, false, 0.0f, SilverEngine::Ui_Align::Start);
                ui->text_halign_set(handle, align);
                g_hud_nodes.push_back(handle);
        }

        //取渲染层帧输入快照（未初始化返回空）
        const SilverEngine::Input_Frame* input_frame(void)
        {
                SilverEngine::Input_Aggregator* aggregator = g_renderer.ui().input_aggregator();
                //未接入输入时返回空
                if (aggregator == nullptr)
                        return nullptr;
                return &aggregator->frame_get();
        }

        //鼠标键下标（SDL 按键 1..5 → 快照下标 0..4）
        int mouse_button_index(uint8_t button)
        {
                int index = static_cast<int>(button) - 1;
                if (index < 0)
                        index = 0;
                if (index >= static_cast<int>(SilverEngine::INPUT_MOUSE_BUTTON_COUNT))
                        index = static_cast<int>(SilverEngine::INPUT_MOUSE_BUTTON_COUNT) - 1;
                return index;
        }
        void initial_window_size(uint32_t& out_width, uint32_t& out_height)
        {
                out_width = 1280;
                out_height = 720;

                const config::window_setting& window = config::get().window;
                int index = window.resolution_index;
                if (index < 0 || index >= config::resolution_count)
                        index = 0;
                const config::resolution_entry& entry = config::resolution_table[index];

                //显式档位直接采用
                if (entry.width > 0 && entry.height > 0)
                {
                        out_width = static_cast<uint32_t>(entry.width);
                        out_height = static_cast<uint32_t>(entry.height);
                        return;
                }

                //自动档：取主显示器可用范围的四分之三
                SDL_DisplayID display = SDL_GetPrimaryDisplay();
                SDL_Rect usable{};
                if (SDL_GetDisplayUsableBounds(display, &usable))
                {
                        out_width = static_cast<uint32_t>(usable.w * 0.75f);
                        out_height = static_cast<uint32_t>(usable.h * 0.75f);
                }

                //夹到最小尺寸
                if (out_width < static_cast<uint32_t>(setting::window_min_width))
                        out_width = static_cast<uint32_t>(setting::window_min_width);
                if (out_height < static_cast<uint32_t>(setting::window_min_height))
                        out_height = static_cast<uint32_t>(setting::window_min_height);
        }

        //网格句柄缓存
        SilverEngine::Mesh_Handle g_mesh_cube = 0;
        SilverEngine::Mesh_Handle g_mesh_sphere = 0;
        SilverEngine::Mesh_Handle g_mesh_cylinder = 0;
        SilverEngine::Mesh_Handle g_mesh_cone = 0;
        SilverEngine::Mesh_Handle g_mesh_octahedron = 0;
        SilverEngine::Mesh_Handle g_mesh_disc = 0;
        SilverEngine::Mesh_Handle g_mesh_torus = 0;
        SilverEngine::Mesh_Handle g_mesh_ground = 0;
        SilverEngine::Mesh_Handle g_mesh_blade = 0;
        SilverEngine::Mesh_Handle g_mesh_quad = 0;

        //按三角形构造单位八面体网格（赤道半径 1，上下尖点 ±1）
        SilverEngine::Mesh_Data build_octahedron(void)
        {
                SilverEngine::Mesh_Data data;
                //6 个唯一顶点：上下尖点 + 赤道四点
                data.vertices = {
                        { { 0.0f, 1.0f, 0.0f }, { 0.5f, 0.0f }, { 0.0f, 1.0f, 0.0f } },
                        { { 0.0f, -1.0f, 0.0f }, { 0.5f, 1.0f }, { 0.0f, -1.0f, 0.0f } },
                        { { 1.0f, 0.0f, 0.0f }, { 1.0f, 0.5f }, { 1.0f, 0.0f, 0.0f } },
                        { { 0.0f, 0.0f, 1.0f }, { 0.0f, 0.5f }, { 0.0f, 0.0f, 1.0f } },
                        { { -1.0f, 0.0f, 0.0f }, { 0.0f, 0.5f }, { -1.0f, 0.0f, 0.0f } },
                        { { 0.0f, 0.0f, -1.0f }, { 1.0f, 0.5f }, { 0.0f, 0.0f, -1.0f } },
                };
                //上四面：尖点 → 下一赤道点 → 本赤道点（外向绕序）
                for (uint32_t equator = 0; equator < 4; ++equator)
                {
                        const uint32_t next = (equator + 1) % 4;
                        data.indices.push_back(0);
                        data.indices.push_back(2 + next);
                        data.indices.push_back(2 + equator);
                }
                //下四面：底点 → 本赤道点 → 下一赤道点
                for (uint32_t equator = 0; equator < 4; ++equator)
                {
                        const uint32_t next = (equator + 1) % 4;
                        data.indices.push_back(1);
                        data.indices.push_back(2 + equator);
                        data.indices.push_back(2 + next);
                }
                return data;
        }

        //单位叶片（底边宽 1、高 1 的三角面，根部在原点，面向 +Z）
        SilverEngine::Mesh_Data build_blade(void)
        {
                SilverEngine::Mesh_Data data;
                data.vertices = {
                        { { -0.5f, 0.0f, 0.0f }, { 0.0f, 1.0f }, { 0.0f, 0.0f, 1.0f } },
                        { { 0.5f, 0.0f, 0.0f }, { 1.0f, 1.0f }, { 0.0f, 0.0f, 1.0f } },
                        { { 0.0f, 1.0f, 0.0f }, { 0.5f, 0.0f }, { 0.0f, 0.0f, 1.0f } },
                };
                data.indices = { 0, 1, 2 };
                return data;
        }

        //材质缓存键
        struct material_key
        {
                //颜色（RGBA）
                uint32_t color = 0;
                //混合档（0 不透明 / 1 alpha / 2 加法）
                uint8_t blend = 0;
                //是否写深度
                bool depth_write = true;
                //是否双面
                bool double_sided = false;
                //自发光（按百分之一精度区分）
                uint16_t emissive = 0;
                //卡通着色覆盖
                bool toon_override = false;
                uint8_t toon_steps = 0;
                uint8_t toon_rim = 0;
                uint8_t toon_specular = 0;
                uint8_t toon_shadow_tint_r = 0;
                uint8_t toon_shadow_tint_g = 0;
                uint8_t toon_shadow_tint_b = 0;

                //相等比较
                bool operator==(const material_key& other) const
                {
                        return color == other.color && blend == other.blend
                                && depth_write == other.depth_write
                                && double_sided == other.double_sided
                                && emissive == other.emissive
                                && toon_override == other.toon_override
                                && toon_steps == other.toon_steps
                                && toon_rim == other.toon_rim
                                && toon_specular == other.toon_specular
                                && toon_shadow_tint_r == other.toon_shadow_tint_r
                                && toon_shadow_tint_g == other.toon_shadow_tint_g
                                && toon_shadow_tint_b == other.toon_shadow_tint_b;
                }
        };

        //材质缓存键哈希
        struct material_key_hash
        {
                //哈希计算
                std::size_t operator()(const material_key& key) const
                {
                        std::size_t value = key.color;
                        value = value * 131u + key.blend;
                        value = value * 131u + static_cast<std::size_t>(key.depth_write);
                        value = value * 131u + static_cast<std::size_t>(key.double_sided);
                        value = value * 131u + key.emissive;
                        value = value * 131u + static_cast<std::size_t>(key.toon_override);
                        value = value * 131u + key.toon_steps;
                        value = value * 131u + key.toon_rim;
                        value = value * 131u + key.toon_specular;
                        value = value * 131u + key.toon_shadow_tint_r;
                        value = value * 131u + key.toon_shadow_tint_g;
                        value = value * 131u + key.toon_shadow_tint_b;
                        return value;
                }
        };

        //材质缓存
        std::unordered_map<material_key, SilverEngine::Material_Handle, material_key_hash> g_materials;

        //后处理链：渲染目标（2 个）+ 后处理管线句柄
        uint64_t g_render_target_a = 0;
        uint64_t g_render_target_b = 0;
        std::vector<uint64_t> g_post_pipelines;

        //场景数据静态副本（运行期点光源更新时整包回灌）
        SilverEngine::Camera_Data g_camera{};
        SilverEngine::Light_Data g_light{};
        SilverEngine::Fog_Data g_fog{};
}

//============================================================================
// 生命周期
//============================================================================

bool render_ctx::init(void)
{
        //若已初始化则直接返回
        if (g_ready)
                return true;

        //初始窗口尺寸与标题
        uint32_t width = 1280;
        uint32_t height = 720;
        initial_window_size(width, height);

        //渲染器配置
        SilverEngine::Renderer_Config renderer_config{};
        renderer_config.width = width;
        renderer_config.height = height;
        renderer_config.title = "星屑弹幕";
        renderer_config.frame_overlap = 2;
        renderer_config.vsync = true;
        renderer_config.validation = false;
        renderer_config.hidden = false;
        renderer_config.msaa_samples = 4;
        renderer_config.instance_capacity = 4096;
        renderer_config.static_batching = true;

        //初始化渲染器
        if (!g_renderer.init(renderer_config))
                return false;

        //原生 UI 上下文（渲染器初始化时已建立根节点）
        SilverEngine::Ui_Context* ui = g_renderer.ui().ui_context();
        if (ui == nullptr)
        {
                g_renderer.shutdown();
                return false;
        }

        //全局字体取基准小字号（控件各自按需覆盖 text_font）
        const float base_pixel = 16.0f * static_cast<float>(height)
                / static_cast<float>(setting::design_height);
        const uint64_t base_font = font_pixel_get(base_pixel);
        if (base_font != 0)
                ui->font_set(base_font);
        else
                std::printf("[渲染上下文] 警告：未找到中文字体，界面中文可能无法显示。\n");

        //场景基调：晴朗白天（蓝天空 + 中性阳光 + 冷色天光补光 + 淡蓝薄雾）
        g_camera.position[0] = 0.0f;
        g_camera.position[1] = 900.0f;
        g_camera.position[2] = 700.0f;
        g_camera.target[0] = 0.0f;
        g_camera.target[2] = 0.0f;
        g_camera.fov = setting::camera_fov_deg * 0.017453292f;
        g_camera.near_plane = 1.0f;
        g_camera.far_plane = 4000.0f;
        g_camera.clear_color[0] = palette::sky_color[0];
        g_camera.clear_color[1] = palette::sky_color[1];
        g_camera.clear_color[2] = palette::sky_color[2];
        g_camera.clear_color[3] = 1.0f;

        //主方向光：正午阳光，中性白略偏暖
        g_light.direction[0] = -0.35f;
        g_light.direction[1] = -1.0f;
        g_light.direction[2] = -0.45f;
        g_light.color[0] = palette::sun_color[0];
        g_light.color[1] = palette::sun_color[1];
        g_light.color[2] = palette::sun_color[2];
        g_light.intensity = 0.70f;
        g_light.ambient = 0.10f;
        //镜面高光（适度提亮，不做金属化）
        g_light.specular_intensity = 0.15f;
        g_light.specular_shininess = 20.0f;
        g_light.directional_specular = 0.7f;
        //补光：天光蓝从背光侧打来，暗部偏冷不死黑
        g_light.fill_direction[0] = 0.4f;
        g_light.fill_direction[1] = -0.5f;
        g_light.fill_direction[2] = 0.7f;
        g_light.fill_color[0] = palette::fill_color[0];
        g_light.fill_color[1] = palette::fill_color[1];
        g_light.fill_color[2] = palette::fill_color[2];
        g_light.fill_intensity = 0.10f;
        g_light.fill_specular = 0.3f;
        //半球环境光：天空冷蓝 ↔ 地面土色 渐变（保住地面固有色）
        g_light.ambient_color[0] = palette::ambient_sky[0];
        g_light.ambient_color[1] = palette::ambient_sky[1];
        g_light.ambient_color[2] = palette::ambient_sky[2];
        g_light.ambient_ground[0] = palette::ambient_ground[0];
        g_light.ambient_ground[1] = palette::ambient_ground[1];
        g_light.ambient_ground[2] = palette::ambient_ground[2];
        g_light.ambient_hemisphere = 0.10f;
        //方向光阴影：双级级联（暖阳阴影柔和，不死黑）
        g_light.shadow_enabled = 1;
        g_light.shadow_bias = 0.008f;
        g_light.shadow_softness = 0.45f;
        g_light.shadow_strength = 0.62f;
        g_light.shadow_resolution = 1024;
        /*
        点光源三盏（运行期位置由 render_ctx::point_light_update 跟进）：
        [0] 玩家跟随光（中性暖白，只做体积提亮，不为地面染色）
        [1] 首领跟随光（红橙，危险氛围；无首领时停在场景中心上方）
        [2] 场景补光（冷白，照亮画面暗角）
        */
        g_light.point_count = 3;
        g_light.point_position[0][0] = 0.0f;
        g_light.point_position[0][1] = 40.0f;
        g_light.point_position[0][2] = 0.0f;
        g_light.point_color[0][0] = 1.00f;
        g_light.point_color[0][1] = 0.95f;
        g_light.point_color[0][2] = 0.86f;
        g_light.point_radius[0] = 140.0f;
        g_light.point_intensity[0] = 0.55f;
        g_light.point_attenuation[0] = 1;
        g_light.point_specular[0] = 0.6f;
        g_light.point_shininess[0] = 32.0f;
        g_light.point_position[1][0] = 0.0f;
        g_light.point_position[1][1] = 90.0f;
        g_light.point_position[1][2] = 0.0f;
        g_light.point_color[1][0] = 1.00f;
        g_light.point_color[1][1] = 0.70f;
        g_light.point_color[1][2] = 0.60f;
        g_light.point_radius[1] = 220.0f;
        g_light.point_intensity[1] = 0.65f;
        g_light.point_attenuation[1] = 1;
        g_light.point_specular[1] = 0.5f;
        g_light.point_shininess[1] = 32.0f;
        g_light.point_position[2][0] = -160.0f;
        g_light.point_position[2][1] = 70.0f;
        g_light.point_position[2][2] = -120.0f;
        g_light.point_color[2][0] = 0.86f;
        g_light.point_color[2][1] = 0.91f;
        g_light.point_color[2][2] = 1.00f;
        g_light.point_radius[2] = 200.0f;
        g_light.point_intensity[2] = 0.35f;
        g_light.point_attenuation[2] = 1;
        g_light.point_specular[2] = 0.4f;
        g_light.point_shininess[2] = 32.0f;

        g_fog.color[0] = palette::fog_color[0];
        g_fog.color[1] = palette::fog_color[1];
        g_fog.color[2] = palette::fog_color[2];
        g_fog.density = 0.0f;

        g_renderer.scene().scene_apply(g_camera, g_light, g_fog);
        //PBR：全局开启，粗糙度适中、金属度弱量让宝石类显金属
        g_renderer.scene().pbr_enable_set(true);
        g_renderer.scene().pbr_roughness_set(0.50f);
        g_renderer.scene().pbr_metallic_set(0.18f);
        g_renderer.scene().shadow_enable_set(true);
        g_renderer.scene().shadow_cascade_set(2, 3.0f, 600.0f);
        g_renderer.scene().shadow_bias_set(0.010f);
        g_renderer.scene().shadow_softness_set(0.45f);
        g_renderer.scene().shadow_strength_set(0.62f);
        //阴影用双级级联（光源跟相机走），单级 shadow_range_set 不再生效

        //距离雾：关闭（雾会让整个画面发灰，本作不需要纵深雾化）
        g_renderer.scene().fog_exp2_set(g_fog.color, 0.0f, 400.0f);
        //反向外扩描边：中性深灰 1.2‰ 宽（卡通描边，不染暖色）
        const float outline_color[3] = { palette::outline_color[0],
                palette::outline_color[1], palette::outline_color[2] };
        g_renderer.scene().outline_set(0.012f, outline_color);
        //Bloom 泛光参数（阈值高、强度收敛，只让真发光体起辉）
        g_renderer.device().bloom_param_set(1.00f, 0.10f, 0.40f);

        //后处理链：创建 2 个离屏渲染目标 + 加载 4 级后处理管线
        //链序：亮度阈值(Bloom提取) → 泛光叠加 → 色调映射(HDR→LDR) → 暗角柔化
        uint32_t rt_w = 1280;
        uint32_t rt_h = 720;
        if (!g_renderer.resource().render_target_create(g_render_target_a, rt_w, rt_h))
                return false;
        if (!g_renderer.resource().render_target_create(g_render_target_b, rt_w, rt_h))
        {
                g_renderer.resource().render_target_destroy(g_render_target_a);
                g_render_target_a = 0;
                return false;
        }
        //加载每级后处理管线（共用 后处理.vert，Opaque 覆盖全屏）
        auto load_post = [&](const std::string& frag) -> uint64_t {
                uint64_t h = 0;
                g_renderer.resource().pipeline_load(h, "后处理.vert.spv", frag, SilverEngine::Blend_Mode::Opaque);
                return h;
        };
        g_post_pipelines.push_back(load_post("亮度阈值.frag.spv"));
        g_post_pipelines.push_back(load_post("泛光叠加.frag.spv"));
        g_post_pipelines.push_back(load_post("色调映射.frag.spv"));
        g_post_pipelines.push_back(load_post("暗角.frag.spv"));
        //设置链
        uint64_t targets[2] = { g_render_target_a, g_render_target_b };
        g_renderer.device().render_target_present_chain_set(targets, 2);
        g_renderer.device().post_chain_set(g_post_pipelines.data(), static_cast<uint32_t>(g_post_pipelines.size()));

        //全屏设置（窗口已创建，非全屏时再按档位设尺寸）
        //此处临时置就绪标记，使 apply_window 不被前置检查拦下（失败路径均已提前返回）
        g_ready = true;
        apply_window();

        //计时起点
        g_last_time = std::chrono::steady_clock::now();
        g_dt = 0.0f;
        return true;
}

void render_ctx::shutdown(void)
{
        //未初始化则忽略
        if (!g_ready)
                return;

        //先等尽在途帧，再销毁渲染器
        g_renderer.frame_wait_idle();

        //清空逐帧 HUD 节点记录与字体缓存（节点随渲染器销毁）
        g_hud_nodes.clear();
        g_layer_reserve.clear();
        g_layers_reserved = false;
        g_font_handles.clear();

        g_materials.clear();
        g_mesh_cube = 0;
        g_mesh_sphere = 0;
        g_mesh_cylinder = 0;
        g_mesh_cone = 0;
        g_mesh_octahedron = 0;
        g_mesh_disc = 0;
        g_mesh_torus = 0;
        g_mesh_ground = 0;
        g_mesh_blade = 0;
        g_mesh_quad = 0;

        //销毁后处理链资源（先清链，再依次销毁管线与渲染目标）
        g_renderer.device().post_chain_set(nullptr, 0);
        g_renderer.device().render_target_present_chain_set(nullptr, 0);
        for (auto pipe : g_post_pipelines)
                g_renderer.resource().pipeline_unload(pipe);
        g_post_pipelines.clear();
        if (g_render_target_a) { g_renderer.resource().render_target_destroy(g_render_target_a); g_render_target_a = 0; }
        if (g_render_target_b) { g_renderer.resource().render_target_destroy(g_render_target_b); g_render_target_b = 0; }

        g_renderer.shutdown();
        g_ready = false;
}

SilverEngine::Renderer* render_ctx::renderer(void)
{
        //未初始化返回空
        return g_ready ? &g_renderer : nullptr;
}

bool render_ctx::frame(void)
{
        //未初始化视为失败
        if (!g_ready)
                return false;

        //帧间隔（限制上限，避免卡顿后瞬移）
        const std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now();
        g_dt = std::chrono::duration<float>(now - g_last_time).count();
        if (g_dt > 0.1f)
                g_dt = 0.1f;
        g_last_time = now;

        //推进渲染器（事件泵 → 取图像 → 录制 → 提交 → 呈现）
        if (!g_renderer.frame_render())
                return false;
        g_frame_ms = static_cast<float>(g_renderer.frame_stats_get().frame_ms);

        //帧率上限（与垂直同步互为兜底）
        const int fps_limit = config::get().render.fps_limit;
        if (fps_limit > 0)
        {
                const std::chrono::steady_clock::time_point finished = std::chrono::steady_clock::now();
                const float elapsed = std::chrono::duration<float>(finished - g_last_time).count();
                const float target = 1.0f / static_cast<float>(fps_limit);
                if (elapsed < target)
                        std::this_thread::sleep_for(std::chrono::duration<float>(target - elapsed));
        }

        return true;
}

bool render_ctx::close_requested(void)
{
        //未初始化视为关闭
        return g_ready ? g_renderer.close_requested() : true;
}

float render_ctx::dt(void)
{
        return g_dt;
}

int render_ctx::width(void)
{
        //未初始化返回设计宽
        return g_ready ? static_cast<int>(g_renderer.device().extent_width()) : setting::design_width;
}

int render_ctx::height(void)
{
        //未初始化返回设计高
        return g_ready ? static_cast<int>(g_renderer.device().extent_height()) : setting::design_height;
}

float render_ctx::scale(void)
{
        return static_cast<float>(height()) / static_cast<float>(setting::design_height);
}

void render_ctx::apply_window(void)
{
        //未初始化则忽略
        if (!g_ready)
                return;
        const config::window_setting& window = config::get().window;

        //全屏状态对齐
        g_renderer.device().window_fullscreen_set(window.fullscreen);

        //非全屏时套用分辨率档位
        if (!window.fullscreen)
        {
                uint32_t width = 1280;
                uint32_t height = 720;
                initial_window_size(width, height);
                g_renderer.device().window_size_set(width, height);
        }
}

void render_ctx::point_light_update(int index, float x, float y, float z)
{
        //未初始化或索引越界则忽略
        if (!g_ready || index < 0 || index >= g_light.point_count)
                return;

        //更新目标点光源位置并整包回灌场景数据
        g_light.point_position[index][0] = x;
        g_light.point_position[index][1] = y;
        g_light.point_position[index][2] = z;
        g_renderer.scene().scene_apply(g_camera, g_light, g_fog);
}

//============================================================================
// 输入（渲染层帧快照）
//============================================================================

bool render_ctx::key_down(SDL_Scancode scancode)
{
        const SilverEngine::Input_Frame* frame = input_frame();
        //未接入输入视为未按住
        if (frame == nullptr)
                return false;
        return frame->key_held(static_cast<uint32_t>(scancode));
}

bool render_ctx::key_pressed(SDL_Scancode scancode)
{
        const SilverEngine::Input_Frame* frame = input_frame();
        //未接入输入视为无按下沿
        if (frame == nullptr)
                return false;
        return frame->key_pressed_check(static_cast<uint32_t>(scancode));
}

bool render_ctx::mouse_down(uint8_t button)
{
        const SilverEngine::Input_Frame* frame = input_frame();
        //未接入输入视为未按住
        if (frame == nullptr)
                return false;
        return frame->pointer.button_down[mouse_button_index(button)];
}

bool render_ctx::mouse_pressed(uint8_t button)
{
        const SilverEngine::Input_Frame* frame = input_frame();
        //未接入输入视为无按下沿
        if (frame == nullptr)
                return false;
        return frame->pointer.button_pressed[mouse_button_index(button)];
}

float render_ctx::mouse_x(void)
{
        const SilverEngine::Input_Frame* frame = input_frame();
        return frame != nullptr ? frame->pointer.x : 0.0f;
}

float render_ctx::mouse_y(void)
{
        const SilverEngine::Input_Frame* frame = input_frame();
        return frame != nullptr ? frame->pointer.y : 0.0f;
}

//============================================================================
// 资源缓存
//============================================================================

SilverEngine::Mesh_Handle render_ctx::mesh_cube(void)
{
        //惰性加载
        if (g_mesh_cube == 0 && g_ready)
                g_renderer.resource().mesh_cube_load(g_mesh_cube, 1.0f);
        return g_mesh_cube;
}

SilverEngine::Mesh_Handle render_ctx::mesh_sphere(void)
{
        if (g_mesh_sphere == 0 && g_ready)
                g_renderer.resource().mesh_sphere_load(g_mesh_sphere, 1.0f, 24, 16);
        return g_mesh_sphere;
}

SilverEngine::Mesh_Handle render_ctx::mesh_cylinder(void)
{
        if (g_mesh_cylinder == 0 && g_ready)
                g_renderer.resource().mesh_cylinder_load(g_mesh_cylinder, 1.0f, 1.0f, 20);
        return g_mesh_cylinder;
}

SilverEngine::Mesh_Handle render_ctx::mesh_cone(void)
{
        if (g_mesh_cone == 0 && g_ready)
                g_renderer.resource().mesh_cone_load(g_mesh_cone, 1.0f, 1.0f, 20);
        return g_mesh_cone;
}

SilverEngine::Mesh_Handle render_ctx::mesh_octahedron(void)
{
        if (g_mesh_octahedron == 0 && g_ready)
                g_renderer.resource().mesh_load(g_mesh_octahedron, build_octahedron());
        return g_mesh_octahedron;
}

SilverEngine::Mesh_Handle render_ctx::mesh_disc(void)
{
        if (g_mesh_disc == 0 && g_ready)
                g_renderer.resource().mesh_disc_load(g_mesh_disc, 1.0f, 32);
        return g_mesh_disc;
}

SilverEngine::Mesh_Handle render_ctx::mesh_torus(void)
{
        if (g_mesh_torus == 0 && g_ready)
                g_renderer.resource().mesh_torus_load(g_mesh_torus, 1.0f, 0.08f, 32, 8);
        return g_mesh_torus;
}

SilverEngine::Mesh_Handle render_ctx::mesh_ground(void)
{
        if (g_mesh_ground == 0 && g_ready)
                g_renderer.resource().mesh_ground_grid_load(g_mesh_ground, 1.0f, 1.0f, 8, 8);
        return g_mesh_ground;
}

SilverEngine::Mesh_Handle render_ctx::mesh_blade(void)
{
        if (g_mesh_blade == 0 && g_ready)
                g_renderer.resource().mesh_load(g_mesh_blade, build_blade());
        return g_mesh_blade;
}

SilverEngine::Mesh_Handle render_ctx::mesh_quad(void)
{
        if (g_mesh_quad == 0 && g_ready)
                g_renderer.resource().mesh_plane_load(g_mesh_quad, 1.0f, 1.0f);
        return g_mesh_quad;
}

SilverEngine::Material_Handle render_ctx::material_get(const Color& color, bool additive,
        bool depth_write, float emissive, bool double_sided,
        bool toon_override, float toon_steps, float toon_rim, float toon_specular,
        const float toon_shadow_tint[3])
{
        //未初始化返回 0
        if (!g_ready)
                return 0;

        //缓存键
        material_key key;
        //alpha 量化到 16 级，避免逐帧变化的淡出值把材质缓存无限撑大
        //（255 必须保持 255，否则全不透明材质会被误判成 Alpha 混合档）
        unsigned char quantized_alpha = (color.a >= 240u)
                ? 255u
                : static_cast<unsigned char>((color.a / 16u) * 16u);
        if (color.a > 0 && quantized_alpha == 0)
                quantized_alpha = 16;
        const Color adjusted{ color.r, color.g, color.b, quantized_alpha };

        /*
        默认卡通着色：
        不透明、非加法的材质若调用方未显式指定 toon 参数，则统一启用三色阶卡通着色
        （描边光 + 弱高光）。表现层大量实体部件都是这种材质，
        若逐个调用点传参，既啰嗦又容易漏，故在材质封装层做统一默认值。
        加法光晕与半透明批次保持原样（它们本就是发光叠加，不需要色阶）
        */
        //双面薄片（草叶 / 花瓣）不参与自动卡通：薄片边缘光会整片发白
        if (!additive && !double_sided && adjusted.a >= 255u && !toon_override)
        {
                toon_override = true;
                if (toon_steps <= 0.0f)
                        toon_steps = 3.0f;
                if (toon_rim <= 0.0f)
                        toon_rim = 0.08f;
                if (toon_specular <= 0.0f)
                        toon_specular = 0.04f;
        }

        key.color = (static_cast<uint32_t>(adjusted.r) << 24)
                | (static_cast<uint32_t>(adjusted.g) << 16)
                | (static_cast<uint32_t>(adjusted.b) << 8)
                | static_cast<uint32_t>(adjusted.a);
        key.blend = additive ? 2 : (adjusted.a < 255 ? 1 : 0);
        key.depth_write = depth_write;
        key.double_sided = double_sided;
        key.emissive = static_cast<uint16_t>(emissive * 100.0f);
        //卡通着色参数（量化到 uint8 存储）
        key.toon_override = toon_override;
        key.toon_steps = static_cast<uint8_t>(toon_steps * 32.0f);
        key.toon_rim = static_cast<uint8_t>(toon_rim * 255.0f);
        key.toon_specular = static_cast<uint8_t>(toon_specular * 255.0f);
        //暗部色调：无传入时用恒等 1,1,1
        float tint_r = 1.0f, tint_g = 1.0f, tint_b = 1.0f;
        if (toon_shadow_tint != nullptr)
        {
                tint_r = toon_shadow_tint[0];
                tint_g = toon_shadow_tint[1];
                tint_b = toon_shadow_tint[2];
        }
        key.toon_shadow_tint_r = static_cast<uint8_t>(tint_r * 255.0f);
        key.toon_shadow_tint_g = static_cast<uint8_t>(tint_g * 255.0f);
        key.toon_shadow_tint_b = static_cast<uint8_t>(tint_b * 255.0f);

        //命中缓存直接返回
        const auto found = g_materials.find(key);
        if (found != g_materials.end())
                return found->second;

        //登记材质
        float rgba[4];
        color_to_rgba(adjusted, rgba);

        SilverEngine::Material_Data data{};
        data.blend = additive ? SilverEngine::Blend_Mode::Additive
                : (adjusted.a < 255 ? SilverEngine::Blend_Mode::Alpha : SilverEngine::Blend_Mode::Opaque);
        data.tint_override = true;
        if (additive)
        {
                /*
                加法混合档只累加 RGB、忽略源 alpha：
                若把淡出值留在 alpha 通道，RGB 仍是满亮度，光晕/光环会变成实心白斑。
                故这里把 alpha 预乘进 RGB，并把 tint alpha 固定为 1。
                */
                data.tint[0] = rgba[0] * rgba[3];
                data.tint[1] = rgba[1] * rgba[3];
                data.tint[2] = rgba[2] * rgba[3];
                data.tint[3] = 1.0f;
        }
        else
        {
                data.tint[0] = rgba[0];
                data.tint[1] = rgba[1];
                data.tint[2] = rgba[2];
                data.tint[3] = rgba[3];
        }
        data.emissive = emissive;
        data.depth_write = depth_write;
        data.double_sided = double_sided;
        //卡通着色覆盖（材质级，不影响其他材质）
        data.toon_override = toon_override;
        data.toon_steps = toon_steps;
        data.toon_rim = toon_rim;
        data.toon_specular = toon_specular;
        data.toon_shadow_tint[0] = tint_r;
        data.toon_shadow_tint[1] = tint_g;
        data.toon_shadow_tint[2] = tint_b;

        SilverEngine::Material_Handle handle = 0;
        if (!g_renderer.resource().material_load(handle, data))
                return 0;

        g_materials.emplace(key, handle);
        return handle;
}

void render_ctx::draw(SilverEngine::Mesh_Handle mesh, SilverEngine::Material_Handle material, const float* transform)
{
        //未初始化或句柄无效则忽略
        if (!g_ready || mesh == 0)
                return;
        g_renderer.resource().material_bind_set(material);
        g_renderer.resource().mesh_draw(mesh, transform);
}

void render_ctx::draw_instanced(SilverEngine::Mesh_Handle mesh, SilverEngine::Material_Handle material,
        const float* transforms, uint32_t count)
{
        //未初始化或句柄无效或数量为零则忽略
        if (!g_ready || mesh == 0 || count == 0)
                return;
        g_renderer.resource().material_bind_set(material);
        g_renderer.resource().mesh_draw_instanced(mesh, transforms, count);
}

//============================================================================
// 变换与投影
//============================================================================

void render_ctx::transform_build(float out[16], const float position[3],
        float yaw, float pitch, float roll, const float scale[3])
{
        //各轴三角函数
        const float cy = std::cos(yaw), sy = std::sin(yaw);
        const float cp = std::cos(pitch), sp = std::sin(pitch);
        const float cr = std::cos(roll), sr = std::sin(roll);

        /*
        旋转矩阵 R = Ry · Rx · Rz（列主序存储前三个基向量）
        Ry = [ cy 0 sy; 0 1 0; -sy 0 cy ]
        Rx = [ 1 0 0; 0 cp -sp; 0 sp cp ]
        Rz = [ cr -sr 0; sr cr 0; 0 0 1 ]
        */
        const float r00 = cy * cr + sy * sp * sr;
        const float r01 = -cy * sr + sy * sp * cr;
        const float r02 = sy * cp;

        const float r10 = cp * sr;
        const float r11 = cp * cr;
        const float r12 = -sp;

        const float r20 = -sy * cr + cy * sp * sr;
        const float r21 = sy * sr + cy * sp * cr;
        const float r22 = cy * cp;

        //列主序：前三列 = R 的三列 × 对应轴缩放，第四列 = 平移
        out[0] = r00 * scale[0];
        out[1] = r10 * scale[0];
        out[2] = r20 * scale[0];
        out[3] = 0.0f;

        out[4] = r01 * scale[1];
        out[5] = r11 * scale[1];
        out[6] = r21 * scale[1];
        out[7] = 0.0f;

        out[8] = r02 * scale[2];
        out[9] = r12 * scale[2];
        out[10] = r22 * scale[2];
        out[11] = 0.0f;

        out[12] = position[0];
        out[13] = position[1];
        out[14] = position[2];
        out[15] = 1.0f;
}

bool render_ctx::project_to_screen(const float world[3], float& pixel_x, float& pixel_y, float& depth)
{
        //未初始化返回假
        if (!g_ready)
                return false;

        float u = 0.0f, v = 0.0f, z = 0.0f;
        if (!g_renderer.scene().camera_project(world, &u, &v, &z))
                return false;

        pixel_x = u * static_cast<float>(width());
        pixel_y = v * static_cast<float>(height());
        depth = z;
        return true;
}

float render_ctx::frame_ms(void)
{
        return g_frame_ms;
}

//============================================================================
// 原生界面
//============================================================================

SilverEngine::Ui_Context* render_ctx::ui_context(void)
{
        //未初始化返回空
        return g_ready ? g_renderer.ui().ui_context() : nullptr;
}

float render_ctx::ui_pixels(float design)
{
        return design * scale();
}

uint64_t render_ctx::ui_font_pixel(float pixel_height)
{
        //未初始化不加载字体
        return g_ready ? font_pixel_get(pixel_height) : 0;
}

bool render_ctx::ui_layers_begin(void)
{
        //仅首次调用需要预留
        if (g_layers_reserved)
                return false;
        SilverEngine::Ui_Context* ui = ui_context();
        //未初始化则无法预留
        if (ui == nullptr)
                return false;

        //预留低位槽：先占住，等常驻交互层建好后再释放
        g_layer_reserve.clear();
        g_layer_reserve.reserve(hud_layer_capacity);
        for (std::size_t index = 0; index < hud_layer_capacity; ++index)
        {
                const SilverEngine::Ui_Handle handle = ui->panel_create(ui->root_get(),
                        SilverEngine::Ui_Rect{ 0.0f, 0.0f, 0.0f, 0.0f },
                        SilverEngine::Ui_Color{ 0.0f, 0.0f, 0.0f, 0.0f });
                //创建失败即停止预留
                if (handle == 0)
                        break;
                g_layer_reserve.push_back(handle);
        }
        g_layers_reserved = true;
        return true;
}

void render_ctx::ui_layers_end(void)
{
        SilverEngine::Ui_Context* ui = ui_context();
        //上下文缺失时只清记录
        if (ui == nullptr)
        {
                g_layer_reserve.clear();
                return;
        }
        for (const SilverEngine::Ui_Handle handle : g_layer_reserve)
                ui->destroy(handle);
        g_layer_reserve.clear();
}

void render_ctx::ui_frame_begin(void)
{
        SilverEngine::Ui_Context* ui = ui_context();
        //上下文缺失时只清记录
        if (ui == nullptr)
        {
                g_hud_nodes.clear();
                return;
        }
        //销毁上一帧创建的 HUD 节点（槽位由后续创建复用）
        for (const SilverEngine::Ui_Handle handle : g_hud_nodes)
                ui->destroy(handle);
        g_hud_nodes.clear();
}

//============================================================================
// 界面绘制辅助
//============================================================================

void render_ctx::ui_text(const char* text, float design_x, float design_y, float design_size,
        const Color& color, int align)
{
        //空文本不绘制
        if (text == nullptr || text[0] == '\0')
                return;
        const float scale_factor = scale();
        //缩放非法不绘制
        if (!(scale_factor > 0.0f))
                return;

        const float screen_w = static_cast<float>(width());
        const float pixel_height = design_size * scale_factor;
        const float pixel_y = design_y * scale_factor;

        /*
        以"足够宽的标签 + 水平对齐"实现三种落笔方式：
        文本宽度由渲染层在绘制时按已烘焙字形度量，故本模块不做像素测量。
        */
        float pixel_x = design_x * scale_factor;
        float label_width = 0.0f;
        SilverEngine::Ui_Align halign = SilverEngine::Ui_Align::Start;
        if (align == 1)
        {
                pixel_x = design_x * scale_factor - screen_w * 0.5f;
                label_width = screen_w;
                halign = SilverEngine::Ui_Align::Center;
        }
        else if (align == 2)
        {
                pixel_x = design_x * scale_factor - screen_w;
                label_width = screen_w;
                halign = SilverEngine::Ui_Align::End;
        }
        else
        {
                label_width = screen_w - pixel_x > 1.0f ? screen_w - pixel_x : 1.0f;
        }

        hud_label_add(text, pixel_x, pixel_y, label_width, pixel_height, color, halign);
}

void render_ctx::ui_rect(float x, float y, float width, float height, const Color& color)
{
        const float scale_factor = scale();
        //缩放非法不绘制
        if (!(scale_factor > 0.0f))
                return;
        hud_rect_add(x * scale_factor, y * scale_factor, width * scale_factor,
                height * scale_factor, color);
}

void render_ctx::ui_rect_round(float x, float y, float width, float height, float rounding,
        const Color& color)
{
        const float scale_factor = scale();
        //缩放非法不绘制
        if (!(scale_factor > 0.0f) || color.a == 0)
                return;
        hud_panel_add(x * scale_factor, y * scale_factor, width * scale_factor,
                height * scale_factor, rounding * scale_factor, 0.0f, color, nullptr);
}

void render_ctx::ui_rect_line(float x, float y, float width, float height, float thickness,
        const Color& color)
{
        const float scale_factor = scale();
        //缩放或描边非法不绘制
        if (!(scale_factor > 0.0f) || !(thickness > 0.0f) || color.a == 0)
                return;
        const Color clear{ 0, 0, 0, 0 };
        hud_panel_add(x * scale_factor, y * scale_factor, width * scale_factor,
                height * scale_factor, 0.0f, thickness * scale_factor, clear, &color);
}

void render_ctx::ui_rect_round_line(float x, float y, float width, float height, float rounding,
        float thickness, const Color& color)
{
        const float scale_factor = scale();
        //缩放或描边非法不绘制
        if (!(scale_factor > 0.0f) || !(thickness > 0.0f) || color.a == 0)
                return;
        const Color clear{ 0, 0, 0, 0 };
        hud_panel_add(x * scale_factor, y * scale_factor, width * scale_factor,
                height * scale_factor, rounding * scale_factor, thickness * scale_factor,
                clear, &color);
}

void render_ctx::ui_circle(float center_x, float center_y, float radius, const Color& color)
{
        const float scale_factor = scale();
        //缩放或半径非法不绘制
        if (!(scale_factor > 0.0f) || !(radius > 0.0f) || color.a == 0)
                return;
        const float pixel_radius = radius * scale_factor;
        //正方形 + 圆角半径等于半边长即近似实心圆
        hud_panel_add(center_x * scale_factor - pixel_radius,
                center_y * scale_factor - pixel_radius,
                pixel_radius * 2.0f, pixel_radius * 2.0f, pixel_radius, 0.0f, color, nullptr);
}

//颜色按比例插值（含 A 通道）
static Color color_lerp(const Color& left, const Color& right, float t)
{
        //比例超界钳制
        if (t < 0.0f)
                t = 0.0f;
        if (t > 1.0f)
                t = 1.0f;
        auto mix = [t](unsigned char a, unsigned char b) -> unsigned char
        {
                return static_cast<unsigned char>(static_cast<float>(a)
                        + (static_cast<float>(b) - static_cast<float>(a)) * t);
        };
        return Color{ mix(left.r, right.r), mix(left.g, right.g), mix(left.b, right.b),
                mix(left.a, right.a) };
}

void render_ctx::ui_rect_gradient_h(float x, float y, float width, float height,
        const Color& left, const Color& right)
{
        const float scale_factor = scale();
        //缩放或尺寸非法不绘制
        if (!(scale_factor > 0.0f) || !(width > 0.0f) || !(height > 0.0f))
                return;
        //等宽条带近似水平渐变
        constexpr int band_count = 12;
        const float band_width = width / static_cast<float>(band_count);
        for (int index = 0; index < band_count; ++index)
        {
                const float t = (static_cast<float>(index) + 0.5f) / static_cast<float>(band_count);
                hud_rect_add((x + band_width * static_cast<float>(index)) * scale_factor,
                        y * scale_factor, band_width * scale_factor, height * scale_factor,
                        color_lerp(left, right, t));
        }
}

void render_ctx::ui_rect_gradient_v(float x, float y, float width, float height,
        const Color& top, const Color& bottom)
{
        const float scale_factor = scale();
        //缩放或尺寸非法不绘制
        if (!(scale_factor > 0.0f) || !(width > 0.0f) || !(height > 0.0f))
                return;
        //等高条带近似垂直渐变
        constexpr int band_count = 12;
        const float band_height = height / static_cast<float>(band_count);
        for (int index = 0; index < band_count; ++index)
        {
                const float t = (static_cast<float>(index) + 0.5f) / static_cast<float>(band_count);
                hud_rect_add(x * scale_factor,
                        (y + band_height * static_cast<float>(index)) * scale_factor,
                        width * scale_factor, band_height * scale_factor,
                        color_lerp(top, bottom, t));
        }
}

