/**
 * @file      HierarchyStateMachine.hpp
 * @brief     Define the hierarchical state machine and its transitions.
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
#include <concepts>
#include <cstddef>
#include <functional>
#include <mutex>
#include <stdexcept>
#include <tuple>
#include <type_traits>
#include <utility>

namespace HierarchyStateMachine {

/**
 * @brief A state with an explicitly invoked action.
 *
 * Override entry, exit, and Act as needed. Each may delegate to a strategy
 * obtained from a caller-owned SimpleStateMachine context.
 */
class HierarchicalStateBase : public SimpleStateMachine::StateBase {
public:
    /** @brief Perform an explicitly requested action. */
    virtual void Act() {}
};

/**
 * @brief Declare a state, its immediate parent, and its initial child.
 * @tparam State A StateBase-derived state type.
 * @tparam Parent Immediate parent type, or void for a top-level state.
 * @tparam InitialChild Immediate initial child, or void for a leaf or parallel state.
 * @tparam RegionTag Region of this state within its parent, or void for an ordinary child.
 */
template <typename State, typename Parent = void, typename InitialChild = void,
          typename RegionTag = void>
struct StateNode {
    using state = State; ///< State type.
    using parent = Parent; ///< Parent type or void.
    using initial_child = InitialChild; ///< Initial child type or void.
    using region = RegionTag; ///< Region tag or void.
};

/**
 * @brief Declare one orthogonal region of a composite state.
 * @tparam Parent Composite state which owns the region.
 * @tparam Tag Type identifying this region within the parent.
 * @tparam Initial Initial direct child in this region.
 */
template <typename Parent, typename Tag, typename Initial>
struct Region {
    using parent = Parent; ///< Owning composite state.
    using tag = Tag; ///< Region identifier.
    using initial = Initial; ///< Initial state in this region.
};

/**
 * @brief An event-driven transition which does not exit or enter a state.
 * @tparam State Active state which handles the event.
 * @tparam Event Event type.
 * @tparam Action Default-constructible callable accepting State&, optionally the
 *         event, and optionally Context&.
 * @tparam Guard Guard type, as for SimpleStateMachine::Transition.
 */
template <typename State, typename Event, typename Action,
          typename Guard = SimpleStateMachine::Always>
struct InternalTransition {
    using source = State; ///< State handling the event.
    using event = Event; ///< Event type.
    using target = State; ///< State passed to the transition guard.
    using action = Action; ///< Action invoked when the guard succeeds.
    using guard = Guard; ///< Guard type.
};

/** @brief Scope of a composite state's restored history. */
enum class HistoryMode {
    shallow, ///< Restore direct children, then enter their initial descendants.
    deep ///< Restore the complete previously active configuration.
};

/**
 * @brief An external transition restoring a composite state's history.
 * @tparam Source Source state.
 * @tparam Event Event type.
 * @tparam Target Composite state whose history is restored.
 * @tparam Mode Shallow or deep history.
 * @tparam Guard Guard type, as for SimpleStateMachine::Transition.
 */
template <typename Source, typename Event, typename Target, HistoryMode Mode,
          typename Guard = SimpleStateMachine::Always>
struct HistoryTransition : SimpleStateMachine::Transition<Source, Event, Target, Guard> {
    static_assert(Mode == HistoryMode::shallow || Mode == HistoryMode::deep,
                  "History mode must be shallow or deep");
    static constexpr HistoryMode history_mode = Mode; ///< History restoration scope.
};

namespace detail {

enum class Restoration { initial, shallow, deep };

template <typename T>
inline constexpr bool is_internal_transition = false;

template <typename State, typename Event, typename Action, typename Guard>
inline constexpr bool is_internal_transition<InternalTransition<State, Event, Action, Guard>> = true;

template <typename T>
inline constexpr bool is_history_transition = false;

template <typename Source, typename Event, typename Target, HistoryMode Mode, typename Guard>
inline constexpr bool is_history_transition<HistoryTransition<Source, Event, Target, Mode, Guard>> = true;

template <typename State, typename... Nodes>
consteval std::size_t state_index()
{
    constexpr std::array<bool, sizeof...(Nodes)> matches{
        std::is_same_v<State, typename Nodes::state>...
    };
    for (std::size_t index = 0; index < matches.size(); ++index) {
        if (matches[index]) {
            return index;
        }
    }
    return matches.size();
}

template <typename... Types>
struct UniqueTypes : std::true_type {};

template <typename First, typename... Rest>
struct UniqueTypes<First, Rest...>
    : std::bool_constant<(!std::same_as<First, Rest> && ...) && UniqueTypes<Rest...>::value> {};

} // namespace detail

/**
 * @brief Read-only active-state view supplied to hierarchy-aware guards.
 * @tparam Nodes Tuple of StateNode declarations.
 *
 * The view is only valid during the guard callback.
 */
template <typename Nodes>
class ActiveStatesView;

/** @brief Active-state view for a tuple of state declarations. */
template <typename... Nodes>
class ActiveStatesView<std::tuple<Nodes...>> {
public:
    /** @brief Create a non-owning view of active flags. */
    explicit ActiveStatesView(const std::array<bool, sizeof...(Nodes)>& active) noexcept
        : active_(active) {}
    ActiveStatesView(const std::array<bool, sizeof...(Nodes)>&&) = delete;

    /**
     * @brief Test whether a state in any hierarchy level is active.
     * @tparam State State type in the hierarchy.
     * @return True when the state is active in any region.
     */
    template <typename State>
    [[nodiscard]] bool is_active() const noexcept
    {
        constexpr auto index = detail::state_index<State, Nodes...>();
        static_assert(index < sizeof...(Nodes), "State must be in the hierarchy");
        return active_[index];
    }

private:
    const std::array<bool, sizeof...(Nodes)>& active_;
};

/**
 * @brief Polymorphic guard with read-only access to the active hierarchy.
 * @tparam Source Transition source.
 * @tparam Event Event type.
 * @tparam Target Transition target.
 * @tparam Context Shared context type, or void.
 * @tparam View ActiveStatesView for the machine's node tuple.
 */
template <typename Source, typename Event, typename Target, typename Context, typename View>
class HierarchicalTransitionGuardBase {
public:
    /** @brief Destroy the guard polymorphically. */
    virtual ~HierarchicalTransitionGuardBase() = default;
    /**
     * @brief Decide whether the transition may execute.
     * @param source Source state.
     * @param event Input event.
     * @param target Target state.
     * @param context Shared context.
     * @param active Current active states.
     * @return True if the transition is permitted.
     */
    virtual bool CanTrans(const Source& source, const Event& event, const Target& target,
                          const Context& context, const View& active) const = 0;
};

/** @brief Hierarchy-aware guard for a machine without shared context. */
template <typename Source, typename Event, typename Target, typename View>
class HierarchicalTransitionGuardBase<Source, Event, Target, void, View> {
public:
    /** @brief Destroy the guard polymorphically. */
    virtual ~HierarchicalTransitionGuardBase() = default;
    /**
     * @brief Decide whether the transition may execute.
     * @param source Source state.
     * @param event Input event.
     * @param target Target state.
     * @param active Current active states.
     * @return True if the transition is permitted.
     */
    virtual bool CanTrans(const Source& source, const Event& event, const Target& target,
                          const View& active) const = 0;
};

/**
 * @brief Hierarchical, synchronous state machine with one active state per region.
 *
 * Public operations on one machine are serialized, including their callbacks.
 * Returned state references are not protected after return; use
 * with_active_state() for synchronized access to state data. The caller must
 * synchronize external objects and must not destroy the machine while in use.
 * @tparam Initial Initial top-level state.
 * @tparam Nodes Tuple of StateNode declarations.
 * @tparam Transitions Tuple of SimpleStateMachine::Transition definitions.
 * @tparam Context Shared context type, or void.
 * @tparam Regions Tuple of orthogonal Region declarations.
 */
template <typename Initial, typename Nodes, typename Transitions, typename Context = void,
          typename Regions = std::tuple<>>
class StateMachine;

/** @brief Hierarchical implementation for state-node and transition tuples. */
template <typename Initial, typename Context, typename... Nodes, typename... Transitions,
          typename... Regions>
class StateMachine<Initial, std::tuple<Nodes...>, std::tuple<Transitions...>, Context,
                   std::tuple<Regions...>> {
    static constexpr std::size_t count = sizeof...(Nodes);
    static constexpr std::size_t none = count;
    static constexpr std::size_t region_count = sizeof...(Regions);
    static constexpr std::size_t no_region = region_count;
    using NodeTuple = std::tuple<Nodes...>;
    using View = ActiveStatesView<NodeTuple>;
    using States = std::tuple<typename Nodes::state...>;
    using TransitionTuple = std::tuple<Transitions...>;
    using ContextValue = std::conditional_t<std::is_void_v<Context>, std::nullptr_t, Context>;
    using ConstContext = const ContextValue&;
    static constexpr std::array<std::size_t, count> parents{
        detail::state_index<typename Nodes::parent, Nodes...>()...
    };
    static constexpr std::array<std::size_t, count> initials{
        detail::state_index<typename Nodes::initial_child, Nodes...>()...
    };
    template <typename Parent, typename Tag>
    static consteval std::size_t region_index()
    {
        constexpr std::array<bool, region_count> matches{
            (std::same_as<Parent, typename Regions::parent> &&
             std::same_as<Tag, typename Regions::tag>)...
        };
        for (std::size_t index = 0; index < region_count; ++index) {
            if (matches[index]) {
                return index;
            }
        }
        return no_region;
    }
    static constexpr std::array<std::size_t, count> node_regions{
        region_index<typename Nodes::parent, typename Nodes::region>()...
    };
    static constexpr std::array<bool, count> tagged_nodes{!std::is_void_v<typename Nodes::region>...};
    static constexpr std::array<std::size_t, region_count> region_parents{
        detail::state_index<typename Regions::parent, Nodes...>()...
    };
    static constexpr std::array<std::size_t, region_count> region_initials{
        detail::state_index<typename Regions::initial, Nodes...>()...
    };

    template <typename T>
    using FlatGuard = SimpleStateMachine::TransitionGuardBase<
        typename T::source, typename T::event, typename T::target, Context>;
    template <typename T>
    using HierarchyGuard = HierarchicalTransitionGuardBase<
        typename T::source, typename T::event, typename T::target, Context, View>;
    template <typename T>
    static constexpr bool bound_guard =
        std::same_as<typename T::guard, FlatGuard<T>> ||
        std::same_as<typename T::guard, HierarchyGuard<T>>;
    struct EmptySlot {};
    template <typename T>
    using GuardSlot = std::conditional_t<bound_guard<T>, const typename T::guard*, EmptySlot>;
    struct Selection {
        std::array<std::size_t, count> indices{};
        std::array<std::size_t, count> sources{};
        std::array<bool, count> exits{};
        std::array<bool, count> claimed{};
        std::size_t size = 0;
    };

    static consteval bool valid_tree()
    {
        for (std::size_t region = 0; region < region_count; ++region) {
            if (region_parents[region] == none || region_initials[region] == none ||
                parents[region_initials[region]] != region_parents[region] ||
                node_regions[region_initials[region]] != region) {
                return false;
            }
            for (std::size_t previous = 0; previous < region; ++previous) {
                if (region_parents[previous] == region_parents[region] &&
                    node_regions[region_initials[previous]] == node_regions[region_initials[region]]) {
                    return false;
                }
            }
        }
        for (std::size_t node = 0; node < count; ++node) {
            auto parent = parents[node];
            for (std::size_t visited = 0; parent != none; ++visited) {
                if (parent >= count || visited >= count) {
                    return false;
                }
                parent = parents[parent];
            }
            bool has_child = false;
            bool has_regions = false;
            for (std::size_t other = 0; other < count; ++other) {
                has_child = has_child || parents[other] == node;
            }
            for (std::size_t region = 0; region < region_count; ++region) {
                has_regions = has_regions || region_parents[region] == node;
            }
            if (has_regions && initials[node] != none) {
                return false;
            }
            if (!has_regions && has_child != (initials[node] != none)) {
                return false;
            }
            if (initials[node] != none && parents[initials[node]] != node) {
                return false;
            }
            if (parents[node] == none) {
                if (tagged_nodes[node]) {
                    return false;
                }
            } else {
                bool parent_has_regions = false;
                for (std::size_t region = 0; region < region_count; ++region) {
                    parent_has_regions = parent_has_regions || region_parents[region] == parents[node];
                }
                if (parent_has_regions != tagged_nodes[node] ||
                    (tagged_nodes[node] && node_regions[node] == no_region)) {
                    return false;
                }
            }
        }
        return true;
    }

    template <typename T>
    static consteval bool valid_guard()
    {
        using G = typename T::guard;
        using S = const typename T::source&;
        using E = const typename T::event&;
        using D = const typename T::target&;
        if constexpr (bound_guard<T>) {
            return true;
        } else if constexpr (std::is_void_v<Context>) {
            return std::default_initializable<G> &&
                   (std::predicate<G&, S, E, D, const View&> || std::predicate<G&, S, E, D>);
        } else {
            return std::default_initializable<G> &&
                   (std::predicate<G&, S, E, D, const Context&, const View&> ||
                    std::predicate<G&, S, E, D, const View&> ||
                    std::predicate<G&, S, E, D, const Context&> ||
                    std::predicate<G&, S, E, D>);
        }
    }

    template <typename T>
    static consteval bool valid_history()
    {
        if constexpr (detail::is_history_transition<T>) {
            constexpr auto target = detail::state_index<typename T::target, Nodes...>();
            if (target >= count) {
                return false;
            }
            for (const auto parent : parents) {
                if (parent == target) {
                    return true;
                }
            }
            return false;
        }
        return true;
    }

    static_assert(count > 0, "At least one state is required");
    static_assert(detail::UniqueTypes<typename Nodes::state...>::value, "State types must be distinct");
    static_assert((std::derived_from<typename Nodes::state, SimpleStateMachine::StateBase> && ...),
                  "States must derive from StateBase");
    static_assert(std::is_void_v<Context> || std::is_object_v<Context>, "Context must be an object type");
    static_assert([] {
        if constexpr (std::is_void_v<Context>) {
            return (std::default_initializable<typename Nodes::state> && ...);
        } else {
            return (std::constructible_from<typename Nodes::state, Context&> && ...);
        }
    }(), "States must be constructible from their context or default-constructible");
    static_assert(((std::is_void_v<typename Nodes::parent> ||
                    detail::state_index<typename Nodes::parent, Nodes...>() < count) && ...),
                  "Every parent must be in the hierarchy");
    static_assert(((std::is_void_v<typename Nodes::initial_child> ||
                    detail::state_index<typename Nodes::initial_child, Nodes...>() < count) && ...),
                  "Every initial child must be in the hierarchy");
    static_assert((!std::is_void_v<typename Regions::tag> && ...), "Region tags must not be void");
    static_assert(valid_tree(), "Invalid hierarchy or region declarations");
    static_assert(detail::state_index<Initial, Nodes...>() < count, "Initial state must exist");
    static_assert([] {
        constexpr auto index = detail::state_index<Initial, Nodes...>();
        return index < count && parents[index] == none;
    }(), "Initial state must be top-level");
    static_assert(((detail::state_index<typename Transitions::source, Nodes...>() < count &&
                    detail::state_index<typename Transitions::target, Nodes...>() < count) && ...),
                  "Transition states must be in the hierarchy");
    static_assert((std::derived_from<typename Transitions::event, SimpleStateMachine::EventBase> && ...),
                  "Transition events must derive from EventBase");
    static_assert((valid_guard<Transitions>() && ...), "Invalid transition guard");
    static_assert((valid_history<Transitions>() && ...), "History target must be a composite state");

public:
    using ActiveView = View; ///< Read-only view type usable by hierarchy-aware guards.

    /** @brief Construct a machine without a context or guard bindings. */
    StateMachine() requires std::is_void_v<Context> { validate_bindings(); }

    /**
     * @brief Construct a machine with indexed, caller-owned transition guards.
     * @tparam Bindings Binding types returned by bind_transition_guard.
     * @param bindings Guard bindings.
     */
    template <typename... Bindings>
        requires (std::is_void_v<Context> && sizeof...(Bindings) > 0)
    explicit StateMachine(Bindings... bindings)
    {
        initialize_bindings(bindings...);
    }

    /**
     * @brief Construct states using a caller-owned context and guard bindings.
     * @tparam C Deduced context type.
     * @tparam Bindings Binding types returned by bind_transition_guard.
     * @param context Shared context, which must outlive the machine.
     * @param bindings Caller-owned guard bindings, which must outlive the machine.
     */
    template <typename C, typename... Bindings>
        requires (!std::is_void_v<Context> && std::same_as<C, Context>)
    explicit StateMachine(C& context, Bindings... bindings)
        : context_(&context), states_((static_cast<void>(sizeof(Nodes)), context)...)
    {
        initialize_bindings(bindings...);
    }

    StateMachine(const StateMachine&) = delete;
    StateMachine& operator=(const StateMachine&) = delete;
    StateMachine(StateMachine&&) = delete;
    StateMachine& operator=(StateMachine&&) = delete;

    /**
     * @brief Register a caller-owned trace sink, or pass nullptr to disable tracing.
     * @param sink Sink that remains alive until unregistered or the machine is destroyed.
     * @throws std::logic_error If called from a machine callback.
     */
    void set_trace_sink(SimpleStateMachine::TraceSink* sink)
    {
        std::lock_guard lock(mutex_);
        if (busy_) {
            throw std::logic_error("State machine is executing a callback");
        }
        trace_sink_ = sink;
    }

    /** @brief Enter the initial path, from outermost state to innermost. */
    void start()
    {
        std::lock_guard lock(mutex_);
        require_idle();
        if (started_) {
            throw std::logic_error("The machine has already started");
        }
        CallbackScope scope(*this);
        std::array<bool, count> desired{};
        std::array<detail::Restoration, count> restoration{};
        desired[state_index<Initial>()] = true;
        enter_branch(state_index<Initial>(), desired, restoration, detail::Restoration::initial);
        started_ = true;
        scope.complete();
    }

    /**
     * @brief Exit all active states and allow the machine to be started again.
     *
     * Active history is recorded and retained. A subsequent start() enters the
     * initial configuration; history remains available to history transitions.
     * @throws std::logic_error If not started, busy, or faulted.
     * @throws Exit exceptions; the machine faults.
     */
    void stop()
    {
        std::lock_guard lock(mutex_);
        require_started();
        CallbackScope scope(*this);
        const auto exits = active_;
        save_history(exits);
        exit_states(exits);
        started_ = false;
        scope.complete();
    }

    /**
     * @brief Broadcast an event to active regions, selecting non-conflicting transitions.
     * @tparam Event EventBase-derived event type.
     * @param event Event supplied to guards.
     * @return True if at least one transition was executed.
     */
    template <typename Event>
        requires std::derived_from<Event, SimpleStateMachine::EventBase>
    bool process_event(const Event& event)
    {
        std::lock_guard lock(mutex_);
        require_started();
        emit({.kind = SimpleStateMachine::TraceKind::event_received,
              .event = SimpleStateMachine::detail::compiler_type_name<Event>()});
        Selection selection;
        for (std::size_t level = count; level > 0; --level) {
            for (std::size_t state = 0; state < count; ++state) {
                if (active_[state] && state_depth(state) == level) {
                    select_for_state(event, state, selection, std::index_sequence_for<Transitions...>{});
                }
            }
        }
        if (selection.size == 0) {
            emit({.kind = SimpleStateMachine::TraceKind::event_unhandled,
                  .event = SimpleStateMachine::detail::compiler_type_name<Event>()});
            return false;
        }
        CallbackScope scope(*this);
        save_history(selection.exits);
        exit_states(selection.exits);
        std::array<bool, count> desired{};
        std::array<detail::Restoration, count> restoration{};
        bool external = false;
        for (std::size_t index = 0; index < selection.size; ++index) {
            apply_selected(selection.indices[index], event, desired, restoration, external,
                           std::index_sequence_for<Transitions...>{});
        }
        if (external) {
            enter_configuration(desired, restoration);
        }
        scope.complete();
        emit({.kind = SimpleStateMachine::TraceKind::event_handled,
              .event = SimpleStateMachine::detail::compiler_type_name<Event>()});
        return true;
    }

    /**
     * @brief Invoke Act on an active HierarchicalStateBase-derived state.
     * @tparam State State type at any level.
     * @return True if the state was active and Act ran.
     */
    template <typename State>
    bool execute_action()
    {
        static_assert(std::derived_from<State, HierarchicalStateBase>,
                      "State must derive from HierarchicalStateBase to invoke Act");
        std::lock_guard lock(mutex_);
        require_started();
        constexpr auto index = state_index<State>();
        if (!active_[index]) {
            return false;
        }
        CallbackScope scope(*this);
        emit({.kind = SimpleStateMachine::TraceKind::action,
              .state = SimpleStateMachine::detail::compiler_type_name<State>(),
              .action = "Act", .state_index = index});
        static_cast<HierarchicalStateBase&>(std::get<State>(states_)).Act();
        scope.complete();
        return true;
    }

    /**
     * @brief Invoke an action callable on an active state, optionally with context.
     * @tparam State State type.
     * @tparam Action Default-constructible action type.
     * @tparam Guard Default-constructible action predicate.
     * @return True if the state was active and the action ran.
     */
    template <typename State, typename Action, typename Guard = SimpleStateMachine::Always>
    bool execute_action()
    {
        static_assert(std::default_initializable<Guard>, "Action guard must be default-constructible");
        return execute_action_impl<State, Action>([&](const State& state) {
            Guard guard{};
            if constexpr (!std::is_void_v<Context> &&
                          std::predicate<Guard&, const State&, ConstContext>) {
                return std::invoke(guard, state, std::as_const(*context_));
            } else {
                static_assert(std::predicate<Guard&, const State&>, "Invalid action guard");
                return std::invoke(guard, state);
            }
        });
    }

    /**
     * @brief Invoke an action with an existing ActionGuardBase guard.
     * @tparam State State type.
     * @tparam Action Default-constructible action type.
     * @param guard Caller-owned guard.
     * @return True if the state was active and the action ran.
     */
    template <typename State, typename Action>
    bool execute_action(const SimpleStateMachine::ActionGuardBase<State, Context>& guard)
    {
        return execute_action_impl<State, Action>([&](const State& state) {
            if constexpr (std::is_void_v<Context>) {
                return guard.CanAct(state);
            } else {
                return guard.CanAct(state, std::as_const(*context_));
            }
        });
    }

    /** @brief Return the maximum number of active hierarchy levels. */
    [[nodiscard]] std::size_t depth() const
    {
        std::lock_guard lock(mutex_);
        require_started();
        std::size_t result = 0;
        for (std::size_t state = 0; state < count; ++state) {
            if (active_[state] && state_depth(state) > result) {
                result = state_depth(state);
            }
        }
        return result;
    }

    /**
     * @brief Access an active state by level, with the top-level state at zero.
     * @param level Zero-based level.
     * @return Read-only reference valid for the lifetime of the machine.
     * @warning The reference is not protected after this method returns.
     *          Use with_active_state() for synchronized access to state data.
     * @throws std::out_of_range If level is not active.
     * @throws std::logic_error If multiple regions have states at this level.
     */
    [[nodiscard]] const SimpleStateMachine::StateBase& state_at(std::size_t level) const
    {
        std::lock_guard lock(mutex_);
        require_started();
        std::size_t found = none;
        for (std::size_t state = 0; state < count; ++state) {
            if (active_[state] && state_depth(state) == level + 1) {
                if (found != none) {
                    throw std::logic_error("Multiple active states at this level");
                }
                found = state;
            }
        }
        if (found == none) {
            throw std::out_of_range("State level is not active");
        }
        return *pointers_[found];
    }

    /** @brief Return the total number of active states in all regions. */
    [[nodiscard]] std::size_t active_count() const
    {
        std::lock_guard lock(mutex_);
        require_started();
        std::size_t result = 0;
        for (bool active : active_) {
            result += active ? 1U : 0U;
        }
        return result;
    }

    /**
     * @brief Access an active state in node declaration order.
     * @param index Zero-based active-state index.
     * @return Read-only reference valid for the machine's lifetime.
     * @warning The reference is not protected after this method returns.
     *          Use with_active_state() for synchronized access to state data.
     * @throws std::out_of_range If index is not active.
     */
    [[nodiscard]] const SimpleStateMachine::StateBase& active_state_at(std::size_t index) const
    {
        std::lock_guard lock(mutex_);
        require_started();
        for (std::size_t state = 0; state < count; ++state) {
            if (active_[state]) {
                if (index == 0) {
                    return *pointers_[state];
                }
                --index;
            }
        }
        throw std::out_of_range("Active state index is out of range");
    }
    /**
     * @brief Test whether a state is active in any region.
     * @tparam State State type.
     * @return True if active.
     */
    template <typename State>
    [[nodiscard]] bool is_active() const
    {
        std::lock_guard lock(mutex_);
        require_started();
        return active_[state_index<State>()];
    }

    /**
     * @brief Access an active state with its concrete type.
     * @tparam State State type.
     * @return Read-only reference valid for the machine's lifetime.
     * @warning The reference is not protected after this method returns.
     *          Use with_active_state() for synchronized access to state data.
     * @throws std::logic_error If the state is not active.
     */
    template <typename State>
    [[nodiscard]] const State& active_state() const
    {
        std::lock_guard lock(mutex_);
        require_started();
        if (!active_[state_index<State>()]) {
            throw std::logic_error("State is not active");
        }
        return std::get<State>(states_);
    }

    /**
     * @brief Read an active state while excluding other machine operations.
     * @tparam State A state included in the node tuple.
     * @tparam Visitor Callable returning void and accepting const State&.
     * @param visitor Called synchronously while the machine lock is held.
     *        It must not retain state references or re-enter this machine.
     * @return True if the state was active and the visitor was called.
     * @throws std::logic_error If not started, busy, or faulted.
     * @throws Visitor exceptions without faulting the machine.
     */
    template <typename State, typename Visitor>
        requires std::invocable<Visitor&, const State&> &&
                 std::same_as<std::invoke_result_t<Visitor&, const State&>, void>
    bool with_active_state(Visitor&& visitor) const
    {
        std::lock_guard lock(mutex_);
        require_started();
        if (!active_[state_index<State>()]) {
            return false;
        }
        GuardScope scope(*this);
        std::invoke(visitor, std::as_const(std::get<State>(states_)));
        return true;
    }

private:
    void emit(const SimpleStateMachine::TraceRecord& record) noexcept
    {
        SimpleStateMachine::detail::emit_trace(trace_sink_, busy_, record);
    }

    void emit_state(SimpleStateMachine::TraceKind kind, std::size_t state) noexcept
    {
        constexpr std::array<std::string_view, count> names{
            SimpleStateMachine::detail::compiler_type_name<typename Nodes::state>()...
        };
        emit({.kind = kind, .state = names[state], .state_index = state});
    }

    template <std::size_t Index, typename T>
    void emit_transition(SimpleStateMachine::TraceKind kind) noexcept
    {
        emit({.kind = kind,
              .event = SimpleStateMachine::detail::compiler_type_name<typename T::event>(),
              .source = SimpleStateMachine::detail::compiler_type_name<typename T::source>(),
              .target = SimpleStateMachine::detail::compiler_type_name<typename T::target>(),
              .transition_index = Index});
    }

    template <typename State>
    static consteval std::size_t state_index()
    {
        constexpr auto index = detail::state_index<State, Nodes...>();
        static_assert(index < count, "State must be in the hierarchy");
        return index;
    }

    class GuardScope {
    public:
        explicit GuardScope(const StateMachine& machine) : machine_(machine) { machine_.busy_ = true; }
        ~GuardScope() { machine_.busy_ = false; }
    private:
        const StateMachine& machine_;
    };

    class CallbackScope {
    public:
        explicit CallbackScope(StateMachine& machine) : machine_(machine)
        {
            machine_.busy_ = true;
            machine_.faulted_ = true;
        }
        ~CallbackScope() { machine_.busy_ = false; }
        void complete() { machine_.faulted_ = false; }
    private:
        StateMachine& machine_;
    };

    void require_idle() const
    {
        if (busy_) {
            throw std::logic_error("State machine is executing a callback");
        }
        if (faulted_) {
            throw std::logic_error("State machine is faulted");
        }
    }

    void require_started() const
    {
        require_idle();
        if (!started_) {
            throw std::logic_error("State machine has not started");
        }
    }

    template <std::size_t Index, typename Guard>
    void bind_one(const SimpleStateMachine::TransitionGuardBinding<Index, Guard>& binding)
    {
        static_assert(Index < sizeof...(Transitions), "Guard binding index is out of range");
        if constexpr (Index < sizeof...(Transitions)) {
            using T = std::tuple_element_t<Index, TransitionTuple>;
            static_assert(bound_guard<T>, "Transition must use a supported guard base");
            if constexpr (bound_guard<T>) {
                static_assert(std::convertible_to<const Guard*, const typename T::guard*>,
                              "Guard must derive from the transition guard base");
                if constexpr (std::convertible_to<const Guard*, const typename T::guard*>) {
                    auto& slot = std::get<Index>(guards_);
                    if (slot != nullptr) {
                        throw std::invalid_argument("Duplicate transition guard binding");
                    }
                    slot = &binding.guard;
                }
            }
        }
    }

    template <typename... Bindings>
    void initialize_bindings(const Bindings&... bindings)
    {
        (bind_one(bindings), ...);
        validate_bindings();
    }

    void validate_bindings() const
    {
        if constexpr ((false || ... || bound_guard<Transitions>)) {
            std::apply([](const auto&... slots) {
                const auto validate = [](const auto& slot) {
                    if constexpr (std::is_pointer_v<std::remove_cvref_t<decltype(slot)>>) {
                        if (slot == nullptr) {
                            throw std::invalid_argument("Missing transition guard binding");
                        }
                    }
                };
                (validate(slots), ...);
            }, guards_);
        }
    }

    static std::size_t state_depth(std::size_t state) noexcept
    {
        std::size_t result = 0;
        for (auto node = state; node != none; node = parents[node]) {
            ++result;
        }
        return result;
    }

    static bool is_ancestor(std::size_t ancestor, std::size_t state) noexcept
    {
        for (auto node = state; node != none; node = parents[node]) {
            if (node == ancestor) {
                return true;
            }
        }
        return false;
    }

    static std::size_t child_below(std::size_t state, std::size_t ancestor) noexcept
    {
        while (parents[state] != ancestor) {
            state = parents[state];
        }
        return state;
    }

    std::array<bool, count> exit_set(std::size_t source, std::size_t target) const
    {
        std::array<std::size_t, count> source_path{};
        std::array<std::size_t, count> target_nodes{};
        const auto source_depth = target_path(source, source_path);
        const auto target_depth = target_path(target, target_nodes);
        std::size_t retained = 0;
        while (retained < source_depth && retained < target_depth &&
               source_path[retained] == target_nodes[retained]) {
            ++retained;
        }
        if (retained != 0 && (retained == source_depth || retained == target_depth)) {
            --retained;
        }
        std::array<bool, count> result{};
        if (retained == 0) {
            return active_;
        }
        const auto ancestor = source_path[retained - 1];
        const auto source_region = node_regions[source_path[retained]];
        const auto target_region = node_regions[target_nodes[retained]];
        const bool same_region = source_region != no_region && source_region == target_region;
        for (std::size_t state = 0; state < count; ++state) {
            if (active_[state] && state != ancestor && is_ancestor(ancestor, state)) {
                const auto branch = child_below(state, ancestor);
                result[state] = !same_region || node_regions[branch] == source_region;
            }
        }
        return result;
    }

    static bool conflicts(std::size_t source, const std::array<bool, count>& exits,
                          const Selection& selection)
    {
        for (std::size_t index = 0; index < selection.size; ++index) {
            const auto other = selection.sources[index];
            if (is_ancestor(source, other) || is_ancestor(other, source) || exits[other]) {
                return true;
            }
        }
        if (selection.exits[source]) {
            return true;
        }
        for (std::size_t state = 0; state < count; ++state) {
            if (exits[state] && selection.exits[state]) {
                return true;
            }
        }
        return false;
    }

    template <typename Event, std::size_t... Indices>
    void select_for_state(const Event& event, std::size_t source, Selection& selection,
                          std::index_sequence<Indices...>)
    {
        for (std::size_t other = 0; other < count; ++other) {
            if (selection.claimed[other] &&
                (is_ancestor(source, other) || is_ancestor(other, source))) {
                return;
            }
        }
        (void)event;
        (void)source;
        (void)selection;
        (void)(false || ... || try_select<Indices>(event, source, selection));
    }

    template <std::size_t Index, typename Event>
    bool try_select(const Event& event, std::size_t source, Selection& selection)
    {
        using T = std::tuple_element_t<Index, TransitionTuple>;
        if constexpr (std::same_as<Event, typename T::event>) {
            if (source != state_index<typename T::source>()) {
                return false;
            }
            std::array<bool, count> exits{};
            if constexpr (!detail::is_internal_transition<T>) {
                exits = exit_set(source, state_index<typename T::target>());
            }
            const bool passed = guard_passes<Index, T>(event);
            emit_transition<Index, T>(passed ? SimpleStateMachine::TraceKind::guard_passed
                                             : SimpleStateMachine::TraceKind::guard_rejected);
            if (!passed) {
                return false;
            }
            selection.claimed[source] = true;
            if (conflicts(source, exits, selection)) {
                emit_transition<Index, T>(SimpleStateMachine::TraceKind::transition_conflict);
                return true;
            }
            emit_transition<Index, T>(SimpleStateMachine::TraceKind::transition_selected);
            selection.indices[selection.size] = Index;
            selection.sources[selection.size++] = source;
            for (std::size_t state = 0; state < count; ++state) {
                selection.exits[state] = selection.exits[state] || exits[state];
            }
            return true;
        } else {
            return false;
        }
    }

    template <std::size_t Index, typename T, typename Event>
    bool guard_passes(const Event& event)
    {
        GuardScope scope(*this);
        const auto& source = std::get<typename T::source>(states_);
        const auto& target = std::get<typename T::target>(states_);
        const View view(active_);
        using G = typename T::guard;
        if constexpr (std::same_as<G, HierarchyGuard<T>>) {
            if constexpr (std::is_void_v<Context>) {
                return std::get<Index>(guards_)->CanTrans(source, event, target, view);
            } else {
                return std::get<Index>(guards_)->CanTrans(source, event, target,
                                                        std::as_const(*context_), view);
            }
        } else if constexpr (std::same_as<G, FlatGuard<T>>) {
            if constexpr (std::is_void_v<Context>) {
                return std::get<Index>(guards_)->CanTrans(source, event, target);
            } else {
                return std::get<Index>(guards_)->CanTrans(source, event, target,
                                                        std::as_const(*context_));
            }
        } else {
            G guard{};
            if constexpr (!std::is_void_v<Context> &&
                          std::predicate<G&, decltype(source), const Event&, decltype(target),
                                         ConstContext, const View&>) {
                return std::invoke(guard, source, event, target, std::as_const(*context_), view);
            } else if constexpr (std::predicate<G&, decltype(source), const Event&,
                                                decltype(target), const View&>) {
                return std::invoke(guard, source, event, target, view);
            } else if constexpr (!std::is_void_v<Context> &&
                                 std::predicate<G&, decltype(source), const Event&,
                                                decltype(target), ConstContext>) {
                return std::invoke(guard, source, event, target, std::as_const(*context_));
            } else {
                return std::invoke(guard, source, event, target);
            }
        }
    }

    std::size_t target_path(std::size_t target, std::array<std::size_t, count>& result) const
    {
        std::array<std::size_t, count> reverse{};
        std::size_t length = 0;
        for (auto node = target; node != none; node = parents[node]) {
            reverse[length++] = node;
        }
        for (std::size_t index = 0; index < length; ++index) {
            result[index] = reverse[length - index - 1];
        }
        return length;
    }

    void save_history(const std::array<bool, count>& exits)
    {
        for (std::size_t state = 0; state < count; ++state) {
            if (!exits[state]) {
                continue;
            }
            bool has_child = false;
            for (std::size_t child = 0; child < count; ++child) {
                if (parents[child] == state) {
                    has_child = true;
                    history_member_[child] = active_[child];
                }
            }
            if (has_child) {
                has_history_[state] = true;
            }
        }
    }

    void exit_states(const std::array<bool, count>& exits)
    {
        for (std::size_t level = count; level > 0; --level) {
            for (std::size_t index = count; index > 0; --index) {
                const auto state = index - 1;
                if (exits[state] && state_depth(state) == level) {
                    emit_state(SimpleStateMachine::TraceKind::state_exit, state);
                    pointers_[state]->on_exit();
                    active_[state] = false;
                }
            }
        }
    }

    template <typename Event, std::size_t... Indices>
    void apply_selected(std::size_t index, const Event& event, std::array<bool, count>& desired,
                        std::array<detail::Restoration, count>& restoration, bool& external,
                        std::index_sequence<Indices...>)
    {
        (void)event;
        (void)desired;
        (void)restoration;
        (void)external;
        const bool found = (false || ... ||
                            (index == Indices && (apply_one<Indices>(event, desired, restoration, external), true)));
        if (!found) {
            throw std::logic_error("Invalid transition selection");
        }
    }

    template <std::size_t Index, typename Event>
    void apply_one(const Event& event, std::array<bool, count>& desired,
                   std::array<detail::Restoration, count>& restoration, bool& external)
    {
        using T = std::tuple_element_t<Index, TransitionTuple>;
        if constexpr (!std::same_as<Event, typename T::event>) {
            throw std::logic_error("Selected transition has a different event type");
        } else if constexpr (detail::is_internal_transition<T>) {
            using Action = typename T::action;
            using State = typename T::source;
            static_assert(std::default_initializable<Action>, "Internal action must be default-constructible");
            emit({.kind = SimpleStateMachine::TraceKind::action,
                  .event = SimpleStateMachine::detail::compiler_type_name<Event>(),
                  .state = SimpleStateMachine::detail::compiler_type_name<State>(),
                  .action = SimpleStateMachine::detail::compiler_type_name<Action>(),
                  .state_index = state_index<State>(), .transition_index = Index});
            Action action{};
            auto& state = std::get<State>(states_);
            if constexpr (!std::is_void_v<Context> &&
                          std::invocable<Action&, State&, const Event&, ContextValue&>) {
                std::invoke(action, state, event, *context_);
            } else if constexpr (std::invocable<Action&, State&, const Event&>) {
                std::invoke(action, state, event);
            } else if constexpr (!std::is_void_v<Context> &&
                                 std::invocable<Action&, State&, ContextValue&>) {
                std::invoke(action, state, *context_);
            } else {
                static_assert(std::invocable<Action&, State&>, "Invalid internal transition action");
                std::invoke(action, state);
            }
        } else {
            const auto target = state_index<typename T::target>();
            for (auto state = target; state != none; state = parents[state]) {
                desired[state] = true;
            }
            if constexpr (detail::is_history_transition<T>) {
                restoration[target] = T::history_mode == HistoryMode::shallow
                    ? detail::Restoration::shallow : detail::Restoration::deep;
            }
            external = true;
        }
    }

    std::pair<std::size_t, bool> choose_child(std::size_t parent, std::size_t region,
                                             std::size_t initial, const std::array<bool, count>& desired,
                                             detail::Restoration restoration) const
    {
        std::size_t requested = none;
        std::size_t current = none;
        std::size_t remembered = none;
        for (std::size_t child = 0; child < count; ++child) {
            if (parents[child] != parent || node_regions[child] != region) {
                continue;
            }
            if (desired[child]) {
                if (requested != none) {
                    throw std::logic_error("Multiple transition targets in one region");
                }
                requested = child;
            }
            if (active_[child]) {
                if (current != none) {
                    throw std::logic_error("Multiple active states in one region");
                }
                current = child;
            }
            if (history_member_[child]) {
                if (remembered != none) {
                    throw std::logic_error("Invalid history in one region");
                }
                remembered = child;
            }
        }
        if (requested != none && current != none && requested != current) {
            throw std::logic_error("Transition target conflicts with an active state");
        }
        if (requested != none) {
            return {requested, false};
        }
        if (current != none) {
            return {current, false};
        }
        if (restoration != detail::Restoration::initial && has_history_[parent]) {
            if (remembered == none) {
                throw std::logic_error("Missing recorded region history");
            }
            return {remembered, true};
        }
        return {initial, false};
    }

    void enter_branch(std::size_t state, const std::array<bool, count>& desired,
                      const std::array<detail::Restoration, count>& restoration,
                      detail::Restoration inherited)
    {
        if (!active_[state]) {
            emit_state(SimpleStateMachine::TraceKind::state_entry, state);
            pointers_[state]->on_entry();
            active_[state] = true;
        }
        const auto mode = restoration[state] == detail::Restoration::initial
            ? inherited : restoration[state];
        bool has_regions = false;
        for (std::size_t region = 0; region < region_count; ++region) {
            if (region_parents[region] != state) {
                continue;
            }
            has_regions = true;
            const auto [child, remembered] = choose_child(state, region, region_initials[region], desired, mode);
            const auto child_mode = remembered && mode == detail::Restoration::deep
                ? detail::Restoration::deep : detail::Restoration::initial;
            enter_branch(child, desired, restoration, child_mode);
        }
        if (!has_regions && initials[state] != none) {
            const auto [child, remembered] = choose_child(state, no_region, initials[state], desired, mode);
            const auto child_mode = remembered && mode == detail::Restoration::deep
                ? detail::Restoration::deep : detail::Restoration::initial;
            enter_branch(child, desired, restoration, child_mode);
        }
    }

    void enter_configuration(const std::array<bool, count>& desired,
                             const std::array<detail::Restoration, count>& restoration)
    {
        std::size_t root = none;
        for (std::size_t state = 0; state < count; ++state) {
            if (parents[state] == none && (active_[state] || desired[state])) {
                if (root != none && root != state) {
                    throw std::logic_error("Multiple active top-level states");
                }
                root = state;
            }
        }
        if (root == none) {
            throw std::logic_error("Missing top-level state");
        }
        enter_branch(root, desired, restoration, detail::Restoration::initial);
    }

    template <typename State, typename Action, typename Predicate>
    bool execute_action_impl(Predicate&& predicate)
    {
        static_assert(std::default_initializable<Action>, "Action must be default-constructible");
        std::lock_guard lock(mutex_);
        require_started();
        if (!active_[state_index<State>()]) {
            return false;
        }
        auto& state = std::get<State>(states_);
        {
            GuardScope scope(*this);
            const bool passed = std::invoke(predicate, std::as_const(state));
            emit({.kind = passed ? SimpleStateMachine::TraceKind::guard_passed
                                  : SimpleStateMachine::TraceKind::guard_rejected,
                  .state = SimpleStateMachine::detail::compiler_type_name<State>(),
                  .action = SimpleStateMachine::detail::compiler_type_name<Action>(),
                  .state_index = state_index<State>()});
            if (!passed) {
                return false;
            }
        }
        CallbackScope scope(*this);
        emit({.kind = SimpleStateMachine::TraceKind::action,
              .state = SimpleStateMachine::detail::compiler_type_name<State>(),
              .action = SimpleStateMachine::detail::compiler_type_name<Action>(),
              .state_index = state_index<State>()});
        Action action{};
        if constexpr (!std::is_void_v<Context> && std::invocable<Action&, State&, ContextValue&>) {
            std::invoke(action, state, *context_);
        } else {
            static_assert(std::invocable<Action&, State&>, "Invalid action");
            std::invoke(action, state);
        }
        scope.complete();
        return true;
    }

    using ContextPointer = std::conditional_t<std::is_void_v<Context>, std::nullptr_t, Context*>;
    mutable std::recursive_mutex mutex_;
    ContextPointer context_ = nullptr;
    States states_{};
    std::array<SimpleStateMachine::StateBase*, count> pointers_{
        &std::get<typename Nodes::state>(states_)...
    };
    std::tuple<GuardSlot<Transitions>...> guards_{};
    std::array<bool, count> active_{};
    std::array<bool, count> history_member_{};
    std::array<bool, count> has_history_{};
    SimpleStateMachine::TraceSink* trace_sink_ = nullptr;
    bool started_ = false;
    mutable bool busy_ = false;
    bool faulted_ = false;
};

} // namespace HierarchyStateMachine
