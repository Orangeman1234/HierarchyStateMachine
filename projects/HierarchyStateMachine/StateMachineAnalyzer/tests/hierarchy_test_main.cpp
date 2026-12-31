/**
 * @file      hierarchy_test_main.cpp
 * @brief     Test hierarchical state machine analysis.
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

#include <StateMachineAnalyzer/HierarchyStateMachineAnalyzer.hpp>

#include <exception>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <tuple>

namespace ssm = SimpleStateMachine;
namespace hsm = HierarchyStateMachine;
namespace sma = StateMachineAnalyzer;

struct Parent : hsm::HierarchicalStateBase {};
struct Off : hsm::HierarchicalStateBase {};
struct Left0 : hsm::HierarchicalStateBase {};
struct Left1 : hsm::HierarchicalStateBase {};
struct LeafA : hsm::HierarchicalStateBase {};
struct LeafB : hsm::HierarchicalStateBase {};
struct Right0 : hsm::HierarchicalStateBase {};
struct Right1 : hsm::HierarchicalStateBase {};
struct LeftRegion {};
struct RightRegion {};
struct Step : ssm::EventBase {};
struct Advance : ssm::EventBase {};
struct Cross : ssm::EventBase {};
struct Quit : ssm::EventBase {};
struct Resume : ssm::EventBase {};
struct Tick : ssm::EventBase {};
struct Swap : ssm::EventBase {};
struct PrintAction { void operator()(Right0&) const {} };
struct Ready {
    bool operator()(const Right0&, const Swap&, const Right1&) const { return true; }
};

using Nodes = std::tuple<hsm::StateNode<Parent>, hsm::StateNode<Off>,
                         hsm::StateNode<Left0, Parent, void, LeftRegion>,
                         hsm::StateNode<Left1, Parent, LeafA, LeftRegion>,
                         hsm::StateNode<LeafA, Left1>, hsm::StateNode<LeafB, Left1>,
                         hsm::StateNode<Right0, Parent, void, RightRegion>,
                         hsm::StateNode<Right1, Parent, void, RightRegion>>;
using Regions = std::tuple<hsm::Region<Parent, LeftRegion, Left0>,
                           hsm::Region<Parent, RightRegion, Right0>>;
using Machine = hsm::StateMachine<
    Parent, Nodes,
    std::tuple<ssm::Transition<Left0, Step, Left1>,
               ssm::Transition<LeafA, Advance, LeafB>,
               ssm::Transition<Left1, Cross, Right1>,
               ssm::Transition<Parent, Quit, Off>,
               hsm::HistoryTransition<Off, Resume, Parent, hsm::HistoryMode::deep>,
               hsm::InternalTransition<Right0, Tick, PrintAction>,
               ssm::Transition<Right0, Swap, Right1, Ready>>,
    void, Regions>;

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

void test_hierarchy_output()
{
    Machine machine;
    machine.start();
    sma::StateMachineAnalyzer analyzer(machine);
    static_assert(decltype(analyzer)::state_count == 8);
    static_assert(decltype(analyzer)::transition_count == 7);
    static_assert(decltype(analyzer)::region_count == 2);

    std::ostringstream report;
    analyzer.write_hierarchy(report);
    require(report.str() ==
        "# State hierarchy\n\n"
        "| State | Parent | Region | Initial child |\n"
        "| --- | --- | --- | --- |\n"
        "| Parent | - | - | - |\n"
        "| Off | - | - | - |\n"
        "| Left0 | Parent | LeftRegion | - |\n"
        "| Left1 | Parent | LeftRegion | LeafA |\n"
        "| LeafA | Left1 | - | - |\n"
        "| LeafB | Left1 | - | - |\n"
        "| Right0 | Parent | RightRegion | - |\n"
        "| Right1 | Parent | RightRegion | - |\n"
        "\n| Parent | Region | Initial child |\n| --- | --- | --- |\n"
        "| Parent | LeftRegion | Left0 |\n"
        "| Parent | RightRegion | Right0 |\n"
        "\n## Diagrams\n\n"
        "Each diagram shows one parent-child scope. Internal, history, cross-level and "
        "cross-region transitions are listed in the transition table.\n\n"
        "### Top level\n\n```mermaid\n"
        "stateDiagram-v2\n"
        "    state \"Parent\" as S0\n"
        "    state \"Off\" as S1\n"
        "    [*] --> S0\n"
        "    S0 --> S1 : Quit\n"
        "```\n"
        "\n### Left1\n\n```mermaid\n"
        "stateDiagram-v2\n"
        "    state \"LeafA\" as S4\n"
        "    state \"LeafB\" as S5\n"
        "    [*] --> S4\n"
        "    S4 --> S5 : Advance\n"
        "```\n"
        "\n### Parent / LeftRegion\n\n```mermaid\n"
        "stateDiagram-v2\n"
        "    state \"Left0\" as S2\n"
        "    state \"Left1\" as S3\n"
        "    [*] --> S2\n"
        "    S2 --> S3 : Step\n"
        "```\n"
        "\n### Parent / RightRegion\n\n```mermaid\n"
        "stateDiagram-v2\n"
        "    state \"Right0\" as S6\n"
        "    state \"Right1\" as S7\n"
        "    [*] --> S6\n"
        "    S6 --> S7 : Swap [Ready]\n"
        "```\n"
        "\n## Transitions\n\n"
        "| Source | Event | Guard | Target | Kind | Action |\n"
        "| --- | --- | --- | --- | --- | --- |\n"
        "| Left0 | Step | - | Left1 | external | - |\n"
        "| LeafA | Advance | - | LeafB | external | - |\n"
        "| Left1 | Cross | - | Right1 | external | - |\n"
        "| Parent | Quit | - | Off | external | - |\n"
        "| Off | Resume | - | Parent | history deep | - |\n"
        "| Right0 | Tick | - | Right0 | internal | PrintAction |\n"
        "| Right0 | Swap | Ready | Right1 | external | - |\n",
        "Hierarchy report mismatch");
    require(machine.active_count() == 3 && machine.is_active<Left0>() && machine.is_active<Right0>(),
            "Analysis must not change active hierarchy");

    std::ostringstream region;
    analyzer.write_region_mermaid<Parent, LeftRegion>(region);
    require(region.str() == "stateDiagram-v2\n"
                            "    state \"Left0\" as S2\n"
                            "    state \"Left1\" as S3\n"
                            "    [*] --> S2\n"
                            "    S2 --> S3 : Step\n", "Region diagram mismatch");
    std::ostringstream child;
    analyzer.write_mermaid_for<Left1>(child);
    require(child.str().find("S4 --> S5 : Advance") != std::string::npos, "Child diagram mismatch");
    require_throws<std::invalid_argument>([&] { analyzer.write_mermaid_for<Parent>(child); },
                                         "Parallel parent must require a region selection");
}

void test_labels_and_errors()
{
    Machine machine;
    sma::StateMachineAnalyzer analyzer(machine);
    decltype(analyzer)::Labels labels{};
    labels.states[0] = "Machine";
    labels.regions[0] = "Drive";
    labels.transitions[5].action = "Report";
    std::ostringstream report;
    analyzer.write_hierarchy(report, labels);
    require(report.str().find("| Right0 | Tick | - | Right0 | internal | Report |") != std::string::npos,
            "Explicit internal action name must win");
    require(report.str().find("### Machine / Drive") != std::string::npos,
            "Explicit parent and region names must be used");
    labels.regions[1] = "Drive";
    std::ostringstream invalid;
    require_throws<std::invalid_argument>([&] { analyzer.write_hierarchy(invalid, labels); },
                                         "Duplicate region names must throw");
    require(invalid.str().empty(), "Invalid names must not write partial output");
    labels.regions[1] = "";
    labels.transitions[0].action = "Unexpected";
    require_throws<std::invalid_argument>([&] { analyzer.write_hierarchy(invalid, labels); },
                                         "External transitions cannot have action labels");
    require(invalid.str().empty(), "Invalid action label must not write partial output");

    std::ostringstream failed;
    failed.setstate(std::ios_base::badbit);
    require_throws<std::ios_base::failure>([&] { analyzer.write_hierarchy(failed); },
                                          "Stream errors must throw");
}

void test_empty_transitions()
{
    using Empty = hsm::StateMachine<Off, std::tuple<hsm::StateNode<Off>>, std::tuple<>>;
    Empty machine;
    sma::StateMachineAnalyzer analyzer(machine);
    std::ostringstream out;
    analyzer.write_hierarchy(out);
    require(out.str().find("| Off | - | - | - |") != std::string::npos &&
            out.str().find("[*] --> S0") != std::string::npos,
            "A hierarchy with no transitions must be supported");
}

int main()
{
    try {
        test_hierarchy_output();
        test_labels_and_errors();
        test_empty_transitions();
    } catch (const std::exception& error) {
        std::cerr << "Test failed: " << error.what() << '\n';
        return 1;
    }
    std::cout << "All hierarchical analyzer tests passed\n";
}
