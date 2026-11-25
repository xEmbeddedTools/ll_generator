#pragma once

// This file is part of the xmcu project.
// Licensed under the Apache License, Version 2.0 (the \"License\")
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0
//
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an \"AS IS\" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.

// std
#include <cstdint>
#include <format>

namespace common {
struct Version
{
    std::uint32_t major;
    std::uint32_t minor;
    std::uint32_t path;
};
} // namespace common

template<> struct std::formatter<common::Version>
{
    constexpr auto parse(std::format_parse_context& context_a)
    {
        return context_a.begin();
    }

    auto format(const common::Version& version_a, std::format_context& context_a) const
    {
        return std::format_to(context_a.out(), "{}.{}.{}", version_a.major, version_a.minor, version_a.path);
    }
};
