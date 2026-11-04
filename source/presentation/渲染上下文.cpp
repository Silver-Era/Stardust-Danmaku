#include "渲染上下文.h"
#include "../foundation/设置数据.h"
#include "../foundation/界面文案.h"

//Vulkan / SDL3 只在本实现文件内出现
#include <SDL3/SDL.h>
#include "Engine/EngineSystem/src/core/Renderer/src/render/Renderer/渲染器_UI通道.h"

//Dear ImGui 与两条后端
#include "imgui.h"
#include "imgui_impl_sdl3.h"
#include "imgui_impl_vulkan.h"

/*
渲染上下文实现
<1>渲染器与 ImGui 都是进程内唯一实例，故以文件级静态状态持有
<2>事件回调与 UI 回调都是 C 函数指针，通过静态变量取回会话数据
*/

using namespace Stardust_Barrage;
using namespace Stardust_Barrage::render_ctx;

namespace
{
        //渲染器实例（构造不创建 GPU 资源）
        engine::Renderer g_renderer;
        //UI 通道（渲染器持有，不拥有）
        engine::Ui_Channel_Context* g_channel = nullptr;
        //是否已初始化
        bool g_ready = false;
        //每帧 UI 绘制回调
        std::function<void()> g_ui_draw;

        //上一帧间隔（秒）
        float g_dt = 0.0f;
        //最近一帧主机耗时（毫秒）
        float g_frame_ms = 0.0f;
        //上一帧时刻
        std::chrono::steady_clock::time_point g_last_time{};

        //按键状态（索引即 SDL 扫描码）
        std::array<bool, SDL_SCANCODE_COUNT> g_key_down{};
        std::array<bool, SDL_SCANCODE_COUNT> g_key_pressed{};
        //鼠标键状态（索引 1..8，对应 SDL_BUTTON_*）
        std::array<bool, 9> g_mouse_down{};
        std::array<bool, 9> g_mouse_pressed{};
        //鼠标位置（窗口像素）
        float g_mouse_x = 0.0f;
        float g_mouse_y = 0.0f;

        //鼠标键索引钳制到 1..8
        int button_index(uint8_t button)
        {
                int index = static_cast<int>(button);
                if (index < 1)
                        index = 1;
                if (index > 8)
                        index = 8;
                return index;
        }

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

        //小字号字体（界面控件与 HUD 常规文字；全中文）
        ImFont* g_font_small = nullptr;
        //大字号字体（标题 / 菜单主标题；按文案全集做子集，避免全中文大字图集过大）
        ImFont* g_font_large = nullptr;
        //大字号字体的码点范围（须存活到图集构建完成）
        ImVector<ImWchar> g_large_ranges;

        //把 UTF-8 字符串中的码点加入字形范围
        void add_utf8_codepoints(ImFontGlyphRangesBuilder& builder, const char* text)
        {
                const unsigned char* cursor = reinterpret_cast<const unsigned char*>(text);
                while (*cursor != 0)
                {
                        unsigned int codepoint = 0;
                        if (*cursor < 0x80)
                        {
                                codepoint = *cursor++;
                        }
                        else if ((*cursor & 0xE0) == 0xC0 && cursor[1] != 0)
                        {
                                codepoint = ((*cursor & 0x1Fu) << 6) | (cursor[1] & 0x3Fu);
                                cursor += 2;
                        }
                        else if ((*cursor & 0xF0) == 0xE0 && cursor[1] != 0 && cursor[2] != 0)
                        {
                                codepoint = ((*cursor & 0x0Fu) << 12)
                                        | ((cursor[1] & 0x3Fu) << 6) | (cursor[2] & 0x3Fu);
                                cursor += 3;
                        }
                        else if ((*cursor & 0xF8) == 0xF0 && cursor[1] != 0 && cursor[2] != 0
                                && cursor[3] != 0)
                        {
                                codepoint = ((*cursor & 0x07u) << 18)
                                        | ((cursor[1] & 0x3Fu) << 12)
                                        | ((cursor[2] & 0x3Fu) << 6) | (cursor[3] & 0x3Fu);
                                cursor += 4;
                        }
                        else
                                break;

                        builder.AddChar(static_cast<ImWchar>(codepoint));
                }
        }

        //加载中文字体（小字号全中文 + 大字号标题子集；失败时回退默认字体）
        bool load_chinese_font(void)
        {
                ImGuiIO& io = ImGui::GetIO();

                //小字号：中文全范围 + 界面符号
                ImFontGlyphRangesBuilder full_builder;
                full_builder.AddRanges(io.Fonts->GetGlyphRangesChineseFull());
                full_builder.AddChar(0x266A);   //♪
                full_builder.AddChar(0x2022);   //•
                full_builder.AddChar(0x2026);   //…
                full_builder.AddChar(0x2713);   //✓
                ImVector<ImWchar> full_ranges;
                full_builder.BuildRanges(&full_ranges);

                for (const std::string& path : font_candidates())
                {
                        std::error_code error;
                        if (!std::filesystem::is_regular_file(std::filesystem::path(path), error))
                                continue;
                        g_font_small = io.Fonts->AddFontFromFileTTF(path.c_str(), 22.0f, nullptr,
                                full_ranges.Data);
                        if (g_font_small != nullptr)
                                break;
                }

                //小字号全部失败：回退内置字体
                if (g_font_small == nullptr)
                        g_font_small = io.Fonts->AddFontDefault();

                //大字号：只收录文案全集里实际出现的码点（标题专用，图集可控）
                ImFontGlyphRangesBuilder large_builder;
                large_builder.AddRanges(io.Fonts->GetGlyphRangesDefault());
                for (const char* item : text::all_texts)
                        add_utf8_codepoints(large_builder, item);
                large_builder.BuildRanges(&g_large_ranges);

                for (const std::string& path : font_candidates())
                {
                        std::error_code error;
                        if (!std::filesystem::is_regular_file(std::filesystem::path(path), error))
                                continue;
                        g_font_large = io.Fonts->AddFontFromFileTTF(path.c_str(), 64.0f, nullptr,
                                g_large_ranges.Data);
                        if (g_font_large != nullptr)
                                break;
                }

                //大字号失败时退回小字号（标题会略小，但不会缺字）
                if (g_font_large == nullptr)
                        g_font_large = g_font_small;

                io.FontDefault = g_font_small;
                return g_font_small != nullptr;
        }

        //应用深蓝主题（与游玩画面基调一致）
        void apply_theme(void)
        {
                ImGuiStyle& style = ImGui::GetStyle();
                ImVec4* colors = style.Colors;

                colors[ImGuiCol_WindowBg]       = ImVec4(0.06f, 0.09f, 0.16f, 0.96f);
                colors[ImGuiCol_ChildBg]        = ImVec4(0.08f, 0.12f, 0.20f, 0.92f);
                colors[ImGuiCol_PopupBg]        = ImVec4(0.08f, 0.12f, 0.20f, 0.98f);
                colors[ImGuiCol_Border]         = ImVec4(0.35f, 0.55f, 0.80f, 0.55f);
                colors[ImGuiCol_Text]           = ImVec4(0.90f, 0.94f, 1.00f, 1.00f);
                colors[ImGuiCol_TextDisabled]   = ImVec4(0.55f, 0.62f, 0.72f, 1.00f);
                colors[ImGuiCol_FrameBg]        = ImVec4(0.12f, 0.20f, 0.34f, 1.00f);
                colors[ImGuiCol_FrameBgHovered] = ImVec4(0.18f, 0.30f, 0.48f, 1.00f);
                colors[ImGuiCol_FrameBgActive]  = ImVec4(0.22f, 0.38f, 0.58f, 1.00f);
                colors[ImGuiCol_Button]         = ImVec4(0.16f, 0.32f, 0.56f, 1.00f);
                colors[ImGuiCol_ButtonHovered]  = ImVec4(0.26f, 0.48f, 0.78f, 1.00f);
                colors[ImGuiCol_ButtonActive]   = ImVec4(0.12f, 0.26f, 0.46f, 1.00f);
                colors[ImGuiCol_Header]         = ImVec4(0.20f, 0.38f, 0.62f, 0.95f);
                colors[ImGuiCol_HeaderHovered]  = ImVec4(0.28f, 0.50f, 0.80f, 1.00f);
                colors[ImGuiCol_HeaderActive]   = ImVec4(0.16f, 0.34f, 0.58f, 1.00f);
                colors[ImGuiCol_CheckMark]      = ImVec4(0.55f, 0.85f, 1.00f, 1.00f);
                colors[ImGuiCol_SliderGrab]     = ImVec4(0.40f, 0.70f, 1.00f, 1.00f);
                colors[ImGuiCol_SliderGrabActive] = ImVec4(0.60f, 0.88f, 1.00f, 1.00f);
                colors[ImGuiCol_TitleBg]        = ImVec4(0.10f, 0.18f, 0.32f, 1.00f);
                colors[ImGuiCol_TitleBgActive]  = ImVec4(0.16f, 0.32f, 0.56f, 1.00f);

                style.WindowRounding = 8.0f;
                style.FrameRounding = 5.0f;
                style.GrabRounding = 5.0f;
                style.WindowPadding = ImVec2(12.0f, 12.0f);
                style.FramePadding = ImVec2(8.0f, 5.0f);
                style.ItemSpacing = ImVec2(8.0f, 6.0f);
        }

        //每帧 UI 绘制（在渲染层场景 pass 结束后、呈现转换前调用）
        void on_ui_draw(VkCommandBuffer command_buffer, void* user_data)
        {
                (void)user_data;

                //ImGui 帧开始：平台后端先更新尺寸与输入，渲染后端再取帧信息
                ImGui_ImplSDL3_NewFrame();
                ImGui_ImplVulkan_NewFrame();
                ImGui::NewFrame();

                //上层界面绘制
                if (g_ui_draw)
                        g_ui_draw();

                //提交绘制到渲染层命令缓冲
                ImGui::Render();
                ImGui_ImplVulkan_RenderDrawData(ImGui::GetDrawData(), command_buffer);
        }

        //SDL 事件转发（渲染层每帧事件泵逐个事件调用）
        void on_event(const SDL_Event* event, void* user_data)
        {
                (void)user_data;
                if (event == nullptr)
                        return;

                //先交给 ImGui 平台后端（界面输入）
                ImGui_ImplSDL3_ProcessEvent(event);

                switch (event->type)
                {
                case SDL_EVENT_KEY_DOWN:
                {
                        //按键按下（忽略自动重复对按下沿的影响）
                        const int scancode = static_cast<int>(event->key.scancode);
                        if (scancode >= 0 && scancode < SDL_SCANCODE_COUNT)
                        {
                                if (!event->key.repeat)
                                        g_key_pressed[scancode] = true;
                                g_key_down[scancode] = true;
                        }
                        break;
                }
                case SDL_EVENT_KEY_UP:
                {
                        //按键抬起
                        const int scancode = static_cast<int>(event->key.scancode);
                        if (scancode >= 0 && scancode < SDL_SCANCODE_COUNT)
                                g_key_down[scancode] = false;
                        break;
                }
                case SDL_EVENT_MOUSE_BUTTON_DOWN:
                {
                        //鼠标键按下
                        const int index = button_index(event->button.button);
                        g_mouse_pressed[index] = true;
                        g_mouse_down[index] = true;
                        break;
                }
                case SDL_EVENT_MOUSE_BUTTON_UP:
                {
                        //鼠标键抬起
                        const int index = button_index(event->button.button);
                        g_mouse_down[index] = false;
                        break;
                }
                case SDL_EVENT_MOUSE_MOTION:
                {
                        //鼠标位置
                        g_mouse_x = event->motion.x;
                        g_mouse_y = event->motion.y;
                        break;
                }
                default:
                        break;
                }
        }

        //按目标像素高度选择字体（大字号标题用大字图集，其余用小字图集）
        ImFont* font_for_pixel_size(float pixel_size)
        {
                if (pixel_size >= 42.0f && g_font_large != nullptr)
                        return g_font_large;
                if (g_font_small != nullptr)
                        return g_font_small;
                return ImGui::GetFont();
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
        engine::Mesh_Handle g_mesh_cube = 0;
        engine::Mesh_Handle g_mesh_sphere = 0;
        engine::Mesh_Handle g_mesh_cylinder = 0;
        engine::Mesh_Handle g_mesh_cone = 0;
        engine::Mesh_Handle g_mesh_octahedron = 0;
        engine::Mesh_Handle g_mesh_disc = 0;
        engine::Mesh_Handle g_mesh_torus = 0;
        engine::Mesh_Handle g_mesh_ground = 0;
        engine::Mesh_Handle g_mesh_blade = 0;
        engine::Mesh_Handle g_mesh_quad = 0;

        //按三角形构造单位八面体网格（赤道半径 1，上下尖点 ±1）
        engine::Mesh_Data build_octahedron(void)
        {
                engine::Mesh_Data data;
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
        engine::Mesh_Data build_blade(void)
        {
                engine::Mesh_Data data;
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

                //相等比较
                bool operator==(const material_key& other) const
                {
                        return color == other.color && blend == other.blend
                                && depth_write == other.depth_write
                                && double_sided == other.double_sided
                                && emissive == other.emissive;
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
                        return value;
                }
        };

        //材质缓存
        std::unordered_map<material_key, engine::Material_Handle, material_key_hash> g_materials;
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
        engine::Renderer_Config renderer_config{};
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

        //取 UI 通道
        g_channel = g_renderer.ui_channel();
        if (g_channel == nullptr || !g_channel->valid())
        {
                g_renderer.shutdown();
                g_channel = nullptr;
                return false;
        }
        const engine::Ui_Channel_Info& channel_info = g_channel->info_get();

        //Dear ImGui 上下文
        IMGUI_CHECKVERSION();
        ImGui::CreateContext();
        ImGuiIO& io = ImGui::GetIO();
        io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
        io.IniFilename = nullptr;
        apply_theme();

        //平台后端绑定渲染层自建的 SDL3 窗口
        if (!ImGui_ImplSDL3_InitForVulkan(channel_info.window))
        {
                ImGui::DestroyContext();
                g_renderer.shutdown();
                g_channel = nullptr;
                return false;
        }

        //Vulkan 后端
        ImGui_ImplVulkan_InitInfo backend_info{};
        backend_info.ApiVersion = channel_info.api_version;
        backend_info.Instance = channel_info.instance;
        backend_info.PhysicalDevice = channel_info.physical_device;
        backend_info.Device = channel_info.device;
        backend_info.QueueFamily = channel_info.graphics_family;
        backend_info.Queue = channel_info.graphics_queue;
        backend_info.DescriptorPoolSize = 64;
        backend_info.MinImageCount = channel_info.min_image_count;
        backend_info.ImageCount = channel_info.image_count;
        backend_info.UseDynamicRendering = channel_info.use_dynamic_rendering;
        backend_info.PipelineInfoMain.PipelineRenderingCreateInfo = channel_info.pipeline_rendering;
        if (!ImGui_ImplVulkan_Init(&backend_info))
        {
                ImGui_ImplSDL3_Shutdown();
                ImGui::DestroyContext();
                g_renderer.shutdown();
                g_channel = nullptr;
                return false;
        }

        //加载中文字体（失败时仍可运行）
        if (!load_chinese_font())
                std::printf("[渲染上下文] 警告：未找到中文字体，界面中文可能无法显示。\n");

        //接线：UI 绘制回调与 SDL 事件转发
        g_channel->draw_callback_set(on_ui_draw, nullptr);
        g_channel->event_callback_set(on_event, nullptr);

        //场景基调：深蓝夜空 + 冷色主光 + 轻雾
        engine::Camera_Data camera{};
        camera.position[0] = 0.0f;
        camera.position[1] = 900.0f;
        camera.position[2] = 700.0f;
        camera.target[0] = 0.0f;
        camera.target[2] = 0.0f;
        camera.fov = setting::camera_fov_deg * 0.017453292f;
        camera.near_plane = 1.0f;
        camera.far_plane = 4000.0f;
        camera.clear_color[0] = 0.047f;
        camera.clear_color[1] = 0.055f;
        camera.clear_color[2] = 0.094f;
        camera.clear_color[3] = 1.0f;

        engine::Light_Data light{};
        light.direction[0] = -0.35f;
        light.direction[1] = -1.0f;
        light.direction[2] = -0.45f;
        light.color[0] = 0.86f;
        light.color[1] = 0.92f;
        light.color[2] = 1.0f;
        light.intensity = 1.0f;
        light.ambient = 0.28f;
        light.specular_intensity = 0.35f;
        light.specular_shininess = 24.0f;

        engine::Fog_Data fog{};
        fog.color[0] = 0.047f;
        fog.color[1] = 0.055f;
        fog.color[2] = 0.094f;
        fog.density = 0.0f;

        g_renderer.scene_apply(camera, light, fog);
        g_renderer.pbr_enable_set(true);
        g_renderer.pbr_roughness_set(0.85f);
        /*
        方向光阴影（渲染核心）在本作场景下不启用
        原因：核心的单级阴影把光源机位固定在原点、正交范围固定、深度跨度按默认 59 写死，
        且所有非文字绘制项一律投影（没有逐对象“是否投影”控制）；
        本作地图 6400×3600、相机跟随玩家，阴影会在原地抖动并随相机移动闪断。
        画面上的接地感改由表现层自绘的贴地暗盘承担（见 渲染器.cpp 的 draw_contact_shadows）。
        */
        g_renderer.shadow_enable_set(false);

        //距离雾：远处地表向背景色淡出，增强纵深（近距离几乎无影响）
        g_renderer.fog_exp2_set(fog.color, 0.00035f, 400.0f);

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

        //先解接线，再让在途帧收尾，最后销毁 UI 后端与渲染器
        if (g_channel != nullptr)
        {
                g_channel->event_callback_clear();
                g_channel->draw_callback_clear();
        }
        g_ui_draw = nullptr;

        g_renderer.frame_wait_idle();
        ImGui_ImplVulkan_Shutdown();
        ImGui_ImplSDL3_Shutdown();
        ImGui::DestroyContext();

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

        g_renderer.shutdown();
        g_channel = nullptr;
        g_ready = false;
}

engine::Renderer* render_ctx::renderer(void)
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
        return g_ready ? static_cast<int>(g_renderer.extent_width()) : setting::design_width;
}

int render_ctx::height(void)
{
        //未初始化返回设计高
        return g_ready ? static_cast<int>(g_renderer.extent_height()) : setting::design_height;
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
        g_renderer.window_fullscreen_set(window.fullscreen);

        //非全屏时套用分辨率档位
        if (!window.fullscreen)
        {
                uint32_t width = 1280;
                uint32_t height = 720;
                initial_window_size(width, height);
                g_renderer.window_size_set(width, height);
        }
}

void render_ctx::ui_draw_set(std::function<void()> callback)
{
        g_ui_draw = std::move(callback);
}

//============================================================================
// 输入
//============================================================================

bool render_ctx::key_down(SDL_Scancode scancode)
{
        const int index = static_cast<int>(scancode);
        if (index < 0 || index >= SDL_SCANCODE_COUNT)
                return false;
        return g_key_down[index];
}

bool render_ctx::key_pressed(SDL_Scancode scancode)
{
        const int index = static_cast<int>(scancode);
        if (index < 0 || index >= SDL_SCANCODE_COUNT)
                return false;
        return g_key_pressed[index];
}

bool render_ctx::mouse_down(uint8_t button)
{
        return g_mouse_down[button_index(button)];
}

bool render_ctx::mouse_pressed(uint8_t button)
{
        return g_mouse_pressed[button_index(button)];
}

float render_ctx::mouse_x(void)
{
        return g_mouse_x;
}

float render_ctx::mouse_y(void)
{
        return g_mouse_y;
}

void render_ctx::input_edges_clear(void)
{
        g_key_pressed.fill(false);
        g_mouse_pressed.fill(false);
}

//============================================================================
// 资源缓存
//============================================================================

engine::Mesh_Handle render_ctx::mesh_cube(void)
{
        //惰性加载
        if (g_mesh_cube == 0 && g_ready)
                g_renderer.mesh_cube_load(g_mesh_cube, 1.0f);
        return g_mesh_cube;
}

engine::Mesh_Handle render_ctx::mesh_sphere(void)
{
        if (g_mesh_sphere == 0 && g_ready)
                g_renderer.mesh_sphere_load(g_mesh_sphere, 1.0f, 24, 16);
        return g_mesh_sphere;
}

engine::Mesh_Handle render_ctx::mesh_cylinder(void)
{
        if (g_mesh_cylinder == 0 && g_ready)
                g_renderer.mesh_cylinder_load(g_mesh_cylinder, 1.0f, 1.0f, 20);
        return g_mesh_cylinder;
}

engine::Mesh_Handle render_ctx::mesh_cone(void)
{
        if (g_mesh_cone == 0 && g_ready)
                g_renderer.mesh_cone_load(g_mesh_cone, 1.0f, 1.0f, 20);
        return g_mesh_cone;
}

engine::Mesh_Handle render_ctx::mesh_octahedron(void)
{
        if (g_mesh_octahedron == 0 && g_ready)
                g_renderer.mesh_load(g_mesh_octahedron, build_octahedron());
        return g_mesh_octahedron;
}

engine::Mesh_Handle render_ctx::mesh_disc(void)
{
        if (g_mesh_disc == 0 && g_ready)
                g_renderer.mesh_disc_load(g_mesh_disc, 1.0f, 32);
        return g_mesh_disc;
}

engine::Mesh_Handle render_ctx::mesh_torus(void)
{
        if (g_mesh_torus == 0 && g_ready)
                g_renderer.mesh_torus_load(g_mesh_torus, 1.0f, 0.08f, 32, 8);
        return g_mesh_torus;
}

engine::Mesh_Handle render_ctx::mesh_ground(void)
{
        if (g_mesh_ground == 0 && g_ready)
                g_renderer.mesh_ground_grid_load(g_mesh_ground, 1.0f, 1.0f, 8, 8);
        return g_mesh_ground;
}

engine::Mesh_Handle render_ctx::mesh_blade(void)
{
        if (g_mesh_blade == 0 && g_ready)
                g_renderer.mesh_load(g_mesh_blade, build_blade());
        return g_mesh_blade;
}

engine::Mesh_Handle render_ctx::mesh_quad(void)
{
        if (g_mesh_quad == 0 && g_ready)
                g_renderer.mesh_plane_load(g_mesh_quad, 1.0f, 1.0f);
        return g_mesh_quad;
}

engine::Material_Handle render_ctx::material_get(const Color& color, bool additive,
        bool depth_write, float emissive, bool double_sided)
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
        key.color = (static_cast<uint32_t>(adjusted.r) << 24)
                | (static_cast<uint32_t>(adjusted.g) << 16)
                | (static_cast<uint32_t>(adjusted.b) << 8)
                | static_cast<uint32_t>(adjusted.a);
        key.blend = additive ? 2 : (adjusted.a < 255 ? 1 : 0);
        key.depth_write = depth_write;
        key.double_sided = double_sided;
        key.emissive = static_cast<uint16_t>(emissive * 100.0f);

        //命中缓存直接返回
        const auto found = g_materials.find(key);
        if (found != g_materials.end())
                return found->second;

        //登记材质
        float rgba[4];
        color_to_rgba(adjusted, rgba);

        engine::Material_Data data{};
        data.blend = additive ? engine::Blend_Mode::Additive
                : (adjusted.a < 255 ? engine::Blend_Mode::Alpha : engine::Blend_Mode::Opaque);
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

        engine::Material_Handle handle = 0;
        if (!g_renderer.material_load(handle, data))
                return 0;

        g_materials.emplace(key, handle);
        return handle;
}

void render_ctx::draw(engine::Mesh_Handle mesh, engine::Material_Handle material, const float* transform)
{
        //未初始化或句柄无效则忽略
        if (!g_ready || mesh == 0)
                return;
        g_renderer.material_bind_set(material);
        g_renderer.mesh_draw(mesh, transform);
}

void render_ctx::draw_instanced(engine::Mesh_Handle mesh, engine::Material_Handle material,
        const float* transforms, uint32_t count)
{
        //未初始化或句柄无效或数量为零则忽略
        if (!g_ready || mesh == 0 || count == 0)
                return;
        g_renderer.material_bind_set(material);
        g_renderer.mesh_draw_instanced(mesh, transforms, count);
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
        if (!g_renderer.camera_project(world, &u, &v, &z))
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
// 界面绘制辅助
//============================================================================

ImDrawList* render_ctx::ui_draw_list(void)
{
        return ImGui::GetBackgroundDrawList();
}

float render_ctx::ui_text_width(const char* text, float design_size)
{
        //空文本宽度为零
        if (text == nullptr || text[0] == '\0')
                return 0.0f;

        const float scale_factor = scale();
        ImFont* font = font_for_pixel_size(design_size * scale_factor);
        const ImVec2 size = font->CalcTextSizeA(design_size * scale_factor,
                std::numeric_limits<float>::max(), 0.0f, text);
        return size.x / scale_factor;
}

void render_ctx::ui_text(const char* text, float design_x, float design_y, float design_size,
        const Color& color, int align)
{
        //空文本不绘制
        if (text == nullptr || text[0] == '\0')
                return;

        const float scale_factor = scale();
        //对齐偏移（以设计单位计算）
        float offset = 0.0f;
        if (align == 1)
                offset = -ui_text_width(text, design_size) * 0.5f;
        else if (align == 2)
                offset = -ui_text_width(text, design_size);

        //设计单位 → 像素
        const ImVec2 position{ (design_x + offset) * scale_factor, design_y * scale_factor };
        const ImU32 packed = IM_COL32(color.r, color.g, color.b, color.a);

        ImFont* font = font_for_pixel_size(design_size * scale_factor);
        ImGui::GetBackgroundDrawList()->AddText(font, design_size * scale_factor,
                position, packed, text);
}

void render_ctx::ui_rect(float x, float y, float width, float height, const Color& color)
{
        const float scale_factor = scale();
        const ImVec2 minimum{ x * scale_factor, y * scale_factor };
        const ImVec2 maximum{ (x + width) * scale_factor, (y + height) * scale_factor };
        ImGui::GetBackgroundDrawList()->AddRectFilled(minimum, maximum,
                IM_COL32(color.r, color.g, color.b, color.a));
}

void render_ctx::ui_rect_round(float x, float y, float width, float height, float rounding,
        const Color& color)
{
        const float scale_factor = scale();
        const ImVec2 minimum{ x * scale_factor, y * scale_factor };
        const ImVec2 maximum{ (x + width) * scale_factor, (y + height) * scale_factor };
        ImGui::GetBackgroundDrawList()->AddRectFilled(minimum, maximum,
                IM_COL32(color.r, color.g, color.b, color.a), rounding * scale_factor);
}

void render_ctx::ui_rect_round_line(float x, float y, float width, float height, float rounding,
        float thickness, const Color& color)
{
        const float scale_factor = scale();
        const ImVec2 minimum{ x * scale_factor, y * scale_factor };
        const ImVec2 maximum{ (x + width) * scale_factor, (y + height) * scale_factor };
        ImGui::GetBackgroundDrawList()->AddRect(minimum, maximum,
                IM_COL32(color.r, color.g, color.b, color.a), rounding * scale_factor, 0,
                thickness * scale_factor);
}

void render_ctx::ui_circle(float center_x, float center_y, float radius, const Color& color)
{
        const float scale_factor = scale();
        const ImVec2 center{ center_x * scale_factor, center_y * scale_factor };
        ImGui::GetBackgroundDrawList()->AddCircleFilled(center, radius * scale_factor,
                IM_COL32(color.r, color.g, color.b, color.a), 16);
}

void render_ctx::ui_rect_gradient_h(float x, float y, float width, float height,
        const Color& left, const Color& right)
{
        const float scale_factor = scale();
        const ImVec2 minimum{ x * scale_factor, y * scale_factor };
        const ImVec2 maximum{ (x + width) * scale_factor, (y + height) * scale_factor };
        ImGui::GetBackgroundDrawList()->AddRectFilledMultiColor(minimum, maximum,
                IM_COL32(left.r, left.g, left.b, left.a),
                IM_COL32(right.r, right.g, right.b, right.a),
                IM_COL32(right.r, right.g, right.b, right.a),
                IM_COL32(left.r, left.g, left.b, left.a));
}

void render_ctx::ui_rect_gradient_v(float x, float y, float width, float height,
        const Color& top, const Color& bottom)
{
        const float scale_factor = scale();
        const ImVec2 minimum{ x * scale_factor, y * scale_factor };
        const ImVec2 maximum{ (x + width) * scale_factor, (y + height) * scale_factor };
        ImGui::GetBackgroundDrawList()->AddRectFilledMultiColor(minimum, maximum,
                IM_COL32(top.r, top.g, top.b, top.a),
                IM_COL32(top.r, top.g, top.b, top.a),
                IM_COL32(bottom.r, bottom.g, bottom.b, bottom.a),
                IM_COL32(bottom.r, bottom.g, bottom.b, bottom.a));
}

