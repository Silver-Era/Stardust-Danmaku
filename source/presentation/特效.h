#ifndef 星屑弹幕_特效_H
#define 星屑弹幕_特效_H

#include "../foundation/前置头文件包含.h"
#include "../foundation/公共类型.h"
#include "../entity/实体.h"
#include "../communication/事件总线.h"

/*
特效
游玩画面的"精细化表现层"：加性光晕、投射物拖尾、枪口迸发、命中粒子、死亡冲击环、
受击红闪、相机震动，以及背景星空与网格

放在表现层的理由（与 渲染器.h 同一约束）：
<1>本模块只消费事件与只读实体，不修改任何游戏状态，不持有任何系统对象的引用
<2>事件驱动：命中 / 击杀 / 受击 / 出膛四类事件由战斗系统与武器系统发布，
   本模块订阅后生成对应表现，不反向调用逻辑层，保持"逻辑层不依赖表现层"的单向依赖

三个开关（设置界面可调，逐帧现取，改动下一帧即生效）：
<1>render.hit_particle 关闭时不生成也不绘制粒子与冲击环
<2>render.bullet_trail 关闭时不绘制投射物拖尾（光晕仍保留，只削减拖尾段）
<3>render.screen_shake 关闭时不产生相机震动偏移
枪口迸发不设单独开关：它是"出膛"这一动作的即时反馈，关掉会让射击失去手感

绘制分层（均由渲染器在既有相机内调用，本模块不自建相机）：
<1>draw_background  相机内、实体下方：地面网格与星空
<2>draw_glow        相机内、投射物本体之上：投射物泛光与拖尾
   （3D 下底衬式光晕会被本体深度遮挡，故改为本体之后叠加的加性球壳）
<3>draw_world       相机内、实体上方：枪口迸发、粒子与冲击环
<4>draw_flash       界面相机内、最上层：受击红闪
<5>shake_offset     供渲染器换算为世界位移后平移世界相机位姿（屏幕像素）

三维坐标映射：游戏世界 (x, y) 映射到 (x, 0, y)，地面平面为 y=0，3D 的 y 轴为高度；
各类表现元素的离地高度取常量表"十一、2.5D 三维相机与呈现高度"组
*/

namespace Stardust_Barrage
{
        //特效
        class Effects
        {
        public:
                //接入事件总线（订阅命中 / 击杀 / 受击 / 出膛四类事件）
                explicit Effects(SilverEngine::Event_Broker& broker);

                //禁止拷贝（含不可拷贝的事件节点）
                Effects(const Effects&) = delete;
                Effects& operator=(const Effects&) = delete;

                //推进一帧（衰减粒子、冲击环、枪口迸发、震动与红闪）
                void advance(float dt);
                //清空全部活动特效（重开一局时调用）
                void reset(void);

                //绘制背景（相机内、实体下方）：地面网格与星空
                void draw_background(void) const;
                //绘制投射物泛光与拖尾（相机内、投射物本体之上）
                void draw_glow(std::span<projectile> list) const;
                //绘制枪口迸发、粒子与冲击环（相机内、实体上方）
                void draw_world(void) const;
                //绘制伤害数字（界面相机内，叠加于 HUD 之上）
                void draw_damage_text(void) const;
                //绘制受击红闪与升级光环（界面相机内）
                void draw_flash(void) const;

                //当前相机震动偏移（屏幕像素；未启用或已衰减完则返回零向量）
                vec2 shake_offset(void) const;

                //表现层时钟（秒；供渲染器的呼吸 / 自转等动画使用）
                float time(void) const;

        private:
                //事件处理
                void on_event(shared_ptr<SilverEngine::Event> evt);

                //生成一簇粒子
                void burst(const vec2& pos, int count, Color color, float speed_min,
                        float speed_max, float life_min, float life_max);
                //生成一簇带方向的粒子（沿 dir 的扇形散布）
                void burst_dir(const vec2& pos, int count, Color color, const vec2& dir,
                        float spread_deg, float speed_min, float speed_max,
                        float life_min, float life_max);
                //生成一次命中冲击闪光（沿入射方向的短光锥）
                void spawn_impact(const vec2& pos, const vec2& dir, Color color, float size, float life);
                //生成一个扩散冲击环
                void spawn_ring(const vec2& pos, float radius_end, float thickness,
                        Color color, float life);
                //生成一次枪口迸发
                void spawn_muzzle(const vec2& pos, const vec2& dir);
                //触发相机震动（取较强的一次，不叠加）
                void trigger_shake(float strength);

                //单个粒子
                struct particle
                {
                        //位置（世界坐标）
                        vec2 pos{};
                        //速度（世界单位/秒）
                        vec2 vel{};
                        //剩余寿命（秒）
                        float life = 0.0f;
                        //初始寿命（秒，用于归一化淡出）
                        float max_life = 1.0f;
                        //半径（世界单位）
                        float size = 2.0f;
                        //颜色
                        Color color{ 255, 255, 255, 255 };
                };

                //单个冲击环
                struct ring
                {
                        //中心（世界坐标）
                        vec2 pos{};
                        //剩余寿命（秒）
                        float life = 0.0f;
                        //初始寿命（秒）
                        float max_life = 1.0f;
                        //扩散终半径（世界单位）
                        float radius_end = 1.0f;
                        //线宽（世界单位）
                        float thickness = 2.0f;
                        //颜色
                        Color color{ 255, 255, 255, 255 };
                };

                //单次枪口迸发
                struct muzzle
                {
                        //枪口位置（世界坐标）
                        vec2 pos{};
                        //出膛朝向（单位向量）
                        vec2 dir{ 1.0f, 0.0f };
                        //剩余寿命（秒）
                        float life = 0.0f;
                        //初始寿命（秒）
                        float max_life = 1.0f;
                };

                //单条伤害数字
                struct damage_text
                {
                        //世界坐标（绘制时投影到屏幕）
                        vec2 pos{};
                        //伤害值
                        int value = 0;
                        //是否暴击（暴击字号更大、颜色更热）
                        bool crit = false;
                        //剩余寿命（秒）
                        float life = 0.0f;
                        //初始寿命（秒）
                        float max_life = 1.0f;
                };

                //单次命中冲击闪光（沿入射方向的短光锥）
                struct impact
                {
                        //命中点（世界坐标）
                        vec2 pos{};
                        //入射方向（单位向量）
                        vec2 dir{ 1.0f, 0.0f };
                        //剩余寿命（秒）
                        float life = 0.0f;
                        //初始寿命（秒）
                        float max_life = 1.0f;
                        //基准尺寸（世界单位）
                        float size = 2.0f;
                        //颜色
                        Color color{ 255, 255, 255, 255 };
                };

                //背景星点（世界坐标，构造时一次性生成）
                struct star
                {
                        //位置
                        vec2 pos{};
                        //半径
                        float size = 1.0f;
                        //基础亮度
                        unsigned char level = 160;
                        //闪烁相位（用于亮度随时间起伏）
                        float phase = 0.0f;
                };

                //活动粒子
                vector<particle> particle_list;
                //活动冲击环
                vector<ring> ring_list;
                //活动枪口迸发
                vector<muzzle> muzzle_list;
                //活动命中冲击闪光
                vector<impact> impact_list;
                //活动伤害数字
                vector<damage_text> damage_list;
                //背景星点
                vector<star> star_list;

                //震动剩余强度（屏幕像素）与计时
                float shake_strength = 0.0f;
                float shake_clock = 0.0f;
                //表现层时钟（秒；推进时累加，供闪烁 / 脉动使用）
                float clock = 0.0f;
                //受击红闪剩余时间（秒）
                float flash_time = 0.0f;
                //升级全屏光环剩余时间（秒）
                float level_flash_time = 0.0f;

                //随机数生成器（粒子散射与星空布点）
                SilverEngine::Random_Generator<int64_t> rng;

                //事件节点（必须最后声明：其构造会捕获 this 并注册回调）
                Event_Node node;
        };
}

#endif

