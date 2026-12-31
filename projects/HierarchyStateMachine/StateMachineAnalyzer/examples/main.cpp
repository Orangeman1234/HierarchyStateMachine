/**
 * @file      main.cpp
 * @brief     Demonstrate flat state machine analysis.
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
#include <string_view>
#include <tuple>

namespace ssm = SimpleStateMachine;
namespace sma = StateMachineAnalyzer;

struct Off : ssm::StateBase {};
struct On : ssm::StateBase {};
struct TurnOn : ssm::EventBase {};
struct TurnOff : ssm::EventBase {};

using TurnOnGuard = ssm::TransitionGuardBase<Off, TurnOn, On>;

struct CanTurnOn : TurnOnGuard {
    explicit CanTurnOn(const bool& power_available) : power_available(power_available) {}
    bool CanTrans(const Off&, const TurnOn&, const On&) const override
    {
        return power_available;
    }
    const bool& power_available;
};

using Machine = ssm::StateMachine<
    Off, std::tuple<Off, On>,
    std::tuple<ssm::Transition<Off, TurnOn, On, TurnOnGuard>,
               ssm::Transition<On, TurnOff, Off>>>;

int main(int argc, char* argv[])
{
    if (argc != 2 || (std::string_view(argv[1]) != "--table" &&
                      std::string_view(argv[1]) != "--mermaid")) {
        std::cerr << "Usage: StateMachineAnalyzerExample --table|--mermaid\n";
        return 2;
    }

    try {
        bool power_available = true;
        CanTurnOn guard(power_available);
        Machine machine(ssm::bind_transition_guard<0>(guard));
        sma::StateMachineAnalyzer analyzer(machine);

        if (std::string_view(argv[1]) == "--table") {
            analyzer.write_transition_table(std::cout);
        } else {
            analyzer.write_mermaid(std::cout);
        }
    } catch (const std::exception& error) {
        std::cerr << "Analysis failed: " << error.what() << '\n';
        return 1;
    }
}
