#include "世界.h"

/*
世界实现

链路：
帧开始（帧戳 +1）
  → 逐实体单点查询（read_only=false，缺失区块即时分配）写入编号
  → 碰撞期范围查询（read_only=true，只读既有区块）取候选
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
        //（引擎新版建树接口统一收 64 位坐标）
        vector<coord_l> seeds{
                coord_l{ static_cast<int64_t>(-setting::map_half_width) + 64,
                        static_cast<int64_t>(-setting::map_half_height) + 64 },
                coord_l{ static_cast<int64_t>(setting::map_half_width) - 64,
                        static_cast<int64_t>(-setting::map_half_height) + 64 },
                coord_l{ static_cast<int64_t>(-setting::map_half_width) + 64,
                        static_cast<int64_t>(setting::map_half_height) - 64 },
                coord_l{ static_cast<int64_t>(setting::map_half_width) - 64,
                        static_cast<int64_t>(setting::map_half_height) - 64 },
                coord_l{ 0, 0 }
        };
        //（引擎新版建树接口改名为 quadtree_build_smart，旧版拼作 qurdtree_build_smart）
        manager.quadtree_build_smart(seeds);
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
        //单点区块句柄（引擎在查询中分配，句柄为 shared_ptr，离开作用域即释放）
        shared_ptr<engine::Tree_Chunk_Data<chunk_entities>> handle;

        //单点查询：read_only=false 表示区块缺失时引擎即时分配，保证写入目标必定存在
        manager.seek(vec_to_coord_l(pos), handle, false);

        //查询失败（越界且不可扩大 / 分配失败）时直接放弃本条索引
        if (handle == nullptr)
                return;

        //取区块载荷
        chunk_entities* data = handle->ptr_data.get();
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
}

//范围查询
void World::query_range(const vec2& center, float radius,
        vector<shared_ptr<engine::Tree_Chunk_Data<chunk_entities>>>& out)
{
        //矩形四边（引擎约定：Rect2 形参顺序为 左、右、上、下，其中 up 为纵坐标上界）
        float left = center.x - radius;
        float right = center.x + radius;
        float down = center.y - radius;
        float up = center.y + radius;

        //对齐到整数网格，保证范围严格包含目标区域（引擎新版范围查询统一收 64 位矩形）
        coord_range_l range{ static_cast<int64_t>(floor(left)), static_cast<int64_t>(ceil(right)),
                static_cast<int64_t>(ceil(up)), static_cast<int64_t>(floor(down)) };

        //read_only=true：只返回既有区块，不建树、不产生新分配
        manager.seek(range, out, true);
}

//释放区块集合
void World::release_chunks(vector<shared_ptr<engine::Tree_Chunk_Data<chunk_entities>>>& chunks)
{
        //区块句柄为 shared_ptr，无需手工回收，清空容器即完成释放
        chunks.clear();
}

//当前帧戳
uint32_t World::frame_stamp(void) const
{
        return stamp;
}

//当前四叉树棵数
uint64_t World::tree_num(void) const
{
        return static_cast<uint64_t>(manager.records_get().size());
}