/**
 * @file      test_main.cpp
 * @brief     Test flat state machine analysis.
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

#include <StateMachineAnalyzer/StateMachineAnalyzer.hpp>

#include <exception>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <tuple>

namespace ssm = SimpleStateMachine;
namespace sma = StateMachineAnalyzer;

struct Off : ssm::StateBase {};
struct On : ssm::StateBase {};
struct Unused : ssm::StateBase {};
struct Toggle : ssm::EventBase {};
struct Repeat : ssm::EventBase {};

struct Disabled {
    bool operator()(const Off&, const Toggle&, const On&) const { return false; }
};

using Machine = ssm::StateMachine<
    On, std::tuple<Off, On, Unused>,
    std::tuple<ssm::Transition<Off, Toggle, On, Disabled>,
               ssm::Transition<Off, Toggle, On>,
               ssm::Transition<On, Repeat, On>>>;

void require(bool condition, const char* message)
{
    if (!condition) {
        throw std::runtime_error(message);
    }
}

template <typename Exception, typename Function>
void require_throws(Function function, const char* message)
{
    try {
        function();
    } catch (const Exception&) {
        return;
    }
    throw std::runtime_error(message);
}

void test_outputs()
{
    Machine machine;
    machine.start();
    sma::StateMachineAnalyzer analyzer(machine);
    static_assert(decltype(analyzer)::state_count == 3);
    static_assert(decltype(analyzer)::transition_count == 3);
    const decltype(analyzer)::Labels labels{
        {"停止", "動作中", "未接続"},
        {{{"切替", "無効"}, {"切替", ""}, {"繰返し", ""}}}
    };

    std::ostringstream table;
    analyzer.write_transition_table(table, labels);
    require(table.str() ==
                "Initial state: 動作中\n\n"
                "| Source | Event | Guard | Target |\n"
                "| --- | --- | --- | --- |\n"
                "| 停止 | 切替 | 無効 | 動作中 |\n"
                "| 停止 | 切替 | - | 動作中 |\n"
                "| 動作中 | 繰返し | - | 動作中 |\n",
            "Markdown table mismatch");

    std::ostringstream mermaid;
    analyzer.write_mermaid(mermaid, labels);
    require(mermaid.str() ==
                "stateDiagram-v2\n"
                "    state \"停止\" as S0\n"
                "    state \"動作中\" as S1\n"
                "    state \"未接続\" as S2\n"
                "    [*] --> S1\n"
                "    S0 --> S1 : 切替 [無効]\n"
                "    S0 --> S1 : 切替\n"
                "    S1 --> S1 : 繰返し\n",
            "Mermaid output mismatch");
    require(machine.is_active<On>(), "Analysis must not change active state");
    require(machine.process_event(Repeat{}), "Machine must still process events");
}

void test_automatic_labels()
{
    Machine machine;
    sma::StateMachineAnalyzer analyzer(machine);
    std::ostringstream table;
    analyzer.write_transition_table(table);
    require(table.str() ==
                "Initial state: On\n\n"
                "| Source | Event | Guard | Target |\n"
                "| --- | --- | --- | --- |\n"
                "| Off | Toggle | Disabled | On |\n"
                "| Off | Toggle | - | On |\n"
                "| On | Repeat | - | On |\n",
            "Automatic transition table mismatch");

    std::ostringstream mermaid;
    analyzer.write_mermaid(mermaid);
    require(mermaid.str() ==
                "stateDiagram-v2\n"
                "    state \"Off\" as S0\n"
                "    state \"On\" as S1\n"
                "    state \"Unused\" as S2\n"
                "    [*] --> S1\n"
                "    S0 --> S1 : Toggle [Disabled]\n"
                "    S0 --> S1 : Toggle\n"
                "    S1 --> S1 : Repeat\n",
            "Automatic diagram mismatch");

    decltype(analyzer)::Labels labels{};
    labels.states[0] = "Stopped";
    labels.transitions[0] = {"Activate", "ManualGuard"};
    std::ostringstream partial;
    analyzer.write_transition_table(partial, labels);
    require(partial.str() ==
                "Initial state: On\n\n"
                "| Source | Event | Guard | Target |\n"
                "| --- | --- | --- | --- |\n"
                "| Stopped | Activate | ManualGuard | On |\n"
                "| Stopped | Toggle | - | On |\n"
                "| On | Repeat | - | On |\n",
            "Explicit labels must override automatic names");
    require(labels.states[1].empty() && labels.transitions[1].event.empty(),
            "Analysis must not modify input labels");
}

void test_empty_transitions()
{
    using EmptyMachine = ssm::StateMachine<Off, std::tuple<Off, Unused>, std::tuple<>>;
    EmptyMachine machine;
    sma::StateMachineAnalyzer analyzer(machine);
    const decltype(analyzer)::Labels labels{{"Off", "Unused"}, {}};
    std::ostringstream table;
    analyzer.write_transition_table(table, labels);
    require(table.str() == "Initial state: Off\n\n"
                           "| Source | Event | Guard | Target |\n"
                           "| --- | --- | --- | --- |\n",
            "Empty transition table mismatch");
    std::ostringstream mermaid;
    analyzer.write_mermaid(mermaid, labels);
    require(mermaid.str() == "stateDiagram-v2\n"
                             "    state \"Off\" as S0\n"
                             "    state \"Unused\" as S1\n"
                             "    [*] --> S0\n",
            "Empty transition diagram mismatch");
}

struct Context {
    bool allowed = false;
};

struct ContextOff : ssm::StateBase {
    explicit ContextOff(Context&) {}
};
struct ContextOn : ssm::StateBase {
    explicit ContextOn(Context&) {}
};
using ContextGuard = ssm::TransitionGuardBase<ContextOff, Toggle, ContextOn, Context>;
struct BoundGuard : ContextGuard {
    mutable int calls = 0;
    bool CanTrans(const ContextOff&, const Toggle&, const ContextOn&,
                  const Context& context) const override
    {
        ++calls;
        return context.allowed;
    }
};

void test_context_and_bound_guard()
{
    using ContextMachine = ssm::StateMachine<
        ContextOff, std::tuple<ContextOff, ContextOn>,
        std::tuple<ssm::Transition<ContextOff, Toggle, ContextOn, ContextGuard>>, Context>;
    Context context;
    BoundGuard guard;
    ContextMachine machine(context, ssm::bind_transition_guard<0>(guard));
    machine.start();
    sma::StateMachineAnalyzer analyzer(machine);
    const decltype(analyzer)::Labels labels{{"Off", "On"}, {{{"Toggle", "PowerAvailable"}}}};
    std::ostringstream out;
    analyzer.write_mermaid(out, labels);
    require(out.str().find("S0 --> S1 : Toggle [PowerAvailable]") != std::string::npos,
            "Bound guard label must be printed");
    std::ostringstream automatic;
    analyzer.write_mermaid(automatic);
    require(automatic.str().find("S0 --> S1 : Toggle [TransitionGuardBase]") != std::string::npos,
            "Bound guard must use its declared base type name");
    require(guard.calls == 0, "Analysis must not evaluate guards");
    require(machine.is_active<ContextOff>(), "Analysis must not change context machine state");
    require(!machine.process_event(Toggle{}), "Original guard must still be used");
    require(guard.calls == 1, "Event must evaluate the bound guard");
}

namespace first {
struct Shared : ssm::StateBase {};
}
namespace second {
struct Shared : ssm::StateBase {};
}

template <int Number>
struct NumberedState : ssm::StateBase {};

void test_name_collisions()
{
    using NamespacedMachine =
        ssm::StateMachine<first::Shared, std::tuple<first::Shared, second::Shared>, std::tuple<>>;
    NamespacedMachine machine;
    sma::StateMachineAnalyzer analyzer(machine);
    std::ostringstream out;
    require_throws<std::invalid_argument>([&] { analyzer.write_mermaid(out); },
                                         "Duplicate automatic names must throw");
    require(out.str().empty(), "Duplicate names must not produce partial output");
    decltype(analyzer)::Labels labels{};
    labels.states[1] = "SecondShared";
    analyzer.write_mermaid(out, labels);
    require(out.str().find("state \"Shared\" as S0") != std::string::npos &&
                out.str().find("state \"SecondShared\" as S1") != std::string::npos,
            "Explicit name must resolve a collision");

    using TemplateMachine = ssm::StateMachine<
        NumberedState<1>, std::tuple<NumberedState<1>, NumberedState<2>>, std::tuple<>>;
    TemplateMachine template_machine;
    sma::StateMachineAnalyzer template_analyzer(template_machine);
    std::ostringstream template_out;
    require_throws<std::invalid_argument>([&] { template_analyzer.write_mermaid(template_out); },
                                         "Template instantiation name collisions must throw");
    decltype(template_analyzer)::Labels template_labels{};
    template_labels.states[1] = "NumberTwo";
    template_analyzer.write_mermaid(template_out, template_labels);
    require(template_out.str().find("state \"NumberedState\" as S0") != std::string::npos,
            "Automatic type name must omit template arguments");
}

void test_invalid_labels()
{
    Machine machine;
    sma::StateMachineAnalyzer analyzer(machine);
    const decltype(analyzer)::Labels valid{
        {"Off", "On", "Unused"},
        {{{"Toggle", "Disabled"}, {"Toggle", ""}, {"Repeat", ""}}}
    };
    auto check_invalid = [&](const decltype(analyzer)::Labels& labels) {
        std::ostringstream out;
        require_throws<std::invalid_argument>([&] { analyzer.write_transition_table(out, labels); },
                                             "Invalid table labels must throw");
        require(out.str().empty(), "Invalid labels must not produce partial output");
        require_throws<std::invalid_argument>([&] { analyzer.write_mermaid(out, labels); },
                                             "Invalid diagram labels must throw");
        require(out.str().empty(), "Invalid labels must not produce partial output");
    };
    auto labels = valid;
    labels.states[1] = "Off";
    check_invalid(labels);
    labels = valid;
    labels.states[0] = "   ";
    check_invalid(labels);
    labels = valid;
    labels.states[0] = "Off\" as Bad";
    check_invalid(labels);
    labels = valid;
    labels.transitions[0].event = "Toggle | other";
    check_invalid(labels);
    labels = valid;
    labels.transitions[0].event = "Toggle\nBad";
    check_invalid(labels);
    labels = valid;
    labels.transitions[1].guard = "Unexpected";
    check_invalid(labels);
}

void test_stream_errors()
{
    Machine machine;
    sma::StateMachineAnalyzer analyzer(machine);
    const decltype(analyzer)::Labels labels{
        {"Off", "On", "Unused"},
        {{{"Toggle", "Disabled"}, {"Toggle", ""}, {"Repeat", ""}}}
    };
    std::ostringstream out;
    out.setstate(std::ios_base::badbit);
    require_throws<std::ios_base::failure>([&] { analyzer.write_transition_table(out, labels); },
                                          "Failed table stream must throw");
    require_throws<std::ios_base::failure>([&] { analyzer.write_mermaid(out, labels); },
                                          "Failed diagram stream must throw");

    struct FailingBuffer : std::streambuf {
        int_type overflow(int_type) override { return traits_type::eof(); }
    } buffer;
    std::ostream failing_stream(&buffer);
    require_throws<std::ios_base::failure>(
        [&] { analyzer.write_mermaid(failing_stream, labels); },
        "A write failure must throw");
}

int main()
{
    try {
        test_outputs();
        test_automatic_labels();
        test_empty_transitions();
        test_context_and_bound_guard();
        test_name_collisions();
        test_invalid_labels();
        test_stream_errors();
    } catch (const std::exception& error) {
        std::cerr << "Test failed: " << error.what() << '\n';
        return 1;
    }
    std::cout << "All StateMachineAnalyzer tests passed\n";
}
