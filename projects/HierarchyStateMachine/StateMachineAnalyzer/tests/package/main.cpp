/**
 * @file      main.cpp
 * @brief     Verify installed state machine packages in a separate consumer.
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

#if defined(TEST_HIERARCHY_ANALYZER)
#include <StateMachineAnalyzer/HierarchyStateMachineAnalyzer.hpp>
#elif defined(TEST_ANALYZER)
#include <StateMachineAnalyzer/StateMachineAnalyzer.hpp>
#elif defined(TEST_HIERARCHY)
#include <HierarchyStateMachine/HierarchyStateMachine.hpp>
#else
#include <SimpleStateMachine/StateMachine.hpp>
#endif

#include <SimpleStateMachine/SMStrategyBase.hpp>

#include <sstream>
#include <tuple>
#include <type_traits>

namespace ssm = SimpleStateMachine;

struct State : ssm::StateBase {};
struct Context {};
static_assert(std::is_abstract_v<ssm::SMStrategyBase<State, Context>>);

int main()
{
#if defined(TEST_HIERARCHY) || defined(TEST_HIERARCHY_ANALYZER)
    namespace hsm = HierarchyStateMachine;
    using Machine = hsm::StateMachine<State, std::tuple<hsm::StateNode<State>>, std::tuple<>>;
#else
    using Machine = ssm::StateMachine<State, std::tuple<State>, std::tuple<>>;
#endif
    Machine machine;
    machine.start();
    machine.stop();
    machine.start();
    if (!machine.is_active<State>()) {
        return 1;
    }
#if defined(TEST_ANALYZER) || defined(TEST_HIERARCHY_ANALYZER)
    StateMachineAnalyzer::StateMachineAnalyzer analyzer(machine);
    std::ostringstream output;
    analyzer.write_transition_table(output);
    if (output.str().empty()) {
        return 1;
    }
#endif
    return 0;
}
