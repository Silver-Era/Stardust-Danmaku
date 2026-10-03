#include "生涯记录.h"

/*
生涯记录实现

存储位置与设置文件同目录（可执行文件所在目录的 assets/config），
基目录由引擎 Engine_Env::absolute_path_get 给出，故"assets 必须与 exe 同级"这一约定与设置一致。

读写的两个要点：
<1>文件不存在不是错误（首次运行即如此），按全 0 记录继续
<2>解析失败也不是错误（玩家手改坏了），同样按全 0 继续，绝不因此中断启动
*/

namespace Stardust_Barrage::career
{
        namespace
        {
                //记录文件相对可执行文件目录的路径
                constexpr const char* record_relative = "assets/config/生涯记录.json";

                //当前生涯记录（进程内唯一实例）
                record current{};

                //记录文件的绝对路径
                std::filesystem::path record_path(void)
                {
                        return engine::Engine_Env::absolute_path_get(string(record_relative));
                }

                //路径转可读字符串（经 u8string 中转，避免中文路径按本地编码输出成乱码）
                string path_to_text(const std::filesystem::path& value)
                {
                        u8string text = value.u8string();
                        return string(reinterpret_cast<const char*>(text.data()), text.size());
                }

                //写回文件（目录不存在则补建）
                bool write_file(void)
                {
                        std::filesystem::path target = record_path();

                        error_code ec;
                        std::filesystem::create_directories(target.parent_path(), ec);
                        if (ec)
                        {
                                cout << format("[career] 创建目录失败：{}\n", ec.message());
                                return false;
                        }

                        nlohmann::json out;
                        out["best_score"] = current.best_score;
                        out["best_wave"] = current.best_wave;
                        out["best_level"] = current.best_level;
                        out["best_combo"] = current.best_combo;

                        ofstream file(target);
                        if (!file.is_open())
                        {
                                cout << format("[career] 写入失败：{}\n", path_to_text(target));
                                return false;
                        }

                        file << out.dump(4);
                        return true;
                }
        }

        //装载生涯记录
        bool load(void)
        {
                //每次装载前先归零，避免重复调用时把上一次的值叠加上去
                current = record{};

                std::filesystem::path target = record_path();

                ifstream file(target);
                if (!file.is_open())
                {
                        cout << format("[career] 生涯记录缺失，按全 0 起步（{}）\n",
                                path_to_text(target));
                        return false;
                }

                nlohmann::json data;
                try
                {
                        file >> data;
                }
                catch (const std::exception& e)
                {
                        cout << format("[career] 生涯记录解析失败，按全 0 起步：{}\n", e.what());
                        return false;
                }

                if (!data.is_object())
                        return false;

                //逐项取值并夹到非负（文件被手改成负数时也不会污染展示）
                current.best_score = data.value("best_score", 0);
                current.best_wave = data.value("best_wave", 0);
                current.best_level = data.value("best_level", 0);
                current.best_combo = data.value("best_combo", 0);

                if (current.best_score < 0)
                        current.best_score = 0;
                if (current.best_wave < 0)
                        current.best_wave = 0;
                if (current.best_level < 0)
                        current.best_level = 0;
                if (current.best_combo < 0)
                        current.best_combo = 0;

                cout << format("[career] 生涯记录装载：最高分 {} / 最高波次 {}（{}）\n",
                        current.best_score, current.best_wave, path_to_text(target));
                return true;
        }

        //当前生涯记录
        const record& get(void)
        {
                return current;
        }

        //提交一局成绩
        bool submit(int score, int wave, int level, int combo)
        {
                //逐项比对，任一刷新即为"新纪录"
                bool improved = false;

                if (score > current.best_score)
                {
                        current.best_score = score;
                        improved = true;
                }
                if (wave > current.best_wave)
                {
                        current.best_wave = wave;
                        improved = true;
                }
                if (level > current.best_level)
                {
                        current.best_level = level;
                        improved = true;
                }
                if (combo > current.best_combo)
                {
                        current.best_combo = combo;
                        improved = true;
                }

                //没有刷新就不落盘（避免每局结束都写一次文件）
                if (!improved)
                        return false;

                write_file();
                return true;
        }

        //立即写回
        void flush(void)
        {
                //本模块的写入是"提交即落盘"，此处无需补写；
                //保留该接口是为了与设置模块的调用形状一致，也便于将来改为延迟写回
        }
}
