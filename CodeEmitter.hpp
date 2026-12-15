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

class CodeEmitter;

class PeripheralContext
{
public:
    ~PeripheralContext();
    PeripheralContext(PeripheralContext&& other_a)
        : p_owner(other_a.p_owner)
    {
        other_a.p_owner = nullptr;
    }

private:
    PeripheralContext(CodeEmitter* p_owner_a, std::string_view name_a);
    CodeEmitter* p_owner = nullptr;

    friend CodeEmitter;
};

class RegisterContext
{
public:
    ~RegisterContext();
    RegisterContext(RegisterContext&& other_a)
        : p_owner(other_a.p_owner)
    {
        other_a.p_owner = nullptr;
    }

private:
    RegisterContext(CodeEmitter* p_owner_a, std::string_view name_a, std::size_t width_a);
    CodeEmitter* p_owner = nullptr;

    friend CodeEmitter;
};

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
    struct trait // non_constructible
    {
        struct Declaration
        {
            Access access;
        };
    };
    struct alias // non_constructible
    {
        struct Flag
        {
            std::string_view alias;
            std::string_view source;
        };
        struct Enum
        {
            std::string_view alias;
            std::string_view owner;
            std::string_view field;
            std::vector<std::string_view> variants;
        };
        struct Bitfield
        {
            std::string_view alias;
            std::string_view source;
        };
        struct Instance
        {
            std::string_view alias;
            std::string_view source;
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
                std::vector<std::string_view> variants;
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
                std::vector<std::string_view> variants;
            };

            std::string_view name;
            std::string_view description;
            Access access;
            std::size_t offset;
            std::vector<Field> fields;
        };
    };

    struct Peripheral
    {
        std::string_view name = "";
    };
    struct Register
    {
        std::string_view name = "";
        std::size_t width = 0u;
    };

    CodeEmitter(FILE* p_file_a, std::string_view namespace_a)
        : p_file(p_file_a)
        , full_namespace(namespace_a)
    {
    }

    [[nodiscard]] PeripheralContext enter(const Peripheral& peripheral_a)
    {
        return { this, peripheral_a.name };
    }
    [[nodiscard]] RegisterContext enter(const Register& register_a)
    {
        return { this, register_a.name, register_a.width };
    }

    void emit(const type::Declaration& declaration_a);
    void emit(const trait::Declaration& declaration_a);
    void emit(const alias::Flag& flag_a);
    void emit(const alias::Enum& enum_a);
    void emit(const alias::Bitfield& flag_a);
    void emit(const alias::Instance& instance_a);
    void emit(const bitfield::Declaration& declaration_a);
    void emit(const flags::Declaration& declaration_a);
    void emit(const enums::Declaration& declaration_a);

private:
    FILE* p_file;

    std::string_view full_namespace;

    Peripheral peripheral;
    Register reg;

    friend PeripheralContext;
    friend RegisterContext;
};

constexpr auto operator|(CodeEmitter::Access left_a, CodeEmitter::Access right_a)
{
    using UT = std::underlying_type_t<CodeEmitter::Access>;
    return static_cast<CodeEmitter::Access>(static_cast<UT>(left_a) | static_cast<UT>(right_a));
}