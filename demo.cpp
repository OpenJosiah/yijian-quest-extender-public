#include "Quest/QuestStateEventModel.hpp"
#include <iostream>

using namespace QuestExtender::QuestStateEvents;

int main()
{
    Model queue;
    // 读档只建立基线，不补发旧存档里的完成事件。
    queue.seed(101, State::Requested);
    (void)queue.observe(101, State::Finished);
    (void)queue.observe(101, State::Finished);
    (void)queue.observe(202, State::Requested);

    int processed{};
    while (const auto event = queue.pop())
    {
        ++processed;
        std::cout << event->quest_id << ' '
                  << (event->state == State::Finished ? "finished" : "requested") << '\n';
        if (event->quest_id == 101)
        {
            // 处理第一条时新产生的事件应该排在 202 后面。
            (void)queue.observe(303, State::Finished);
        }
        if (event->quest_id == 303)
        {
            queue.forget(101);
            if (queue.observe(101, State::Finished)) return 1;
        }
    }
    queue.finish_chain();
    return processed == 3 ? 0 : 1;
}
