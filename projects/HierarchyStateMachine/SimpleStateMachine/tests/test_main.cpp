/**
 * @file      test_main.cpp
 * @brief     Test flat state machine behavior.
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

#include <SimpleStateMachine/ActionGuardBase.hpp>
#include <SimpleStateMachine/EventBase.hpp>
#include <SimpleStateMachine/SMContextBase.hpp>
#include <SimpleStateMachine/SMStrategyBase.hpp>
#include <SimpleStateMachine/StateBase.hpp>
#include <SimpleStateMachine/Transition.hpp>
#include <SimpleStateMachine/TransitionGuardBase.hpp>
#include <SimpleStateMachine/TransitionGuardBinding.hpp>

#include <SimpleStateMachine/Event.hpp>
#include <SimpleStateMachine/Guard.hpp>
#include <SimpleStateMachine/SMContext.hpp>
#include <SimpleStateMachine/SMStrategy.hpp>
#include <SimpleStateMachine/State.hpp>
#include <SimpleStateMachine/StateMachine.hpp>

#include <array>
#include <atomic>
#include <functional>
#include <iostream>
#include <stdexcept>
#include <string>
#include <thread>
#include <tuple>
#include <type_traits>
#include <utility>
#include <vector>

namespace ssm = SimpleStateMachine;

namespace {

std::vector<std::string> trace;
std::string failing_callback;
std::function<void()> callback_hook;

void record(const std::string& callback)
{
    trace.push_back(callback);
    if (callback == failing_callback) {
        throw std::runtime_error(callback);
    }
    if (callback_hook) {
        callback_hook();
    }
}

void require(bool condition, const char* message)
{
    if (!condition) {
        throw std::runtime_error(message);
    }
}

template <typename Exception, typename Function>
void require_throws(Function&& function, const char* message)
{
    try {
        std::forward<Function>(function)();
    } catch (const Exception&) {
        return;
    }
    throw std::runtime_error(message);
}

struct Go : ssm::Event {
    explicit Go(int amount) : amount(amount) {}
    int amount;
};
struct DerivedGo : Go {
    using Go::Go;
};
struct Back : ssm::Event {};
struct Again : ssm::Event {};
struct Unknown : ssm::Event {};

struct Idle : ssm::State {
    int exits = 0;
    void on_entry() override { record("idle entry"); }
    void on_exit() override
    {
        record("idle exit");
        ++exits;
    }
};

struct Running : ssm::State {
    int total = 0;
    void on_entry() override { record("running entry"); }
    void on_exit() override { record("running exit"); }
};

struct Add {
    void operator()(Running& state) const
    {
        record("action");
        ++state.total;
    }
};

struct ThrowOnConstruction {
    ThrowOnConstruction() { throw std::runtime_error("action construction"); }
    void operator()(Running&) const {}
};

using Machine = ssm::StateMachine<
    Idle,
    std::tuple<Idle, Running>,
    std::tuple<ssm::Transition<Idle, Go, Running>,
               ssm::Transition<Running, Back, Idle>,
               ssm::Transition<Running, Again, Running>>>;

using NoTransitionsMachine = ssm::StateMachine<Idle, std::tuple<Idle>, std::tuple<>>;

struct Device {
    std::vector<std::string> calls;
    bool enabled = false;
    Device() = default;
    Device(const Device&) = delete;
    Device& operator=(const Device&) = delete;
};

struct DeviceOff : ssm::State {
    explicit DeviceOff(Device& device) : device(device) {}
    DeviceOff(const DeviceOff&) = delete;
    void on_entry() override { device.calls.emplace_back("off entry"); }
    void on_exit() override { device.calls.emplace_back("off exit"); }
    Device& device;
};

struct DeviceOn : ssm::State {
    explicit DeviceOn(Device& device) : device(device) {}
    DeviceOn(const DeviceOn&) = delete;
    void on_entry() override { device.calls.emplace_back("on entry"); }
    void on_exit() override { device.calls.emplace_back("on exit"); }
    Device& device;
};

struct DeviceAction {
    void operator()(DeviceOn&) const
    {
        throw std::runtime_error("context action must take precedence");
    }

    void operator()(DeviceOn& state, Device& device) const
    {
        require(&state.device == &device, "state and action must receive the same context");
        device.calls.emplace_back("action");
    }
};

struct LegacyDeviceAction {
    void operator()(DeviceOn& state) const
    {
        state.device.calls.emplace_back("state-only action");
    }
};

using DeviceMachine = ssm::StateMachine<
    DeviceOff, std::tuple<DeviceOff, DeviceOn>,
    std::tuple<ssm::Transition<DeviceOff, Go, DeviceOn>,
               ssm::Transition<DeviceOn, Back, DeviceOff>,
               ssm::Transition<DeviceOn, Again, DeviceOn>>,
    Device>;

static_assert(std::is_constructible_v<DeviceMachine, Device&>);
static_assert(!std::is_constructible_v<DeviceMachine, Device&&>);
static_assert(!std::is_default_constructible_v<DeviceMachine>);

struct Counter {
    int value = 0;
};

struct StrategyState;
struct StrategyContext;
using StrategyBase = ssm::SMStrategyBase<StrategyState, StrategyContext>;

struct StrategyContext : ssm::SMContextBase<StrategyBase, bool> {
    using ssm::SMContextBase<StrategyBase, bool>::SMContextBase;
};

struct StrategyWaiting : ssm::StateBase {
    explicit StrategyWaiting(StrategyContext&) {}
};

struct StrategyState : ssm::StateBase {
    explicit StrategyState(StrategyContext& context) : context(context) {}
    void on_entry() override { context.get<StrategyBase>().on_entry(*this, context); }
    void on_exit() override { context.get<StrategyBase>().on_exit(*this, context); }
    StrategyContext& context;
};

struct FirstStrategy : StrategyBase {
    void on_entry(StrategyState&, StrategyContext&) override { record("first entry"); }
    void on_exit(StrategyState&, StrategyContext&) override { record("first exit"); }
    void on_action(StrategyState&, StrategyContext&) override { record("first action"); }
};

struct SecondStrategy : StrategyBase {
    void on_entry(StrategyState&, StrategyContext&) override { record("second entry"); }
    void on_exit(StrategyState&, StrategyContext&) override { record("second exit"); }
    void on_action(StrategyState&, StrategyContext&) override { record("second action"); }
};

struct StrategyAction {
    void operator()(StrategyState& state, StrategyContext& context) const
    {
        context.get<StrategyBase>().on_action(state, context);
    }
};

struct StrategyActionGuard {
    bool operator()(const StrategyState&, const StrategyContext& context) const
    {
        return context.get<bool>();
    }
};

using StrategyMachine = ssm::StateMachine<
    StrategyWaiting, std::tuple<StrategyWaiting, StrategyState>,
    std::tuple<ssm::Transition<StrategyWaiting, Go, StrategyState>,
               ssm::Transition<StrategyState, Back, StrategyWaiting>>,
    StrategyContext>;

struct TestContext : ssm::SMContextBase<Device, Counter> {
    using ssm::SMContextBase<Device, Counter>::SMContextBase;
};

struct ContextIdle : ssm::StateBase {
    explicit ContextIdle(TestContext& context) : context(context) {}
    void on_entry() override { context.get<Device>().calls.emplace_back("entry"); }
    TestContext& context;
};

struct ContextRunning : ssm::StateBase {
    explicit ContextRunning(TestContext& context) : context(context) {}
    void on_entry() override { ++context.get<Counter>().value; }
    TestContext& context;
};

struct ContextEvent : ssm::EventBase {};

struct ContextTransitionGuard : ssm::TransitionGuardBase<
                                    ContextIdle, ContextEvent, ContextRunning, TestContext> {
    bool CanTrans(const ContextIdle&, const ContextEvent&, const ContextRunning&,
                  const TestContext& context) const override
    {
        return context.get<Device>().enabled && context.get<Counter>().value == 0;
    }
};

struct ContextAction {
    void operator()(ContextRunning&, TestContext& context) const
    {
        ++context.get<Counter>().value;
        context.get<Device>().calls.emplace_back("action");
    }
};

struct ContextActionGuard : ssm::ActionGuardBase<ContextRunning, TestContext> {
    bool CanAct(const ContextRunning&, const TestContext& context) const override
    {
        return context.get<Device>().enabled && context.get<Counter>().value < 2;
    }
};

using SharedMachine = ssm::StateMachine<
    ContextIdle, std::tuple<ContextIdle, ContextRunning>,
    std::tuple<ssm::Transition<ContextIdle, ContextEvent, ContextRunning,
                               ssm::TransitionGuardBase<ContextIdle, ContextEvent,
                                                        ContextRunning, TestContext>>>,
    TestContext>;

static_assert(std::is_same_v<ssm::State, ssm::StateBase>);
static_assert(std::is_same_v<ssm::Event, ssm::EventBase>);
static_assert(std::is_same_v<ssm::TransitionGuard<Idle, Go, Running>,
                             ssm::TransitionGuardBase<Idle, Go, Running>>);
static_assert(std::is_same_v<ssm::ActionGuard<Running>, ssm::ActionGuardBase<Running>>);
static_assert(std::is_same_v<ssm::SMContext<Device, Counter>,
                             ssm::SMContextBase<Device, Counter>>);
static_assert(!std::is_constructible_v<ssm::SMContextBase<Device, Counter>, Device&, Counter&&>);
static_assert(!std::is_constructible_v<ssm::SMContextBase<const Counter>, Counter&&>);
static_assert(!std::is_copy_assignable_v<ssm::SMContextBase<Device, Counter>>);
static_assert(std::is_same_v<decltype(std::declval<TestContext&>().get<Counter>()), Counter&>);
static_assert(std::is_same_v<decltype(std::declval<const TestContext&>().get<Counter>()),
                             const Counter&>);
static_assert(std::is_same_v<decltype(std::declval<const TestContext&>().get<0>()),
                             const Device&>);

struct PositiveGuard {
    bool operator()(const Idle&, const Go& event, const Running&) const
    {
        record("positive guard");
        return event.amount > 0;
    }
};

struct ZeroGuard {
    bool operator()(const Idle&, const Go& event, const Idle&) const
    {
        record("zero guard");
        return event.amount == 0;
    }
};

struct ThrowingGuardConstructor {
    ThrowingGuardConstructor() { throw std::runtime_error("guard construction"); }
    bool operator()(const Idle&, const Go&, const Running&) const { return true; }
};

struct EnabledGuard {
    bool operator()(const DeviceOff&, const Go&, const DeviceOn&) const
    {
        throw std::runtime_error("four-argument guard must take precedence");
    }

    bool operator()(const DeviceOff& source, const Go& event,
                    const DeviceOn& target, const Device& device) const
    {
        require(&source.device == &device && &target.device == &device,
                "guard must receive the shared context");
        return device.enabled && event.amount == 7;
    }
};

struct ActionGuard {
    bool operator()(const Running& state) const
    {
        record("action guard");
        return state.total == 0;
    }
};

struct NeverActionGuard {
    bool operator()(const Running&) const { return false; }
};

struct ThrowingActionGuardConstructor {
    ThrowingActionGuardConstructor() { throw std::runtime_error("action guard construction"); }
    bool operator()(const Running&) const { return true; }
};

struct EnabledActionGuard {
    bool operator()(const DeviceOn&) const
    {
        throw std::runtime_error("context action guard must take precedence");
    }

    bool operator()(const DeviceOn&, const Device& device) const { return device.enabled; }
};

using GuardMachine = ssm::StateMachine<
    Idle, std::tuple<Idle, Running>,
    std::tuple<ssm::Transition<Idle, Go, Running, PositiveGuard>,
               ssm::Transition<Idle, Go, Idle, ZeroGuard>>>;

using GuardFallbackMachine = ssm::StateMachine<
    Idle, std::tuple<Idle, Running>,
    std::tuple<ssm::Transition<Idle, Go, Running, PositiveGuard>,
               ssm::Transition<Idle, Go, Idle>>>;

using ThrowingGuardMachine = ssm::StateMachine<
    Idle, std::tuple<Idle, Running>,
    std::tuple<ssm::Transition<Idle, Go, Running, ThrowingGuardConstructor>>>;

using ContextGuardMachine = ssm::StateMachine<
    DeviceOff, std::tuple<DeviceOff, DeviceOn>,
    std::tuple<ssm::Transition<DeviceOff, Go, DeviceOn, EnabledGuard>>,
    Device>;

using DynamicTransitionGuard = ssm::TransitionGuard<Idle, Go, Running>;

struct ToggleTransitionGuard : DynamicTransitionGuard {
    bool enabled = false;
    bool fail = false;
    mutable int calls = 0;
    std::function<void()> callback;

    bool CanTrans(const Idle&, const Go& event, const Running&) const override
    {
        ++calls;
        if (fail) {
            throw std::runtime_error("dynamic transition guard");
        }
        if (callback) {
            callback();
        }
        return enabled && event.amount > 0;
    }
};

struct ToggleActionGuard : ssm::ActionGuard<Running> {
    bool enabled = false;
    bool fail = false;
    mutable int calls = 0;
    std::function<void()> callback;

    bool CanAct(const Running&) const override
    {
        ++calls;
        if (fail) {
            throw std::runtime_error("dynamic action guard");
        }
        if (callback) {
            callback();
        }
        return enabled;
    }
};

struct DeviceTransitionGuard : ssm::TransitionGuard<DeviceOff, Go, DeviceOn, Device> {
    bool CanTrans(const DeviceOff& source, const Go& event, const DeviceOn& target,
                  const Device& device) const override
    {
        require(&source.device == &device && &target.device == &device,
                "polymorphic transition guard must receive the shared context");
        return device.enabled && event.amount == 7;
    }
};

struct DeviceActionGuard : ssm::ActionGuard<DeviceOn, Device> {
    bool CanAct(const DeviceOn& state, const Device& device) const override
    {
        require(&state.device == &device,
                "polymorphic action guard must receive the shared context");
        return device.enabled;
    }
};

using DynamicMachine = ssm::StateMachine<
    Idle, std::tuple<Idle, Running>,
    std::tuple<ssm::Transition<Idle, Go, Running, DynamicTransitionGuard>,
               ssm::Transition<Idle, Go, Running, DynamicTransitionGuard>,
               ssm::Transition<Running, Back, Idle>>>;

using DynamicDeviceMachine = ssm::StateMachine<
    DeviceOff, std::tuple<DeviceOff, DeviceOn>,
    std::tuple<ssm::Transition<DeviceOff, Go, DeviceOn,
                               ssm::TransitionGuard<DeviceOff, Go, DeviceOn, Device>>>,
    Device>;

template <typename T>
concept CanBindTemporary = requires(T&& guard) {
    ssm::bind_transition_guard<0>(std::move(guard));
};

static_assert(!CanBindTemporary<ToggleTransitionGuard>);
static_assert(!std::is_constructible_v<
              ssm::TransitionGuardBinding<0, const DynamicTransitionGuard>,
              ToggleTransitionGuard&&>);

void reset()
{
    trace.clear();
    failing_callback.clear();
    callback_hook = {};
}

void test_lifecycle_and_transitions()
{
    reset();
    Machine machine;
    require(trace.empty(), "construction must not enter the initial state");
    require_throws<std::logic_error>([&] { machine.process_event(Go{3}); },
                                     "event before start must fail");
    require_throws<std::logic_error>([&] { (void)machine.current_state(); },
                                     "current state before start must fail");
    machine.start();
    require(machine.is_active<Idle>(), "initial state must be Idle");
    const ssm::State* initial_state = &machine.current_state();
    require(trace == std::vector<std::string>{"idle entry"}, "initial entry order");
    require_throws<std::logic_error>([&] { machine.start(); }, "second start must fail");

    require(!machine.process_event(Unknown{}), "unknown event must be ignored");
    require(!machine.process_event(DerivedGo{3}), "event matching must be exact");
    require(machine.is_active<Idle>(), "ignored events must not change state");
    require(trace == std::vector<std::string>{"idle entry"}, "ignored events call no hooks");

    require(machine.process_event(Go{3}), "Go must be handled");
    require(machine.is_active<Running>(), "Go must enter Running");
    require(trace == std::vector<std::string>{"idle entry", "idle exit", "running entry"},
            "exit and entry order");
    require(machine.execute_action<Running, Add>(), "active state action must execute");

    trace.clear();
    require(machine.process_event(Again{}), "self transition must be handled");
    require(machine.is_active<Running>(), "self transition must keep Running active");
    require(trace == std::vector<std::string>{"running exit", "running entry"},
            "self transition must exit and enter");

    trace.clear();
    require(machine.process_event(Back{}), "Back must be handled");
    require(machine.is_active<Idle>(), "Back must enter Idle");
    require(&machine.current_state() == initial_state, "current state must be the Idle object");
    require(trace == std::vector<std::string>{"running exit", "idle entry"},
            "transition without action order");
    require(machine.process_event(Go{2}), "second Go must be handled");
    require(static_cast<const Running&>(machine.current_state()).total == 1,
            "state data must persist across transitions");
}

void test_faults()
{
    for (const std::string failure : {"idle entry", "idle exit", "running entry"}) {
        reset();
        Machine machine;
        if (failure == "idle entry") {
            failing_callback = failure;
            require_throws<std::runtime_error>([&] { machine.start(); },
                                               "initial entry exception must propagate");
        } else {
            machine.start();
            failing_callback = failure;
            require_throws<std::runtime_error>([&] { machine.process_event(Go{1}); },
                                               "transition exception must propagate");
        }
        require_throws<std::logic_error>([&] { machine.start(); }, "faulted start must fail");
        require_throws<std::logic_error>([&] { machine.process_event(Go{1}); },
                                         "faulted event must fail");
        require_throws<std::logic_error>([&] { (void)machine.current_state(); },
                                         "faulted current state must fail");
        require_throws<std::logic_error>([&] { (void)machine.is_active<Idle>(); },
                                         "faulted state query must fail");
    }

}

void test_empty_table_and_destruction()
{
    reset();
    {
        NoTransitionsMachine machine;
        machine.start();
        require(!machine.process_event(Unknown{}), "empty table must ignore events");
        require(machine.is_active<Idle>(), "empty table must retain its state");
    }
    require(trace == std::vector<std::string>{"idle entry"},
            "destruction must not call exit");
}

void test_reentrancy()
{
    reset();
    Machine machine;
    int checked = 0;
    callback_hook = [&] {
        require_throws<std::logic_error>([&] { machine.start(); }, "nested start must fail");
        require_throws<std::logic_error>([&] { machine.process_event(Go{1}); },
                                         "nested event must fail");
        require_throws<std::logic_error>([&] { (void)machine.current_state(); },
                                         "nested current state must fail");
        require_throws<std::logic_error>([&] { (void)machine.is_active<Idle>(); },
                                         "nested state query must fail");
        ++checked;
    };
    machine.start();
    require(machine.process_event(Go{1}), "transition after caught reentrancy must succeed");
    require(checked == 3, "reentrancy must be rejected during each callback");
    require(machine.is_active<Running>(), "machine must remain usable after caught errors");

    reset();
    Machine faulted;
    callback_hook = [&] { faulted.process_event(Go{1}); };
    require_throws<std::logic_error>([&] { faulted.start(); },
                                     "uncaught nested call must propagate");
    callback_hook = {};
    require_throws<std::logic_error>([&] { faulted.start(); },
                                     "uncaught callback exception must fault machine");
}

void test_shared_context()
{
    Device device;
    Device other;
    DeviceMachine machine(device);
    DeviceMachine other_machine(other);
    machine.start();
    require(machine.process_event(Go{7}), "context transition must be handled");
    require(machine.execute_action<DeviceOn, DeviceAction>(), "context action must work");
    require(machine.execute_action<DeviceOn, LegacyDeviceAction>(), "state-only action must work");
    require(machine.process_event(Again{}), "context self transition must be handled");
    require(machine.process_event(Back{}), "back transition must work with context");
    require(device.calls == std::vector<std::string>{
                "off entry", "off exit", "on entry", "action", "state-only action",
                "on exit", "on entry", "on exit", "off entry"},
            "context callbacks and actions must execute in order");
    require(other.calls.empty(), "each machine must use its own context");
    other_machine.start();
    require(other.calls == std::vector<std::string>{"off entry"},
            "second machine must use its own context");
}

void test_multiple_shared_objects()
{
    Device device;
    Counter counter;
    TestContext context(device, counter);
    ContextTransitionGuard transition_guard;
    ContextActionGuard action_guard;
    SharedMachine machine(context, ssm::bind_transition_guard<0>(transition_guard));
    machine.start();
    require(!machine.process_event(ContextEvent{}), "disabled device must block transition");
    device.enabled = true;
    require(machine.process_event(ContextEvent{}), "context guard must read both objects");
    require(counter.value == 1, "entry must modify original counter");
    require(machine.execute_action<ContextRunning, ContextAction>(action_guard),
            "context action guard must permit action");
    require(!machine.execute_action<ContextRunning, ContextAction>(action_guard),
            "context action guard must observe updated counter");
    require(counter.value == 2, "action must modify original counter");
    require(device.calls == std::vector<std::string>{"entry", "action"},
            "state and action must use the original device");

    Counter other;
    ssm::SMContext<Counter, Counter> duplicate(counter, other);
    duplicate.get<0>().value = 4;
    duplicate.get<1>().value = 5;
    require(counter.value == 4 && other.value == 5,
            "duplicate types must be independently accessible by index");
}

void test_state_strategies()
{
    reset();
    FirstStrategy first;
    SecondStrategy second;
    bool enabled = false;
    StrategyContext first_context(first, enabled);
    StrategyContext second_context(second, enabled);
    StrategyMachine first_machine(first_context);
    StrategyMachine second_machine(second_context);
    first_machine.start();
    second_machine.start();
    require(!first_machine.execute_action<StrategyState, StrategyAction, StrategyActionGuard>(),
            "inactive strategy state must not run action");
    require(first_machine.process_event(Go{1}), "first strategy transition must succeed");
    require(!first_machine.execute_action<StrategyState, StrategyAction, StrategyActionGuard>(),
            "action guard must block strategy action");
    require(trace == std::vector<std::string>{"first entry"},
            "guarded action must not call strategy");
    first_context.get<bool>() = true;
    require(first_machine.execute_action<StrategyState, StrategyAction, StrategyActionGuard>(),
            "enabled strategy action must execute");
    require(first_machine.execute_action<StrategyState, StrategyAction, StrategyActionGuard>(),
            "strategy action must be repeatable");
    require(first_machine.is_active<StrategyState>(), "strategy action must not change state");
    require(first_machine.process_event(Back{}), "first strategy exit must succeed");
    require(second_machine.process_event(Go{1}), "second strategy transition must succeed");
    require(second_machine.execute_action<StrategyState, StrategyAction, StrategyActionGuard>(),
            "second strategy action must execute");
    require(second_machine.process_event(Back{}), "second strategy exit must succeed");
    require(trace == std::vector<std::string>{"first entry", "first action", "first action",
                                               "first exit", "second entry", "second action",
                                               "second exit"},
            "entry, action and exit must dispatch to the bound strategy");

    require(first_machine.process_event(Go{1}), "strategy re-entry must succeed");
    failing_callback = "first action";
    require_throws<std::runtime_error>([&] {
        first_machine.execute_action<StrategyState, StrategyAction, StrategyActionGuard>();
    }, "strategy action exception must propagate");
    require_throws<std::logic_error>([&] { (void)first_machine.current_state(); },
                                     "strategy action exception must fault machine");
    failing_callback.clear();
}

void test_strategy_entry_exit_exceptions()
{
    for (const std::string failure : {"first entry", "first exit"}) {
        reset();
        FirstStrategy strategy;
        bool enabled = true;
        StrategyContext context(strategy, enabled);
        StrategyMachine machine(context);
        machine.start();
        if (failure == "first exit") {
            require(machine.process_event(Go{1}), "strategy entry must succeed");
        }
        failing_callback = failure;
        require_throws<std::runtime_error>([&] {
            if (failure == "first entry") {
                machine.process_event(Go{1});
            } else {
                machine.process_event(Back{});
            }
        }, "strategy callback exception must propagate");
        require_throws<std::logic_error>([&] { (void)machine.current_state(); },
                                         "strategy callback exception must fault machine");
    }
    reset();
}

void test_guards()
{
    reset();
    GuardMachine machine;
    machine.start();
    trace.clear();
    require(!machine.process_event(Unknown{}), "unrelated event must be ignored");
    require(trace.empty(), "unrelated event must not evaluate guards");
    require(!machine.process_event(Go{-1}), "all failing guards must return false");
    require(machine.is_active<Idle>(), "rejected event must retain the current state");
    require(trace == std::vector<std::string>{"positive guard", "zero guard"},
            "rejected guards must run in order without exit, action, or entry");

    trace.clear();
    require(machine.process_event(Go{0}), "second matching guard must allow transition");
    require(machine.is_active<Idle>(), "zero guard must select self transition");
    require(trace == std::vector<std::string>{"positive guard", "zero guard",
                                               "idle exit", "idle entry"},
            "second guard must select its transition");

    trace.clear();
    require(machine.process_event(Go{1}), "first matching guard must allow transition");
    require(machine.is_active<Running>(), "first guard must select Running");
    require(trace == std::vector<std::string>{"positive guard", "idle exit",
                                               "running entry"},
            "first passing guard must stop further guard evaluation");

    reset();
    GuardFallbackMachine fallback;
    fallback.start();
    trace.clear();
    require(fallback.process_event(Go{-1}), "unguarded fallback must handle event");
    require(fallback.is_active<Idle>(), "fallback must select its own target");
    require(trace == std::vector<std::string>{"positive guard", "idle exit", "idle entry"},
            "unguarded fallback must execute after failed guard");
    trace.clear();
    require(fallback.process_event(Go{1}), "first of two passing guards must be selected");
    require(fallback.is_active<Running>(), "first passing guard must win over fallback");
    require(trace == std::vector<std::string>{"positive guard", "idle exit",
                                               "running entry"},
            "later passing guard must not execute a second transition");
}

void test_guard_exceptions_and_reentrancy()
{
    reset();
    GuardMachine machine;
    machine.start();
    trace.clear();
    failing_callback = "positive guard";
    require_throws<std::runtime_error>([&] { machine.process_event(Go{1}); },
                                       "guard exception must propagate");
    require(machine.is_active<Idle>(), "guard exception must preserve current state");
    require(trace == std::vector<std::string>{"positive guard"},
            "guard exception must stop later guards and callbacks");
    failing_callback.clear();
    callback_hook = [&] { machine.process_event(Go{1}); };
    require_throws<std::logic_error>([&] { machine.process_event(Go{1}); },
                                      "reentrant guard event must fail");
    callback_hook = {};
    require(machine.is_active<Idle>(), "reentrant guard error must not fault machine");
    require(machine.process_event(Go{1}), "machine must work after guard exceptions");

    reset();
    ThrowingGuardMachine constructor_failure;
    constructor_failure.start();
    require_throws<std::runtime_error>([&] { constructor_failure.process_event(Go{1}); },
                                       "guard construction exception must propagate");
    require(constructor_failure.is_active<Idle>(),
            "guard construction exception must preserve current state");
}

void test_context_guard()
{
    Device device;
    ContextGuardMachine machine(device);
    machine.start();
    require(!machine.process_event(Go{7}), "disabled context must reject event");
    require(machine.is_active<DeviceOff>(), "rejected context guard must preserve state");
    require(device.calls == std::vector<std::string>{"off entry"},
            "rejected context guard must not run transition callbacks");
    device.enabled = true;
    require(machine.process_event(Go{7}), "enabled context must allow event");
    require(machine.is_active<DeviceOn>(), "enabled guard must enter target state");
    require(device.calls == std::vector<std::string>{"off entry", "off exit", "on entry"},
            "allowed context guard must precede transition callbacks");
}

void test_action_guard()
{
    reset();
    Machine machine;
    require_throws<std::logic_error>([&] { machine.execute_action<Running, Add>(); },
                                    "action before start must fail");
    machine.start();
    trace.clear();
    require(!machine.execute_action<Running, Add, ActionGuard>(),
            "action must not run in a different state");
    require(trace.empty(), "inactive state must not evaluate guard or action");
    require(machine.process_event(Go{1}), "transition to action state must succeed");
    trace.clear();
    require(!machine.execute_action<Running, ThrowOnConstruction, NeverActionGuard>(),
            "false guard must skip action construction");
    require(machine.execute_action<Running, Add, ActionGuard>(),
            "true guard must execute action");
    require(!machine.execute_action<Running, Add, ActionGuard>(),
            "guard must be checked again on every call");
    require(machine.execute_action<Running, Add>(), "unguarded action must execute");
    require(machine.execute_action<Running, Add>(), "action must be repeatable");
    require(machine.is_active<Running>(), "actions must preserve current state");
    require(trace == std::vector<std::string>{"action guard", "action", "action guard",
                                               "action", "action"},
            "actions must not run entry or exit");
    require(static_cast<const Running&>(machine.current_state()).total == 3,
            "repeated actions must update the active state");
    require(machine.process_event(Back{}), "transition away must succeed");
    trace.clear();
    require(!machine.execute_action<Running, Add, ActionGuard>(),
            "action must stop being available after transition away");
    require(trace.empty(), "inactive action must not evaluate guard");

    Device device;
    DeviceMachine context_machine(device);
    context_machine.start();
    require(context_machine.process_event(Go{7}), "context transition must succeed");
    device.calls.clear();
    require(!context_machine.execute_action<DeviceOn, DeviceAction, EnabledActionGuard>(),
            "false context action guard must skip action");
    require(device.calls.empty(), "false context guard must have no callbacks");
    device.enabled = true;
    require(context_machine.execute_action<DeviceOn, DeviceAction, EnabledActionGuard>(),
            "true context action guard must execute action");
    require(context_machine.execute_action<DeviceOn, DeviceAction, EnabledActionGuard>(),
            "context action must be repeatable");
    require(device.calls == std::vector<std::string>{"action", "action"},
            "repeated context action must use the shared object");
}

void test_action_guard_exceptions()
{
    reset();
    Machine machine;
    machine.start();
    machine.process_event(Go{1});
    trace.clear();
    failing_callback = "action guard";
    require_throws<std::runtime_error>([&] { machine.execute_action<Running, Add, ActionGuard>(); },
                                       "action guard exception must propagate");
    require(machine.is_active<Running>(), "action guard exception must preserve current state");
    require(trace == std::vector<std::string>{"action guard"},
            "action guard exception must not run action");
    failing_callback.clear();
    callback_hook = [&] { machine.execute_action<Running, Add>(); };
    require_throws<std::logic_error>([&] { machine.execute_action<Running, Add, ActionGuard>(); },
                                      "action guard reentrancy must fail");
    callback_hook = {};
    require(machine.is_active<Running>(), "action guard reentrancy must not fault machine");
    require(machine.execute_action<Running, Add>(), "machine must work after guard exceptions");

    reset();
    Machine constructor_failure;
    constructor_failure.start();
    constructor_failure.process_event(Go{1});
    require_throws<std::runtime_error>([&] {
        constructor_failure.execute_action<Running, Add, ThrowingActionGuardConstructor>();
    },
                                       "action guard construction exception must propagate");
    require(constructor_failure.is_active<Running>(),
            "action guard construction exception must preserve current state");

    require_throws<std::runtime_error>([&] {
        constructor_failure.execute_action<Running, ThrowOnConstruction>();
    }, "action construction exception must propagate");
    require_throws<std::logic_error>([&] { (void)constructor_failure.current_state(); },
                                     "action construction failure must fault machine");

    reset();
    Machine action_failure;
    action_failure.start();
    action_failure.process_event(Go{1});
    failing_callback = "action";
    require_throws<std::runtime_error>([&] { action_failure.execute_action<Running, Add>(); },
                                       "action exception must propagate");
    require_throws<std::logic_error>([&] { action_failure.execute_action<Running, Add>(); },
                                     "action failure must fault machine");

    reset();
    Machine reentrant_action;
    reentrant_action.start();
    reentrant_action.process_event(Go{1});
    callback_hook = [&] { reentrant_action.execute_action<Running, Add>(); };
    require_throws<std::logic_error>([&] { reentrant_action.execute_action<Running, Add>(); },
                                    "reentrant action must fail");
    callback_hook = {};
    require_throws<std::logic_error>([&] { (void)reentrant_action.current_state(); },
                                    "uncaught nested action must fault machine");
}

void test_polymorphic_guards()
{
    reset();
    ToggleTransitionGuard first;
    ToggleTransitionGuard second;
    ToggleActionGuard action_guard;
    const DynamicTransitionGuard& first_ref = first;
    const DynamicTransitionGuard& second_ref = second;
    const ssm::ActionGuard<Running>& action_ref = action_guard;

    require_throws<std::invalid_argument>([&] { DynamicMachine missing; },
                                          "missing guard bindings must fail");
    require_throws<std::invalid_argument>([&] {
        DynamicMachine missing(ssm::bind_transition_guard<0>(first_ref));
    }, "missing second guard binding must fail");
    require_throws<std::invalid_argument>([&] {
        DynamicMachine duplicate(ssm::bind_transition_guard<0>(first_ref),
                                 ssm::bind_transition_guard<0>(second_ref));
    }, "duplicate guard binding must fail");

    DynamicMachine machine(ssm::bind_transition_guard<1>(second_ref),
                           ssm::bind_transition_guard<0>(first_ref));
    machine.start();
    require(!machine.execute_action<Running, Add>(action_ref),
            "inactive state must reject polymorphic action");
    require(action_guard.calls == 0, "inactive state must not evaluate polymorphic action guard");
    require(!machine.process_event(Go{1}), "both disabled polymorphic guards must reject");
    require(first.calls == 1 && second.calls == 1, "both transition guards must be called");
    require(machine.is_active<Idle>(), "rejected event must preserve current state");

    second.enabled = true;
    require(machine.process_event(Go{1}), "second polymorphic guard must permit transition");
    require(machine.is_active<Running>(), "second polymorphic guard must enter target");
    require(!machine.execute_action<Running, Add>(action_ref),
            "disabled polymorphic action guard must reject");
    action_guard.enabled = true;
    require(machine.execute_action<Running, Add>(action_ref),
            "enabled polymorphic action guard must permit action");
    require(machine.execute_action<Running, Add>(action_ref),
            "polymorphic action guard must permit repeated action");
    require(static_cast<const Running&>(machine.current_state()).total == 2,
            "repeated polymorphic actions must affect the current state");
    action_guard.fail = true;
    require_throws<std::runtime_error>([&] { machine.execute_action<Running, Add>(action_ref); },
                                       "polymorphic action guard exceptions must propagate");
    require(machine.is_active<Running>(), "action guard exception must not fault machine");
    action_guard.fail = false;
    action_guard.callback = [&] { machine.execute_action<Running, Add>(action_ref); };
    require_throws<std::logic_error>([&] { machine.execute_action<Running, Add>(action_ref); },
                                     "polymorphic action guard reentrancy must fail");
    action_guard.callback = {};
    require(machine.is_active<Running>(), "action guard reentrancy must not fault machine");
    require(machine.process_event(Back{}), "return transition must succeed");
    first.fail = true;
    require_throws<std::runtime_error>([&] { machine.process_event(Go{1}); },
                                       "polymorphic transition guard exceptions must propagate");
    require(machine.is_active<Idle>(), "transition guard exception must not fault machine");
    first.fail = false;
    first.callback = [&] { machine.process_event(Go{1}); };
    require_throws<std::logic_error>([&] { machine.process_event(Go{1}); },
                                     "polymorphic transition guard reentrancy must fail");
    first.callback = {};
    require(machine.is_active<Idle>(), "transition guard reentrancy must not fault machine");
    first.enabled = true;
    const int second_calls = second.calls;
    require(machine.process_event(Go{1}), "first polymorphic guard must permit transition");
    require(second.calls == second_calls, "later guard must not be evaluated after a match");
}

void test_polymorphic_guards_with_context()
{
    Device device;
    DeviceTransitionGuard transition_guard;
    DeviceActionGuard action_guard;
    const ssm::TransitionGuard<DeviceOff, Go, DeviceOn, Device>& transition_ref = transition_guard;
    const ssm::ActionGuard<DeviceOn, Device>& action_ref = action_guard;
    require_throws<std::invalid_argument>([&] { DynamicDeviceMachine missing(device); },
                                          "missing context machine binding must fail");
    DynamicDeviceMachine machine(device, ssm::bind_transition_guard<0>(transition_ref));
    machine.start();
    require(!machine.process_event(Go{7}), "disabled context must reject transition");
    device.enabled = true;
    require(machine.process_event(Go{7}), "enabled context must permit transition");
    require(machine.execute_action<DeviceOn, DeviceAction>(action_ref),
            "enabled context must permit action");
    require(machine.execute_action<DeviceOn, DeviceAction>(action_guard),
            "a derived guard must also be accepted directly");
    device.enabled = false;
    require(!machine.execute_action<DeviceOn, DeviceAction>(action_ref),
            "changed context must be observed by action guard");
    require(device.calls == std::vector<std::string>{"off entry", "off exit",
                                                     "on entry", "action", "action"},
            "context guard must preserve transition and action order");
}

struct TraceDenied {
    bool operator()(const Idle&, const Go&, const Running&) const { return false; }
};

struct TraceGuardError {
    bool operator()(const Idle&, const Go&, const Running&) const
    {
        throw std::runtime_error("trace guard error");
    }
};

struct TraceActionDenied {
    bool operator()(const Running&) const { return false; }
};

struct TraceRecorder : ssm::TraceSink {
    std::array<ssm::TraceRecord, 32> records{};
    std::size_t size = 0;
    bool overflow = false;
    std::function<void()> hook;

    void on_trace(const ssm::TraceRecord& record) noexcept override
    {
        if (size == records.size()) {
            overflow = true;
            return;
        }
        records[size++] = record;
        if (hook) {
            hook();
        }
    }
};

void test_trace()
{
    using TracedMachine = ssm::StateMachine<
        Idle, std::tuple<Idle, Running>,
        std::tuple<ssm::Transition<Idle, Go, Running, TraceDenied>,
                   ssm::Transition<Idle, Go, Running>>>;
    using K = ssm::TraceKind;
    trace.clear();
    failing_callback.clear();
    callback_hook = {};
    TraceRecorder recorder;
    TracedMachine machine;
    machine.set_trace_sink(&recorder);
    machine.start();
    require(recorder.size == 1 && recorder.records[0].kind == K::state_entry &&
            recorder.records[0].state_index == 0 &&
            recorder.records[0].state.find("Idle") != std::string_view::npos,
            "Initial entry trace must identify its state");

    bool rejected_reentry = false;
    recorder.hook = [&] {
        try {
            (void)machine.is_active<Idle>();
        } catch (const std::logic_error&) {
            rejected_reentry = true;
        }
    };
    require(machine.process_event(Go{1}), "Traced transition must succeed");
    recorder.hook = {};
    require(rejected_reentry, "Trace callbacks must not re-enter the machine");
    const std::array expected{K::event_received, K::guard_rejected, K::guard_passed,
                              K::transition_selected, K::state_exit, K::state_entry,
                              K::event_handled};
    require(recorder.size == expected.size() + 1, "Trace must include each transition step");
    for (std::size_t index = 0; index < expected.size(); ++index) {
        require(recorder.records[index + 1].kind == expected[index], "Trace order mismatch");
    }
    require(recorder.records[2].transition_index == 0 &&
            recorder.records[3].transition_index == 1 &&
            recorder.records[4].transition_index == 1 &&
            recorder.records[4].source.find("Idle") != std::string_view::npos &&
            recorder.records[4].target.find("Running") != std::string_view::npos,
            "Trace must identify guard candidates and selected transition");
    require(recorder.records[5].state_index == 0 && recorder.records[6].state_index == 1,
            "Exit and entry trace indices must identify the states");
    require(!machine.process_event(Unknown{}), "Unknown event remains unhandled");
    require(recorder.records[8].kind == K::event_received &&
            recorder.records[9].kind == K::event_unhandled &&
            recorder.records[8].event.find("Unknown") != std::string_view::npos,
            "Unhandled event must be traced");
    require(machine.execute_action<Running, Add>(), "Traced action must run");
    require(recorder.records[10].kind == K::guard_passed &&
            recorder.records[11].kind == K::action &&
            recorder.records[11].action.find("Add") != std::string_view::npos,
            "Action guard and action must be traced");
    require(!machine.execute_action<Running, Add, TraceActionDenied>() &&
            recorder.records[12].kind == K::guard_rejected && recorder.size == 13,
            "Rejected action must be traced without running the action");
    machine.set_trace_sink(nullptr);
    const auto recorded = recorder.size;
    require(!machine.process_event(Unknown{}) && recorder.size == recorded && !recorder.overflow,
            "Unregistering a sink must disable tracing");

    using ThrowingMachine = ssm::StateMachine<
        Idle, std::tuple<Idle, Running>,
        std::tuple<ssm::Transition<Idle, Go, Running, TraceGuardError>>>;
    ThrowingMachine throwing;
    recorder.size = 0;
    throwing.set_trace_sink(&recorder);
    throwing.start();
    require_throws<std::runtime_error>([&] { (void)throwing.process_event(Go{1}); },
                                       "Guard exception must propagate with tracing");
    require(throwing.is_active<Idle>() && recorder.size == 2 &&
            recorder.records[1].kind == K::event_received,
            "Throwing guard must not report a result or fault the machine");
}

void test_stop_and_restart()
{
    trace.clear();
    failing_callback.clear();
    callback_hook = {};
    TraceRecorder recorder;
    Machine machine;
    machine.set_trace_sink(&recorder);
    require_throws<std::logic_error>([&] { machine.stop(); }, "Stop before start must fail");
    machine.start();
    require(machine.process_event(Go{1}), "Prepare a non-initial state");
    trace.clear();
    recorder.size = 0;
    machine.stop();
    require(trace == std::vector<std::string>{"running exit"} &&
            recorder.size == 1 && recorder.records[0].kind == ssm::TraceKind::state_exit &&
            recorder.records[0].state_index == 1,
            "Stop must exit and trace the active state");
    require_throws<std::logic_error>([&] { machine.stop(); }, "Repeated stop must fail");
    require_throws<std::logic_error>([&] { (void)machine.is_active<Idle>(); },
                                     "Stopped machine must reject state queries");
    machine.start();
    require(machine.is_active<Idle>(), "Restart must enter the initial state");

    bool reentry_rejected = false;
    callback_hook = [&] {
        try {
            machine.stop();
        } catch (const std::logic_error&) {
            reentry_rejected = true;
        }
    };
    machine.stop();
    callback_hook = {};
    require(reentry_rejected, "Stop must reject callback reentry");

    Machine failing;
    failing.start();
    failing_callback = "idle exit";
    require_throws<std::runtime_error>([&] { failing.stop(); }, "Stop must propagate exit errors");
    failing_callback.clear();
    require_throws<std::logic_error>([&] { failing.start(); }, "Failed stop must fault the machine");
}

struct ConcurrentState : ssm::StateBase {
    int value = 0;
    void on_exit() override { ++value; }
};
struct InactiveState : ssm::StateBase {};
struct ConcurrentEvent : ssm::EventBase {};
struct IncrementState {
    void operator()(ConcurrentState& state) const { ++state.value; }
};

void test_concurrent_state_access()
{
    using ConcurrentMachine = ssm::StateMachine<
        ConcurrentState, std::tuple<ConcurrentState, InactiveState>,
        std::tuple<ssm::Transition<ConcurrentState, ConcurrentEvent, ConcurrentState>>>;
    ConcurrentMachine machine;
    machine.start();
    bool called = false;
    require(!machine.with_active_state<InactiveState>([&](const InactiveState&) { called = true; }) &&
            !called, "Inactive states must not invoke the reader");
    require_throws<std::logic_error>(
        [&] { machine.with_active_state<ConcurrentState>(
                  [&](const ConcurrentState&) { (void)machine.is_active<ConcurrentState>(); }); },
        "State reader must not re-enter the machine");
    require_throws<std::runtime_error>(
        [&] { machine.with_active_state<ConcurrentState>(
                  [](const ConcurrentState&) { throw std::runtime_error("read failed"); }); },
        "State reader exceptions must propagate");
    require(machine.is_active<ConcurrentState>(), "Reader exceptions must not fault the machine");

    constexpr int writer_count = 4;
    constexpr int iterations = 2000;
    std::atomic<bool> valid{true};
    std::vector<std::jthread> threads;
    for (int writer = 0; writer < writer_count; ++writer) {
        threads.emplace_back([&, writer] {
            for (int index = 0; index < iterations; ++index) {
                const bool done = writer % 2 == 0
                    ? machine.process_event(ConcurrentEvent{})
                    : machine.execute_action<ConcurrentState, IncrementState>();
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
            if (!machine.with_active_state<ConcurrentState>([&](const ConcurrentState& state) {
                    if (state.value < previous) {
                        valid.store(false);
                    }
                    previous = state.value;
                })) {
                valid.store(false);
            }
        }
    });
    for (auto& thread : threads) {
        thread.join();
    }
    int total = 0;
    require(machine.with_active_state<ConcurrentState>([&](const ConcurrentState& state) {
        total = state.value;
    }) && valid.load() && total == writer_count * iterations,
            "Concurrent events, actions, and readers must be serialized");
}

} // namespace

int main()
{
    try {
        test_lifecycle_and_transitions();
        test_faults();
        test_empty_table_and_destruction();
        test_reentrancy();
        test_shared_context();
        test_multiple_shared_objects();
        test_state_strategies();
        test_strategy_entry_exit_exceptions();
        test_guards();
        test_guard_exceptions_and_reentrancy();
        test_context_guard();
        test_action_guard();
        test_action_guard_exceptions();
        test_polymorphic_guards();
        test_polymorphic_guards_with_context();
        test_trace();
        test_stop_and_restart();
        test_concurrent_state_access();
    } catch (const std::exception& error) {
        std::cerr << "Test failed: " << error.what() << '\n';
        return 1;
    }
    std::cout << "All SimpleStateMachine tests passed\n";
}
