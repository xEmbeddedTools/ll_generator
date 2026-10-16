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

const std::string_view bit_functions = R"(class bit : private non_constructible
{
public:
    template<typename Register_t, typename Index_t>
    [[nodiscard]] constexpr static bool is(Register_t a_register, Index_t a_index)
    {
        const Register_t flag = static_cast<Register_t>(0x1u) << a_index;
        return flag == (a_register & flag);
    }

    template<typename Register_t, typename Mask_t>
    [[nodiscard]] constexpr static bool is_any(Register_t a_register, Mask_t mask_a)
    {
        return static_cast<Mask_t>(0u) != (a_register & mask_a);
    }

    template<typename Register_t, typename Index_t> constexpr static void set(Register_t* a_p_register, Index_t a_index)
    {
        (*a_p_register) = (*a_p_register) | (0x1u << a_index);
    }

    template<typename Register_t, typename Index_t>
    constexpr static void clear(Register_t* a_p_register, Index_t a_index)
    {
        (*a_p_register) = (*a_p_register) & ~(0x1u << a_index);
    }

    template<typename Register_t, typename Index_t>
    constexpr static void toggle(Register_t* a_p_register, Index_t a_index)
    {
        (*a_p_register) = (*a_p_register) ^ (0x1u << a_index);
    }

    class flag : private non_constructible
    {
    public:
        template<typename Register_t, typename Flag_t> constexpr static bool is(Register_t a_register, Flag_t a_flag)
        {
            return a_flag == (a_register & a_flag);
        }

        template<typename Register_t, typename Mask_t> constexpr static Mask_t get(Register_t a_register, Mask_t a_mask)
        {
            return (a_register & a_mask);
        }

        template<typename Register_t, typename Flag_t>
        constexpr static void set(Register_t* a_p_register, Flag_t a_flag)
        {
            (*a_p_register) = (*a_p_register) | a_flag;
        }

        template<typename Register_t, typename Clear_mask_t, typename Flag_t>
        constexpr static void set(Register_t* a_p_register, Clear_mask_t a_clear_mask, Flag_t a_set_flag)
        {
            (*a_p_register) = ((*a_p_register & (~a_clear_mask)) | a_set_flag);
        }

        template<typename Register_t, typename Flag_t>
        constexpr static void clear(Register_t* a_p_register, Flag_t a_flag)
        {
            (*a_p_register) = (*a_p_register) & ~a_flag;
        }
    };
};
)";

struct declaration
{
    static constexpr std::string_view default_storage = "enum class Data : std::uint32_t;";
    static constexpr std::string_view read_only_storage = "enum class ROData : std::uint32_t;";
    static constexpr std::string_view write_only_storage = "enum class WOData : std::uint32_t;";
    static constexpr std::string_view read_write_storage = "enum class RWData : std::uint32_t;";

    static constexpr std::string_view read_only_flag = "enum class ROFlag : std::uint32_t";
    static constexpr std::string_view write_only_flag = "enum class WOFlag : std::uint32_t";
    static constexpr std::string_view read_write_flag = "enum class RWFlag : std::uint32_t";
};

struct type
{
    static constexpr std::string_view default_storage = "Data";
    static constexpr std::string_view read_only_storage = "ROData";
    static constexpr std::string_view write_only_storage = "WOData";
    static constexpr std::string_view read_write_storage = "RWData";

    static constexpr std::string_view read_only_flag = "ROFlag";
    static constexpr std::string_view write_only_flag = "WOFlag";
    static constexpr std::string_view read_write_flag = "RWFlag";

    static constexpr std::string_view registers_group = "Peripheral";
};

struct x
{
    static void read_only_conversion_operator(FILE* p_file_a)
    {
        std::print(p_file_a, "operator {}() const\n", r::type::read_only_storage);
        std::print(p_file_a, "{{\n");
        std::print(p_file_a, "return static_cast<{}>(this->data);\n", r::type::read_only_storage);
        std::print(p_file_a, "}}\n");
    }
    static void write_only_conversion_operator(FILE* p_file_a)
    {
        std::print(p_file_a, "operator {}() const\n", r::type::write_only_storage);
        std::print(p_file_a, "{{\n");
        std::print(p_file_a, "return static_cast<{}>(this->data);\n", r::type::write_only_storage);
        std::print(p_file_a, "}}\n");
    }
    static void read_write_conversion_operator(FILE* p_file_a)
    {
        std::print(p_file_a, "operator {}() const\n", r::type::read_write_storage);
        std::print(p_file_a, "{{\n");
        std::print(p_file_a, "return static_cast<{}>(this->data);\n", r::type::read_write_storage);
        std::print(p_file_a, "}}\n");
    }

    static void uint32_conversion_operator(FILE* p_file_a)
    {
        std::print(p_file_a, "operator std::uint32_t() const\n");
        std::print(p_file_a, "{{\n");
        std::print(p_file_a, "return static_cast<std::uint32_t>(this->data);\n");
        std::print(p_file_a, "}}\n");
    }

    static void assigment_operator(FILE* p_file_a, std::string_view register_name_a, std::string_view read_only_data_type)
    {
        std::print(p_file_a, "constexpr {}& operator = ({} data_a)\n", register_name_a, read_only_data_type);
        std::print(p_file_a, "{{\n");
        std::print(p_file_a, "this->data = static_cast<{}>(data_a);\n", type::default_storage);
        std::print(p_file_a, "return *this;\n");
        std::print(p_file_a, "}}\n");
    }
};
} // namespace r