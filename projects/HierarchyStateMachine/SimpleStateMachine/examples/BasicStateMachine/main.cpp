/**
 * @file      main.cpp
 * @brief     Demonstrate a basic flat state machine.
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

#include <iostream>
#include <tuple>

namespace ssm = SimpleStateMachine;

struct SwitchOn : ssm::Event {};
struct SwitchOff : ssm::Event {};

struct Off : ssm::State {
    void on_entry() override { std::cout << "Off\n"; }
};

struct On : ssm::State {
    void on_entry() override { std::cout << "On\n"; }
};

using Machine = ssm::StateMachine<
    Off,
    std::tuple<Off, On>,
    std::tuple<ssm::Transition<Off, SwitchOn, On>,
               ssm::Transition<On, SwitchOff, Off>>>;

int main()
{
    Machine machine;
    machine.start();
    machine.process_event(SwitchOn{});
    machine.process_event(SwitchOff{});
}
