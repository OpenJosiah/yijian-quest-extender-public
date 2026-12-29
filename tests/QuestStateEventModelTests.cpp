#include "Quest/QuestStateEventModel.hpp"

#include <array>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <string_view>

namespace
{
    using namespace QuestExtender::QuestStateEvents;

    auto require(bool condition, std::string_view message) -> void
    {
        if (!condition)
        {
            std::cerr << "FAILED: " << message << '\n';
            std::exit(1);
        }
    }

    auto require_event(Model& model, std::int32_t quest_id, State state, std::string_view message) -> void
    {
        const auto event = model.pop();
        require(event && event->quest_id == quest_id && event->state == state, message);
    }

    auto initial_lifecycle_changes_enqueue_events() -> void
    {
        constexpr std::array states{State::Requested, State::Failed, State::Finished};
        for (const auto state : states)
        {
            Model model;
            require(model.observe(101, state), "未知任务应以未接取为基线，实际进入接取、失败、完成时均应入队");
            require_event(model, 101, state, "事件必须保留实际发生变化的任务 ID 和状态");
            require(!model.pop(), "一次状态变化不得生成多个事件");
        }
    }

    auto repeated_notifications_do_not_replay_events() -> void
    {
        Model model;
        require(model.observe(101, State::Finished), "首次完成应入队");
        require(!model.observe(101, State::Finished), "事件仍在队列中时，相同状态通知不得重复入队");
        require_event(model, 101, State::Finished, "重复通知不得改变首个事件");
        require(!model.observe(101, State::Finished), "事件出队后，相同状态通知仍不得重复入队");
        require(!model.pop(), "重复完成通知不得产生额外奖励事件");

        model.finish_chain();
        require(!model.observe(101, State::Finished), "结束连锁只清本链去重，不能丢失实际状态基线");
        require(!model.pop(), "独立通知没有状态变化时仍不得触发");
    }

    auto non_trigger_states_still_update_the_baseline() -> void
    {
        Model model;
        model.seed(101, State::Requested);
        require(!model.observe(101, State::Unrequested), "取消接取不属于三种触发事件");
        require(!model.pop(), "取消接取不应生成事件");
        require(model.observe(101, State::Requested), "取消接取后重新接取必须识别为新的实际变化");
        require_event(model, 101, State::Requested, "重新接取应产生接取事件");
        require(!model.pop(), "非触发状态不得残留在事件队列中");
        model.finish_chain();

        require(!model.observe(101, State::None), "未接取状态不应生成事件");
        require(model.observe(101, State::Requested), "未接取状态也必须更新基线，允许之后重新接取");
        require_event(model, 101, State::Requested, "从未接取重新进入接取应正常入队");
        require(!model.pop(), "未接取状态不应残留事件");
    }

    auto immediate_completion_preserves_both_transitions() -> void
    {
        Model model;
        require(model.observe(101, State::Requested), "自动完成任务也必须先保留实际接取事件");
        require(model.observe(101, State::Finished), "接取后立即完成必须保留完成事件");
        require_event(model, 101, State::Requested, "当前状态已经完成时，队列内先前的接取事件不能被覆盖");
        require_event(model, 101, State::Finished, "自动完成事件必须排在接取事件之后");
        require(!model.pop(), "自动完成只能产生实际发生的接取和完成事件");
    }

    auto different_states_of_one_quest_are_not_deduplicated_together() -> void
    {
        Model model;
        require(model.observe(101, State::Requested), "接取事件应入队");
        require(model.observe(101, State::Failed), "同一任务失败事件不能被接取事件去重");
        require(model.observe(101, State::Finished), "同一任务完成事件不能被其他状态事件去重");
        require_event(model, 101, State::Requested, "同一任务的接取顺序错误");
        require_event(model, 101, State::Failed, "同一任务的失败顺序错误");
        require_event(model, 101, State::Finished, "同一任务的完成顺序错误");
        require(!model.pop(), "同一任务每种实际状态只能保留一个本链事件");
    }

    auto chained_events_follow_fifo_without_discarding_pending_events() -> void
    {
        Model model;
        require(model.observe(101, State::Finished), "任务 A 完成应入队");
        require(model.observe(900, State::Requested), "原本已经等待处理的事件应入队");
        require_event(model, 101, State::Finished, "应先处理任务 A 完成");

        // 模拟 A 的规则修改 B：只把 B 排入队尾，不能抢在已有事件前执行。
        require(model.observe(102, State::Finished), "A 的规则完成 B 后，B 应允许入队");
        require_event(model, 900, State::Requested, "已有待处理事件不能因规则连锁丢失或被插队");
        require_event(model, 102, State::Finished, "应在先前事件处理后执行 B 完成规则");

        // 模拟 B 的规则继续修改 C，事件链不依赖帧、计时器或递归调用。
        require(model.observe(103, State::Finished), "B 的规则完成 C 后，C 应允许入队");
        require_event(model, 103, State::Finished, "C 完成应按连锁产生顺序执行");
        require(!model.pop(), "A 到 B 到 C 的事件链处理完后队列应为空");
    }

    auto a_reset_and_recomplete_loop_is_suppressed_within_one_chain() -> void
    {
        Model model;
        require(model.observe(101, State::Finished), "A 首次完成应入队");
        require_event(model, 101, State::Finished, "应取出 A 首次完成事件");
        require(model.observe(102, State::Finished), "A 触发 B 完成应入队");
        require_event(model, 102, State::Finished, "应取出 B 完成事件");

        // 模拟 B 删除并再次完成 A：删除基线不得解除当前同步链的防环记录。
        model.forget(101);
        require(!model.observe(101, State::Finished), "同一同步链删除并重做 A 不得再次触发 A 完成");
        require(!model.pop(), "循环依赖不能不断追加同一任务同一状态");
        model.finish_chain();

        require(!model.observe(101, State::Finished), "本链被抑制的真实变化仍必须更新基线");
        require(!model.observe(101, State::Unrequested), "取消接取只更新基线");
        require(model.observe(101, State::Finished), "后续独立链重新完成 A 时应正常触发");
        require_event(model, 101, State::Finished, "本链防环不能永久禁止该任务再次触发");
        require(!model.pop(), "独立链也只应产生一次完成事件");
    }

    auto forgetting_does_not_remove_already_queued_events() -> void
    {
        Model model;
        require(model.observe(101, State::Requested), "删除前已实际发生的接取应入队");
        model.forget(101);
        require(!model.observe(101, State::Requested), "队列尚未处理时删除重接也不得逃过本链去重");
        require_event(model, 101, State::Requested, "删除基线不能抹去已经发生的待处理事件");
        require(!model.pop(), "删除重接不能在同一链生成第二次接取事件");
        model.finish_chain();

        model.forget(101);
        require(model.observe(101, State::Requested), "后续独立链删除后重新接取必须正常触发");
        require_event(model, 101, State::Requested, "新一轮接取应正常生成事件");
        require(!model.pop(), "重新接取不应重放历史事件");
    }

    auto restored_save_baselines_do_not_replay_historical_rewards() -> void
    {
        Model model;
        model.seed(101, State::Finished);
        model.seed(102, State::Requested);
        require(!model.pop(), "读取存档设置基线不能生成历史接取或完成事件");
        require(!model.observe(101, State::Finished), "已完成存档的重复通知不得再发完成奖励");
        require(!model.observe(102, State::Requested), "存档内已接取任务不能因恢复状态再次触发");
        require(model.observe(102, State::Finished), "读档后新发生的完成必须正常触发");
        require_event(model, 102, State::Finished, "恢复基线后只应触发后续真实变化");
        require(!model.pop(), "恢复存档不能夹带历史奖励事件");
    }

    auto changing_save_discards_old_queue_baselines_and_chain_deduplication() -> void
    {
        Model model;
        model.seed(101, State::Finished);
        require(model.observe(102, State::Requested), "切档前存在尚未处理的接取事件");
        model.reset();
        require(!model.pop(), "切档必须丢弃旧存档尚未处理的事件");

        require(model.observe(101, State::Finished), "旧存档的完成基线不能污染新存档同 ID 任务");
        require(model.observe(102, State::Requested), "旧存档的本链去重记录不能压制新存档事件");
        require_event(model, 101, State::Finished, "新存档完成事件应使用新基线");
        require_event(model, 102, State::Requested, "新存档接取事件应独立处理");
        require(!model.pop(), "切档后不得重放旧队列");
    }
}

auto main() -> int
{
    initial_lifecycle_changes_enqueue_events();
    repeated_notifications_do_not_replay_events();
    non_trigger_states_still_update_the_baseline();
    immediate_completion_preserves_both_transitions();
    different_states_of_one_quest_are_not_deduplicated_together();
    chained_events_follow_fifo_without_discarding_pending_events();
    a_reset_and_recomplete_loop_is_suppressed_within_one_chain();
    forgetting_does_not_remove_already_queued_events();
    restored_save_baselines_do_not_replay_historical_rewards();
    changing_save_discards_old_queue_baselines_and_chain_deduplication();
    return 0;
}
