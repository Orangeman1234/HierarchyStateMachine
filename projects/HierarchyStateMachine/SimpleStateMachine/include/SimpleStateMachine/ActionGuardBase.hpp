/**
 * @file      ActionGuardBase.hpp
 * @brief     Define the action guard interface.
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
 * @brief Polymorphic action guard for a state and shared context.
 * @tparam StateType State in which the action may run.
 * @tparam Context Shared context type.
 */
template <typename StateType, typename Context = void>
class ActionGuardBase {
public:
    /** @brief Destroy the guard polymorphically. */
    virtual ~ActionGuardBase() = default;

    /**
     * @brief Decide whether the action may execute.
     * @param state Current state.
     * @param context Shared context.
     * @return True to permit the action.
     */
    virtual bool CanAct(const StateType& state, const Context& context) const = 0;
};

/** @brief Action guard specialization for a machine without shared context. */
template <typename StateType>
class ActionGuardBase<StateType, void> {
public:
    /** @brief Destroy the guard polymorphically. */
    virtual ~ActionGuardBase() = default;

    /**
     * @brief Decide whether the action may execute.
     * @param state Current state.
     * @return True to permit the action.
     */
    virtual bool CanAct(const StateType& state) const = 0;
};

/** @brief Backward-compatible name for ActionGuardBase. */
template <typename StateType, typename Context = void>
using ActionGuard = ActionGuardBase<StateType, Context>;

} // namespace SimpleStateMachine
