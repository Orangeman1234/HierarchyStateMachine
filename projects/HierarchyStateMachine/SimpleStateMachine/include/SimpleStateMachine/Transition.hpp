/**
 * @file      Transition.hpp
 * @brief     Define transition types and the default guard.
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

/** @brief Default guard, which always permits a transition or action. */
struct Always {
    /**
     * @brief Permit a transition or action without inspecting its arguments.
     * @tparam Args Argument types.
     * @return Always true.
     */
    template <typename... Args>
    bool operator()(const Args&...) const noexcept
    {
        return true;
    }
};

/**
 * @brief A transition selected by its source state and exact event type.
 * @tparam Source State active before the transition.
 * @tparam EventType Event that triggers the transition.
 * @tparam Target State entered by the transition.
 * @tparam Guard Default-constructible predicate, or the matching TransitionGuardBase
 *         interface bound to a caller-owned object at machine construction.
 */
template <typename Source, typename EventType, typename Target, typename Guard = Always>
struct Transition {
    using source = Source;   ///< Source state type.
    using event = EventType; ///< Event type.
    using target = Target;   ///< Target state type.
    using guard = Guard;     ///< Transition guard type.
};

} // namespace SimpleStateMachine
