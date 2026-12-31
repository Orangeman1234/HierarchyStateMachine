/**
 * @file      HierarchyStateMachineAnalyzer.hpp
 * @brief     Describe hierarchical state machines as reports and diagrams.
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

#include <HierarchyStateMachine/HierarchyStateMachine.hpp>
#include <StateMachineAnalyzer/StateMachineAnalyzer.hpp>

#include <array>
#include <cstddef>
#include <ostream>
#include <stdexcept>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <utility>

namespace StateMachineAnalyzer {

namespace detail {

template <typename State, typename... States>
consteval std::size_t optional_state_index()
{
    if constexpr (std::is_void_v<State>) {
        return sizeof...(States);
    } else {
        return state_index<State, States...>();
    }
}

template <typename T>
struct TransitionInfo {
    static constexpr bool internal = false;
    static constexpr bool history = false;
};

template <typename State, typename Event, typename Action, typename Guard>
struct TransitionInfo<HierarchyStateMachine::InternalTransition<State, Event, Action, Guard>> {
    static constexpr bool internal = true;
    static constexpr bool history = false;
    using action = Action;
};

template <typename Source, typename Event, typename Target,
          HierarchyStateMachine::HistoryMode Mode, typename Guard>
struct TransitionInfo<HierarchyStateMachine::HistoryTransition<Source, Event, Target, Mode, Guard>> {
    static constexpr bool internal = false;
    static constexpr bool history = true;
    static constexpr auto mode = Mode;
};

} // namespace detail

/**
 * @brief Analyze a hierarchical state machine without modifying it.
 * @tparam Initial Initial top-level state.
 * @tparam Context Shared context type.
 * @tparam Nodes State-node declarations.
 * @tparam Transitions Transition declarations.
 * @tparam Regions Orthogonal-region declarations.
 */
template <typename Initial, typename Context, typename... Nodes, typename... Transitions,
          typename... Regions>
class StateMachineAnalyzer<HierarchyStateMachine::StateMachine<
    Initial, std::tuple<Nodes...>, std::tuple<Transitions...>, Context, std::tuple<Regions...>>> {
    using Machine = HierarchyStateMachine::StateMachine<
        Initial, std::tuple<Nodes...>, std::tuple<Transitions...>, Context, std::tuple<Regions...>>;
    using StateTuple = std::tuple<typename Nodes::state...>;
    using TransitionTuple = std::tuple<Transitions...>;
    static constexpr std::size_t none = sizeof...(Nodes);
    static constexpr std::size_t no_region = sizeof...(Regions);
    static constexpr std::array<std::size_t, sizeof...(Nodes)> parents{
        detail::optional_state_index<typename Nodes::parent, typename Nodes::state...>()...
    };
    static constexpr std::array<std::size_t, sizeof...(Nodes)> initials{
        detail::optional_state_index<typename Nodes::initial_child, typename Nodes::state...>()...
    };
    static constexpr std::array<std::size_t, sizeof...(Regions)> region_parents{
        detail::state_index<typename Regions::parent, typename Nodes::state...>()...
    };
    static constexpr std::array<std::size_t, sizeof...(Regions)> region_initials{
        detail::state_index<typename Regions::initial, typename Nodes::state...>()...
    };

    template <typename Parent, typename Tag>
    static consteval std::size_t region_index()
    {
        constexpr std::array<bool, sizeof...(Regions)> matches{
            (std::is_same_v<Parent, typename Regions::parent> &&
             std::is_same_v<Tag, typename Regions::tag>)...
        };
        for (std::size_t index = 0; index < matches.size(); ++index) {
            if (matches[index]) {
                return index;
            }
        }
        return no_region;
    }

    static constexpr std::array<std::size_t, sizeof...(Nodes)> node_regions{
        region_index<typename Nodes::parent, typename Nodes::region>()...
    };

public:
    static constexpr std::size_t state_count = sizeof...(Nodes); ///< Number of states.
    static constexpr std::size_t transition_count = sizeof...(Transitions); ///< Number of transitions.
    static constexpr std::size_t region_count = sizeof...(Regions); ///< Number of explicit regions.

    /**
     * @brief Optional state, transition and region labels in declaration order.
     *
     * Empty entries use compiler-specific type names. String references must
     * remain valid until the output function returns.
     */
    struct Labels {
        std::array<std::string_view, state_count> states{}; ///< State labels.
        std::array<TransitionLabels, transition_count> transitions{}; ///< Transition labels.
        std::array<std::string_view, region_count> regions{}; ///< Region labels.
    };

    /**
     * @brief Select a hierarchical machine definition.
     * @param machine Machine whose static type defines the hierarchy; it is not retained.
     */
    explicit StateMachineAnalyzer(const Machine& machine) noexcept { (void)machine; }

    /**
     * @brief Write all transitions, including internal and history transitions.
     * @param out Destination stream.
     * @param labels Optional display labels.
     * @throws std::invalid_argument If labels are invalid or cannot be inferred.
     * @throws std::ios_base::failure If writing fails.
     */
    void write_transition_table(std::ostream& out, const Labels& labels = {}) const
    {
        const auto resolved = resolve(labels);
        write_table(out, resolved);
        detail::check_output(out);
    }

    /**
     * @brief Write the top-level Mermaid state diagram.
     * @param out Destination stream.
     * @param labels Optional display labels.
     *
     * Only ordinary transitions between states in this scope are drawn.
     */
    void write_mermaid(std::ostream& out, const Labels& labels = {}) const
    {
        const auto resolved = resolve(labels);
        write_diagram(out, resolved, none, no_region, detail::state_index<Initial, typename Nodes::state...>());
        detail::check_output(out);
    }

    /**
     * @brief Write the immediate children of an ordinary composite state.
     * @tparam Parent Composite state with an ordinary initial child.
     * @param out Destination stream.
     * @param labels Optional display labels.
     * @throws std::invalid_argument If the state has no ordinary child scope.
     */
    template <typename Parent>
    void write_mermaid_for(std::ostream& out, const Labels& labels = {}) const
    {
        constexpr auto parent = detail::state_index<Parent, typename Nodes::state...>();
        if constexpr (initials[parent] == none) {
            throw std::invalid_argument("State has no ordinary child scope");
        } else {
            const auto resolved = resolve(labels);
            write_diagram(out, resolved, parent, no_region, initials[parent]);
            detail::check_output(out);
        }
    }

    /**
     * @brief Write the direct states of one orthogonal region.
     * @tparam Parent Owning composite state.
     * @tparam Tag Region identifier type.
     * @param out Destination stream.
     * @param labels Optional display labels.
     */
    template <typename Parent, typename Tag>
    void write_region_mermaid(std::ostream& out, const Labels& labels = {}) const
    {
        constexpr auto region = region_index<Parent, Tag>();
        static_assert(region < region_count, "Region must exist in the hierarchy");
        if constexpr (region < region_count) {
            const auto resolved = resolve(labels);
            write_diagram(out, resolved, region_parents[region], region, region_initials[region]);
            detail::check_output(out);
        }
    }

    /**
     * @brief Write a Markdown hierarchy report with one Mermaid diagram per scope.
     * @param out Destination stream.
     * @param labels Optional display labels.
     * @throws std::invalid_argument If labels are invalid or cannot be inferred.
     * @throws std::ios_base::failure If writing fails.
     */
    void write_hierarchy(std::ostream& out, const Labels& labels = {}) const
    {
        const auto resolved = resolve(labels);
        out << "# State hierarchy\n\n| State | Parent | Region | Initial child |\n"
               "| --- | --- | --- | --- |\n";
        for (std::size_t state = 0; state < state_count; ++state) {
            out << "| " << resolved.states[state] << " | ";
            write_name(out, resolved.states, parents[state], none);
            out << " | ";
            write_name(out, resolved.regions, node_regions[state], no_region);
            out << " | ";
            write_name(out, resolved.states, initials[state], none);
            out << " |\n";
        }
        if constexpr (region_count > 0) {
            out << "\n| Parent | Region | Initial child |\n| --- | --- | --- |\n";
            for (std::size_t region = 0; region < region_count; ++region) {
                out << "| " << resolved.states[region_parents[region]] << " | "
                    << resolved.regions[region] << " | " << resolved.states[region_initials[region]]
                    << " |\n";
            }
        }
        out << "\n## Diagrams\n\n"
               "Each diagram shows one parent-child scope. Internal, history, cross-level and "
               "cross-region transitions are listed in the transition table.\n\n"
               "### Top level\n\n```mermaid\n";
        write_diagram(out, resolved, none, no_region, detail::state_index<Initial, typename Nodes::state...>());
        out << "```\n";
        for (std::size_t state = 0; state < state_count; ++state) {
            if (initials[state] != none) {
                out << "\n### " << resolved.states[state] << "\n\n```mermaid\n";
                write_diagram(out, resolved, state, no_region, initials[state]);
                out << "```\n";
            }
        }
        for (std::size_t region = 0; region < region_count; ++region) {
            out << "\n### " << resolved.states[region_parents[region]] << " / "
                << resolved.regions[region] << "\n\n```mermaid\n";
            write_diagram(out, resolved, region_parents[region], region, region_initials[region]);
            out << "```\n";
        }
        out << "\n## Transitions\n\n";
        write_table(out, resolved);
        detail::check_output(out);
    }

private:
    static Labels resolve(Labels labels)
    {
        auto resolved = detail::LabelResolver<StateTuple, TransitionTuple>::resolve(labels);
        constexpr std::array<std::string_view, region_count> region_names{
            detail::type_name<typename Regions::tag>()...
        };
        for (std::size_t region = 0; region < region_count; ++region) {
            if (resolved.regions[region].empty()) {
                resolved.regions[region] = region_names[region];
            }
            if (resolved.regions[region].empty()) {
                throw std::invalid_argument("Cannot determine region type name; provide a label");
            }
            detail::validate_label(resolved.regions[region]);
            for (std::size_t previous = 0; previous < region; ++previous) {
                if (region_parents[previous] == region_parents[region] &&
                    resolved.regions[previous] == resolved.regions[region]) {
                    throw std::invalid_argument("Region labels under a parent must be distinct");
                }
            }
        }
        resolve_actions(resolved, std::index_sequence_for<Transitions...>{});
        return resolved;
    }

    template <std::size_t... Indices>
    static void resolve_actions(Labels& labels, std::index_sequence<Indices...>)
    {
        (void)labels;
        (resolve_action<Indices, Transitions>(labels), ...);
    }

    template <std::size_t Index, typename Transition>
    static void resolve_action(Labels& labels)
    {
        auto& action = labels.transitions[Index].action;
        if constexpr (detail::TransitionInfo<Transition>::internal) {
            if (action.empty()) {
                action = detail::type_name<typename detail::TransitionInfo<Transition>::action>();
            }
            if (action.empty()) {
                throw std::invalid_argument("Cannot determine internal action type name; provide a label");
            }
            detail::validate_label(action);
        } else if (!action.empty()) {
            throw std::invalid_argument("Only internal transitions may have action labels");
        }
    }

    template <std::size_t Size>
    static void write_name(std::ostream& out, const std::array<std::string_view, Size>& names,
                           std::size_t index, std::size_t missing)
    {
        if (index == missing) {
            out << '-';
        } else {
            out << names[index];
        }
    }

    static void write_table(std::ostream& out, const Labels& labels)
    {
        out << "| Source | Event | Guard | Target | Kind | Action |\n"
               "| --- | --- | --- | --- | --- | --- |\n";
        write_rows(out, labels, std::index_sequence_for<Transitions...>{});
    }

    template <std::size_t... Indices>
    static void write_rows(std::ostream& out, const Labels& labels, std::index_sequence<Indices...>)
    {
        (void)out;
        (void)labels;
        (write_row<Indices, Transitions>(out, labels), ...);
    }

    template <std::size_t Index, typename Transition>
    static void write_row(std::ostream& out, const Labels& labels)
    {
        const auto& row = labels.transitions[Index];
        out << "| " << labels.states[detail::state_index<typename Transition::source, typename Nodes::state...>()]
            << " | " << row.event << " | " << (row.guard.empty() ? "-" : row.guard)
            << " | " << labels.states[detail::state_index<typename Transition::target, typename Nodes::state...>()]
            << " | ";
        if constexpr (detail::TransitionInfo<Transition>::internal) {
            out << "internal";
        } else if constexpr (detail::TransitionInfo<Transition>::history) {
            out << (detail::TransitionInfo<Transition>::mode == HierarchyStateMachine::HistoryMode::shallow
                        ? "history shallow" : "history deep");
        } else {
            out << "external";
        }
        out << " | " << (row.action.empty() ? "-" : row.action) << " |\n";
    }

    static void write_diagram(std::ostream& out, const Labels& labels, std::size_t parent,
                              std::size_t region, std::size_t initial)
    {
        out << "stateDiagram-v2\n";
        for (std::size_t state = 0; state < state_count; ++state) {
            if (parents[state] == parent && node_regions[state] == region) {
                out << "    state \"" << labels.states[state] << "\" as S" << state << '\n';
            }
        }
        out << "    [*] --> S" << initial << '\n';
        write_edges(out, labels, parent, region, std::index_sequence_for<Transitions...>{});
    }

    template <std::size_t... Indices>
    static void write_edges(std::ostream& out, const Labels& labels, std::size_t parent,
                            std::size_t region, std::index_sequence<Indices...>)
    {
        (void)out;
        (void)labels;
        (void)parent;
        (void)region;
        (write_edge<Indices, Transitions>(out, labels, parent, region), ...);
    }

    template <std::size_t Index, typename Transition>
    static void write_edge(std::ostream& out, const Labels& labels,
                           std::size_t parent, std::size_t region)
    {
        if constexpr (!detail::TransitionInfo<Transition>::internal &&
                      !detail::TransitionInfo<Transition>::history) {
            constexpr auto source = detail::state_index<typename Transition::source, typename Nodes::state...>();
            constexpr auto target = detail::state_index<typename Transition::target, typename Nodes::state...>();
            if (parents[source] == parent && parents[target] == parent &&
                node_regions[source] == region && node_regions[target] == region) {
                const auto& row = labels.transitions[Index];
                out << "    S" << source << " --> S" << target << " : " << row.event;
                if (!row.guard.empty()) {
                    out << " [" << row.guard << ']';
                }
                out << '\n';
            }
        }
    }
};

} // namespace StateMachineAnalyzer
