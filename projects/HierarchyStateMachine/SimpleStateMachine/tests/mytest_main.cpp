/**
 * @file      mytest_main.cpp
 * @brief     Demonstrate shared contexts, guards, and strategies.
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

#include <SimpleStateMachine/StateMachine.hpp>

#include <exception>
#include <iostream>
#include <tuple>
#include <memory>

namespace ssm = SimpleStateMachine;

// Events represent inputs to the state machine.
struct TurnOn : ssm::EventBase {};
struct TurnOff : ssm::EventBase {};

class Lamp {
public:
    void turn_on() { std::cout << "  Lamp: on\n"; }
    void turn_off() { std::cout << "  Lamp: off\n"; }
    void report_on() { std::cout << "  Action: lamp is on\n"; }
    void set_logging_enabled(bool enabled) { logging_enabled_ = enabled; }
    bool is_logging_enabled() const { return logging_enabled_; }

private:
    bool logging_enabled_ = false;
};

class PowerSupply {
public:
    void set_power_available(bool available) { power_available_ = available; }
    bool is_power_available() const { return power_available_; }
    void set_safety_switch_on(bool on) { safety_switch_on_ = on; }
    bool is_safety_switch_on() const { return safety_switch_on_; }

private:
    bool power_available_ = false;
    bool safety_switch_on_ = false;
};

struct Off;
struct On;
struct LampContext;

using OffStrategy = ssm::SMStrategyBase<Off, LampContext>;
using OnStrategy = ssm::SMStrategyBase<On, LampContext>;

struct LampContext : ssm::SMContextBase<Lamp, PowerSupply, OffStrategy, OnStrategy> {
    using ssm::SMContextBase<Lamp, PowerSupply, OffStrategy, OnStrategy>::SMContextBase;
};

struct Off : ssm::StateBase {
    explicit Off(LampContext& context) : context_(context) {}
    void on_entry() override
    {
        context_.get<OffStrategy>().on_entry(*this, context_);
    }
    void on_exit() override
    {
        context_.get<OffStrategy>().on_exit(*this, context_);
    }

private:
    LampContext& context_;
};

struct On : ssm::StateBase {
    explicit On(LampContext& context) : context_(context) {}
    void on_entry() override
    {
        context_.get<OnStrategy>().on_entry(*this, context_);
    }
    void on_exit() override
    {
        context_.get<OnStrategy>().on_exit(*this, context_);
    }

private:
    LampContext& context_;
};

struct LampOffStrategy : OffStrategy {
    void on_entry(Off&, LampContext& context) override
    {
        std::cout << "  Enter Off\n";
        context.get<Lamp>().turn_off();
    }
    void on_exit(Off&, LampContext&) override { std::cout << "  Exit Off\n"; }
    void on_action(Off&, LampContext&) override { std::cout << "  Action: lamp is off\n"; }
};

struct LampOnStrategy : OnStrategy {
    void on_entry(On&, LampContext& context) override
    {
        std::cout << "  Enter On\n";
        context.get<Lamp>().turn_on();
    }
    void on_exit(On&, LampContext&) override { std::cout << "  Exit On\n"; }
    void on_action(On&, LampContext& context) override { context.get<Lamp>().report_on(); }
};

struct ReportOn {
    void operator()(On& state, LampContext& context) const
    {
        context.get<OnStrategy>().on_action(state, context);
    }
};

struct CanTurnOn : ssm::TransitionGuardBase<Off, TurnOn, On, LampContext> {
    bool CanTrans(const Off&, const TurnOn&, const On&, const LampContext& context) const override
    {
        const auto& power = context.get<PowerSupply>();
        return power.is_power_available() && power.is_safety_switch_on();
    }
};

struct LoggingEnabled : ssm::ActionGuardBase<On, LampContext> {
    bool CanAct(const On&, const LampContext& context) const override
    {
        return context.get<Lamp>().is_logging_enabled();
    }
};

// Transition<source state, event, target state, transition guard>
using Machine = ssm::StateMachine<
    Off,
    std::tuple<Off, On>,
    std::tuple<ssm::Transition<Off, TurnOn, On,
                               ssm::TransitionGuardBase<Off, TurnOn, On, LampContext>>,
               ssm::Transition<On, TurnOff, Off>>,
    LampContext>;

int main()
{
    try {
        auto lamp_ptr = std::make_unique<Lamp>();
        PowerSupply power;
        LampOffStrategy off_strategy;
        LampOnStrategy on_strategy;
        LampContext context(*lamp_ptr, power, off_strategy, on_strategy);
        CanTurnOn transition_guard;
        LoggingEnabled action_guard;
        const ssm::TransitionGuardBase<Off, TurnOn, On, LampContext>& transition_guard_ref = transition_guard;
        const ssm::ActionGuardBase<On, LampContext>& action_guard_ref = action_guard;
        Machine machine(context, ssm::bind_transition_guard<0>(transition_guard_ref));
        std::cout << std::boolalpha;

        std::cout << "1. Start\n";
        machine.start();

        std::cout << "  Off is active: " << machine.is_active<Off>() << '\n';

        std::cout << "2. TurnOn: power off, safety switch off\n";
        bool handled = machine.process_event(TurnOn{});
        std::cout << "  Handled: " << handled << '\n';
        std::cout << "  Off is active: " << machine.is_active<Off>() << '\n';

        std::cout << "3. TurnOn: power on, safety switch off\n";
        power.set_power_available(true);
        handled = machine.process_event(TurnOn{});
        std::cout << "  Handled: " << handled << '\n';
        std::cout << "  Off is active: " << machine.is_active<Off>() << '\n';

        std::cout << "4. TurnOn: power off, safety switch on\n";
        power.set_power_available(false);
        power.set_safety_switch_on(true);
        handled = machine.process_event(TurnOn{});
        std::cout << "  Handled: " << handled << '\n';
        std::cout << "  Off is active: " << machine.is_active<Off>() << '\n';

        std::cout << "5. TurnOn: power on, safety switch on\n";
        power.set_power_available(true);
        handled = machine.process_event(TurnOn{});
        std::cout << "  Handled: " << handled << '\n';
        std::cout << "  On is active: " << machine.is_active<On>() << '\n';

        std::cout << "6. Run action with logging disabled\n";
        bool executed = machine.execute_action<On, ReportOn>(action_guard_ref);
        std::cout << "  Action executed: " << executed << '\n';

        std::cout << "7. Enable logging and run the action twice\n";
        lamp_ptr->set_logging_enabled(true);
        executed = machine.execute_action<On, ReportOn>(action_guard_ref);
        std::cout << "  Action executed: " << executed << '\n';
        executed = machine.execute_action<On, ReportOn>(action_guard_ref);
        std::cout << "  Action executed: " << executed << '\n';
        std::cout << "  On is active: " << machine.is_active<On>() << '\n';

        std::cout << "8. Send TurnOn again\n";
        handled = machine.process_event(TurnOn{});
        std::cout << "  Handled: " << handled << '\n';
        std::cout << "  On is active: " << machine.is_active<On>() << '\n';

        std::cout << "9. Send TurnOff\n";
        handled = machine.process_event(TurnOff{});
        std::cout << "  Handled: " << handled << '\n';
        std::cout << "  Off is active: " << machine.is_active<Off>() << '\n';

        std::cout << "10. Try the On action while Off\n";
        executed = machine.execute_action<On, ReportOn>(action_guard_ref);
        std::cout << "  Action executed: " << executed << '\n';
    } catch (const std::exception& error) {
        std::cerr << "Error: " << error.what() << '\n';
        return 1;
    }
}