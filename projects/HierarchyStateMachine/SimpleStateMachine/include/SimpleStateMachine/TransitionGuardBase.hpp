/**
 * @file      TransitionGuardBase.hpp
 * @brief     Define the transition guard interface.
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
 * @brief Polymorphic guard for a specific transition with shared context.
 * @tparam Source Source state type.
 * @tparam EventType Event type.
 * @tparam Target Target state type.
 * @tparam Context Shared context type.
 */
template <typename Source, typename EventType, typename Target, typename Context = void>
class TransitionGuardBase {
public:
    /** @brief Destroy the guard polymorphically. */
    virtual ~TransitionGuardBase() = default;

    /**
     * @brief Decide whether the transition may execute.
     * @param source Current state.
     * @param event Event being processed.
     * @param target Proposed target state.
     * @param context Shared context.
     * @return True to permit the transition.
     */
    virtual bool CanTrans(const Source& source, const EventType& event,
                          const Target& target, const Context& context) const = 0;
};

/** @brief Transition guard specialization for a machine without shared context. */
template <typename Source, typename EventType, typename Target>
class TransitionGuardBase<Source, EventType, Target, void> {
public:
    /** @brief Destroy the guard polymorphically. */
    virtual ~TransitionGuardBase() = default;

    /**
     * @brief Decide whether the transition may execute.
     * @param source Current state.
     * @param event Event being processed.
     * @param target Proposed target state.
     * @return True to permit the transition.
     */
    virtual bool CanTrans(const Source& source, const EventType& event,
                          const Target& target) const = 0;
};

/** @brief Backward-compatible name for TransitionGuardBase. */
template <typename Source, typename EventType, typename Target, typename Context = void>
using TransitionGuard = TransitionGuardBase<Source, EventType, Target, Context>;

} // namespace SimpleStateMachine
