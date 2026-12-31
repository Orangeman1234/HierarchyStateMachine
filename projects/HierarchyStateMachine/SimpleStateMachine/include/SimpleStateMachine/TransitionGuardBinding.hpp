/**
 * @file      TransitionGuardBinding.hpp
 * @brief     Bind caller-owned transition guards.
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

#include <cstddef>
#include <type_traits>

namespace SimpleStateMachine {

/**
 * @brief Reference to a transition guard associated with a transition-table index.
 * @tparam Index Zero-based index in the transition tuple.
 * @tparam Guard Guard object type.
 */
template <std::size_t Index, typename Guard>
struct TransitionGuardBinding {
    static constexpr std::size_t index = Index; ///< Index in the transition table.

    /** @brief Bind a caller-owned guard lvalue. */
    explicit TransitionGuardBinding(Guard& value) : guard(value) {}

    template <typename T>
        requires (!std::is_lvalue_reference_v<T>)
    TransitionGuardBinding(T&&) = delete;

    const Guard& guard; ///< Caller-owned guard; it must outlive the machine.
};

/**
 * @brief Bind an existing guard to a transition-table index.
 * @tparam Index Zero-based index in the transition tuple.
 * @tparam Guard Guard object type.
 * @param guard Caller-owned guard lvalue.
 * @return A binding to pass to the state machine constructor.
 */
template <std::size_t Index, typename Guard>
[[nodiscard]] TransitionGuardBinding<Index, Guard> bind_transition_guard(Guard& guard)
{
    return TransitionGuardBinding<Index, Guard>(guard);
}

} // namespace SimpleStateMachine
