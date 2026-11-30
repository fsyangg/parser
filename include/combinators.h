#pragma once

#include <meta>
#include <optional>
#include <utility>
#include <vector>

#include "values.h"

namespace rp
{
namespace parser
{

template <typename Production>
struct star
{
    static consteval std::vector<std::meta::info> value_type()
    {
        // clang-format off
        using namespace std::meta;
        return {substitute(^^std::vector, {substitute(^^std::tuple, Production::value_type())})};
        // clang-format on
    }

    template <typename It, typename Next, typename... Args>
    static constexpr auto parse(It& cur, It end, Next&& next, Args&&... args)
    {
        typename[:value_type()[0]:] acc;

        auto collector = [&](It&, It, auto&&... vals)
        {
            acc.emplace_back(std::forward<decltype(vals)>(vals)...);
            return true;
        };

        It tmp = cur;
        // parse failing gives {}, bool{} == false. otherwise collector gives true
        while (bool matched{Production::parse(cur, end, collector)})
        {
            // lowk edge case but if star is empty
            if (cur == tmp)
            {
                break;
            }
            tmp = cur;
        }

        cur = tmp; // cur might be incremented atp
        return next(cur, end, std::forward<Args>(args)..., std::move(acc));
    }
};

template <typename Production>
struct plus : star<Production>
{
    template <typename It, typename Next, typename... Args>
    static constexpr auto parse(It& cur, It end, Next&& next, Args&&... args)
    {
        auto nonempty_cont = [&next, &args...](It& cur, It end, auto&& acc)
        {
            using result_t = decltype(next(cur, end, std::forward<Args>(args)..., std::move(acc)));
            if (acc.empty())
            {
                return result_t{};
            }
            return next(cur, end, std::forward<Args>(args)..., std::move(acc));
        };

        // Args&&... in star::parse() is empty, so nonempty_cont's auto&& acc gets the accumulator
        return star<Production>::parse(cur, end, nonempty_cont);
    }
};

template <typename... Ps>
struct seq;

template <typename First, typename... Rest>
struct seq<First, Rest...>
{
    static consteval std::vector<std::meta::info> value_type()
    {
        std::vector<std::meta::info> v{First::value_type()};
        (v.append_range(Rest::value_type()), ...);
        return v;
    }

    template <typename It, typename Next, typename... Args>
    static constexpr auto parse(It& cur, It end, Next&& next, Args&&... args)
    {
        // construct the continuation for the first parser, which is a call to the second parser, etc.
        // use auto&&... vals instead of args so first parser can add when it calls continuation
        auto continuation = [&next](It& cur, It end, auto&&... vals)
        { return seq<Rest...>::parse(cur, end, next, std::forward<decltype(vals)>(vals)...); };

        return First::parse(cur, end, continuation, std::forward<Args>(args)...);
    }
};

template <>
struct seq<>
{
    static consteval std::vector<std::meta::info> value_type() { return {}; };

    template <typename It, typename Next, typename... Args>
    static constexpr auto parse(It& cur, It end, Next&& next, Args&&... args)
    {
        return next(cur, end, std::forward<Args>(args)...);
    }
};

// TODO
template <typename First, typename... Rest>
struct branch : emits_nothing  // TEMPORARY
{
    template <typename Iterator>
    static constexpr auto match(Iterator& cur, Iterator end)
    {
        const auto copy = cur;
        if (First::match(cur, end))
        {
            return true;
        }
        cur = copy;
        return (Rest::match(cur, end) || ...);
    }
};

// TODO
template <typename First>
struct branch<First> : emits_nothing  // TEMPORARY
{
    template <typename Iterator>
    static constexpr auto match(Iterator& cur, Iterator end)
    {
        return First::match(cur, end);
    }
};

}  // namespace parser
}  // namespace rp
