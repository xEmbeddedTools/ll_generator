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
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string_view>
#include <type_traits>
#include <vector>

class CodeEmitter
{
public:
    enum class Access : std::uint32_t
    {
        read = 0x1u,
        write = 0x2u
    };
    struct type // non_constructible
    {
        struct Declaration
        {
            std::string_view name;
        };
    };
    struct bitfield // non_constructible
    {
        struct Declaration
        {
            std::string_view name;
            std::string_view description;
            std::size_t width;
            std::size_t offset;
            Access access;
        };
    };
    struct flags // non_constructible
    {
        struct Declaration
        {
            struct Field
            {
                std::string_view name;
                std::string_view description;
                std::size_t offset;
            };

            Access access;
            std::vector<Field> fields;
        };
    };
    struct enums // non_constructible
    {
        struct Declaration
        {
            struct Field
            {
                std::string_view name;
                std::string_view description;
                std::size_t value;
            };

            std::string_view name;
            std::string_view description;
            Access access;
            std::size_t offset;
            std::vector<Field> fields;
        };
    };

    struct Register
    {
        std::string_view name;
        std::size_t width;
    };

    CodeEmitter(FILE* p_file_a)
        : p_file(p_file_a)
    {
    }

    void emit(const Register& register_a, const type::Declaration& declaration_a);
    void emit(const Register& register_a, const bitfield::Declaration& declaration_a);
    void emit(const Register& register_a, const flags::Declaration& declaration_a);
    void emit(const Register& register_a, const enums::Declaration& declaration_a);

private:
    FILE* p_file;
};

constexpr auto operator|(CodeEmitter::Access left_a, CodeEmitter::Access right_a)
{
    using UT = std::underlying_type_t<CodeEmitter::Access>;
    return static_cast<CodeEmitter::Access>(static_cast<UT>(left_a) | static_cast<UT>(right_a));
}