/**
 * @file      StateMachine.hpp
 * @brief     Define the flat state machine implementation.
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

#include "ActionGuardBase.hpp"
#include "EventBase.hpp"
#include "SMContextBase.hpp"
#include "SMStrategyBase.hpp"
#include "StateBase.hpp"
#include "Trace.hpp"
#include "Transition.hpp"
#include "TransitionGuardBase.hpp"
#include "TransitionGuardBinding.hpp"

#include <concepts>
#include <functional>
#include <mutex>
#include <stdexcept>
#include <tuple>
#include <type_traits>
#include <utility>

namespace SimpleStateMachine {

namespace detail {

template <typename T, typename... Types>
inline constexpr bool contains = (std::same_as<T, Types> || ...);

template <typename... Types>
struct UniqueTypes : std::true_type {};

template <typename First, typename... Rest>
struct UniqueTypes<First, Rest...>
    : std::bool_constant<!contains<First, Rest...> && UniqueTypes<Rest...>::value> {};

template <typename TransitionType, typename Context>
using TransitionGuardInterface = TransitionGuardBase<typename TransitionType::source,
                                                 typename TransitionType::event,
                                                 typename TransitionType::target,
                                                 Context>;

template <typename TransitionType, typename Context>
inline constexpr bool has_bound_guard =
    std::same_as<typename TransitionType::guard, TransitionGuardInterface<TransitionType, Context>>;

struct EmptyGuardSlot {};

template <typename TransitionType, typename Context>
using GuardSlot = std::conditional_t<has_bound_guard<TransitionType, Context>,
                                     const typename TransitionType::guard*, EmptyGuardSlot>;

template <typename Guard, typename TransitionType, typename Context>
consteval bool valid_guard()
{
    if constexpr (has_bound_guard<TransitionType, Context>) {
        return true;
    } else if constexpr (std::is_void_v<Context>) {
        return std::predicate<Guard&, const typename TransitionType::source&,
                              const typename TransitionType::event&,
                              const typename TransitionType::target&>;
    } else {
        return std::predicate<Guard&, const typename TransitionType::source&,
                              const typename TransitionType::event&,
                              const typename TransitionType::target&, const Context&> ||
               std::predicate<Guard&, const typename TransitionType::source&,
                              const typename TransitionType::event&,
                              const typename TransitionType::target&>;
    }
}

} // namespace detail

/**
 * @brief A flat, synchronous state machine.
 *
 * Public operations on one machine are serialized, including their callbacks.
 * References returned by current_state() are not protected after return; use
 * with_active_state() for synchronized access to state data. The caller must
 * synchronize external objects and must not destroy the machine while in use.
 * @tparam Initial Initial state, which must be present in States.
 * @tparam States std::tuple of distinct StateBase subclasses.
 * @tparam Transitions std::tuple of Transition definitions.
 * @tparam Context Optional shared object type. When specified, each state must
 *         be constructible from Context&; the caller owns the object and must
 *         keep it alive until after the machine and its states are destroyed.
 */
template <typename Initial, typename States, typename Transitions, typename Context = void>
class StateMachine;

/** @brief Implementation of the state machine for state and transition tuples. */
template <typename Initial, typename Context, typename... States, typename... Transitions>
class StateMachine<Initial, std::tuple<States...>, std::tuple<Transitions...>, Context> {
    static_assert(detail::contains<Initial, States...>,
                  "The initial state must be in the state list");
    static_assert(detail::UniqueTypes<States...>::value,
                  "State types must be distinct");
    static_assert((std::derived_from<States, StateBase> && ...),
                  "Each state must publicly derive from StateBase");
    static_assert(std::is_void_v<Context> || std::is_object_v<Context>,
                  "Context must be an object type or void");
    static_assert([] {
        if constexpr (std::is_void_v<Context>) {
            return (std::default_initializable<States> && ...);
        } else {
            return (std::constructible_from<States, Context&> && ...);
        }
    }(), "States must be default-constructible or constructible from Context&");
    static_assert(((detail::contains<typename Transitions::source, States...> &&
                    detail::contains<typename Transitions::target, States...>) && ...),
                  "Transition states must be in the state list");
    static_assert((std::derived_from<typename Transitions::event, EventBase> && ...),
                  "Each transition event must publicly derive from EventBase");
    static_assert(((detail::has_bound_guard<Transitions, Context> ||
                    std::default_initializable<typename Transitions::guard>) && ...),
                  "Each function-object guard must be default-constructible");
    static_assert((detail::valid_guard<typename Transitions::guard, Transitions, Context>() && ...),
                  "Each transition guard must accept const source, event, target, and optionally context");

public:
    /** @brief Construct a machine without entering its initial state. */
    StateMachine() requires std::is_void_v<Context>
    {
        validate_bindings();
    }

    /**
     * @brief Construct a machine with transition guard bindings and no context.
     * @tparam Bindings Types produced by bind_transition_guard().
     * @param bindings Caller-owned guard references indexed by transition.
     * @throws std::invalid_argument If a binding is missing or duplicated.
     */
    template <typename... Bindings>
        requires (std::is_void_v<Context> && sizeof...(Bindings) > 0)
    explicit StateMachine(Bindings... bindings)
    {
        initialize_bindings(bindings...);
    }

    /**
     * @brief Construct each state with the same caller-owned context.
     * @tparam C The context type, deduced from the argument.
     * @tparam Bindings Types produced by bind_transition_guard().
     * @param context An lvalue that must outlive this machine and its states.
     * @param bindings Caller-owned guard references indexed by transition.
     * @throws std::invalid_argument If a binding is missing or duplicated.
     */
    template <typename C, typename... Bindings>
        requires (!std::is_void_v<Context> && std::same_as<C, Context>)
    explicit StateMachine(C& context, Bindings... bindings)
        : context_(&context), states_((static_cast<void>(sizeof(States)), context)...)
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
    void set_trace_sink(TraceSink* sink)
    {
        std::lock_guard lock(mutex_);
        if (busy_) {
            throw std::logic_error("State machine is executing a callback");
        }
        trace_sink_ = sink;
    }

    /**
     * @brief Enter the initial state.
     * @throws std::logic_error If already started, busy, or faulted.
     * @throws Any exception from the initial entry callback; the machine faults.
     */
    void start()
    {
        std::lock_guard lock(mutex_);
        require_idle();
        if (current_ != nullptr) {
            throw std::logic_error("State machine has already started");
        }

        CallbackScope scope(*this);
        auto& initial = std::get<Initial>(states_);
        emit_state<Initial>(TraceKind::state_entry);
        static_cast<StateBase&>(initial).on_entry();
        current_ = &initial;
        scope.complete();
    }

    /**
     * @brief Exit the current state and allow the machine to be started again.
     * @throws std::logic_error If not started, busy, or faulted.
     * @throws Exit exceptions; the machine faults.
     */
    void stop()
    {
        std::lock_guard lock(mutex_);
        require_started();
        CallbackScope scope(*this);
        ([&] {
            auto& state = std::get<States>(states_);
            if (current_ == &state) {
                emit_state<States>(TraceKind::state_exit);
                static_cast<StateBase&>(state).on_exit();
            }
        }(), ...);
        current_ = nullptr;
        scope.complete();
    }

    /**
     * @brief Process an event synchronously using its exact static type.
     * @tparam EventType A public EventBase subclass.
     * @param event Event supplied to the transition guard.
     * @return True if a transition was executed; false if none matched or passed its guard.
     * @throws std::logic_error If not started, busy, or faulted.
     * @throws Guard exceptions without faulting the machine.
     * @throws Entry or exit exceptions; the machine faults.
     */
    template <typename EventType>
        requires std::derived_from<EventType, EventBase>
    bool process_event(const EventType& event)
    {
        std::lock_guard lock(mutex_);
        require_started();
        emit({.kind = TraceKind::event_received, .event = detail::compiler_type_name<EventType>()});
        const bool handled = process_event_impl(event, std::index_sequence_for<Transitions...>{});
        emit({.kind = handled ? TraceKind::event_handled : TraceKind::event_unhandled,
              .event = detail::compiler_type_name<EventType>()});
        return handled;
    }

    /**
     * @brief Run an action in the specified active state without a transition.
     * @tparam StateType The state in which the action may run.
     * @tparam Action Default-constructible callable accepting StateType& and
     *         optionally Context&.
     * @tparam Guard Default-constructible predicate accepting const StateType&
     *         and optionally const Context&. Defaults to Always.
     * @return True if the action ran; false if the state or guard did not match.
     * @throws std::logic_error If not started, busy, or faulted.
     * @throws Guard exceptions without faulting the machine.
     * @throws Action exceptions; the machine faults.
     */
    template <typename StateType, typename Action, typename Guard = Always>
    bool execute_action()
    {
        static_assert(detail::contains<StateType, States...>,
                      "Action state must be in the state list");
        static_assert(std::default_initializable<Guard>, "Action guard must be default-constructible");
        static_assert([] {
            if constexpr (std::is_void_v<Context>) {
                return std::predicate<Guard&, const StateType&>;
            } else {
                return std::predicate<Guard&, const StateType&, const Context&> ||
                       std::predicate<Guard&, const StateType&>;
            }
        }(), "Action guard must accept the state and optionally the context");

        return execute_action_impl<StateType, Action>([&](const StateType& state) {
            Guard guard{};
            if constexpr (std::is_void_v<Context>) {
                return std::invoke(guard, state);
            } else if constexpr (std::predicate<Guard&, const StateType&, const Context&>) {
                return std::invoke(guard, state, std::as_const(*context_));
            } else {
                return std::invoke(guard, state);
            }
        });
    }

    /**
     * @brief Run an action using a caller-owned polymorphic guard.
     * @tparam StateType The state in which the action may run.
     * @tparam Action Default-constructible callable accepting the state and
     *         optionally the context.
     * @param guard Guard reference, used only for the duration of this call.
     * @return True if the action ran; false if the state or guard did not match.
     * @throws std::logic_error If not started, busy, or faulted.
     * @throws Guard exceptions without faulting the machine.
     * @throws Action exceptions; the machine faults.
     */
    template <typename StateType, typename Action>
    bool execute_action(const ActionGuardBase<StateType, Context>& guard)
    {
        return execute_action_impl<StateType, Action>([&](const StateType& state) {
            if constexpr (std::is_void_v<Context>) {
                return guard.CanAct(state);
            } else {
                return guard.CanAct(state, std::as_const(*context_));
            }
        });
    }

    /**
     * @brief Obtain a read-only reference to the current state.
     * @return Current state; the reference must not outlive this machine.
     * @warning The returned reference is not protected after this method returns.
     *          Use with_active_state() for synchronized access to state data.
     * @throws std::logic_error If not started, busy, or faulted.
     */
    [[nodiscard]] const StateBase& current_state() const
    {
        std::lock_guard lock(mutex_);
        require_started();
        return *current_;
    }

    /**
     * @brief Test whether the given state type is active.
     * @tparam StateType A state included in States.
     * @return True if StateType is the current state.
     * @throws std::logic_error If not started, busy, or faulted.
     */
    template <typename StateType>
    [[nodiscard]] bool is_active() const
    {
        static_assert(detail::contains<StateType, States...>,
                      "State must be in the state list");
        std::lock_guard lock(mutex_);
        require_started();
        return current_ == &std::get<StateType>(states_);
    }

    /**
     * @brief Read an active state while excluding other machine operations.
     * @tparam StateType A state included in States.
     * @tparam Visitor Callable returning void and accepting const StateType&.
     * @param visitor Called synchronously while the machine lock is held.
     *        It must not retain state references or re-enter this machine.
     * @return True if the state was active and the visitor was called.
     * @throws std::logic_error If not started, busy, or faulted.
     * @throws Visitor exceptions without faulting the machine.
     */
    template <typename StateType, typename Visitor>
        requires std::invocable<Visitor&, const StateType&> &&
                 std::same_as<std::invoke_result_t<Visitor&, const StateType&>, void>
    bool with_active_state(Visitor&& visitor) const
    {
        static_assert(detail::contains<StateType, States...>,
                      "State must be in the state list");
        std::lock_guard lock(mutex_);
        require_started();
        const auto& state = std::get<StateType>(states_);
        if (current_ != &state) {
            return false;
        }
        GuardScope scope(*this);
        std::invoke(visitor, state);
        return true;
    }

private:
    void emit(const TraceRecord& record) noexcept
    {
        detail::emit_trace(trace_sink_, busy_, record);
    }

    template <typename StateType>
    void emit_state(TraceKind kind) noexcept
    {
        emit({.kind = kind, .state = detail::compiler_type_name<StateType>(),
              .state_index = detail::trace_type_index<StateType, States...>()});
    }

    template <std::size_t Index, typename TransitionType>
    void emit_transition(TraceKind kind) noexcept
    {
        emit({.kind = kind,
              .event = detail::compiler_type_name<typename TransitionType::event>(),
              .source = detail::compiler_type_name<typename TransitionType::source>(),
              .target = detail::compiler_type_name<typename TransitionType::target>(),
              .transition_index = Index});
    }

    class GuardScope {
    public:
        explicit GuardScope(const StateMachine& machine) : machine_(machine)
        {
            machine_.busy_ = true;
        }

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

    template <std::size_t Index, typename Guard>
    void bind_one(const TransitionGuardBinding<Index, Guard>& binding)
    {
        static_assert(Index < sizeof...(Transitions), "Guard binding index is out of range");
        if constexpr (Index < sizeof...(Transitions)) {
            using TransitionType = std::tuple_element_t<Index, std::tuple<Transitions...>>;
            static_assert(detail::has_bound_guard<TransitionType, Context>,
                          "The selected transition must use its TransitionGuardBase interface");
            if constexpr (detail::has_bound_guard<TransitionType, Context>) {
                using Interface = detail::TransitionGuardInterface<TransitionType, Context>;
                static_assert(std::convertible_to<const Guard*, const Interface*>,
                              "Guard must publicly derive from the selected transition interface");
                if constexpr (std::convertible_to<const Guard*, const Interface*>) {
                    auto& slot = std::get<Index>(guard_slots_);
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
        if constexpr ((false || ... || detail::has_bound_guard<Transitions, Context>)) {
            std::apply([](const auto&... slots) {
                const auto validate = [](const auto& slot) {
                    if constexpr (std::is_pointer_v<std::remove_cvref_t<decltype(slot)>>) {
                        if (slot == nullptr) {
                            throw std::invalid_argument("Missing transition guard binding");
                        }
                    }
                };
                (validate(slots), ...);
            }, guard_slots_);
        }
    }

    template <typename StateType, typename Action, typename Predicate>
    bool execute_action_impl(Predicate&& predicate)
    {
        static_assert(detail::contains<StateType, States...>,
                      "Action state must be in the state list");
        static_assert(std::default_initializable<Action>, "Action must be default-constructible");
        static_assert([] {
            if constexpr (std::is_void_v<Context>) {
                return std::invocable<Action&, StateType&>;
            } else {
                return std::invocable<Action&, StateType&, Context&> ||
                       std::invocable<Action&, StateType&>;
            }
        }(), "Action must accept the state and optionally the context");

        std::lock_guard lock(mutex_);
        require_started();
        auto& state = std::get<StateType>(states_);
        if (current_ != &state) {
            return false;
        }
        {
            GuardScope scope(*this);
            const bool passed = std::invoke(predicate, std::as_const(state));
            emit({.kind = passed ? TraceKind::guard_passed : TraceKind::guard_rejected,
                  .state = detail::compiler_type_name<StateType>(),
                  .action = detail::compiler_type_name<Action>(),
                  .state_index = detail::trace_type_index<StateType, States...>()});
            if (!passed) {
                return false;
            }
        }

        CallbackScope scope(*this);
        emit({.kind = TraceKind::action, .state = detail::compiler_type_name<StateType>(),
              .action = detail::compiler_type_name<Action>(),
              .state_index = detail::trace_type_index<StateType, States...>()});
        Action action{};
        if constexpr (std::is_void_v<Context>) {
            std::invoke(action, state);
        } else if constexpr (std::invocable<Action&, StateType&, Context&>) {
            std::invoke(action, state, *context_);
        } else {
            std::invoke(action, state);
        }
        scope.complete();
        return true;
    }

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
        if (current_ == nullptr) {
            throw std::logic_error("State machine has not started");
        }
    }

    template <std::size_t Index, typename TransitionType>
    bool guard_passes(const typename TransitionType::source& source,
                      const typename TransitionType::event& event,
                      const typename TransitionType::target& target)
    {
        GuardScope scope(*this);
        if constexpr (detail::has_bound_guard<TransitionType, Context>) {
            const auto& guard = *std::get<Index>(guard_slots_);
            if constexpr (std::is_void_v<Context>) {
                return guard.CanTrans(source, event, target);
            } else {
                return guard.CanTrans(source, event, target, std::as_const(*context_));
            }
        } else {
            typename TransitionType::guard guard{};
            if constexpr (std::is_void_v<Context>) {
                return std::invoke(guard, source, event, target);
            } else if constexpr (std::predicate<typename TransitionType::guard&,
                                                const typename TransitionType::source&,
                                                const typename TransitionType::event&,
                                                const typename TransitionType::target&,
                                                const Context&>) {
                return std::invoke(guard, source, event, target, std::as_const(*context_));
            } else {
                return std::invoke(guard, source, event, target);
            }
        }
    }

    template <typename EventType, std::size_t... Indices>
    bool process_event_impl(const EventType& event, std::index_sequence<Indices...>)
    {
        return (false || ... || try_transition<Indices>(event));
    }

    template <std::size_t Index, typename EventType>
    bool try_transition(const EventType& event)
    {
        using TransitionType = std::tuple_element_t<Index, std::tuple<Transitions...>>;
        if constexpr (std::same_as<typename TransitionType::event, EventType>) {
            auto& source = std::get<typename TransitionType::source>(states_);
            if (current_ == &source) {
                auto& target = std::get<typename TransitionType::target>(states_);
                const bool passed = guard_passes<Index, TransitionType>(source, event, target);
                emit_transition<Index, TransitionType>(
                    passed ? TraceKind::guard_passed : TraceKind::guard_rejected);
                if (!passed) {
                    return false;
                }
                emit_transition<Index, TransitionType>(TraceKind::transition_selected);
                CallbackScope scope(*this);
                emit_state<typename TransitionType::source>(TraceKind::state_exit);
                static_cast<StateBase&>(source).on_exit();
                emit_state<typename TransitionType::target>(TraceKind::state_entry);
                static_cast<StateBase&>(target).on_entry();
                current_ = &target;
                scope.complete();
                return true;
            }
        }
        return false;
    }

    mutable std::recursive_mutex mutex_;
    Context* context_ = nullptr;
    std::tuple<States...> states_;
    std::tuple<detail::GuardSlot<Transitions, Context>...> guard_slots_{};
    StateBase* current_ = nullptr;
    TraceSink* trace_sink_ = nullptr;
    mutable bool busy_ = false;
    bool faulted_ = false;
};
} // namespace SimpleStateMachine
