/**
 * @file      test_main.cpp
 * @brief     Test hierarchical state machine behavior.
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

#include <array>
#include <atomic>
#include <exception>
#include <iostream>
#include <stdexcept>
#include <string>
#include <thread>
#include <tuple>
#include <vector>

namespace hsm = HierarchyStateMachine;
namespace ssm = SimpleStateMachine;

struct AppContext;
template <int Number>
struct TestState;

using DeepStrategy = ssm::SMStrategyBase<TestState<3>, AppContext>;
struct Log {
    std::vector<std::string> entries;
    bool throw_entry = false;
    bool throw_exit = false;
    bool throw_action = false;
};
struct AppContext : ssm::SMContextBase<Log, DeepStrategy> {
    using ssm::SMContextBase<Log, DeepStrategy>::SMContextBase;
};

template <int Number>
struct TestState : hsm::HierarchicalStateBase {
    explicit TestState(AppContext& context) : context(context) {}
    void on_entry() override
    {
        if constexpr (Number == 3) {
            context.get<DeepStrategy>().on_entry(*this, context);
        } else {
            context.get<Log>().entries.push_back("E" + std::to_string(Number));
        }
    }
    void on_exit() override
    {
        if constexpr (Number == 3) {
            context.get<DeepStrategy>().on_exit(*this, context);
        } else {
            context.get<Log>().entries.push_back("X" + std::to_string(Number));
        }
    }
    void Act() override
    {
        if constexpr (Number == 3) {
            context.get<DeepStrategy>().on_action(*this, context);
        } else {
            context.get<Log>().entries.push_back("A" + std::to_string(Number));
        }
    }
    AppContext& context;
};

struct TestStrategy : DeepStrategy {
    void on_entry(TestState<3>&, AppContext& context) override
    {
        if (context.get<Log>().throw_entry) {
            throw std::runtime_error("entry error");
        }
        context.get<Log>().entries.push_back("E3");
    }
    void on_exit(TestState<3>&, AppContext& context) override
    {
        if (context.get<Log>().throw_exit) {
            throw std::runtime_error("exit error");
        }
        context.get<Log>().entries.push_back("X3");
    }
    void on_action(TestState<3>&, AppContext& context) override
    {
        if (context.get<Log>().throw_action) {
            throw std::runtime_error("action error");
        }
        context.get<Log>().entries.push_back("A3");
    }
};

using Root = TestState<0>;
using Child = TestState<1>;
using Grandchild = TestState<2>;
using GreatGrandchild = TestState<3>;
using Alternative = TestState<4>;
using OtherRoot = TestState<5>;
using Level4 = TestState<6>;
using Level5 = TestState<7>;

struct Change : ssm::EventBase {};
struct Reset : ssm::EventBase {};
struct Leave : ssm::EventBase {};
struct Return : ssm::EventBase {};
struct Propagate : ssm::EventBase {};
struct Repeat : ssm::EventBase {};
struct Priority : ssm::EventBase {};
struct Tick : ssm::EventBase {};
struct BlockedTick : ssm::EventBase {};
struct ExitNow : ssm::EventBase {};
struct ResumeShallow : ssm::EventBase {};
struct ResumeDeep : ssm::EventBase {};
struct Unknown : ssm::EventBase {};

using Nodes = std::tuple<
    hsm::StateNode<Root, void, Child>,
    hsm::StateNode<Child, Root, Grandchild>,
    hsm::StateNode<Grandchild, Child, GreatGrandchild>,
    hsm::StateNode<GreatGrandchild, Grandchild, Level4>,
    hsm::StateNode<Level4, GreatGrandchild, Level5>,
    hsm::StateNode<Level5, Level4>,
    hsm::StateNode<Alternative, Child>,
    hsm::StateNode<OtherRoot>>;
using View = hsm::ActiveStatesView<Nodes>;
using ParentGuardBase = hsm::HierarchicalTransitionGuardBase<Root, Leave, OtherRoot, AppContext, View>;
struct ParentGuard : ParentGuardBase {
    mutable int calls = 0;
    bool throw_now = false;
    bool CanTrans(const Root&, const Leave&, const OtherRoot&, const AppContext&,
                  const View& active) const override
    {
        ++calls;
        if (throw_now) {
            throw std::runtime_error("guard error");
        }
        return active.is_active<Level5>();
    }
};
struct BlockChild {
    bool operator()(const Level5&, const Propagate&, const Alternative&) const { return false; }
};
struct ContextViewPredicate {
    bool operator()(const Root&, const Leave&, const OtherRoot&, const AppContext& context,
                    const View& active) const
    {
        return !context.get<Log>().entries.empty() && active.is_active<Level5>();
    }
};
struct BlockPriority {
    bool operator()(const Level5&, const Priority&, const OtherRoot&) const { return false; }
};
struct DelegateTick {
    void operator()(GreatGrandchild& state, AppContext&) const { state.Act(); }
};
struct CanTick {
    bool operator()(const GreatGrandchild&, const Tick&, const GreatGrandchild&,
                    const AppContext&, const View& active) const
    {
        return active.is_active<Level5>();
    }
};
struct BlockTick {
    bool operator()(const GreatGrandchild&, const BlockedTick&, const GreatGrandchild&) const
    {
        return false;
    }
};

using Machine = hsm::StateMachine<
    Root, Nodes,
    std::tuple<ssm::Transition<Level5, Change, Alternative>,
               ssm::Transition<Child, Reset, Root>,
               ssm::Transition<Root, Leave, OtherRoot, ParentGuardBase>,
               ssm::Transition<OtherRoot, Return, Child>,
               ssm::Transition<Level5, Propagate, Alternative, BlockChild>,
               ssm::Transition<Child, Propagate, Alternative>,
               ssm::Transition<Alternative, Repeat, Alternative>,
               ssm::Transition<Root, Priority, OtherRoot>,
               ssm::Transition<Level5, Priority, OtherRoot, BlockPriority>,
               ssm::Transition<Level5, Priority, Alternative>,
               hsm::InternalTransition<GreatGrandchild, Tick, DelegateTick, CanTick>,
               hsm::InternalTransition<GreatGrandchild, BlockedTick, DelegateTick, BlockTick>,
               ssm::Transition<Child, ExitNow, OtherRoot>,
               hsm::HistoryTransition<OtherRoot, ResumeShallow, Root, hsm::HistoryMode::shallow>,
               hsm::HistoryTransition<OtherRoot, ResumeDeep, Root, hsm::HistoryMode::deep>>, AppContext>;

void require(bool condition, const char* message)
{
    if (!condition) {
        throw std::runtime_error(message);
    }
}

template <typename Exception, typename F>
void require_throws(F function, const char* message)
{
    try {
        function();
    } catch (const Exception&) {
        return;
    }
    throw std::runtime_error(message);
}

struct Fixture {
    Log log;
    TestStrategy strategy;
    AppContext context{log, strategy};
    ParentGuard guard;
    Machine machine{context, ssm::bind_transition_guard<2>(guard)};
};

void test_hierarchy_and_transitions()
{
    Fixture fixture;
    auto& machine = fixture.machine;
    auto& log = fixture.log.entries;
    require_throws<std::logic_error>([&] { (void)machine.depth(); }, "Not started must throw");
    machine.start();
    require(log == std::vector<std::string>({"E0", "E1", "E2", "E3", "E6", "E7"}),
            "Initial entry order");
    require(machine.depth() == 6, "Six levels must be active");
    require(machine.is_active<Root>() && machine.is_active<Level5>() && !machine.is_active<Alternative>(),
            "Active path mismatch");
    require(&machine.state_at(0) == &machine.active_state<Root>() &&
            &machine.state_at(5) == &machine.active_state<Level5>(), "State access mismatch");
    require_throws<std::out_of_range>([&] { (void)machine.state_at(6); }, "Invalid level must throw");
    require_throws<std::logic_error>([&] { (void)machine.active_state<Alternative>(); },
                                     "Inactive state access must throw");
    log.clear();
    require(machine.execute_action<Root>() && machine.execute_action<GreatGrandchild>() &&
            machine.execute_action<Level5>() && !machine.execute_action<Alternative>(),
            "Actions must execute only on active states");
    require(log == std::vector<std::string>({"A0", "A3", "A7"}), "Strategy action mismatch");
    log.clear();
    require(!machine.process_event(Unknown{}), "Unknown event must not transition");
    require(machine.process_event(Change{}), "Child transition must succeed");
    require(log == std::vector<std::string>({"X7", "X6", "X3", "X2", "E4"}),
            "Sibling transition must preserve common ancestors");
    require(machine.depth() == 3 && machine.is_active<Alternative>(), "Sibling target mismatch");
    log.clear();
    require(!machine.process_event(Leave{}), "Parent guard must see inactive deep child");
    require(fixture.guard.calls == 1 && log.empty(), "Blocked parent must not change states");
    require(machine.process_event(Repeat{}), "Self transition must succeed");
    require(log == std::vector<std::string>({"X4", "E4"}), "Self transition order");
    log.clear();
    require(machine.process_event(Reset{}), "Transition to parent must succeed");
    require(log == std::vector<std::string>({"X4", "X1", "X0", "E0", "E1", "E2", "E3", "E6", "E7"}),
            "External transition to parent must re-enter parent and initial children");
    log.clear();
    require(machine.process_event(Propagate{}), "Blocked child event must propagate to parent");
    require(log == std::vector<std::string>({"X7", "X6", "X3", "X2", "X1", "E1", "E4"}),
            "External parent-to-child transition order");
    log.clear();
    require(machine.process_event(Reset{}), "Reset must restore initial path");
    log.clear();
    require(machine.process_event(Leave{}), "Parent guard must see active deep child");
    require(fixture.guard.calls == 2, "Parent guard calls");
    require(log == std::vector<std::string>({"X7", "X6", "X3", "X2", "X1", "X0", "E5"}),
            "Cross-root transition order");
    require(machine.depth() == 1 && machine.is_active<OtherRoot>(), "Cross-root target mismatch");
    log.clear();
    require(machine.process_event(Return{}), "Transition into child must succeed");
    require(log == std::vector<std::string>({"X5", "E0", "E1", "E2", "E3", "E6", "E7"}),
            "Transition into child must enter ancestors and initial descendants");
}

void test_bindings_and_faults()
{
    Log log;
    TestStrategy strategy;
    AppContext context(log, strategy);
    ParentGuard guard;
    require_throws<std::invalid_argument>([&] { Machine machine(context); }, "Missing guard must throw");
    require_throws<std::invalid_argument>([&] {
        Machine machine(context, ssm::bind_transition_guard<2>(guard),
                        ssm::bind_transition_guard<2>(guard));
    }, "Duplicate guards must throw");
    Machine machine(context, ssm::bind_transition_guard<2>(guard));
    machine.start();
    guard.throw_now = true;
    require_throws<std::runtime_error>([&] { (void)machine.process_event(Leave{}); },
                                       "Guard exception must propagate");
    require(machine.is_active<Level5>(), "Guard exception must not fault or transition");
    guard.throw_now = false;
    log.throw_action = true;
    require_throws<std::runtime_error>([&] { (void)machine.execute_action<GreatGrandchild>(); },
                                       "Action exception must propagate");
    require_throws<std::logic_error>([&] { (void)machine.depth(); }, "Faulted machine must reject access");

    Fixture entry_failure;
    entry_failure.log.throw_entry = true;
    require_throws<std::runtime_error>([&] { entry_failure.machine.start(); },
                                       "Entry exception must propagate");
    require_throws<std::logic_error>([&] { (void)entry_failure.machine.depth(); },
                                     "Entry failure must fault the machine");

    Fixture exit_failure;
    exit_failure.machine.start();
    exit_failure.log.throw_exit = true;
    require_throws<std::runtime_error>([&] { (void)exit_failure.machine.process_event(Change{}); },
                                       "Exit exception must propagate");
    require_throws<std::logic_error>([&] { (void)exit_failure.machine.depth(); },
                                     "Exit failure must fault the machine");
}

void test_transition_priority()
{
    Fixture fixture;
    fixture.machine.start();
    fixture.log.entries.clear();
    require(fixture.machine.process_event(Priority{}), "Priority event must transition");
    require(fixture.machine.is_active<Alternative>(), "Deepest valid transition must win");
    require(fixture.log.entries == std::vector<std::string>({"X7", "X6", "X3", "X2", "E4"}),
            "Blocked candidate must fall through to the next transition before the parent");
}

void test_internal_transitions()
{
    Fixture fixture;
    fixture.machine.start();
    fixture.log.entries.clear();
    require(fixture.machine.process_event(Tick{}), "Internal transition must handle its event");
    require(fixture.log.entries == std::vector<std::string>({"A3"}),
            "Internal transition must execute action without exit or entry");
    require(fixture.machine.depth() == 6 && fixture.machine.is_active<Level5>(),
            "Internal transition must preserve the entire active path");
    fixture.log.entries.clear();
    require(!fixture.machine.process_event(BlockedTick{}), "Guard must block internal transition");
    require(fixture.log.entries.empty(), "Blocked internal transition must not execute action");
    fixture.log.throw_action = true;
    require_throws<std::runtime_error>([&] { (void)fixture.machine.process_event(Tick{}); },
                                       "Internal action exception must propagate");
    require_throws<std::logic_error>([&] { (void)fixture.machine.depth(); },
                                     "Internal action exception must fault the machine");
}

void test_history()
{
    Fixture fixture;
    auto& machine = fixture.machine;
    machine.start();
    require(machine.process_event(Change{}) && machine.is_active<Alternative>(), "Prepare history");
    require(machine.process_event(ExitNow{}) && machine.is_active<OtherRoot>(), "Exit composite");
    fixture.log.entries.clear();
    require(machine.process_event(ResumeShallow{}), "Shallow history must transition");
    require(machine.is_active<Level5>() && !machine.is_active<Alternative>(),
            "Shallow history must restore the direct child and its initial descendants");
    require(fixture.log.entries == std::vector<std::string>({"X5", "E0", "E1", "E2", "E3", "E6", "E7"}),
            "Shallow history entry order");

    require(machine.process_event(Change{}) && machine.is_active<Alternative>(), "Prepare deep history");
    require(machine.process_event(ExitNow{}), "Exit before deep history");
    fixture.log.entries.clear();
    require(machine.process_event(ResumeDeep{}), "Deep history must transition");
    require(machine.is_active<Alternative>() && !machine.is_active<Grandchild>(),
            "Deep history must restore descendants");
    require(fixture.log.entries == std::vector<std::string>({"X5", "E0", "E1", "E4"}),
            "Deep history entry order");

    using FreshMachine = hsm::StateMachine<
        OtherRoot, Nodes,
        std::tuple<hsm::HistoryTransition<OtherRoot, ResumeDeep, Root, hsm::HistoryMode::deep>>,
        AppContext>;
    Log log;
    TestStrategy strategy;
    AppContext context(log, strategy);
    FreshMachine fresh(context);
    fresh.start();
    require(fresh.process_event(ResumeDeep{}) && fresh.is_active<Level5>(),
            "History without a previous exit must use the initial path");
}

struct FlatA : hsm::HierarchicalStateBase {
    void Act() override { ++actions; }
    int actions = 0;
};
struct FlatB : hsm::HierarchicalStateBase {};
struct Go : ssm::EventBase {};
using FlatGuard = ssm::TransitionGuardBase<FlatA, Go, FlatB>;
struct FlatGuardImpl : FlatGuard {
    bool CanTrans(const FlatA&, const Go&, const FlatB&) const override { return true; }
};
struct Payload : ssm::EventBase {
    explicit Payload(int amount) : amount(amount) {}
    int amount;
};
struct ApplyPayload {
    void operator()(FlatA& state, const Payload& event) const { state.actions += event.amount; }
};
using FlatNodes = std::tuple<hsm::StateNode<FlatA>, hsm::StateNode<FlatB>>;
using FlatView = hsm::ActiveStatesView<FlatNodes>;
using FlatHierarchyGuard = hsm::HierarchicalTransitionGuardBase<FlatA, Go, FlatB, void, FlatView>;
struct FlatHierarchyGuardImpl : FlatHierarchyGuard {
    bool CanTrans(const FlatA&, const Go&, const FlatB&, const FlatView& active) const override
    {
        return active.is_active<FlatA>() && !active.is_active<FlatB>();
    }
};
struct ViewPredicate {
    bool operator()(const FlatA&, const Go&, const FlatB&, const FlatView& active) const
    {
        return active.is_active<FlatA>();
    }
};
struct Increment {
    void operator()(FlatA& state) const { ++state.actions; }
};
struct ActionAllowed : ssm::ActionGuardBase<FlatA> {
    bool allowed = false;
    bool CanAct(const FlatA&) const override { return allowed; }
};

void test_existing_guard_base()
{
    using FlatMachine = hsm::StateMachine<
        FlatA, FlatNodes,
        std::tuple<ssm::Transition<FlatA, Go, FlatB, FlatGuard>>>;
    FlatGuardImpl guard;
    FlatMachine machine(ssm::bind_transition_guard<0>(guard));
    machine.start();
    ActionAllowed action_guard;
    require(machine.execute_action<FlatA>(), "State Act must run without a context");
    require(!machine.execute_action<FlatA, Increment>(action_guard), "Action guard must block");
    action_guard.allowed = true;
    require(machine.execute_action<FlatA, Increment>(action_guard), "Action guard must permit");
    require(machine.execute_action<FlatA, Increment>(), "Callable action must run");
    require(machine.active_state<FlatA>().actions == 3, "Actions must affect the active state");
    require(machine.process_event(Go{}) && machine.is_active<FlatB>(),
            "Existing transition guard base must be supported");
}

void test_context_free_hierarchy_guards()
{
    using BaseMachine = hsm::StateMachine<
        FlatA, FlatNodes, std::tuple<ssm::Transition<FlatA, Go, FlatB, FlatHierarchyGuard>>>;
    FlatHierarchyGuardImpl guard;
    BaseMachine bound(ssm::bind_transition_guard<0>(guard));
    bound.start();
    require(bound.process_event(Go{}) && bound.is_active<FlatB>(),
            "Context-free hierarchical guard base must receive the active view");

    using FunctorMachine = hsm::StateMachine<
        FlatA, FlatNodes, std::tuple<ssm::Transition<FlatA, Go, FlatB, ViewPredicate>>>;
    FunctorMachine functor;
    functor.start();
    require(functor.process_event(Go{}) && functor.is_active<FlatB>(),
            "Context-free guard function object must receive the active view");
}

void test_internal_event_payload()
{
    using PayloadMachine = hsm::StateMachine<
        FlatA, FlatNodes, std::tuple<hsm::InternalTransition<FlatA, Payload, ApplyPayload>>>;
    PayloadMachine machine;
    machine.start();
    require(machine.process_event(Payload{7}) && machine.active_state<FlatA>().actions == 7,
            "Internal actions must receive event payloads");
}

void test_context_view_functor()
{
    using FunctorMachine = hsm::StateMachine<
        Root, Nodes, std::tuple<ssm::Transition<Root, Leave, OtherRoot, ContextViewPredicate>>,
        AppContext>;
    Log log;
    TestStrategy strategy;
    AppContext context(log, strategy);
    FunctorMachine machine(context);
    machine.start();
    require(machine.process_event(Leave{}) && machine.is_active<OtherRoot>(),
            "Guard function object must receive context and active view");
}

struct PlainState : ssm::StateBase {};
struct PlainAction {
    void operator()(PlainState&) const {}
};

void test_plain_state_base()
{
    using PlainMachine =
        hsm::StateMachine<PlainState, std::tuple<hsm::StateNode<PlainState>>, std::tuple<>>;
    PlainMachine machine;
    machine.start();
    require(machine.execute_action<PlainState, PlainAction>(),
            "Existing StateBase-derived states and callable actions must work");
}

template <int Number>
struct ParallelState : hsm::HierarchicalStateBase {
    explicit ParallelState(AppContext& context) : context(context) {}
    void on_entry() override { context.get<Log>().entries.push_back("E" + std::to_string(Number)); }
    void on_exit() override { context.get<Log>().entries.push_back("X" + std::to_string(Number)); }
    void Act() override { context.get<Log>().entries.push_back("A" + std::to_string(Number)); }
    AppContext& context;
};

using ParallelRoot = ParallelState<10>;
using ParallelOff = ParallelState<11>;
using Left0 = ParallelState<12>;
using Left1 = ParallelState<13>;
using LeafA = ParallelState<14>;
using LeafB = ParallelState<15>;
using Right0 = ParallelState<16>;
using Right1 = ParallelState<17>;
struct LeftRegion {};
struct RightRegion {};
struct Both : ssm::EventBase {};
struct NextLeaf : ssm::EventBase {};
struct Cross : ssm::EventBase {};
struct ParallelExit : ssm::EventBase {};
struct ParallelResumeShallow : ssm::EventBase {};
struct ParallelResumeDeep : ssm::EventBase {};
struct ParallelInternal : ssm::EventBase {};
struct ParallelMixed : ssm::EventBase {};
struct ParallelGuardError : ssm::EventBase {};
struct ConflictChoice : ssm::EventBase {};
using ParallelNodes = std::tuple<
    hsm::StateNode<ParallelRoot>,
    hsm::StateNode<ParallelOff>,
    hsm::StateNode<Left0, ParallelRoot, void, LeftRegion>,
    hsm::StateNode<Left1, ParallelRoot, LeafA, LeftRegion>,
    hsm::StateNode<LeafA, Left1>,
    hsm::StateNode<LeafB, Left1>,
    hsm::StateNode<Right0, ParallelRoot, void, RightRegion>,
    hsm::StateNode<Right1, ParallelRoot, void, RightRegion>>;
using ParallelRegions = std::tuple<hsm::Region<ParallelRoot, LeftRegion, Left0>,
                                   hsm::Region<ParallelRoot, RightRegion, Right0>>;
using ParallelView = hsm::ActiveStatesView<ParallelNodes>;
struct RightSnapshotGuard {
    bool operator()(const Right0&, const Both&, const Right1&, const AppContext&,
                    const ParallelView& active) const
    {
        return active.is_active<Left0>() && active.is_active<Right0>();
    }
};
struct ThrowingParallelGuard {
    bool operator()(const Right0&, const ParallelGuardError&, const Right1&) const
    {
        throw std::runtime_error("parallel guard error");
    }
};
template <typename State>
struct InvokeAct {
    void operator()(State& state) const { state.Act(); }
};
using ParallelMachine = hsm::StateMachine<
    ParallelRoot, ParallelNodes,
    std::tuple<ssm::Transition<Left0, Both, Left1>,
               ssm::Transition<Right0, Both, Right1, RightSnapshotGuard>,
               ssm::Transition<LeafA, NextLeaf, LeafB>,
               ssm::Transition<Left1, Cross, Right0>,
               hsm::InternalTransition<Right1, Cross, InvokeAct<Right1>>,
               ssm::Transition<ParallelRoot, ParallelExit, ParallelOff>,
               hsm::HistoryTransition<ParallelOff, ParallelResumeShallow, ParallelRoot,
                                      hsm::HistoryMode::shallow>,
               hsm::HistoryTransition<ParallelOff, ParallelResumeDeep, ParallelRoot,
                                      hsm::HistoryMode::deep>,
               ssm::Transition<ParallelRoot, ParallelInternal, ParallelOff>,
               hsm::InternalTransition<Left1, ParallelInternal, InvokeAct<Left1>>,
               hsm::InternalTransition<Right1, ParallelInternal, InvokeAct<Right1>>,
               hsm::InternalTransition<Left1, ParallelMixed, InvokeAct<Left1>>,
               ssm::Transition<Right1, ParallelMixed, Right0>,
               ssm::Transition<Left0, ParallelGuardError, Left1>,
               ssm::Transition<Right0, ParallelGuardError, Right1, ThrowingParallelGuard>,
               ssm::Transition<Left0, ConflictChoice, Left1>,
               ssm::Transition<Right0, ConflictChoice, Left1>,
               ssm::Transition<Right0, ConflictChoice, Right1>>,
    AppContext, ParallelRegions>;

void test_orthogonal_regions()
{
    Log log;
    TestStrategy strategy;
    AppContext context(log, strategy);
    ParallelMachine machine(context);
    machine.start();
    require(log.entries == std::vector<std::string>({"E10", "E12", "E16"}),
            "Regions must enter in declaration order");
    require(machine.active_count() == 3 && machine.depth() == 2 &&
            machine.is_active<Left0>() && machine.is_active<Right0>(),
            "Both region initial states must be active");
    require_throws<std::logic_error>([&] { (void)machine.state_at(1); },
                                     "Ambiguous level lookup must throw");
    require_throws<std::out_of_range>([&] { (void)machine.active_state_at(3); },
                                      "Invalid active index must throw");
    require(&machine.active_state_at(0) == &machine.active_state<ParallelRoot>() &&
            &machine.active_state_at(1) == &machine.active_state<Left0>() &&
            &machine.active_state_at(2) == &machine.active_state<Right0>(),
            "Active state enumeration must use declaration order");
    log.entries.clear();
    require(machine.process_event(Both{}), "Event must reach both regions");
    require(machine.is_active<LeafA>() && machine.is_active<Right1>(),
            "Both non-conflicting transitions must execute using the original guard snapshot");
    require(log.entries == std::vector<std::string>({"X16", "X12", "E13", "E14", "E17"}),
            "Parallel transition exit and entry order");
    log.entries.clear();
    require(machine.process_event(ParallelInternal{}), "Internal events must reach both regions");
    require(log.entries == std::vector<std::string>({"A13", "A17"}) &&
            machine.is_active<ParallelRoot>() && machine.is_active<LeafA>() &&
            machine.is_active<Right1>(), "Child handlers must take precedence over parent transition");
    log.entries.clear();
    require(machine.process_event(Cross{}), "Cross-region transition must succeed");
    require(machine.is_active<Left0>() && machine.is_active<Right0>() &&
            machine.is_active<ParallelRoot>(), "Cross-region transition must reset other regions");
    require(log.entries == std::vector<std::string>({"X14", "X17", "X13", "E12", "E16"}),
            "Cross-region transition order");
}

void test_parallel_selection_and_guard_failure()
{
    Log log;
    TestStrategy strategy;
    AppContext context(log, strategy);
    ParallelMachine machine(context);
    machine.start();
    log.entries.clear();
    require_throws<std::runtime_error>([&] { (void)machine.process_event(ParallelGuardError{}); },
                                      "Parallel guard exception must propagate");
    require(log.entries.empty() && machine.is_active<Left0>() && machine.is_active<Right0>(),
            "All guards must finish before any transition changes state");
    require(machine.process_event(Both{}), "Machine must remain usable after a guard exception");
    log.entries.clear();
    require(machine.process_event(ParallelMixed{}), "Internal and external transitions must coexist");
    require(log.entries == std::vector<std::string>({"X17", "A13", "E16"}) &&
            machine.is_active<LeafA>() && machine.is_active<Right0>(),
            "Mixed parallel transitions must exit, act and enter in order");
}

void test_parallel_conflict_priority()
{
    Log log;
    TestStrategy strategy;
    AppContext context(log, strategy);
    ParallelMachine machine(context);
    machine.start();
    log.entries.clear();
    require(machine.process_event(ConflictChoice{}), "Non-conflicting earlier transition must run");
    require(machine.is_active<LeafA>() && machine.is_active<Right0>() &&
            !machine.is_active<Right1>(), "A conflicting first enabled choice must not fall through");
    require(log.entries == std::vector<std::string>({"X12", "E13", "E14"}),
            "Conflicting transition must not exit the other region");
}

void test_conflicted_child_does_not_propagate()
{
    using RootState = ParallelState<20>;
    using LeftState = ParallelState<21>;
    using LeftLeaf = ParallelState<22>;
    using RightState = ParallelState<23>;
    using RightLeaf = ParallelState<24>;
    using ConflictNodes = std::tuple<
        hsm::StateNode<RootState>,
        hsm::StateNode<LeftState, RootState, LeftLeaf, LeftRegion>,
        hsm::StateNode<LeftLeaf, LeftState>,
        hsm::StateNode<RightState, RootState, RightLeaf, RightRegion>,
        hsm::StateNode<RightLeaf, RightState>>;
    using ConflictRegions = std::tuple<hsm::Region<RootState, LeftRegion, LeftState>,
                                       hsm::Region<RootState, RightRegion, RightState>>;
    using ConflictMachine = hsm::StateMachine<
        RootState, ConflictNodes,
        std::tuple<hsm::InternalTransition<LeftLeaf, ConflictChoice, InvokeAct<LeftLeaf>>,
                   ssm::Transition<RightLeaf, ConflictChoice, LeftLeaf>,
                   hsm::InternalTransition<RightState, ConflictChoice, InvokeAct<RightState>>>,
        AppContext, ConflictRegions>;
    Log log;
    TestStrategy strategy;
    AppContext context(log, strategy);
    ConflictMachine machine(context);
    machine.start();
    log.entries.clear();
    require(machine.process_event(ConflictChoice{}), "The first internal transition must run");
    require(log.entries == std::vector<std::string>({"A22"}) && machine.is_active<RightLeaf>(),
            "A conflicted child candidate must not propagate to its parent");
}

void test_parallel_history()
{
    Log log;
    TestStrategy strategy;
    AppContext context(log, strategy);
    ParallelMachine machine(context);
    machine.start();
    require(machine.process_event(Both{}) && machine.process_event(NextLeaf()),
            "Prepare parallel deep history");
    require(machine.is_active<LeafB>() && machine.is_active<Right1>(), "History preparation");
    require(machine.process_event(ParallelExit{}) && machine.is_active<ParallelOff>(),
            "Exit all parallel regions");
    require(machine.process_event(ParallelResumeShallow{}), "Restore shallow parallel history");
    require(machine.is_active<Left1>() && machine.is_active<LeafA>() &&
            machine.is_active<Right1>(), "Shallow history must restore each region's direct child");
    require(machine.process_event(NextLeaf{}) && machine.process_event(ParallelExit{}),
            "Prepare second parallel history");
    require(machine.process_event(ParallelResumeDeep{}), "Restore deep parallel history");
    require(machine.is_active<LeafB>() && machine.is_active<Right1>(),
            "Deep history must restore descendants in all regions");

    using FreshParallelMachine = hsm::StateMachine<
        ParallelOff, ParallelNodes,
        std::tuple<hsm::HistoryTransition<ParallelOff, ParallelResumeDeep, ParallelRoot,
                                          hsm::HistoryMode::deep>>,
        AppContext, ParallelRegions>;
    FreshParallelMachine fresh(context);
    fresh.start();
    require(fresh.process_event(ParallelResumeDeep{}) && fresh.is_active<Left0>() &&
            fresh.is_active<Right0>(), "First history entry must initialize every region");
}

struct TraceRecorder : ssm::TraceSink {
    std::array<ssm::TraceRecord, 128> records{};
    std::size_t size = 0;
    bool overflow = false;

    void on_trace(const ssm::TraceRecord& record) noexcept override
    {
        if (size == records.size()) {
            overflow = true;
            return;
        }
        records[size++] = record;
    }
};

void test_parallel_trace()
{
    using K = ssm::TraceKind;
    Log log;
    TestStrategy strategy;
    AppContext context(log, strategy);
    TraceRecorder recorder;
    ParallelMachine machine(context);
    machine.set_trace_sink(&recorder);
    machine.start();
    require(recorder.size == 3 && recorder.records[0].state_index == 0 &&
            recorder.records[1].state_index == 2 && recorder.records[2].state_index == 6,
            "Parallel initial entry trace must follow region order");
    recorder.size = 0;
    require(machine.process_event(Both{}), "Both parallel transitions must run");
    const std::array expected{K::event_received, K::guard_passed, K::transition_selected,
                              K::guard_passed, K::transition_selected,
                              K::state_exit, K::state_exit,
                              K::state_entry, K::state_entry, K::state_entry,
                              K::event_handled};
    require(recorder.size == expected.size(), "Parallel trace must include both transitions");
    for (std::size_t index = 0; index < expected.size(); ++index) {
        require(recorder.records[index].kind == expected[index], "Parallel trace order mismatch");
    }
    require(recorder.records[2].transition_index == 0 &&
            recorder.records[4].transition_index == 1 &&
            recorder.records[5].state_index == 6 && recorder.records[6].state_index == 2 &&
            recorder.records[7].state_index == 3 && recorder.records[8].state_index == 4 &&
            recorder.records[9].state_index == 7,
            "Parallel trace indices must reflect exit and entry order");

    recorder.size = 0;
    require(machine.process_event(ParallelInternal{}), "Parallel internal actions must run");
    require(recorder.size == 8 && recorder.records[1].kind == K::guard_passed &&
            recorder.records[2].kind == K::transition_selected &&
            recorder.records[3].kind == K::guard_passed &&
            recorder.records[4].kind == K::transition_selected &&
            recorder.records[5].kind == K::action && recorder.records[5].transition_index == 9 &&
            recorder.records[6].kind == K::action && recorder.records[6].transition_index == 10 &&
            recorder.records[7].kind == K::event_handled,
            "Internal transitions must trace actions without entry or exit");
    recorder.size = 0;
    require(machine.execute_action<Left1>() && recorder.size == 1 &&
            recorder.records[0].kind == K::action && recorder.records[0].state_index == 3 &&
            recorder.records[0].action == "Act",
            "Explicit hierarchical Act must be traced");

    recorder.size = 0;
    require(machine.process_event(NextLeaf{}) && machine.process_event(ParallelExit{}),
            "Prepare history for trace");
    recorder.size = 0;
    require(machine.process_event(ParallelResumeDeep{}), "Restore traced deep history");
    const std::array history_entries{0U, 3U, 5U, 7U};
    std::size_t found = 0;
    for (std::size_t index = 0; index < recorder.size; ++index) {
        if (recorder.records[index].kind == K::state_entry) {
            require(found < history_entries.size() &&
                    recorder.records[index].state_index == history_entries[found],
                    "History entry trace must identify restored states");
            ++found;
        }
    }
    require(found == history_entries.size() && !recorder.overflow,
            "Deep history must trace all restored states");

    ParallelMachine conflict(context);
    recorder.size = 0;
    conflict.set_trace_sink(&recorder);
    conflict.start();
    recorder.size = 0;
    require(conflict.process_event(ConflictChoice{}), "First parallel choice must run");
    bool found_conflict = false;
    for (std::size_t index = 0; index < recorder.size; ++index) {
        if (recorder.records[index].kind == K::transition_conflict) {
            found_conflict = recorder.records[index].transition_index == 16;
        }
    }
    require(found_conflict, "A suppressed transition must be traced as a conflict");

    ParallelMachine guarded(context);
    recorder.size = 0;
    guarded.set_trace_sink(&recorder);
    guarded.start();
    recorder.size = 0;
    require_throws<std::runtime_error>([&] { (void)guarded.process_event(ParallelGuardError{}); },
                                       "Parallel guard exception must propagate");
    require(recorder.size == 3 && recorder.records[0].kind == K::event_received &&
            recorder.records[1].kind == K::guard_passed &&
            recorder.records[2].kind == K::transition_selected &&
            guarded.is_active<Left0>() && guarded.is_active<Right0>(),
            "Selection must not imply execution when a later guard throws");
}

void test_stop_and_restart()
{
    Fixture fixture;
    require_throws<std::logic_error>([&] { fixture.machine.stop(); }, "Stop before start must fail");
    fixture.machine.start();
    fixture.log.entries.clear();
    fixture.machine.stop();
    require(fixture.log.entries == std::vector<std::string>({"X7", "X6", "X3", "X2", "X1", "X0"}),
            "Stop must exit states from inner to outer");
    require_throws<std::logic_error>([&] { fixture.machine.stop(); }, "Repeated stop must fail");
    require_throws<std::logic_error>([&] { (void)fixture.machine.depth(); },
                                     "Stopped machine must reject state queries");
    fixture.log.entries.clear();
    fixture.machine.start();
    require(fixture.machine.is_active<Level5>() &&
            fixture.log.entries == std::vector<std::string>({"E0", "E1", "E2", "E3", "E6", "E7"}),
            "Restart must enter the initial hierarchy");

    Fixture failing;
    failing.machine.start();
    failing.log.throw_exit = true;
    require_throws<std::runtime_error>([&] { failing.machine.stop(); },
                                       "Stop must propagate exit failures");
    require_throws<std::logic_error>([&] { failing.machine.start(); },
                                     "Failed stop must fault the machine");

    Log log;
    TestStrategy strategy;
    AppContext context(log, strategy);
    using HistoryMachine = hsm::StateMachine<
        OtherRoot, Nodes,
        std::tuple<ssm::Transition<OtherRoot, Return, Root>,
                   ssm::Transition<Level5, Change, Alternative>,
                   hsm::HistoryTransition<OtherRoot, ResumeDeep, Root, hsm::HistoryMode::deep>>,
        AppContext>;
    HistoryMachine history(context);
    history.start();
    require(history.process_event(Return{}) && history.process_event(Change{}),
            "Prepare non-initial history before stopping");
    history.stop();
    history.start();
    require(history.is_active<OtherRoot>() && history.process_event(ResumeDeep{}) &&
            history.is_active<Alternative>(), "Stop must retain history across restart");

    TraceRecorder recorder;
    ParallelMachine parallel(context);
    parallel.set_trace_sink(&recorder);
    parallel.start();
    require(parallel.process_event(Both{}) && parallel.process_event(NextLeaf()),
            "Prepare parallel states");
    recorder.size = 0;
    log.entries.clear();
    parallel.stop();
    require(log.entries == std::vector<std::string>({"X15", "X17", "X13", "X10"}) &&
            recorder.size == 4 && recorder.records[0].state_index == 5 &&
            recorder.records[1].state_index == 7 && recorder.records[2].state_index == 3 &&
            recorder.records[3].state_index == 0,
            "Stop must trace exits in parallel exit order");
    for (std::size_t index = 0; index < recorder.size; ++index) {
        require(recorder.records[index].kind == ssm::TraceKind::state_exit,
                "Stop must trace each state exit");
    }
}

struct ConcurrentRoot : hsm::HierarchicalStateBase {};
struct ConcurrentChild : hsm::HierarchicalStateBase {
    int value = 0;
    void on_exit() override { ++value; }
    void Act() override { ++value; }
};
struct ConcurrentInactive : hsm::HierarchicalStateBase {};
struct ConcurrentEvent : ssm::EventBase {};

void test_concurrent_state_access()
{
    using ConcurrentNodes = std::tuple<hsm::StateNode<ConcurrentRoot, void, ConcurrentChild>,
                                       hsm::StateNode<ConcurrentChild, ConcurrentRoot>,
                                       hsm::StateNode<ConcurrentInactive>>;
    using ConcurrentMachine = hsm::StateMachine<
        ConcurrentRoot, ConcurrentNodes,
        std::tuple<ssm::Transition<ConcurrentChild, ConcurrentEvent, ConcurrentChild>>>;
    ConcurrentMachine machine;
    machine.start();
    bool called = false;
    require(!machine.with_active_state<ConcurrentInactive>(
                [&](const ConcurrentInactive&) { called = true; }) && !called,
            "Inactive hierarchical state must not invoke reader");
    require_throws<std::logic_error>(
        [&] { machine.with_active_state<ConcurrentChild>(
                  [&](const ConcurrentChild&) { (void)machine.depth(); }); },
        "Hierarchical state reader must not re-enter machine");
    require_throws<std::runtime_error>(
        [&] { machine.with_active_state<ConcurrentChild>(
                  [](const ConcurrentChild&) { throw std::runtime_error("read failed"); }); },
        "Hierarchical state reader exceptions must propagate");
    require(machine.is_active<ConcurrentChild>(), "Reader exception must not fault machine");

    constexpr int writer_count = 4;
    constexpr int iterations = 2000;
    std::atomic<bool> valid{true};
    std::vector<std::jthread> threads;
    for (int writer = 0; writer < writer_count; ++writer) {
        threads.emplace_back([&, writer] {
            for (int index = 0; index < iterations; ++index) {
                const bool done = writer % 2 == 0
                    ? machine.process_event(ConcurrentEvent{})
                    : machine.execute_action<ConcurrentChild>();
                if (!done) {
                    valid.store(false);
                }
                if (index % 64 == 0) {
                    std::this_thread::yield();
                }
            }
        });
    }
    threads.emplace_back([&] {
        int previous = 0;
        for (int index = 0; index < iterations; ++index) {
            if (!machine.with_active_state<ConcurrentChild>([&](const ConcurrentChild& state) {
                    if (state.value < previous) {
                        valid.store(false);
                    }
                    previous = state.value;
                }) || machine.depth() != 2 || machine.active_count() != 2) {
                valid.store(false);
            }
        }
    });
    for (auto& thread : threads) {
        thread.join();
    }
    int total = 0;
    require(machine.with_active_state<ConcurrentChild>([&](const ConcurrentChild& state) {
        total = state.value;
    }) && valid.load() && total == writer_count * iterations,
            "Hierarchical events, actions, and readers must be serialized");
}

template <std::size_t Index>
struct DeepState : hsm::HierarchicalStateBase {};

template <std::size_t... Indices>
auto deep_nodes(std::index_sequence<Indices...>) -> std::tuple<hsm::StateNode<
    DeepState<Indices>,
    std::conditional_t<Indices == 0, void, DeepState<Indices - 1>>,
    std::conditional_t<Indices + 1 == sizeof...(Indices), void, DeepState<Indices + 1>>>...>;

void test_deep_hierarchy()
{
    using DeepNodes = decltype(deep_nodes(std::make_index_sequence<64>{}));
    using DeepMachine = hsm::StateMachine<DeepState<0>, DeepNodes, std::tuple<>>;
    DeepMachine machine;
    machine.start();
    require(machine.depth() == 64 && machine.is_active<DeepState<63>>(),
            "Deep hierarchy must not have a fixed library depth limit");
    require(!machine.process_event(Unknown{}), "Event with no transitions must be ignored");
}

int main()
{
    try {
        test_hierarchy_and_transitions();
        test_bindings_and_faults();
        test_transition_priority();
        test_internal_transitions();
        test_history();
        test_existing_guard_base();
        test_context_free_hierarchy_guards();
        test_internal_event_payload();
        test_context_view_functor();
        test_plain_state_base();
        test_orthogonal_regions();
        test_parallel_selection_and_guard_failure();
        test_parallel_conflict_priority();
        test_conflicted_child_does_not_propagate();
        test_parallel_history();
        test_parallel_trace();
        test_stop_and_restart();
        test_concurrent_state_access();
        test_deep_hierarchy();
    } catch (const std::exception& error) {
        std::cerr << "Test failed: " << error.what() << '\n';
        return 1;
    }
    std::cout << "All hierarchy tests passed\n";
}
