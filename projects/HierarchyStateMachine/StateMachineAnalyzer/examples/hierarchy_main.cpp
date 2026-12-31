/**
 * @file      hierarchy_main.cpp
 * @brief     Demonstrate hierarchical state machine analysis.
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
#include <tuple>

namespace hsm = HierarchyStateMachine;
namespace ssm = SimpleStateMachine;
namespace sma = StateMachineAnalyzer;

struct Running : hsm::HierarchicalStateBase {};
struct Stopped : hsm::HierarchicalStateBase {};
struct Manual : hsm::HierarchicalStateBase {};
struct Automatic : hsm::HierarchicalStateBase {};
struct FanOff : hsm::HierarchicalStateBase {};
struct FanOn : hsm::HierarchicalStateBase {};
struct ModeRegion {};
struct FanRegion {};
struct Switch : ssm::EventBase {};
struct Stop : ssm::EventBase {};
struct Resume : ssm::EventBase {};
struct Report : ssm::EventBase {};
struct ReportAction {
    void operator()(Automatic&) const {}
};

using Nodes = std::tuple<hsm::StateNode<Running>, hsm::StateNode<Stopped>,
                         hsm::StateNode<Manual, Running, void, ModeRegion>,
                         hsm::StateNode<Automatic, Running, void, ModeRegion>,
                         hsm::StateNode<FanOff, Running, void, FanRegion>,
                         hsm::StateNode<FanOn, Running, void, FanRegion>>;
using Regions = std::tuple<hsm::Region<Running, ModeRegion, Manual>,
                           hsm::Region<Running, FanRegion, FanOff>>;
using Machine = hsm::StateMachine<
    Running, Nodes,
    std::tuple<ssm::Transition<Manual, Switch, Automatic>,
               ssm::Transition<FanOff, Switch, FanOn>,
               ssm::Transition<Running, Stop, Stopped>,
               hsm::HistoryTransition<Stopped, Resume, Running, hsm::HistoryMode::deep>,
               hsm::InternalTransition<Automatic, Report, ReportAction>>,
    void, Regions>;

int main()
{
    try {
        Machine machine;
        sma::StateMachineAnalyzer analyzer(machine);
        analyzer.write_hierarchy(std::cout);
    } catch (const std::exception& error) {
        std::cerr << "Analysis failed: " << error.what() << '\n';
        return 1;
    }
}
