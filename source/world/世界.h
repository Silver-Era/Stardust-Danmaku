#ifndef 星屑弹幕_世界_H
#define 星屑弹幕_世界_H

#include "../foundation/前置头文件包含.h"
#include "../foundation/公共类型.h"
#include "../foundation/常量表.h"

/*
世界
持有引擎层四叉树管理器，维护敌人的空间索引

设计要点：
<1>引擎 Quadtree_Manager::seek 返回的区块（tree_chunk_data<T>*）由引擎 new 出，
   文档未规定所有权，本作统一约定"谁取谁释放"，集中在 release_chunks 内完成，
   杜绝 delete 散落在业务各处
<2>载荷 chunk_entities 带帧戳：写入时帧戳不符即先清空再写，读取时只认本帧帧戳。
   以此实现"逐帧重建索引"而无需任何全局清空操作
<3>区块尺寸/树的边长由常量表给定并显式覆盖引擎默认值
   （引擎默认 block_size=16 / 初始边长 256，与本作 6400x3600 的地图尺度不匹配）
<4>建树种子点取地图四角与中心：地图放大五倍后，种子点必须同步放大，
   否则中心以外的实体要靠 stable 查询逐点补建树，首帧会出现明显卡顿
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
                //注意：返回的区块由调用方通过 release_chunks 释放
                void query_range(const vec2& center, float radius,
                        vector<engine::tree_chunk_data<chunk_entities>*>& out);

                //释放查询返回的区块集合
                static void release_chunks(vector<engine::tree_chunk_data<chunk_entities>*>& chunks);

                //当前帧戳
                uint32_t frame_stamp(void) const;
                //当前四叉树棵数（自检用）
                //注意：引擎 records_get 未加 const 修饰，故此接口不可为 const
                uint64_t tree_num(void);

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