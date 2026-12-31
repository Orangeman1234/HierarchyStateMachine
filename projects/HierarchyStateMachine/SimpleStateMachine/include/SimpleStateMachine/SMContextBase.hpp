/**
 * @file      SMContextBase.hpp
 * @brief     Define the non-owning shared context base.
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
#include <tuple>
#include <type_traits>
#include <utility>

namespace SimpleStateMachine {

/**
 * @brief Extensible, non-owning collection of shared objects.
 * @tparam Objects Object types to reference, in order.
 *
 * All referenced objects must outlive the context and its users.
 * A const context provides only const access through get().
 */
template <typename... Objects>
class SMContextBase {
    static_assert((std::is_object_v<Objects> && ...),
                  "Context entries must be object types");

public:
    /**
     * @brief Store references to existing objects.
     * @param objects Lvalues which must outlive this context.
     */
    explicit SMContextBase(Objects&... objects) noexcept : objects_(objects...) {}

    template <typename... Args>
        requires (sizeof...(Args) == sizeof...(Objects) &&
                  !(std::is_lvalue_reference_v<Args&&> && ...))
    SMContextBase(Args&&...) = delete;

    /** @brief Copy the references without copying their objects. */
    SMContextBase(const SMContextBase&) = default;
    /** @brief Move the context while retaining references to the same objects. */
    SMContextBase(SMContextBase&&) = default;
    SMContextBase& operator=(const SMContextBase&) = delete;
    SMContextBase& operator=(SMContextBase&&) = delete;

    /** @brief Destroy the context without polymorphic deletion. */
    ~SMContextBase() = default;

    /**
     * @brief Access a shared object by its zero-based index.
     * @tparam Index Index in Objects.
     * @return Reference to the original object.
     */
    template <std::size_t Index>
    [[nodiscard]] decltype(auto) get() noexcept
    {
        return std::get<Index>(objects_);
    }

    /**
     * @brief Read a shared object by its zero-based index.
     * @tparam Index Index in Objects.
     * @return Const reference to the original object.
     */
    template <std::size_t Index>
    [[nodiscard]] decltype(auto) get() const noexcept
    {
        return std::as_const(std::get<Index>(objects_));
    }

    /**
     * @brief Access a shared object by its unique type.
     * @tparam Object A type appearing exactly once in Objects.
     * @return Reference to the original object.
     */
    template <typename Object>
    [[nodiscard]] Object& get() noexcept
    {
        return std::get<Object&>(objects_);
    }

    /**
     * @brief Read a shared object by its unique type.
     * @tparam Object A type appearing exactly once in Objects.
     * @return Const reference to the original object.
     */
    template <typename Object>
    [[nodiscard]] const Object& get() const noexcept
    {
        return std::get<Object&>(objects_);
    }

private:
    std::tuple<Objects&...> objects_;
};

/** @brief Short name for the non-owning context base. */
template <typename... Objects>
using SMContext = SMContextBase<Objects...>;

} // namespace SimpleStateMachine
