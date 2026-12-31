/**
 * @file      Trace.hpp
 * @brief     Define state machine trace records and sinks.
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

#include <concepts>
#include <cstddef>
#include <string_view>

namespace SimpleStateMachine {

/** @brief Kind of a synchronous state-machine trace notification. */
enum class TraceKind {
    event_received, ///< Event processing started.
    guard_passed, ///< A transition or action guard returned true.
    guard_rejected, ///< A transition or action guard returned false.
    transition_selected, ///< An enabled transition was selected, not necessarily executed yet.
    transition_conflict, ///< An enabled transition was suppressed by a competing transition.
    state_exit, ///< An exit callback is about to be invoked.
    state_entry, ///< An entry callback is about to be invoked.
    action, ///< An action is about to be constructed or invoked.
    event_handled, ///< Event processing completed with at least one transition.
    event_unhandled ///< Event processing completed without a transition.
};

/**
 * @brief A trace notification. Empty names are unavailable or not applicable.
 *
 * State and transition indices refer to the machine's state/node tuple and
 * transition tuple respectively. `npos` means the index does not apply.
 */
struct TraceRecord {
    static constexpr std::size_t npos = static_cast<std::size_t>(-1); ///< No applicable index.

    TraceKind kind; ///< Notification kind.
    std::string_view event{}; ///< Event type name, when applicable and available.
    std::string_view source{}; ///< Transition source type name, when applicable and available.
    std::string_view target{}; ///< Transition target type name, when applicable and available.
    std::string_view state{}; ///< State type name, when applicable and available.
    std::string_view action{}; ///< Action type name or "Act", when applicable and available.
    std::size_t state_index = npos; ///< State or node tuple index, when applicable.
    std::size_t transition_index = npos; ///< Transition tuple index, when applicable.
};

/**
 * @brief Caller-owned sink for synchronous, non-throwing trace callbacks.
 *
 * The sink must outlive its registration and must not re-enter the machine.
 * A callback must handle its own output errors without throwing.
 */
class TraceSink {
public:
    virtual ~TraceSink() = default;
    /** @brief Observe a record; the reference is valid only during this call. */
    virtual void on_trace(const TraceRecord& record) noexcept = 0;
};

namespace detail {

inline void emit_trace(TraceSink* sink, bool& busy, const TraceRecord& record) noexcept
{
    if (sink != nullptr) {
        const bool was_busy = busy;
        busy = true;
        sink->on_trace(record);
        busy = was_busy;
    }
}

template <typename T>
constexpr std::string_view compiler_type_name()
{
#if defined(__clang__) || defined(__GNUC__)
    constexpr std::string_view signature = __PRETTY_FUNCTION__;
    constexpr std::string_view marker = "T = ";
    const auto position = signature.find(marker);
    if (position == std::string_view::npos) {
        return {};
    }
    const auto start = position + marker.size();
    auto end = signature.find("; ", start);
    if (end == std::string_view::npos) {
        end = signature.rfind(']');
    }
#elif defined(_MSC_VER)
    constexpr std::string_view signature = __FUNCSIG__;
    constexpr std::string_view marker = "compiler_type_name<";
    const auto position = signature.find(marker);
    if (position == std::string_view::npos) {
        return {};
    }
    const auto start = position + marker.size();
    const auto end = signature.rfind(">(void)");
#else
    return {};
#endif

#if defined(__clang__) || defined(__GNUC__) || defined(_MSC_VER)
    if (end == std::string_view::npos || end <= start) {
        return {};
    }
    auto name = signature.substr(start, end - start);
    if (name.starts_with("class ")) {
        name.remove_prefix(6);
    } else if (name.starts_with("struct ")) {
        name.remove_prefix(7);
    } else if (name.starts_with("enum ")) {
        name.remove_prefix(5);
    }
    return name;
#endif
}

template <typename T, typename... Types>
consteval std::size_t trace_type_index()
{
    constexpr bool matches[]{std::same_as<T, Types>...};
    for (std::size_t index = 0; index < sizeof...(Types); ++index) {
        if (matches[index]) {
            return index;
        }
    }
    return TraceRecord::npos;
}

} // namespace detail
} // namespace SimpleStateMachine
