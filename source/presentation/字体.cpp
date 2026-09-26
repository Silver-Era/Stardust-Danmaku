#include "字体.h"
#include "../foundation/常量表.h"
#include "../foundation/界面文案.h"

/*
字体实现

为什么要自己拆 TTC：
raylib 的 LoadFontEx / LoadFontFromMemory 一律以偏移 0 解析字体文件
（rtext.c 中 stbtt_InitFont(&fontInfo, fileData, 0)），
而微软雅黑是 TrueType 集合（msyh.ttc，文件头为 'ttcf'），偏移 0 处不是字体表目录，
stb 解析必然失败、raylib 于是静默退回内置位图字体（中文全空白）。
故本模块先按 TTC 规范取出第 0 号字体的表目录，重建为独立 TTF 内存块，
再交给 LoadFontFromMemory。

退化顺序：微软雅黑（TTC 拆包）→ 等线（TTF）→ 黑体（TTF）→ raylib 内置字体。
选中的字体路径会打印到控制台，便于验证实际生效的是哪一款。
*/

using namespace Stardust_Barrage;

namespace
{
        //界面字体（不能叫 ui_font：那与本模块所处的命名空间同名）
        Font font_handle{};
        //是否已加载
        bool font_ready = false;

        //大端 32 位读取（TrueType 全为大端序）
        uint32_t read_u32(const unsigned char* p)
        {
                return (static_cast<uint32_t>(p[0]) << 24) | (static_cast<uint32_t>(p[1]) << 16)
                        | (static_cast<uint32_t>(p[2]) << 8) | static_cast<uint32_t>(p[3]);
        }

        //大端 16 位读取
        uint16_t read_u16(const unsigned char* p)
        {
                return static_cast<uint16_t>((static_cast<uint16_t>(p[0]) << 8) | p[1]);
        }

        //大端 32 位写入
        void write_u32(unsigned char* p, uint32_t value)
        {
                p[0] = static_cast<unsigned char>((value >> 24) & 0xFF);
                p[1] = static_cast<unsigned char>((value >> 16) & 0xFF);
                p[2] = static_cast<unsigned char>((value >> 8) & 0xFF);
                p[3] = static_cast<unsigned char>(value & 0xFF);
        }

        //四字节对齐后的长度（表数据须按 4 字节对齐）
        size_t align4(size_t value)
        {
                return (value + 3u) & ~static_cast<size_t>(3u);
        }

        //UTF-8 解码：把一条文案拆成码点追加到 out
        void collect_codepoints(const char* text, vector<int>& out)
        {
                const unsigned char* p = reinterpret_cast<const unsigned char*>(text);

                while (*p != 0)
                {
                        //首字节决定字节数
                        int cp = 0;
                        int len = 1;

                        if (*p < 0x80)
                        {
                                cp = *p;
                                len = 1;
                        }
                        else if ((*p & 0xE0) == 0xC0)
                        {
                                cp = *p & 0x1F;
                                len = 2;
                        }
                        else if ((*p & 0xF0) == 0xE0)
                        {
                                cp = *p & 0x0F;
                                len = 3;
                        }
                        else if ((*p & 0xF8) == 0xF0)
                        {
                                cp = *p & 0x07;
                                len = 4;
                        }
                        else
                        {
                                //非法首字节：跳过，避免死循环
                                p++;
                                continue;
                        }

                        //续字节（遇到串尾则截断当前字符）
                        for (int k = 1; k < len; k++)
                        {
                                if (p[k] == 0)
                                {
                                        len = k;
                                        break;
                                }
                                cp = (cp << 6) | (p[k] & 0x3F);
                        }

                        out.push_back(cp);
                        p += len;
                }
        }

        //从 TTC 集合中取出第 index 号字体，重建为独立 TTF 内存块
        //非 TTC 文件原样返回；结构异常返回空
        vector<unsigned char> extract_ttf(const vector<unsigned char>& raw, int index)
        {
                //过短的文件直接判为非 TTC
                if (raw.size() < 16)
                        return raw;

                //文件头不是 'ttcf' 说明本身就是单字体文件
                if (!(raw[0] == 't' && raw[1] == 't' && raw[2] == 'c' && raw[3] == 'f'))
                        return raw;

                //集合内字体数与第 index 号字体的表目录偏移
                uint32_t num_fonts = read_u32(&raw[8]);
                if (index < 0 || static_cast<uint32_t>(index) >= num_fonts)
                        return {};

                size_t base = read_u32(&raw[12 + static_cast<size_t>(index) * 4]);
                if (base + 12 > raw.size())
                        return {};

                //表数量
                uint16_t num_tables = read_u16(&raw[base + 4]);
                if (num_tables == 0 || num_tables > 512)
                        return {};

                //先算总长度：12 字节偏移表 + 每表 16 字节表记录 + 对齐后的表数据
                size_t header_len = 12 + static_cast<size_t>(num_tables) * 16;
                size_t total = header_len;

                for (uint16_t i = 0; i < num_tables; i++)
                {
                        const unsigned char* rec = &raw[base + 12 + static_cast<size_t>(i) * 16];
                        total += align4(read_u32(rec + 12));
                }

                //重建为独立 TTF
                vector<unsigned char> out(total, 0);

                //偏移表（sfntVersion / numTables / searchRange / entrySelector / rangeShift）原样复制
                memcpy(out.data(), &raw[base], 12);

                size_t cursor = header_len;

                for (uint16_t i = 0; i < num_tables; i++)
                {
                        const unsigned char* rec = &raw[base + 12 + static_cast<size_t>(i) * 16];
                        size_t offset = read_u32(rec + 8);
                        size_t length = read_u32(rec + 12);

                        if (offset + length > raw.size())
                                return {};

                        //表记录：tag 与 checksum 原样，偏移改为新位置
                        unsigned char* dst = &out[12 + static_cast<size_t>(i) * 16];
                        memcpy(dst, rec, 8);
                        write_u32(dst + 8, static_cast<uint32_t>(cursor));
                        write_u32(dst + 12, static_cast<uint32_t>(length));

                        //表数据
                        if (length > 0)
                                memcpy(&out[cursor], &raw[offset], length);

                        cursor += align4(length);
                }

                return out;
        }
}

//加载
void ui_font::load(void)
{
        if (font_ready)
                return;

        //---------- 码点集合：ASCII 可见字符 + 全部界面文案用字 ----------
        vector<int> codepoints;

        for (int c = 32; c <= 126; c++)
                codepoints.push_back(c);

        for (const char* line : text::all_texts)
                collect_codepoints(line, codepoints);

        sort(codepoints.begin(), codepoints.end());
        codepoints.erase(unique(codepoints.begin(), codepoints.end()), codepoints.end());

        //---------- 候选字体 ----------
        struct candidate
        {
                //字体文件路径
                const char* path;
                //是否为 TTC 集合（需拆包）
                bool is_collection;
        };

        const candidate candidates[] = {
                { "C:/Windows/Fonts/msyh.ttc", true },     //微软雅黑（系统默认中文界面字体）
                { "C:/Windows/Fonts/Deng.ttf", false },    //等线（雅黑不可用时的保底）
                { "C:/Windows/Fonts/simhei.ttf", false }   //黑体（再退一步）
        };

        //内置默认字体的纹理编号：加载失败时 raylib 会原样返回它，以此判定成败
        unsigned int default_texture = GetFontDefault().texture.id;

        for (const candidate& item : candidates)
        {
                if (!FileExists(item.path))
                        continue;

                //读入整份字体文件
                int size = 0;
                unsigned char* data = LoadFileData(item.path, &size);
                if (data == nullptr || size <= 0)
                {
                        if (data != nullptr)
                                UnloadFileData(data);
                        continue;
                }

                vector<unsigned char> raw(static_cast<size_t>(size));
                memcpy(raw.data(), data, static_cast<size_t>(size));
                UnloadFileData(data);

                //TTC 集合拆出第 0 号字体
                vector<unsigned char> ttf = item.is_collection ? extract_ttf(raw, 0) : raw;
                if (ttf.empty())
                        continue;

                //按码点集合栅格化字体
                Font loaded = LoadFontFromMemory(".ttf", ttf.data(), static_cast<int>(ttf.size()),
                        setting::font_base_size, codepoints.data(),
                        static_cast<int>(codepoints.size()));

                //baseSize 未变成请求值（或纹理仍是默认字体）即为加载失败
                if (!IsFontValid(loaded) || loaded.baseSize != setting::font_base_size
                        || loaded.texture.id == default_texture)
                        continue;

                font_handle = loaded;
                font_ready = true;

                //放大绘制时用双线性过滤，避免放大的锯齿
                SetTextureFilter(font_handle.texture, TEXTURE_FILTER_BILINEAR);

                cout << format("[font] 界面字体：{}（基准字号 {}，字形 {}）\n", item.path,
                        font_handle.baseSize, font_handle.glyphCount);
                break;
        }

        //---------- 全部候选失败：退回内置字体 ----------
        if (!font_ready)
        {
                font_handle = GetFontDefault();
                font_ready = true;
                cout << "[font] 未找到可用的系统中文字体，退回 raylib 内置字体（中文将显示为空）\n";
        }
}

//卸载
void ui_font::unload(void)
{
        if (!font_ready)
                return;

        //内置字体不归本模块释放
        if (font_handle.texture.id != GetFontDefault().texture.id)
                UnloadFont(font_handle);

        font_handle = Font{};
        font_ready = false;
}

//取字体句柄
Font ui_font::font(void)
{
        return font_handle;
}

/*
字号的单位说明：
调用本模块时必须已处于 view::ui_camera() 之内（zoom = 视口缩放系数），
故 DrawTextEx 的字号取"设计字号"即可——相机矩阵会把它放大到真实像素，
坐标同理按设计单位直传，本模块不做任何额外的乘法，
否则会与相机缩放叠加成"二次缩放"
*/

//测量文本宽度（设计单位）
float ui_font::measure(const char* text, float design_size)
{
        //空文本宽度为 0（MeasureTextEx 对空串行为不明确，此处直接挡掉）
        if (text == nullptr || text[0] == 0)
                return 0.0f;

        Vector2 size = MeasureTextEx(font_handle, text, design_size, design_size * 0.1f);
        return size.x;
}

//绘制（左上角对齐，坐标为设计单位）
void ui_font::draw(const char* text, float x, float y, float design_size, Color color)
{
        DrawTextEx(font_handle, text, Vector2{ x, y }, design_size, design_size * 0.1f, color);
}

//绘制（水平居中）
void ui_font::draw_center(const char* text, float center_x, float y, float design_size, Color color)
{
        draw(text, center_x - measure(text, design_size) * 0.5f, y, design_size, color);
}

//绘制（右对齐）
void ui_font::draw_right(const char* text, float right_x, float y, float design_size, Color color)
{
        draw(text, right_x - measure(text, design_size), y, design_size, color);
}