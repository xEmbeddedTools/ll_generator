#pragma once

// This file is part of the xmcu project.
// Licensed under the Apache License, Version 2.0 (the "License")
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0
//
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.

// std
#include <string_view>

namespace r {
constexpr std::string_view eula = R"(// This file is part of the xmcu project.
// Licensed under the Apache License, Version 2.0 (the "License")
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0
//
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.
)";

constexpr std::string_view non_constructible_class = R"(class non_constructible
{
protected:
    non_constructible() = delete;
    non_constructible(const non_constructible&) = delete;
    non_constructible(non_constructible&&) = delete;

    non_constructible& operator=(const non_constructible&) = delete;
    non_constructible& operator=(non_constructible&&) = delete;
};)";

constexpr std::string_view reg = R"(template<typename Flags>
    requires std::is_enum<Flags>::value
struct Register
{
public:
    enum class Data : std::uint32_t;

    Register operator=(Flags flag_a)
    {
        this->value = static_cast<decltype(this->value)>(flag_a);
        return *this;
    }
    Register operator=(Data data_a)
    {
        this->value = static_cast<decltype(this->value)>(data_a);
        return *this;
    }

    operator Data() const
    {
        return static_cast<Data>(this->value);
    }
    operator Data&()
    {
        return static_cast<Data>(this->value);
    }
    operator volatile Data*()
    {
        return reinterpret_cast<volatile Data*>(&(this->value));
    }

private:
    std::uint32_t value = 0x0u;
};
)";

const std::string_view peripheral_begin = R"(    struct Peripheral
    {
)";
} // namespace r