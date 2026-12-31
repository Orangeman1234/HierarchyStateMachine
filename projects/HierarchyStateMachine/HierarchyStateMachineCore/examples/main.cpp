/**
 * @file      main.cpp
 * @brief     Demonstrate hierarchical states, guards, and strategies.
 *
 * @copyright Copyright (c) 2026 Atsushi Oshiro
 * @license   MIT License
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in all
 * copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 * SOFTWARE.
 */

#include <HierarchyStateMachine/HierarchyStateMachine.hpp>

#include <exception>
#include <iostream>
#include <tuple>

namespace hsm = HierarchyStateMachine;
namespace ssm = SimpleStateMachine;

struct AppContext;
struct Working;
using WorkingStrategy = ssm::SMStrategyBase<Working, AppContext>;

struct Device {
    bool can_stop = true;
};
struct AppContext : ssm::SMContextBase<Device, WorkingStrategy> {
    using ssm::SMContextBase<Device, WorkingStrategy>::SMContextBase;
};

struct Online : hsm::HierarchicalStateBase {
    explicit Online(AppContext&) {}
    void on_entry() override { std::cout << "Enter Online\n"; }
    void on_exit() override { std::cout << "Exit Online\n"; }
    void Act() override { std::cout << "Online action\n"; }
};
struct Operating : hsm::HierarchicalStateBase {
    explicit Operating(AppContext&) {}
    void on_entry() override { std::cout << "Enter Operating\n"; }
    void on_exit() override { std::cout << "Exit Operating\n"; }
};
struct Working : hsm::HierarchicalStateBase {
    explicit Working(AppContext& context) : context(context) {}
    void on_entry() override { context.get<WorkingStrategy>().on_entry(*this, context); }
    void on_exit() override { context.get<WorkingStrategy>().on_exit(*this, context); }
    void Act() override { context.get<WorkingStrategy>().on_action(*this, context); }
    AppContext& context;
};
struct Offline : hsm::HierarchicalStateBase {
    explicit Offline(AppContext&) {}
    void on_entry() override { std::cout << "Enter Offline\n"; }
};
struct WorkingBehavior : WorkingStrategy {
    void on_entry(Working&, AppContext&) override { std::cout << "Enter Working\n"; }
    void on_exit(Working&, AppContext&) override { std::cout << "Exit Working\n"; }
    void on_action(Working&, AppContext&) override { std::cout << "Working action\n"; }
};
struct Stop : ssm::EventBase {};
struct Start : ssm::EventBase {};
using Nodes = std::tuple<hsm::StateNode<Online, void, Operating>,
                         hsm::StateNode<Operating, Online, Working>,
                         hsm::StateNode<Working, Operating>,
                         hsm::StateNode<Offline>>;
using View = hsm::ActiveStatesView<Nodes>;
using StopGuardBase = hsm::HierarchicalTransitionGuardBase<Online, Stop, Offline, AppContext, View>;
struct StopGuard : StopGuardBase {
    bool CanTrans(const Online&, const Stop&, const Offline&, const AppContext& context,
                  const View& active) const override
    {
        return context.get<Device>().can_stop && active.is_active<Working>();
    }
};
using Machine = hsm::StateMachine<
    Online, Nodes,
    std::tuple<ssm::Transition<Online, Stop, Offline, StopGuardBase>,
               ssm::Transition<Offline, Start, Online>>, AppContext>;

int main()
{
    try {
        Device device;
        WorkingBehavior strategy;
        AppContext context(device, strategy);
        StopGuard guard;
        Machine machine(context, ssm::bind_transition_guard<0>(guard));
        machine.start();
        std::cout << "Active levels: " << machine.depth() << '\n';
        machine.execute_action<Online>();
        machine.execute_action<Working>();
        machine.process_event(Stop{});
        std::cout << "Offline active: " << std::boolalpha << machine.is_active<Offline>() << '\n';
    } catch (const std::exception& error) {
        std::cerr << "Error: " << error.what() << '\n';
        return 1;
    }
}
