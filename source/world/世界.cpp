#include "世界.h"

/*
世界实现

链路：
帧开始（帧戳 +1）
  → 逐实体稳定单点查询（stable=true，缺失区块即时分配）写入编号
  → 碰撞期以非稳定范围查询（stable=false，只读既有区块）取候选
*/

using namespace Stardust_Barrage;

//构造
World::World(void)
{
        //设置最小区块边长（覆盖引擎默认值 16）
        manager.set_block_size(setting::tree_block_size);
        //设置新建树的最小边长（引擎默认 256，远不足以覆盖 6400x3600 的地图）
        manager.set_min_size(setting::tree_min_size);
        //设置树边长上限
        manager.set_max_size(setting::tree_max_size);

        //按地图四角与中心预建树，使整片游玩区域一次落位，
        //避免逐帧插入时才触发建树造成首帧抖动
        vector<coord_int> seeds{
                coord_int{ static_cast<int>(-setting::map_half_width) + 64,
                        static_cast<int>(-setting::map_half_height) + 64 },
                coord_int{ static_cast<int>(setting::map_half_width) - 64,
                        static_cast<int>(-setting::map_half_height) + 64 },
                coord_int{ static_cast<int>(-setting::map_half_width) + 64,
                        static_cast<int>(setting::map_half_height) - 64 },
                coord_int{ static_cast<int>(setting::map_half_width) - 64,
                        static_cast<int>(setting::map_half_height) - 64 },
                coord_int{ 0, 0 }
        };
        manager.qurdtree_build_smart(seeds);
}

//帧开始
void World::frame_begin(void)
{
        //帧戳递增：上一帧写入的区块数据就此失效
        stamp++;
}

//插入敌人
void World::insert_enemy(uint32_t id, const vec2& pos)
{
        insert(pos, id, true);
}

//插入投射物
void World::insert_projectile(uint32_t id, const vec2& pos)
{
        insert(pos, id, false);
}

//插入实现
void World::insert(const vec2& pos, uint32_t id, bool is_enemy)
{
        //单点区块句柄（引擎在查询中分配，本函数负责释放）
        engine::tree_chunk_data<chunk_entities>* handle = nullptr;

        //稳定单点查询：区块缺失时引擎即时分配，保证写入目标必定存在
        manager.seek(handle, vec_to_coord(pos), true);

        //查询失败（越界且不可扩大 / 分配失败）时直接放弃本条索引
        if (handle == nullptr)
                return;

        //取区块载荷
        chunk_entities* data = handle->ptr_data;
        if (data != nullptr)
        {
                //帧戳不符说明是本帧首次落入该区块，先清空上一帧残留
                if (data->stamp != stamp)
                {
                        data->stamp = stamp;
                        data->enemies.clear();
                        data->projectiles.clear();
                }

                //按归属写入编号
                if (is_enemy)
                        data->enemies.push_back(id);
                else
                        data->projectiles.push_back(id);
        }

        //释放引擎分配的区块载体
        delete handle;
}

//范围查询
void World::query_range(const vec2& center, float radius,
        vector<engine::tree_chunk_data<chunk_entities>*>& out)
{
        //矩形四边（引擎约定：Rect2 形参顺序为 左、右、上、下，其中 up 为纵坐标上界）
        float left = center.x - radius;
        float right = center.x + radius;
        float down = center.y - radius;
        float up = center.y + radius;

        //对齐到整数网格，保证范围严格包含目标区域
        coord_range range{ static_cast<int>(floor(left)), static_cast<int>(ceil(right)),
                static_cast<int>(ceil(up)), static_cast<int>(floor(down)) };

        //非稳定范围查询：只返回既有区块，不产生新分配
        manager.seek(out, range, false);
}

//释放区块集合
void World::release_chunks(vector<engine::tree_chunk_data<chunk_entities>*>& chunks)
{
        //逐个释放引擎分配的区块载体（块内 ptr_data 指向树内叶子，不属于调用方）
        for (engine::tree_chunk_data<chunk_entities>* chunk : chunks)
                delete chunk;

        chunks.clear();
}

//当前帧戳
uint32_t World::frame_stamp(void) const
{
        return stamp;
}

//当前四叉树棵数
uint64_t World::tree_num(void)
{
        //引擎 records_get 非 const，故本接口亦非 const
        return static_cast<uint64_t>(manager.records_get().size());
}