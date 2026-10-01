#pragma once
//预编译头
#include "common/前置头文件包含.h"
//获取预定义事件类型
#include "../Event/事件.h"

namespace engine
{
    //事件中转器
    class Event_Broker
    {
        //事件订阅权限结构体
        struct event_acl
        {
            //事件标签
            std::string tag;                
            //订阅者编号集合
            std::vector<int32_t> ID_set{};
        };

        //事件订阅权限集合
        std::unordered_map<std::string, std::vector<event_acl>> acl_set{};
        //事件订阅者集合
        std::unordered_map<std::string, int32_t> mapping_set{};
        //事件转发入口集合
        std::unordered_map<int32_t, std::function<void(std::shared_ptr<event> evt)>>
            event_entries;

    public:
        //订阅者登记注册
        //【星屑弹幕本地快照补丁，非引擎层原始内容】
        //引擎层工作区已把本接口并入下方的 attach，但本作链接的 EngineCore.lib
        //（2026-09-26 构建）里仍是本接口的实现，且本作 事件总线.cpp / 配置装载.cpp
        //两处都在调用它；没有这条声明，编译会因名字查不到而失败。
        //引擎层重建静态库、本作跟进新接口之后，删除本段并重新拉取快照即可。
        void info_register(const std::string& module_name,
            const std::vector<event>& needed_events,
            std::function<void(std::shared_ptr<event>)> event_entry);
        //中转站接入
        void attach(const std::string& module_name,
            const std::vector<event>& needed_events,
            std::function<void(std::shared_ptr<event>)> event_entry);
        //事件接收 —— 单事件重载
        void receive(std::shared_ptr<event> evt);
        //事件接收 —— 多事件重载
        void receive(std::vector<std::shared_ptr<event>> event_set);
        //事件处理 —— 单事件重载
        std::shared_ptr<event> process(std::shared_ptr<event> evt);
        //事件处理 —— 多事件重载
        std::vector<std::shared_ptr<event>> process(std::vector<std::shared_ptr<event>> event_set);
    };
}