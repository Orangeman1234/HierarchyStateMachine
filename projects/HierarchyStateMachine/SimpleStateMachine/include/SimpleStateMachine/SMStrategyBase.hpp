/**
 * @file      SMStrategyBase.hpp
 * @brief     Define the state behavior strategy interface.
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

#pragma once

namespace SimpleStateMachine {

/**
 * @brief Interface for state-specific entry, exit and action behavior.
 * @tparam StateType State whose behavior is delegated.
 * @tparam Context Shared context supplied by the state machine.
 *
 * States and actions explicitly delegate to this interface; the state machine
 * does not call it automatically.
 */
template <typename StateType, typename Context>
class SMStrategyBase {
public:
    /** @brief Destroy the strategy polymorphically. */
    virtual ~SMStrategyBase() = default;

    /**
     * @brief Execute behavior when the state is entered.
     * @param state State being entered.
     * @param context Shared context.
     */
    virtual void on_entry(StateType& state, Context& context) = 0;

    /**
     * @brief Execute behavior when the state is exited.
     * @param state State being exited.
     * @param context Shared context.
     */
    virtual void on_exit(StateType& state, Context& context) = 0;

    /**
     * @brief Execute explicitly requested behavior in the active state.
     * @param state Active state.
     * @param context Shared context.
     */
    virtual void on_action(StateType& state, Context& context) = 0;
};

} // namespace SimpleStateMachine
