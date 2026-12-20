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

// this
#include <CodeEmitter.hpp>

// ll_generator
#include <VariantWriter.hpp>

// std
#include <cassert>
#include <print>
#include <utility>

namespace {
std::uint32_t get_bitmask(std::uint32_t width_a)
{
    std::uint32_t mask = 0;

    if (width_a >= 32u)
    {
        mask = 0xFFFFFFFFu;
    }
    else
    {
        mask = (1u << width_a) - 1u;
    }

    return mask;
}

std::string_view get_field_value_type(std::size_t width_a)
{
    assert(0u != width_a);

    if (1u == width_a)
    {
        return "std::uint8_t";
    }
    if (2u == width_a)
    {
        return "std::uint16_t";
    }
    if (4u == width_a)
    {
        return "std::uint32_t";
    }
    if (8u == width_a)
    {
        return "std::uint64_t";
    }

    return "";
}
std::string_view get_register_value_type(std::size_t width_a)
{
    assert(0u != width_a);

    if (1u == width_a)
    {
        return "std::uint8_t";
    }
    if (2u == width_a)
    {
        return "std::uint16_t";
    }
    if (width_a >= 4u)
    {
        return "std::uint32_t";
    }

    return "";
}

std::string_view to_string(CodeEmitter::Access access_a)
{
    if (access_a == CodeEmitter::Access::read)
    {
        return "ReadAccess";
    }
    if (access_a == CodeEmitter::Access::write)
    {
        return "WriteAccess";
    }
    if (access_a == (CodeEmitter::Access::read | CodeEmitter::Access::write))
    {
        return "ReadWriteAccess";
    }

    std::unreachable();
}
} // namespace

PeripheralContext::PeripheralContext(CodeEmitter* p_owner_a, std::string_view name_a)
    : p_owner(p_owner_a)
{
    this->p_owner->peripheral = CodeEmitter::Peripheral { .name = name_a };
}
PeripheralContext::~PeripheralContext()
{
    if (nullptr != this->p_owner)
    {
        this->p_owner->peripheral = {};
        this->p_owner = nullptr;
    }
}

RegisterContext::RegisterContext(CodeEmitter* p_owner_a, std::string_view name_a, std::size_t width_a)
    : p_owner(p_owner_a)
{
    this->p_owner->reg = CodeEmitter::Register { .name = name_a, .width = width_a };
}
RegisterContext::~RegisterContext()
{
    if (nullptr != this->p_owner)
    {
        this->p_owner->reg = {};
        this->p_owner = nullptr;
    }
}

void CodeEmitter::emit(const types::Declaration& declaration_a)
{
    assert(nullptr != this->p_file);
    assert(false == this->reg.name.empty() && 0u != this->reg.width);
    assert(false == this->peripheral.name.empty());

    if (this->reg.width <= 4u)
    {
        std::println(this->p_file, "enum class {} : {};", declaration_a.name, get_field_value_type(this->reg.width));
    }
    else
    {
        std::println(this->p_file, "struct {}", declaration_a.name);
        std::println(this->p_file, "{{");
        // TODO: not safe!
        std::size_t i = 0u;
        std::uint32_t w = this->reg.width;
        while (0u != w)
        {
            std::println(this->p_file, "std::uint32_t _{0};", i);
            w -= 4u;
            i++;
        }
        std::println(this->p_file, "}};");
    }
}
void CodeEmitter::emit(const traits::Declaration& declaration_a)
{
    if (declaration_a.access == Access::read)
    {
        std::println(p_file, "template<typename T> static constexpr bool is_read_access_field_v = false;");
    }
    else if (declaration_a.access == Access::write)
    {
        std::println(p_file, "template<typename T> static constexpr bool is_write_access_field_v = false;");
    }
    else if ((Access::read | Access::write) == declaration_a.access)
    {
        std::println(p_file, "template<typename T> static constexpr bool is_read_write_access_field_v = false;");
    }
    else
    {
        std::unreachable();
    }
}
void CodeEmitter::emit(const aliases::Flag& flag_a)
{
    assert(nullptr != this->p_file);
    assert(false == this->reg.name.empty() && 0u != this->reg.width);
    assert(false == this->peripheral.name.empty());

    std::println(
        this->p_file, "constexpr auto {0} = {1}::{2}::{3}::{4};", flag_a.alias, this->full_namespace, this->peripheral.name, this->reg.name, flag_a.source);
}
void CodeEmitter::emit(const aliases::Enum& enum_a)
{
    assert(nullptr != this->p_file);
    assert(false == this->reg.name.empty() && 0u != this->reg.width);
    assert(false == this->peripheral.name.empty());

    VariantWriter variant_writter { this->p_file, enum_a.variants };
    std::println(this->p_file,
                 "constexpr auto {0} = {1}::{2}::{3}::{4}::{5};",
                 enum_a.alias,
                 this->full_namespace,
                 this->peripheral.name,
                 this->reg.name,
                 enum_a.owner,
                 enum_a.field);
}
void CodeEmitter::emit(const aliases::Bitfield& bitfield_a)
{
    assert(nullptr != this->p_file);
    assert(false == this->reg.name.empty() && 0u != this->reg.width);
    assert(false == this->peripheral.name.empty());

    std::println(
        this->p_file, "using {0} = {1}::{2}::{3}::{4};", bitfield_a.alias, this->full_namespace, this->peripheral.name, this->reg.name, bitfield_a.source);
}
void CodeEmitter::emit(const aliases::Instance& instance_a)
{
    assert(nullptr != this->p_file);
    assert(false == this->peripheral.name.empty());

    std::println(this->p_file, "using {0} = {1}::{2}::{3};", instance_a.alias, this->full_namespace, this->peripheral.name, instance_a.source);
}

void CodeEmitter::emit(const bitfields::Declaration& declaration_a)
{
    assert(nullptr != this->p_file);
    assert(false == this->reg.name.empty() && 0u != this->reg.width);
    assert(false == this->peripheral.name.empty());

    std::println(this->p_file, "// {0}", declaration_a.description);
    std::println(this->p_file, "struct {0}", declaration_a.name);
    std::println(this->p_file, "{{");
    if (Access::write == declaration_a.access || (Access::read | Access::write) == declaration_a.access)
    {
        std::println(this->p_file, "{0}({1} value_a)", declaration_a.name, get_register_value_type(this->reg.width));
        std::println(this->p_file, ": value(value_a & 0x{0:X}u)", get_bitmask(declaration_a.width));
        std::println(this->p_file, "{{");
        std::println(this->p_file, "}}");
    }

    std::println(this->p_file, "operator {0}Data() const", to_string(declaration_a.access));
    std::println(this->p_file, "{{");

    if (this->reg.width <= 4u)
    {
        std::println(p_file, "return static_cast<{0}Data>(this->value << {1}u);", to_string(declaration_a.access), declaration_a.offset);
    }
    else
    {
        const std::uint32_t idx = declaration_a.offset / 32u;
        const std::uint32_t count = this->reg.width / 4u;

        std::println(this->p_file, "return {0}Data{{", to_string(declaration_a.access));

        for (std::uint32_t i = 0; i < count; i++)
        {
            if (i != idx)
            {
                std::print(this->p_file, "0x0u");
            }
            else
            {
                std::print(this->p_file, "(this->value) << {0}", declaration_a.offset % 32u);
            }

            std::print(this->p_file, "{0}", i + 1u < count ? "," : "");
        }
        std::println(this->p_file, "}};");
    }
    std::println(this->p_file, "}}");

    std::println(this->p_file, "private:");
    if (this->reg.width > 4u)
    {
        std::println(this->p_file, "operator Data() const");
        std::println(this->p_file, "{{");
        const std::uint32_t idx = declaration_a.offset / 32u;
        const std::uint32_t count = this->reg.width / 4u;

        std::println(this->p_file, "return Data{{");

        for (std::uint32_t i = 0; i < count; i++)
        {
            if (i != idx)
            {
                std::print(this->p_file, "0x0u");
            }
            else
            {
                std::print(this->p_file, "(this->value) << {0}", declaration_a.offset % 32u);
            }

            std::print(this->p_file, "{0}", i + 1u < count ? "," : "");
        }
        std::println(this->p_file, "}};");
        std::println(this->p_file, "}}");
    }

    std::println(this->p_file, "{0} value;", get_register_value_type(this->reg.width));

    std::println(this->p_file, "friend {0};", this->reg.name);
    std::println(this->p_file, "}};");
}
void CodeEmitter::emit(const flags::Declaration& declaration_a)
{
    assert(nullptr != this->p_file);
    assert(false == this->reg.name.empty() && 0u != this->reg.width);
    assert(false == this->peripheral.name.empty());

    std::println(this->p_file, "enum class {0}Flag : {1}", to_string(declaration_a.access), get_field_value_type(this->reg.width));
    std::println(this->p_file, "{{");
    const std::string_view value_literal = this->reg.width <= 4u ? "u" : "ull";
    for (const auto& field : declaration_a.fields)
    {
        std::println(p_file,
                     "{0} = 0x1{2} << {1}{2}{3} // {4}",
                     field.name,
                     field.offset,
                     value_literal,
                     &field != &(declaration_a.fields.back()) ? "," : "",
                     field.description);
    }
    std::println(this->p_file, "}};");
    std::println(this->p_file, "using enum {0}Flag;", to_string(declaration_a.access));
}
void CodeEmitter::emit(const enums::Declaration& declaration_a)
{
    assert(nullptr != this->p_file);
    assert(false == this->reg.name.empty() && 0u != this->reg.width);
    assert(false == this->peripheral.name.empty());

    std::println(this->p_file, "// {0}", declaration_a.description);
    std::println(this->p_file, "enum class {0} : {1}", declaration_a.name, get_field_value_type(this->reg.width));
    std::println(this->p_file, "{{");
    const std::string_view value_literal = this->reg.width <= 4u ? "u" : "ull";
    for (const auto& field : declaration_a.fields)
    {
        VariantWriter variant_writer { this->p_file, field.variants };
        std::println(p_file,
                     "{0} = {1}{2} << {3}{2}{4} // {5}",
                     field.name,
                     field.value,
                     value_literal,
                     declaration_a.offset,
                     &field != &(declaration_a.fields.back()) ? "," : "",
                     field.description);
    }

    std::println(this->p_file, "}};");
}