/**
 * @file      StateMachineAnalyzer.hpp
 * @brief     Describe flat state machines as tables and diagrams.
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

#include <SimpleStateMachine/StateMachine.hpp>

#include <array>
#include <cstddef>
#include <ios>
#include <ostream>
#include <stdexcept>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <utility>

namespace StateMachineAnalyzer {

/**
 * @brief Display labels for one transition, in transition-table order.
 *
 * Empty labels are inferred from the corresponding types. An unguarded
 * transition must have an empty guard label. Labels do not describe guard logic.
 */
struct TransitionLabels {
    std::string_view event; ///< Event label, or empty for automatic naming.
    std::string_view guard; ///< Guard label, or empty for automatic naming.
    std::string_view action{}; ///< Internal action label, or empty for automatic naming.
};

namespace detail {

template <typename T>
constexpr std::string_view type_name()
{
    const auto name = SimpleStateMachine::detail::compiler_type_name<T>();
    if (name.empty()) {
        return {};
    }
    std::size_t scope_start = 0;
    std::size_t name_end = name.size();
    std::size_t depth = 0;
    for (std::size_t index = 0; index < name.size(); ++index) {
        if (name[index] == '<') {
            if (depth == 0) {
                name_end = index;
            }
            ++depth;
        } else if (name[index] == '>') {
            if (depth == 0) {
                return {};
            }
            --depth;
        } else if (depth == 0 && name[index] == ':' &&
                   index + 1 < name.size() && name[index + 1] == ':') {
            scope_start = index + 2;
            name_end = name.size();
            ++index;
        }
    }
    if (depth != 0 || name_end <= scope_start) {
        return {};
    }
    return name.substr(scope_start, name_end - scope_start);
}

template <typename T, typename... Types>
consteval std::size_t state_index()
{
    constexpr std::array<bool, sizeof...(Types)> matches{std::is_same_v<T, Types>...};
    for (std::size_t index = 0; index < matches.size(); ++index) {
        if (matches[index]) {
            return index;
        }
    }
    throw "Transition state must be in the state list";
}

inline void validate_label(std::string_view label)
{
    bool visible = false;
    for (const char raw_character : label) {
        const auto character = static_cast<unsigned char>(raw_character);
        const bool ascii_letter = (character >= 'A' && character <= 'Z') ||
                                  (character >= 'a' && character <= 'z');
        const bool ascii_digit = character >= '0' && character <= '9';
        if (!(ascii_letter || ascii_digit || character == ' ' || character == '_' ||
              character == '-' || character == '.' || character >= 0x80)) {
            throw std::invalid_argument("Label contains an unsupported character");
        }
        visible = visible || character != ' ';
    }
    if (!visible) {
        throw std::invalid_argument("Label must not be empty or blank");
    }
}

inline void check_output(const std::ostream& out)
{
    if (!out) {
        throw std::ios_base::failure("Failed to write state machine description");
    }
}

template <typename StateTuple, typename TransitionTuple>
struct LabelResolver;

template <typename... States, typename... Transitions>
struct LabelResolver<std::tuple<States...>, std::tuple<Transitions...>> {
    template <typename Labels>
    static Labels resolve(Labels labels)
    {
        constexpr std::array<std::string_view, sizeof...(States)> default_names{
            type_name<States>()...
        };
        for (std::size_t index = 0; index < sizeof...(States); ++index) {
            if (labels.states[index].empty()) {
                labels.states[index] = default_names[index];
            }
            if (labels.states[index].empty()) {
                throw std::invalid_argument("Cannot determine state type name; provide a label");
            }
            validate_label(labels.states[index]);
            for (std::size_t previous = 0; previous < index; ++previous) {
                if (labels.states[index] == labels.states[previous]) {
                    throw std::invalid_argument("State labels must be distinct");
                }
            }
        }
        resolve_transitions(labels, std::index_sequence_for<Transitions...>{});
        return labels;
    }

private:
    template <typename Labels, std::size_t... Indices>
    static void resolve_transitions(Labels& labels, std::index_sequence<Indices...>)
    {
        (void)labels;
        (resolve_transition<Indices, Transitions>(labels), ...);
    }

    template <std::size_t Index, typename Transition, typename Labels>
    static void resolve_transition(Labels& labels)
    {
        auto& transition = labels.transitions[Index];
        if (transition.event.empty()) {
            transition.event = type_name<typename Transition::event>();
        }
        if (transition.event.empty()) {
            throw std::invalid_argument("Cannot determine event type name; provide a label");
        }
        validate_label(transition.event);
        if constexpr (std::is_same_v<typename Transition::guard, SimpleStateMachine::Always>) {
            if (!transition.guard.empty()) {
                throw std::invalid_argument("Unguarded transition must not have a guard label");
            }
        } else {
            if (transition.guard.empty()) {
                transition.guard = type_name<typename Transition::guard>();
            }
            if (transition.guard.empty()) {
                throw std::invalid_argument("Cannot determine guard type name; provide a label");
            }
            validate_label(transition.guard);
        }
    }
};

} // namespace detail

/**
 * @brief Describe the static states and transitions of a supported machine.
 * @tparam Machine A SimpleStateMachine::StateMachine specialization, or a
 *         hierarchical machine when its analyzer header is included.
 *
 * The machine is not modified or retained. This describes the definition,
 * not the active state, current guard values, or independently invoked actions.
 */
template <typename Machine>
class StateMachineAnalyzer;

/**
 * @brief Analyzer implementation for state and transition tuples.
 * @tparam Initial Initial state type.
 * @tparam Context Shared context type, or void.
 * @tparam States State types in declaration order.
 * @tparam Transitions Transition types in declaration order.
 */
template <typename Initial, typename Context, typename... States, typename... Transitions>
class StateMachineAnalyzer<SimpleStateMachine::StateMachine<
    Initial, std::tuple<States...>, std::tuple<Transitions...>, Context>> {
    using Machine = SimpleStateMachine::StateMachine<
        Initial, std::tuple<States...>, std::tuple<Transitions...>, Context>;

public:
    static constexpr std::size_t state_count = sizeof...(States); ///< Number of defined states.
    static constexpr std::size_t transition_count = sizeof...(Transitions); ///< Number of transitions.

    /**
     * @brief User-provided labels in the order of the machine's type tuples.
     *
     * Empty entries use compiler-specific type names. Strings must remain valid
     * while an output function is executing. Resolved state names must be
     * distinct. Event and guard names may repeat.
     */
    struct Labels {
        std::array<std::string_view, state_count> states{}; ///< Names in state tuple order.
        std::array<TransitionLabels, transition_count> transitions{}; ///< Labels in transition order.
    };

    /**
     * @brief Select a machine definition for analysis.
     * @param machine Machine whose static type defines the table; it is not retained.
     */
    explicit StateMachineAnalyzer(const Machine& machine) noexcept { (void)machine; }

    /**
     * @brief Write a Markdown transition table.
     * @param out Destination stream.
     * @param labels Optional labels; empty entries use type names.
     * @throws std::invalid_argument If resolved labels are ambiguous or unsupported.
     * @throws std::ios_base::failure If writing fails.
     */
    void write_transition_table(std::ostream& out, const Labels& labels = {}) const
    {
        const auto resolved = resolve(labels);
        out << "Initial state: " << resolved.states[detail::state_index<Initial, States...>()]
            << "\n\n| Source | Event | Guard | Target |\n"
               "| --- | --- | --- | --- |\n";
        write_rows(out, resolved, std::index_sequence_for<Transitions...>{});
        detail::check_output(out);
    }

    /**
     * @brief Write Mermaid stateDiagram-v2 source.
     * @param out Destination stream.
     * @param labels Optional labels; empty entries use type names.
     * @throws std::invalid_argument If resolved labels are ambiguous or unsupported.
     * @throws std::ios_base::failure If writing fails.
     */
    void write_mermaid(std::ostream& out, const Labels& labels = {}) const
    {
        const auto resolved = resolve(labels);
        out << "stateDiagram-v2\n";
        for (std::size_t index = 0; index < state_count; ++index) {
            out << "    state \"" << resolved.states[index] << "\" as S" << index << '\n';
        }
        out << "    [*] --> S" << detail::state_index<Initial, States...>() << '\n';
        write_edges(out, resolved, std::index_sequence_for<Transitions...>{});
        detail::check_output(out);
    }

private:
    static Labels resolve(Labels labels)
    {
        auto resolved = detail::LabelResolver<std::tuple<States...>, std::tuple<Transitions...>>::resolve(labels);
        for (const auto& transition : resolved.transitions) {
            if (!transition.action.empty()) {
                throw std::invalid_argument("A flat transition must not have an action label");
            }
        }
        return resolved;
    }

    template <std::size_t... Indices>
    static void write_rows(std::ostream& out, const Labels& labels, std::index_sequence<Indices...>)
    {
        (write_row<Indices, Transitions>(out, labels), ...);
    }

    template <std::size_t Index, typename Transition>
    static void write_row(std::ostream& out, const Labels& labels)
    {
        const auto& row = labels.transitions[Index];
        out << "| " << labels.states[detail::state_index<typename Transition::source, States...>()]
            << " | " << row.event << " | " << (row.guard.empty() ? "-" : row.guard)
            << " | " << labels.states[detail::state_index<typename Transition::target, States...>()]
            << " |\n";
    }

    template <std::size_t... Indices>
    static void write_edges(std::ostream& out, const Labels& labels, std::index_sequence<Indices...>)
    {
        (write_edge<Indices, Transitions>(out, labels), ...);
    }

    template <std::size_t Index, typename Transition>
    static void write_edge(std::ostream& out, const Labels& labels)
    {
        const auto& row = labels.transitions[Index];
        out << "    S" << detail::state_index<typename Transition::source, States...>()
            << " --> S" << detail::state_index<typename Transition::target, States...>()
            << " : " << row.event;
        if (!row.guard.empty()) {
            out << " [" << row.guard << ']';
        }
        out << '\n';
    }

};

/** @brief Deduce the analyzer's machine type from its constructor argument. */
template <typename Machine>
StateMachineAnalyzer(const Machine&) -> StateMachineAnalyzer<Machine>;

} // namespace StateMachineAnalyzer
