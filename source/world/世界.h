#ifndef 星屑弹幕_世界_H
#define 星屑弹幕_世界_H

#include "../foundation/前置头文件包含.h"
#include "../foundation/公共类型.h"
#include "../foundation/常量表.h"

/*
世界
持有引擎层四叉树管理器，维护敌人的空间索引

设计要点：
<1>引擎 Quadtree_Manager::seek 返回的区块（Tree_Chunk_Data<T>）由引擎以
   shared_ptr 交出，所有权随句柄走，本作只需在查询结束后清空容器，
   不再有任何 delete（旧版裸指针"谁取谁释放"的约定已随引擎改造作废）
<2>载荷 chunk_entities 带帧戳：写入时帧戳不符即先清空再写，读取时只认本帧帧戳。
   以此实现"逐帧重建索引"而无需任何全局清空操作
<3>区块尺寸/树的边长由常量表给定并显式覆盖引擎默认值
   （引擎默认 block_size=16 / 初始边长 256，与本作 6400x3600 的地图尺度不匹配）
<4>建树种子点取地图四角与中心：地图放大五倍后，种子点必须同步放大，
   否则中心以外的实体要靠逐次补建树，首帧会出现明显卡顿
<5>引擎新版 seek 的第三个形参是 read_only，与旧版的 stable **语义相反**：
   read_only=true 只查既有区块（缺失即返回空），read_only=false 缺失即分配。
   故写入路径取 false，查询路径取 true
*/

namespace Stardust_Barrage
{
        //世界：四叉树空间索引的持有者与唯一入口
        class World
        {
        public:
                //构造：配置四叉树参数并按世界尺度预建树
                World(void);

                //禁止拷贝（内部持有引擎管理器，含指针成员）
                World(const World&) = delete;
                World& operator=(const World&) = delete;

                //帧开始：推进帧戳，使上一帧的区块数据整体失效
                void frame_begin(void);

                //插入敌人至空间索引
                void insert_enemy(uint32_t id, const vec2& pos);
                //插入投射物至空间索引
                void insert_projectile(uint32_t id, const vec2& pos);

                //范围查询：取回与"以 center 为心、radius 为半径的方形"相交的全部区块
                //注意：只查既有区块（不建树、不分配），区块句柄随容器析构自动释放
                void query_range(const vec2& center, float radius,
                        vector<shared_ptr<engine::Tree_Chunk_Data<chunk_entities>>>& out);

                //释放查询返回的区块集合（句柄为 shared_ptr，此处只负责清空容器）
                static void release_chunks(vector<shared_ptr<engine::Tree_Chunk_Data<chunk_entities>>>& chunks);

                //当前帧戳
                uint32_t frame_stamp(void) const;
                //当前四叉树棵数（自检用）
                uint64_t tree_num(void) const;

        private:
                //插入实现：按归属写入对应编号集合
                void insert(const vec2& pos, uint32_t id, bool is_enemy);

                //引擎四叉树管理器（载荷为区块实体集合）
                engine::Quadtree_Manager<chunk_entities> manager;
                //帧戳
                uint32_t stamp = 0;
        };
}

#endif