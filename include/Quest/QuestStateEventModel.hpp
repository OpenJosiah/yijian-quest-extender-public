#pragma once

#include <cstdint>
#include <deque>
#include <optional>
#include <unordered_map>
#include <unordered_set>

namespace QuestExtender::QuestStateEvents
{
    // 与原生任务记录的状态字节一致；取消接取只改变基线，不产生配置事件。
    enum class State : uint8_t
    {
        None = 0,
        Requested = 1,
        Failed = 2,
        Unrequested = 3,
        Finished = 4,
    };

    struct Event
    {
        int32_t quest_id{};
        State state{};
    };

    // 只保存纯值。原生状态通知负责 observe，Runtime 在原生修改完整返回、
    // 且当前规则组结束后消费 FIFO；这里不持有 UObject，也不依赖时钟或帧。
    class Model
    {
      public:
        auto seed(int32_t quest_id, State state) -> void
        {
            m_states[quest_id] = state;
        }

        [[nodiscard]] auto observe(int32_t quest_id, State state) -> bool
        {
            auto& previous = m_states[quest_id];
            if (previous == state)
            {
                return false;
            }
            previous = state;
            if (state != State::Requested && state != State::Failed && state != State::Finished)
            {
                return false;
            }
            const auto key = (static_cast<uint64_t>(static_cast<uint32_t>(quest_id)) << 8) |
                static_cast<uint8_t>(state);
            if (!m_seen.insert(key).second)
            {
                return false;
            }
            m_pending.push_back({quest_id, state});
            return true;
        }

        auto forget(int32_t quest_id) -> void
        {
            // RQuest/清理子任务允许以后重新接取，但不能借删除逃过本次连锁防环。
            m_states.erase(quest_id);
        }

        [[nodiscard]] auto pop() -> std::optional<Event>
        {
            if (m_pending.empty())
            {
                return std::nullopt;
            }
            const auto event = m_pending.front();
            m_pending.pop_front();
            return event;
        }

        auto finish_chain() -> void
        {
            if (m_pending.empty())
            {
                m_seen.clear();
            }
        }

        auto reset() -> void
        {
            m_states.clear();
            m_pending.clear();
            m_seen.clear();
        }

      private:
        std::unordered_map<int32_t, State> m_states;
        std::deque<Event> m_pending;
        std::unordered_set<uint64_t> m_seen;
    };
}
