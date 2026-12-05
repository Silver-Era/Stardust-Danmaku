#ifndef 星屑弹幕_战斗系统_H
#define 星屑弹幕_战斗系统_H

#include "前置头文件包含.h"
#include "公共类型.h"
#include "实体.h"
#include "世界.h"
#include "事件总线.h"

/*
战斗系统
以四叉树做广相筛选、以圆-圆相交做窄相判定，并把战斗结果以事件发布

设计要点：
<1>本模块是纯"发送方"：只发事件不做统计，得分/统计/提示由订阅者各自消费，
   三者互不持有指针——这正是事件系统解耦价值的落点
<2>广相复用 World 的区块查询：以弹丸为心、弹丸半径 + 最大敌人半径为范围，
   只与该范围内区块登记的敌人做窄相，避免 O(弹丸 x 敌人) 的全量两两比较
<3>卸载操作只置无效不擦除容器；经对象池 begin()/end() 取到的是有效区，
   遍历无需再判有效。遍历中不得做任何 build（对象池扩容会使引用失效）

调用时序（每个逻辑帧）：
实体位移 → World 写入本帧索引 → Combat_System::resolve → 渲染
*/

namespace Stardust_Barrage
{
        //战斗系统
        class Combat_System
        {
        public:
                //接入事件总线（仅需发送通道与密钥）
                explicit Combat_System(SilverEngine::Event_Broker& broker);

                //禁止拷贝（含不可拷贝的事件节点）
                Combat_System(const Combat_System&) = delete;
                Combat_System& operator=(const Combat_System&) = delete;

                //结算一帧战斗（必须在世界索引写入完成之后调用）
                void resolve(World& world, Entity_Store& store);

                //上一帧的窄相判定次数（性能观测用：广相筛掉的数量越多，此值越小）
                int narrow_tests(void) const;

        private:
                //玩家弹丸 → 敌人
                void bullet_to_enemy(World& world, Entity_Store& store);
                //敌人接触与敌弹 → 玩家
                void harm_to_player(Entity_Store& store);

                //击杀掉落：按敌人类型在死亡点生成掉落物（生成与规则分离，吸收在成长系统）
                void spawn_drops(Entity_Store& store, enemy_kind kind, const vec2& pos);

                //发布命中事件（pos 为命中点，dir 为弹体入射方向，crit 供表现层放大伤害数字）
                void publish_hit(uint64_t target, enemy_kind kind, int damage, const vec2& pos,
                        const vec2& dir, bool crit);
                //发布击杀事件
                void publish_death(uint64_t target, enemy_kind kind, int score, const vec2& pos);
                //发布玩家受击事件
                void publish_hurt(int hp, int max_hp);

                //事件节点
                Event_Node node;
                //上一帧窄相判定次数
                int narrow_test_num = 0;
        };
}

#endif