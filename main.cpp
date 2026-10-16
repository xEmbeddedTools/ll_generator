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
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <print>
#include <vector>

// externals
#include <xjson/Document.hpp>

// this
#include <HPPPeripheral.hpp>
#include <UniversalDeviceDescriptor.hpp>
#include <common/Version.hpp>
#include <resources.hpp>
#include <utils/CLIArgs.hpp>

constexpr common::Version generator_version = { 0, 1, 0 };

template<> struct std::formatter<xjson::Document::Value> : std::formatter<std::string_view>
{
    auto format(xjson::Document::Value value_a, std::format_context& ctx) const
    {
        return std::formatter<std::string_view>::format(static_cast<std::string_view>(value_a), ctx);
    }
};

std::vector<char> read_file(const char* p_file_name_a)
{
    FILE* p_file = nullptr;

    errno_t ret = fopen_s(&p_file, p_file_name_a, "rb");

    if (0 == ret)
    {
        fseek(p_file, 0, SEEK_END);
        const std::size_t file_length = static_cast<std::size_t>(ftell(p_file));
        fseek(p_file, 0, SEEK_SET);

        std::vector<char> buffer(file_length + 1u);

        fread(buffer.data(), 1u, file_length, p_file);
        buffer.push_back(0);

        fclose(p_file);

        return buffer;
    }
    return {};
}

std::string to_lower(std::string_view data_a)
{
    std::string result(data_a.size(), '\0');
    std::transform(data_a.begin(), data_a.end(), result.begin(), [](unsigned char c) { return std::tolower(c); });
    return result;
}
std::string to_upper(std::string_view data_a)
{
    std::string result(data_a.size(), '\0');
    std::transform(data_a.begin(), data_a.end(), result.begin(), [](unsigned char c) { return std::toupper(c); });
    return result;
}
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

bool validate_uud_file(const xjson::Document::Object& root_a)
{
    const auto version = root_a.get<xjson::Document::Value>("version");
    const auto mcu = root_a.get<xjson::Document::Object>("mcu");
    const auto cpu = root_a.get<xjson::Document::Object>("cpu");
    const auto buses = root_a.get<xjson::Document::Array>("buses");

    if ((false == version || xjson::Document::Value::string != version.kind || 0u == version.length) || false == mcu || false == cpu || false == buses)
    {
        return false;
    }

    // mcu
    {
        const auto vendor = mcu.get<xjson::Document::Value>("vendor");
        const auto family = mcu.get<xjson::Document::Value>("family");
        const auto rm = mcu.get<xjson::Document::Value>("rm");

        if ((false == vendor || xjson::Document::Value::string != vendor.kind || 0u == vendor.length) ||
            (false == family || xjson::Document::Value::string != family.kind || 0u == family.length) ||
            (false == rm || xjson::Document::Value::string != rm.kind || 0u == rm.length))
        {
            return false;
        }
    }

    // cpu
    {
        const auto architecture = cpu.get<xjson::Document::Value>("architecture");
        const auto name = cpu.get<xjson::Document::Value>("name");
        const auto revision = cpu.get<xjson::Document::Value>("revision");
        const auto endian = cpu.get<xjson::Document::Value>("endian");

        if (false == architecture || false == name || false == revision || false == endian)
        {
            return false;
        }
    }

    // buses
    {
        for (std::size_t bus_index = 0u; bus_index < buses.elements_count; bus_index++)
        {
            const auto bus = buses.get<xjson::Document::Object>(bus_index);

            if (false == bus)
            {
                return false;
            }

            const auto name = bus.get<xjson::Document::Value>("name");
            const auto address = bus.get<xjson::Document::Value>("address");
            const auto peripherals = bus.get<xjson::Document::Array>("peripherals");

            if (false == name || false == address || false == peripherals)
            {
                return false;
            }

            // peripherals
            for (std::size_t peripheral_index = 0u; peripheral_index < peripherals.elements_count; peripheral_index++)
            {
                const auto peripheral = peripherals.get<xjson::Document::Object>(peripheral_index);

                const auto description = peripheral.get<xjson::Document::Value>("description");
                const auto instances = peripheral.get<xjson::Document::Array>("instances");
                const auto registers = peripheral.get<xjson::Document::Array>("registers");

                if (false == name || false == description || false == instances || 0u == instances || false == registers || 0u == registers.elements_count)
                {
                    return false;
                }

                for (std::size_t instance_index = 0u; instance_index < instances.elements_count; instance_index++)
                {
                    const auto instance = instances.get<xjson::Document::Object>(instance_index);

                    if (false == instance)
                    {
                        return false;
                    }

                    const auto name = instance.get<xjson::Document::Object>("name");
                    const auto offset = instance.get<xjson::Document::Value>("offset");
                    const auto variants = instance.get<xjson::Document::Array>("variants");
                    const auto pins = instance.get<xjson::Document::Array>("pins");

                    if (false == name || false == offset || false == variants || 0u == variants.elements_count)
                    {
                        return false;
                    }

                    if (true == pins)
                    {
                        if (0u == pins.elements_count)
                        {
                            return false;
                        }

                        for (std::size_t pin_index = 0u; pin_index < pins.elements_count; pin_index++)
                        {
                            const auto pin = pins.get<xjson::Document::Object>(pin_index);

                            if (false == pin)
                            {
                                return false;
                            }

                            const auto name = pin.get<xjson::Document::Object>("name");
                            const auto value = pin.get<xjson::Document::Value>("value");
                            const auto variants = pin.get<xjson::Document::Array>("variants");

                            if (false == name || false == value || false == variants || 0u == variants.elements_count)
                            {
                                return false;
                            }

                            // name
                            {
                                const auto def = name.get<xjson::Document::Value>("default");
                                const auto macro = name.get<xjson::Document::Value>("macro");

                                if (false == def || false == macro)
                                {
                                    return false;
                                }
                            }
                        }
                    }
                }

                for (std::size_t register_index = 0u; register_index < registers.elements_count; register_index++)
                {
                    const auto reg = registers.get<xjson::Document::Object>(register_index);

                    const auto name = reg.get<xjson::Document::Value>("name");
                    const auto description = reg.get<xjson::Document::Value>("description");
                    const auto fields = reg.get<xjson::Document::Object>("fields");

                    if (false == reg || false == name || false == description || false == fields)
                    {
                        return false;
                    }

                    // fields
                    {
                        const auto looped = fields.get<xjson::Document::Object>("looped");
                        const auto linear = fields.get<xjson::Document::Array>("linear");

                        if (false == looped || false == linear)
                        {
                            return false;
                        }

                        bool not_empty = 0u != looped.fields_count || 0u != linear.elements_count;

                        if (false == not_empty)
                        {
                            return false;
                        }

                        for (std::size_t linear_field_index = 0u; linear_field_index < linear.elements_count; linear_field_index++)
                        {
                            const auto linear_field = linear.get<xjson::Document::Object>(linear_field_index);

                            if (false == linear_field)
                            {
                                return false;
                            }

                            // field
                            {
                                const auto name = linear_field.get<xjson::Document::Object>("name");
                                const auto description = linear_field.get<xjson::Document::Value>("description");
                                const auto width = linear_field.get<xjson::Document::Value>("width");
                                const auto offset = linear_field.get<xjson::Document::Value>("offset");
                                const auto access = linear_field.get<xjson::Document::Value>("access");
                                const auto enums = linear_field.get<xjson::Document::Array>("enums");

                                if (false == name || false == description || false == width || false == offset || false == access)
                                {
                                    return false;
                                }

                                if (true == enums)
                                {
                                    for (std::size_t enum_index = 0u; enum_index < enums.elements_count; enum_index++)
                                    {
                                        const auto en = enums.get<xjson::Document::Object>(enum_index);

                                        if (false == en)
                                        {
                                            return false;
                                        }

                                        const auto name = en.get<xjson::Document::Object>("name");
                                        const auto description = en.get<xjson::Document::Value>("description");
                                        const auto value = en.get<xjson::Document::Value>("value");

                                        if (false == name || false == description || false == value)
                                        {
                                            return false;
                                        }

                                        // name
                                        {
                                            const auto default_ = name.get<xjson::Document::Value>("default");
                                            const auto macro = name.get<xjson::Document::Value>("macro");

                                            if (false == default_ || false == macro)
                                            {
                                                return false;
                                            }
                                        }
                                    }
                                }
                            }
                        }

                        if (0u != looped.fields_count)
                        {
                            const auto width = looped.get<xjson::Document::Value>("width");
                            const auto offset = looped.get<xjson::Document::Value>("offset");
                            const auto count = looped.get<xjson::Document::Value>("count");
                            const auto access = looped.get<xjson::Document::Value>("access");
                            const auto enums = looped.get<xjson::Document::Array>("enums");

                            if (false == width || false == offset || false == count || false == access || false == enums)
                            {
                                return false;
                            }

                            for (std::size_t enum_index = 0u; enum_index < enums.elements_count; enum_index++)
                            {
                                const auto en = enums.get<xjson::Document::Object>(enum_index);

                                if (false == en)
                                {
                                    return false;
                                }

                                // enum
                                {
                                    const auto name = en.get<xjson::Document::Object>("name");
                                    const auto description = en.get<xjson::Document::Value>("description");
                                    const auto value = en.get<xjson::Document::Value>("value");

                                    if (false == name || false == description || false == value)
                                    {
                                        return false;
                                    }

                                    // name
                                    {
                                        const auto default_ = name.get<xjson::Document::Value>("default");
                                        const auto macro = name.get<xjson::Document::Value>("macro");

                                        if (false == default_ || false == macro)
                                        {
                                            return false;
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    return true;
}
bool validate_format_file(const xjson::Document::Object& root_a)
{
    const auto kind = root_a.get<xjson::Document::Value>("kind");
    const auto executable = root_a.get<xjson::Document::Value>("executable");
    const auto config = root_a.get<xjson::Document::Value>("config");

    if ((false == kind || xjson::Document::Value::string != kind.string || 0u == kind.length) ||
        (false == executable || xjson::Document::Value::string != executable.string || 0u == executable.length) ||
        (false == config || xjson::Document::Value::string != config.string || 0u == config.length))
    {
        return false;
    }

    return true;
}

int main(int argc, char* argv[])
{
    utils::CLIArgs cli_args(argc, argv);

    const auto udd_file_name = 1u == cli_args.get("udd").size() ? cli_args.get("udd")[0] : "";
    const auto format_file_name = 1u == cli_args.get("format").size() ? cli_args.get("format")[0] : "";

    if (true == udd_file_name.empty())
    {
        return -1;
    }

    const auto udd_file_data = read_file(udd_file_name.data());

    if (true == udd_file_data.empty())
    {
        return -1;
    }

    const auto json_document = xjson::Document({ udd_file_data.data(), udd_file_data.size() });

    if (false == json_document.is_valid())
    {
        return -1;
    }

    if (false == validate_uud_file(json_document.get_root<xjson::Document::Object>()))
    {
        return -1;
    }

    UniversalDeviceDescriptor udd;

    const auto json_root = json_document.get_root<xjson::Document::Object>();

    udd.version = json_root.get<xjson::Document::Value>("version");
    udd.cpu = UniversalDeviceDescriptor::CPU { json_root.get<xjson::Document::Object>("cpu") };
    udd.mcu = UniversalDeviceDescriptor::MCU { json_root.get<xjson::Document::Object>("mcu") };

    const auto buses_node = json_root.get<xjson::Document::Array>("buses");

    for (std::size_t bus_index = 0u; bus_index < buses_node.elements_count; bus_index++)
    {
        const auto bus_node = buses_node.get<xjson::Document::Object>(bus_index);
        const auto peripherals_node = bus_node.get<xjson::Document::Array>("peripherals");

        UniversalDeviceDescriptor::Bus bus(bus_node);

        for (std::size_t peripheral_index = 0u; peripheral_index < peripherals_node.elements_count; peripheral_index++)
        {
            const auto peripheral_node = peripherals_node.get<xjson::Document::Object>(peripheral_index);
            const auto instances_node = peripheral_node.get<xjson::Document::Array>("instances");
            const auto registers_node = peripheral_node.get<xjson::Document::Array>("registers");

            UniversalDeviceDescriptor::Bus::Peripheral peripheral(peripheral_node);

            for (std::size_t instance_index = 0u; instance_index < instances_node.elements_count; instance_index++)
            {
                const auto instance_node = instances_node.get<xjson::Document::Object>(instance_index);
                const auto variants_node = instance_node.get<xjson::Document::Array>("variants");
                const auto pins_node = instance_node.get<xjson::Document::Array>("pins");

                UniversalDeviceDescriptor::Bus::Peripheral::Instance instance(instance_node);

                for (std::size_t variant_index = 0u; variant_index < variants_node.elements_count; variant_index++)
                {
                    instance.variants.push_back(variants_node.get<xjson::Document::Value>(variant_index));
                }

                for (std::size_t pin_index = 0u; pin_index < pins_node.elements_count; pin_index++)
                {
                    const auto pin_node = pins_node.get<xjson::Document::Object>(pin_index);
                    const auto variants_node = pin_node.get<xjson::Document::Array>("variants");

                    UniversalDeviceDescriptor::Bus::Peripheral::Instance::Pin pin(pin_node);

                    for (std::size_t variant_index = 0u; variant_index < variants_node.elements_count; variant_index++)
                    {
                        pin.variants.emplace_back(variants_node.get<xjson::Document::Value>(variant_index));
                    }

                    instance.pins.emplace_back(pin);
                }

                peripheral.instances.emplace_back(instance);
            }

            for (std::size_t register_index = 0u; register_index < registers_node.elements_count; register_index++)
            {
                const auto register_node = registers_node.get<xjson::Document::Object>(register_index);
                const auto fields_node = register_node.get<xjson::Document::Object>("fields");

                UniversalDeviceDescriptor::Bus::Peripheral::Register reg(register_node);

                const auto linear_fields_node = fields_node.get<xjson::Document::Array>("linear");
                const auto looped_field_node = fields_node.get<xjson::Document::Object>("looped");

                for (std::size_t linear_field_index = 0u; linear_field_index < linear_fields_node.elements_count; linear_field_index++)
                {
                    const auto linear_field_node = linear_fields_node.get<xjson::Document::Object>(linear_field_index);

                    UniversalDeviceDescriptor::Bus::Peripheral::Register::Field field(linear_field_node);

                    const auto enums_node = linear_field_node.get<xjson::Document::Array>("enums");

                    for (std::size_t enum_index = 0u; enum_index < enums_node.elements_count; enum_index++)
                    {
                        const auto enum_node = enums_node.get<xjson::Document::Object>(enum_index);

                        UniversalDeviceDescriptor::Bus::Peripheral::Register::Field::Enum en(enum_node);
                        field.enums.emplace_back(en);
                    }

                    if ("ro" == field.access)
                    {
                        if (true == field.enums.empty() && 1u == field.width)
                        {
                            reg.linear.ro.flags.push_back(field);
                        }
                        else if (true == field.enums.empty() && field.width > 1u)
                        {
                            reg.linear.ro.bitfields.push_back(field);
                        }
                        else if (false == field.enums.empty())
                        {
                            reg.linear.ro.enums.push_back(field);
                        }
                    }
                    if ("wo" == field.access)
                    {
                        if (true == field.enums.empty() && 1u == field.width)
                        {
                            reg.linear.wo.flags.push_back(field);
                        }
                        else if (true == field.enums.empty() && field.width > 1u)
                        {
                            reg.linear.wo.bitfields.push_back(field);
                        }
                        else if (false == field.enums.empty())
                        {
                            reg.linear.wo.enums.push_back(field);
                        }
                    }
                    if ("rw" == field.access)
                    {
                        if (true == field.enums.empty() && 1u == field.width)
                        {
                            reg.linear.rw.flags.push_back(field);
                        }
                        else if (true == field.enums.empty() && field.width > 1u)
                        {
                            reg.linear.rw.bitfields.push_back(field);
                        }
                        else if (false == field.enums.empty())
                        {
                            reg.linear.rw.enums.push_back(field);
                        }
                    }
                }

                if (looped_field_node.fields_count > 0u)
                {
                    const auto enums_node = looped_field_node.get<xjson::Document::Array>("enums");

                    UniversalDeviceDescriptor::Bus::Peripheral::Register::Looped looped_register(looped_field_node);

                    for (std::size_t enum_index = 0u; enum_index < enums_node.elements_count; enum_index++)
                    {
                        const auto enum_node = enums_node.get<xjson::Document::Object>(enum_index);

                        UniversalDeviceDescriptor::Bus::Peripheral::Register::Field::Enum en(enum_node);
                        looped_register.enums.emplace_back(en);
                    }

                    reg.looped = looped_register;
                }

                peripheral.registers.emplace_back(reg);
            }

            std::size_t looped_registers_count = 0u;
            for (const auto& reg : peripheral.registers)
            {
                if (0u != reg.looped.count)
                {
                    looped_registers_count++;
                }
            }

            peripheral.indexed = looped_registers_count == peripheral.registers.size();
            bus.peripherals.emplace_back(peripheral);
        }

        udd.buses.emplace_back(bus);
    }

    // generating hpp file
    char hpp_file_name[_MAX_PATH] = { 0 };
    *std::format_to(hpp_file_name, "{}.hpp", udd_file_name.substr(0, udd_file_name.find(".json"))) = '\0';

    FILE* p_file = nullptr;
    errno_t ret = fopen_s(&p_file, hpp_file_name, "wb");

    if (0 != ret)
    {
        return -1;
    }

    const auto now = std::chrono::floor<std::chrono::seconds>(std::chrono::system_clock::now());
    const auto local_time = std::chrono::current_zone()->to_local(now);
    const auto peripherial_namespace =
        std::format("xmcu::soc::{}::{}::{}::{}::{}", udd.mcu.vendor, udd.cpu.architecture, udd.cpu.name, udd.mcu.family, udd.mcu.rm);

    std::vector<HPPPeripheral> hpp_peripherals;

    std::println(p_file, "#pragma once\n");
    std::println(p_file, "{}", r::eula);
    std::println(p_file, "// Generation date: {}", local_time);
    std::println(p_file, "// Generator version: {}.{}.{}", generator_version.major, generator_version.minor, generator_version.path);
    std::println(p_file, "// UDD version: {}\n", udd.version);

    std::println(p_file, "// std");
    std::println(p_file, "#include <cstdint>");
    std::println(p_file, "#include <type_traits>\n");
    std::println(p_file, "namespace {} {{\n", peripherial_namespace);
    std::println(p_file, "{}", r::non_constructible_class);
    std::println(p_file, "{}", r::bit_functions);
    std::println(p_file, "}}\n");
    std::println(p_file, "namespace {} {{\n", peripherial_namespace); // namespace begin

    auto get_internal_storage_type = [](std::size_t width_a) -> std::string_view {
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
    };

    enum Access : std::uint32_t
    {
        read = 0x1u,
        write = 0x2u
    };

    auto write_ = [get_internal_storage_type](const UniversalDeviceDescriptor::Bus::Peripheral::Register::Linear::Fields& fields_a,
                                              std::string_view register_name_a,
                                              std::uint32_t acccess_a,
                                              std::uint32_t register_width_a,
                                              FILE* p_file_a) {
        std::string_view access_string[] = { "", "RO", "WO", "RW" };

        if (false == fields_a.flags.empty() || false == fields_a.bitfields.empty() || false == fields_a.enums.empty())
        {
            if (register_width_a <= 4u)
            {
                std::println(p_file_a, "enum class {0}Data : {1};", access_string[acccess_a], get_internal_storage_type(register_width_a));
            }
        }

        // flags
        if (false == fields_a.flags.empty())
        {
            std::println(p_file_a, "enum class {0}Flag : {1}", access_string[acccess_a], get_internal_storage_type(register_width_a));
            std::println(p_file_a, "{{");
            for (const auto& flag : fields_a.flags)
            {
                std::println(p_file_a,
                             "{0} = 1u << {1}u{2} // {3} ({4})",
                             flag.name.default_,
                             flag.offset,
                             &flag != &(fields_a.flags.back()) ? "," : "",
                             flag.description,
                             access_string[acccess_a]);
            }
            std::println(p_file_a, "}};");

            if (Access::read != acccess_a)
            {
                std::println(p_file_a, "{0}& operator = ({1}Flag data_a)", register_name_a, access_string[acccess_a]);
                std::println(p_file_a, "{{");
                if (register_width_a <= 4u)
                {
                    std::println(p_file_a,
                                 "this->data = static_cast<Data>((static_cast<{0}>(this->data) & ~write_mask) | static_cast<{0}>(data_a));",
                                 get_internal_storage_type(register_width_a));
                }
                else
                {
                    std::println(p_file_a, "// TODO: implementation");
                }
                std::println(p_file_a, "return *this;");
                std::println(p_file_a, "}}");
            }
        }

        // enums
        if (false == fields_a.enums.empty())
        {
            for (const auto& en : fields_a.enums)
            {
                std::println(p_file_a, "enum class {0} : {1}", en.name.default_, get_internal_storage_type(register_width_a));
                std::println(p_file_a, "{{");
                for (const auto& flag : en.enums)
                {
                    std::println(p_file_a, "{0} = {1}u{2} // {3}", flag.name.default_, flag.value, &flag != &(en.enums.back()) ? "," : "", flag.description);
                }
                std::println(p_file_a, "}};");
            }

            if (Access::read != acccess_a)
            {
                for (const auto& en : fields_a.enums)
                {
                    std::println(p_file_a, "{0}& operator = ({1} data_a)", register_name_a, en.name.default_);
                    std::println(p_file_a, "{{");
                    if (register_width_a <= 4u)
                    {
                        std::println(p_file_a,
                                     "this->data = static_cast<Data>((static_cast<{0}>(this->data) & ~write_mask) | static_cast<{0}>(data_a));",
                                     get_internal_storage_type(register_width_a));
                    }
                    else
                    {
                        std::println(p_file_a, "// TODO: implementation");
                    }
                    std::println(p_file_a, "return *this;");
                    std::println(p_file_a, "}}");
                }
            }
        }

        // bitfields
        if (false == fields_a.bitfields.empty())
        {
            for (const auto& bitfield : fields_a.bitfields)
            {
                std::println(p_file_a, "struct {0}", bitfield.name.default_);
                std::println(p_file_a, "{{");
                if (Access::read != acccess_a)
                {
                    std::println(p_file_a, "{0}({1} data_a)", bitfield.name.default_, get_internal_storage_type(register_width_a));
                    if (register_width_a <= 4u)
                    {
                        std::println(p_file_a,
                                     ": data(static_cast<{0}Data>((data_a & {2}u) << {1}u))",
                                     access_string[acccess_a],
                                     bitfield.offset,
                                     get_bitmask(bitfield.width));
                    }
                    else
                    {
                        std::println(p_file_a, "// TODO: implementation");
                    }

                    std::println(p_file_a, "{{");
                    std::println(p_file_a, "}}");
                }
                std::println(p_file_a, "operator {0}Data() const", access_string[acccess_a]);
                std::println(p_file_a, "{{");
                if (register_width_a <= 4u)
                {
                    std::println(p_file_a, "return this->data;");
                }
                else
                {
                    std::println(p_file_a, "// TODO: implementation");
                }
                std::println(p_file_a, "}}");
                std::println(p_file_a, "private:");
                std::println(p_file_a, "{0}Data data;", access_string[acccess_a]);
                std::println(p_file_a, "}};");
            }

            if (Access::read != acccess_a)
            {
                for (const auto& bitfield : fields_a.bitfields)
                {
                    std::println(p_file_a, "{0}& operator = ({1} data_a)", register_name_a, bitfield.name.default_);
                    std::println(p_file_a, "{{");
                    if (register_width_a <= 4u)
                    {
                        std::println(p_file_a,
                                     "this->data = static_cast<Data>((static_cast<{0}>(this->data) & ~write_mask) | "
                                     "static_cast<{0}>(static_cast<{1}Data>(data_a)));",
                                     get_internal_storage_type(register_width_a),
                                     access_string[acccess_a]);
                    }
                    else
                    {
                        std::println(p_file_a, "// TODO: implementation");
                    }
                    std::println(p_file_a, "return *this;");
                    std::println(p_file_a, "}}");
                }
            }
        }

        if (false == fields_a.flags.empty())
        {
            std::println(p_file_a, "using enum {0}Flag;", access_string[acccess_a]);
        }
    };
    auto get_mask = [](const UniversalDeviceDescriptor::Bus::Peripheral::Register::Linear::Fields& fields_a) -> std::uint32_t {
        std::uint32_t ret = 0x0u;

        for (const auto& field : fields_a.flags)
        {
            ret = ret | (1u << field.offset);
        }
        for (const auto& field : fields_a.enums)
        {
            for (const auto& en : field.enums)
            {
                ret = ret | (en.value << field.offset);
            }
        }
        for (const auto& field : fields_a.bitfields)
        {
            ret = ret | (get_bitmask(field.width) << field.offset);
        }

        return ret;
    };

    for (const auto& bus : udd.buses)
    {
        for (const auto& peripheral : bus.peripherals)
        {
            std::println(p_file, "// {0}", peripheral.description);
            std::println(p_file, "struct {0} : private non_constructible", peripheral.name); // register begin
            std::println(p_file, "{{");

            for (const auto& instance : peripheral.instances)
            {
                std::print(p_file, "#if defined ");
                for (const auto& variant : instance.variants)
                {
                    std::print(p_file, "{0} {1} ", variant, &variant != &(instance.variants.back()) ? "||" : "\n");
                }

                if (true == instance.pins.empty())
                {
                    std::println(p_file, "enum class {0} : std::uint32_t;", instance.name.default_);
                }
                else
                {
                    std::println(p_file, "enum class {0} : std::uint32_t", instance.name.default_);
                    std::println(p_file, "{{");
                    for (const auto& pin : instance.pins)
                    {
                        std::print(p_file, "#if defined ");
                        for (const auto& variant : pin.variants)
                        {
                            std::print(p_file, "{0} {1} ", variant, &variant != &(pin.variants.back()) ? "||" : "\n");
                        }

                        std::println(p_file, "{} = {}u{}", pin.name.default_, pin.value, &pin != &(instance.pins.back()) ? "," : "");

                        std::println(p_file, "#endif");
                    }
                    std::println(p_file, "}};");
                }

                std::println(p_file, "#endif");
            }

            for (const auto& reg : peripheral.registers)
            {
                std::println(p_file, "// {0}", reg.description);
                std::println(p_file, "struct {0}", reg.name);
                std::println(p_file, "{{");

                if (reg.width <= 4u)
                {
                    std::println(p_file, "enum class Data : {0};", get_internal_storage_type(reg.width));
                }
                else
                {
                    // combined register
                    std::println(p_file, "struct Data");
                    std::println(p_file, "{{");
                    for (std::size_t i = 0; i < reg.width; i += 4)
                    {
                        std::println(p_file, "volatile std::uint32_t r{0};", i / 4u);
                    }
                    std::println(p_file, "}};");
                }

                // looped register only
                if (0u != reg.looped.count)
                {
                    if (reg.width <= 4u)
                    {
                        std::println(p_file, "enum class {0}Data : {1};", to_upper(reg.looped.access), get_internal_storage_type(reg.width));
                    }
                    else
                    {
                        std::println(p_file, "struct {0}Data", to_upper(reg.looped.access));
                        std::println(p_file, "{{");
                        for (std::size_t i = 0; i < reg.width; i += 4)
                        {
                            std::println(p_file, "volatile std::uint32_t r{0};", i / 4u);
                        }
                        std::println(p_file, "}};");
                    }
                    std::println(p_file, "enum class {0}LoopedFlags : {1}", to_upper(reg.looped.access), get_internal_storage_type(reg.width));
                    std::println(p_file, "{{");
                    for (const auto& en : reg.looped.enums)
                    {
                        std::println(p_file, "{0} = {1}{2} // {3}", en.name.default_, en.value, &en != &(reg.looped.enums.back()) ? "," : "", en.description);
                    }
                    std::println(p_file, "}};");
                    std::println(p_file, "using enum {0}LoopedFlags;", to_upper(reg.looped.access));
                }

                std::uint32_t read_mask = 0x0u;
                std::uint32_t write_mask = 0x0u;

                // read only linear fields
                if (false == reg.linear.ro.is_empty())
                {
                    std::println(p_file, "// read only");
                    write_(reg.linear.ro, reg.name, Access::read, reg.width, p_file);

                    if (false == reg.linear.wo.is_empty() || false == reg.linear.rw.is_empty())
                    {
                        std::print(p_file, "\n");
                    }

                    read_mask = read_mask | get_mask(reg.linear.wo);
                }
                // write only linear fields
                if (false == reg.linear.wo.is_empty())
                {
                    std::println(p_file, "// write only");
                    write_(reg.linear.wo, reg.name, Access::write, reg.width, p_file);

                    if (false == reg.linear.rw.is_empty())
                    {
                        std::print(p_file, "\n");
                    }

                    write_mask = write_mask | get_mask(reg.linear.wo);

                    std::println(p_file, "{0}& operator = (WOData data_a)", reg.name);
                    std::println(p_file, "{{");
                    if (reg.width <= 4u)
                    {
                        std::println(p_file,
                                     "this->data = static_cast<Data>((static_cast<{0}>(this->data) & ~write_mask) | static_cast<{0}>(data_a));",
                                     get_internal_storage_type(reg.width));
                        std::println(p_file, "return *this;");
                    }
                    std::println(p_file, "}}");
                }
                // read write linear fields
                if (false == reg.linear.rw.is_empty())
                {
                    std::println(p_file, "// read write");
                    write_(reg.linear.rw, reg.name, Access::read | Access::write, reg.width, p_file);

                    read_mask = read_mask | get_mask(reg.linear.rw);
                    write_mask = write_mask | get_mask(reg.linear.rw);

                    std::println(p_file, "{0}& operator = (RWData data_a)", reg.name);
                    std::println(p_file, "{{");
                    if (reg.width <= 4u)
                    {
                        std::println(p_file,
                                     "this->data = static_cast<Data>((static_cast<{0}>(this->data) & ~write_mask) | static_cast<{0}>(data_a));",
                                     get_internal_storage_type(reg.width));
                        std::println(p_file, "return *this;");
                    }
                    std::println(p_file, "}}");
                }

                if (0x0u != read_mask || 0x0u != write_mask)
                {
                    std::print(p_file, "\n");

                    if (0x0u != read_mask)
                    {
                        std::println(p_file, "static constexpr {0} read_mask = 0x{1:X}u;", get_internal_storage_type(reg.width), read_mask);
                    }
                    if (0x0u != write_mask)
                    {
                        std::println(p_file, "static constexpr {0} write_mask = 0x{1:X}u;", get_internal_storage_type(reg.width), write_mask);
                    }

                    std::print(p_file, "\n");
                }

                if (false == reg.linear.ro.is_empty() || "ro" == reg.looped.access)
                {
                    std::println(p_file, "template<typename T> static constexpr bool is_ro_field_v = false;");
                }
                if (false == reg.linear.wo.is_empty() || "wo" == reg.looped.access)
                {
                    std::println(p_file, "template<typename T> static constexpr bool is_wo_field_v = false;");
                }
                if (false == reg.linear.rw.is_empty() || "rw" == reg.looped.access)
                {
                    std::println(p_file, "template<typename T> static constexpr bool is_rw_field_v = false;");
                }

                std::println(p_file, "private:");
                std::println(p_file, "{0} Data data;\n", reg.width <= 4u ? "volatile" : "");
                std::println(p_file, "}};"); // register end
            }

            if (true == peripheral.indexed)
            {
            }
            else
            {
            }

            std::print(p_file, "\n");
            std::println(p_file, "struct Peripheral");
            std::println(p_file, "{{");
            for (const auto& reg : peripheral.registers)
            {
                std::println(p_file, "{0} {1}; // {2}", reg.name, to_lower(reg.name), reg.description);
            }
            std::println(p_file, "}};");

            std::println(p_file, "}};\n");
        }
    }

    std::print(p_file, "}}\n\n"); // namespace end

    for (const auto& bus : udd.buses)
    {
        for (const auto& peripheral : bus.peripherals)
        {
            for (const auto& reg : peripheral.registers)
            {
                // write only
                if (false == reg.linear.wo.is_empty() || "wo" == reg.looped.access)
                {
                    std::println(p_file,
                                 "template<typename Field> concept {0}_{1}_WOField = {2}::{0}::{1}::is_wo_field_v<Field>;",
                                 peripheral.name,
                                 reg.name,
                                 peripherial_namespace);

                    std::println(p_file,
                                 "template<> constexpr bool {0}::{1}::{2}::is_wo_field_v<{0}::{1}::{2}::WOData> = true;",
                                 peripherial_namespace,
                                 peripheral.name,
                                 reg.name);

                    if (false == reg.linear.wo.flags.empty())
                    {
                        std::println(p_file,
                                     "template<> constexpr bool {0}::{1}::{2}::is_wo_field_v<{0}::{1}::{2}::WOFlag> = true;",
                                     peripherial_namespace,
                                     peripheral.name,
                                     reg.name);
                    }
                    if (false == reg.linear.wo.enums.empty())
                    {
                        for (const auto& en : reg.linear.wo.enums)
                        {
                            std::println(p_file,
                                         "template<> constexpr bool {0}::{1}::{2}::is_wo_field_v<{0}::{1}::{2}::{3}> = true;",
                                         peripherial_namespace,
                                         peripheral.name,
                                         reg.name,
                                         en.name.default_);
                        }
                    }

                    std::println(p_file,
                                 "inline {3} auto operator | ({0}::{1}::{2}::WOData left_a, {0}::{1}::{2}::WOData right_a)",
                                 peripherial_namespace,
                                 peripheral.name,
                                 reg.name,
                                 reg.width <= 4u ? "constexpr" : "");
                    std::println(p_file, "{{");
                    if (reg.width <= 4u)
                    {
                        std::println(p_file,
                                     "return static_cast<{0}::{1}::{2}::WOData>(static_cast<{3}>(left_a) | static_cast<{3}>(right_a));",
                                     peripherial_namespace,
                                     peripheral.name,
                                     reg.name,
                                     get_internal_storage_type(reg.width));
                    }
                    else
                    {
                        std::println(p_file, "// TODO: implementation");
                    }
                    std::println(p_file, "}}");
                }

                // read only
                if (false == reg.linear.ro.is_empty() || "ro" == reg.looped.access)
                {
                    std::println(p_file,
                                 "template<typename Field> concept {0}_{1}_ROField = {2}::{0}::{1}::is_ro_field_v<Field>;",
                                 peripheral.name,
                                 reg.name,
                                 peripherial_namespace);

                    std::println(p_file,
                                 "template<> constexpr bool {0}::{1}::{2}::is_ro_field_v<{0}::{1}::{2}::ROData> = true;",
                                 peripherial_namespace,
                                 peripheral.name,
                                 reg.name);

                    if (false == reg.linear.ro.flags.empty())
                    {
                        std::println(p_file,
                                     "template<> constexpr bool {0}::{1}::{2}::is_ro_field_v<{0}::{1}::{2}::ROFlag> = true;",
                                     peripherial_namespace,
                                     peripheral.name,
                                     reg.name);
                    }
                    if (false == reg.linear.ro.enums.empty())
                    {
                        for (const auto& en : reg.linear.ro.enums)
                        {
                            std::println(p_file,
                                         "template<> constexpr bool {0}::{1}::{2}::is_ro_field_v<{0}::{1}::{2}::{3}> = true;",
                                         peripherial_namespace,
                                         peripheral.name,
                                         reg.name,
                                         en.name.default_);
                        }
                    }

                    std::println(p_file,
                                 "inline {3} auto operator | ({0}::{1}::{2}::ROData left_a, {0}::{1}::{2}::ROData right_a)",
                                 peripherial_namespace,
                                 peripheral.name,
                                 reg.name,
                                 reg.width <= 4u ? "constexpr" : "");
                    std::println(p_file, "{{");
                    if (reg.width <= 4u)
                    {
                        std::println(p_file,
                                     "return static_cast<{0}::{1}::{2}::ROData>(static_cast<{3}>(left_a) | static_cast<{3}>(right_a));",
                                     peripherial_namespace,
                                     peripheral.name,
                                     reg.name,
                                     get_internal_storage_type(reg.width));
                    }
                    else
                    {
                        std::println(p_file, "// TODO: implementation");
                    }
                    std::println(p_file, "}}");
                }

                // read write
                if (false == reg.linear.rw.is_empty() || "rw" == reg.looped.access)
                {
                    std::println(p_file,
                                 "template<typename Field> concept {0}_{1}_RWField = {2}::{0}::{1}::is_rw_field_v<Field>;",
                                 peripheral.name,
                                 reg.name,
                                 peripherial_namespace);

                    std::println(p_file,
                                 "template<> constexpr bool {0}::{1}::{2}::is_rw_field_v<{0}::{1}::{2}::RWData> = true;",
                                 peripherial_namespace,
                                 peripheral.name,
                                 reg.name);

                    if (false == reg.linear.rw.flags.empty())
                    {
                        std::println(p_file,
                                     "template<> constexpr bool {0}::{1}::{2}::is_rw_field_v<{0}::{1}::{2}::RWFlag> = true;",
                                     peripherial_namespace,
                                     peripheral.name,
                                     reg.name);
                    }
                    if (false == reg.linear.rw.enums.empty())
                    {
                        for (const auto& en : reg.linear.rw.enums)
                        {
                            std::println(p_file,
                                         "template<> constexpr bool {0}::{1}::{2}::is_rw_field_v<{0}::{1}::{2}::{3}> = true;",
                                         peripherial_namespace,
                                         peripheral.name,
                                         reg.name,
                                         en.name.default_);
                        }
                    }

                    // operators
                    std::println(p_file,
                                 "inline {3} auto operator | ({0}::{1}::{2}::RWData left_a, {0}::{1}::{2}::RWData right_a)",
                                 peripherial_namespace,
                                 peripheral.name,
                                 reg.name,
                                 reg.width <= 4u ? "constexpr" : "");
                    std::println(p_file, "{{");
                    if (reg.width <= 4u)
                    {
                        std::println(p_file,
                                     "return static_cast<{0}::{1}::{2}::RWData>(static_cast<{3}>(left_a) | static_cast<{3}>(right_a));",
                                     peripherial_namespace,
                                     peripheral.name,
                                     reg.name,
                                     get_internal_storage_type(reg.width));
                    }
                    else
                    {
                        std::println(p_file, "// TODO: implementation");
                    }
                    std::println(p_file, "}}");

                    std::println(p_file,
                                 "inline {3} auto operator & ({0}::{1}::{2}::RWData left_a, {0}::{1}::{2}::RWData right_a)",
                                 peripherial_namespace,
                                 peripheral.name,
                                 reg.name,
                                 reg.width <= 4u ? "constexpr" : "");
                    std::println(p_file, "{{");
                    if (reg.width <= 4u)
                    {
                        std::println(p_file,
                                     "return static_cast<{0}::{1}::{2}::RWData>(static_cast<{3}>(left_a) & static_cast<{3}>(right_a));",
                                     peripherial_namespace,
                                     peripheral.name,
                                     reg.name,
                                     get_internal_storage_type(reg.width));
                    }
                    else
                    {
                        std::println(p_file, "// TODO: implementation");
                    }
                    std::println(p_file, "}}");

                    std::println(p_file,
                                 "template<{0}_{1}_RWField Left, {0}_{1}_RWField Right> requires(false == std::is_same_v<Left, Right>) inline {2} auto "
                                 "operator == (Left left_a, Right right_a)",
                                 peripheral.name,
                                 reg.name,
                                 reg.width <= 4u ? "constexpr" : "");
                    std::println(p_file, "{{");
                    if (reg.width <= 4u)
                    {
                        std::println(p_file, "return static_cast<{0}>(left_a) == static_cast<{0}>(right_a);", get_internal_storage_type(reg.width));
                    }
                    else
                    {
                        std::println(p_file, "// TODO: implementation");
                    }
                    std::println(p_file, "}}");
                    std::println(p_file,
                                 "template<{0}_{1}_RWField Left, {0}_{1}_RWField Right> requires(false == std::is_same_v<Left, Right>) inline {2} auto "
                                 "operator != (Left left_a, Right right_a)",
                                 peripheral.name,
                                 reg.name,
                                 reg.width <= 4u ? "constexpr" : "");
                    std::println(p_file, "{{");
                    if (reg.width <= 4u)
                    {
                        std::println(p_file, "return static_cast<{0}>(left_a) != static_cast<{0}>(right_a);", get_internal_storage_type(reg.width));
                    }
                    else
                    {
                        std::println(p_file, "// TODO: implementation");
                    }
                    std::println(p_file, "}}");

                    std::println(p_file,
                                 "template<{0}_{1}_RWField Left, {0}_{1}_RWField Right> inline {2} auto operator | (Left left_a, Right right_a)",
                                 peripheral.name,
                                 reg.name,
                                 reg.width <= 4u ? "constexpr" : "");
                    std::println(p_file, "{{");
                    std::println(p_file, "const auto l = static_cast<{0}::{1}::{2}::RWData>(left_a);", peripherial_namespace, peripheral.name, reg.name);
                    std::println(p_file, "const auto r = static_cast<{0}::{1}::{2}::RWData>(right_a);", peripherial_namespace, peripheral.name, reg.name);
                    std::println(p_file, "return l | r;");
                    std::println(p_file, "}}");

                    std::println(p_file,
                                 "template<{0}_{1}_RWField Left, {0}_{1}_RWField Right> inline {2} auto operator & (Left left_a, Right right_a)",
                                 peripheral.name,
                                 reg.name,
                                 reg.width <= 4u ? "constexpr" : "");
                    std::println(p_file, "{{");
                    std::println(p_file, "const auto l = static_cast<{0}::{1}::{2}::RWData>(left_a);", peripherial_namespace, peripheral.name, reg.name);
                    std::println(p_file, "const auto r = static_cast<{0}::{1}::{2}::RWData>(right_a);", peripherial_namespace, peripheral.name, reg.name);
                    std::println(p_file, "return l & r;");
                    std::println(p_file, "}}");
                }

                // mixed operators
                if ((false == reg.linear.ro.is_empty() || "ro" == reg.looped.access) && (false == reg.linear.rw.is_empty() || "rw" == reg.looped.access))
                {
                    std::println(p_file, "// mixed operators (ro / rw)");
                    std::println(p_file,
                                 "inline {3} auto operator | ({0}::{1}::{2}::ROData left_a, {0}::{1}::{2}::RWData right_a)",
                                 peripherial_namespace,
                                 peripheral.name,
                                 reg.name,
                                 reg.width <= 4u ? "constexpr" : "");
                    std::println(p_file, "{{");
                    if (reg.width <= 4u)
                    {
                        std::println(p_file,
                                     "return static_cast<{0}::{1}::{2}::ROData>(static_cast<{3}>(left_a) | static_cast<{3}>(right_a));",
                                     peripherial_namespace,
                                     peripheral.name,
                                     reg.name,
                                     get_internal_storage_type(reg.width));
                    }
                    else
                    {
                        std::println(p_file, "// TODO: implementation");
                    }
                    std::println(p_file, "}}");
                    std::println(p_file,
                                 "inline {3} auto operator | ({0}::{1}::{2}::RWData left_a, {0}::{1}::{2}::ROData right_a)",
                                 peripherial_namespace,
                                 peripheral.name,
                                 reg.name,
                                 reg.width <= 4u ? "constexpr" : "");
                    std::println(p_file, "{{");
                    if (reg.width <= 4u)
                    {
                        std::println(p_file,
                                     "return static_cast<{0}::{1}::{2}::ROData>(static_cast<{3}>(left_a) | static_cast<{3}>(right_a));",
                                     peripherial_namespace,
                                     peripheral.name,
                                     reg.name,
                                     get_internal_storage_type(reg.width));
                    }
                    else
                    {
                        std::println(p_file, "// TODO: implementation");
                    }
                    std::println(p_file, "}}");

                    std::println(p_file,
                                 "inline {3} auto operator & ({0}::{1}::{2}::ROData left_a, {0}::{1}::{2}::RWData right_a)",
                                 peripherial_namespace,
                                 peripheral.name,
                                 reg.name,
                                 reg.width <= 4u ? "constexpr" : "");
                    std::println(p_file, "{{");
                    if (reg.width <= 4u)
                    {
                        std::println(p_file,
                                     "return static_cast<{0}::{1}::{2}::ROData>(static_cast<{3}>(left_a) & static_cast<{3}>(right_a));",
                                     peripherial_namespace,
                                     peripheral.name,
                                     reg.name,
                                     get_internal_storage_type(reg.width));
                    }
                    else
                    {
                        std::println(p_file, "// TODO: implementation");
                    }
                    std::println(p_file, "}}");
                    std::println(p_file,
                                 "inline {3} auto operator & ({0}::{1}::{2}::RWData left_a, {0}::{1}::{2}::ROData right_a)",
                                 peripherial_namespace,
                                 peripheral.name,
                                 reg.name,
                                 reg.width <= 4u ? "constexpr" : "");
                    std::println(p_file, "{{");
                    if (reg.width <= 4u)
                    {
                        std::println(p_file,
                                     "return static_cast<{0}::{1}::{2}::ROData>(static_cast<{3}>(left_a) & static_cast<{3}>(right_a));",
                                     peripherial_namespace,
                                     peripheral.name,
                                     reg.name,
                                     get_internal_storage_type(reg.width));
                    }
                    else
                    {
                        std::println(p_file, "// TODO: implementation");
                    }
                    std::println(p_file, "}}");

                    std::println(p_file,
                                 "template<{0}_{1}_ROField Left, {0}_{1}_RWField Right> inline {2} auto operator | (Left left_a, Right right_a)",
                                 peripheral.name,
                                 reg.name,
                                 reg.width <= 4u ? "constexpr" : "");
                    std::println(p_file, "{{");
                    std::println(p_file, "const auto l = static_cast<{0}::{1}::{2}::ROData>(left_a);", peripherial_namespace, peripheral.name, reg.name);
                    std::println(p_file, "const auto r = static_cast<{0}::{1}::{2}::RWData>(right_a);", peripherial_namespace, peripheral.name, reg.name);
                    std::println(p_file, "return l | r;");
                    std::println(p_file, "}}");
                    std::println(p_file,
                                 "template<{0}_{1}_RWField Left, {0}_{1}_ROField Right> inline {2} auto operator | (Left left_a, Right right_a)",
                                 peripheral.name,
                                 reg.name,
                                 reg.width <= 4u ? "constexpr" : "");
                    std::println(p_file, "{{");
                    std::println(p_file, "const auto l = static_cast<{0}::{1}::{2}::RWData>(left_a);", peripherial_namespace, peripheral.name, reg.name);
                    std::println(p_file, "const auto r = static_cast<{0}::{1}::{2}::ROData>(right_a);", peripherial_namespace, peripheral.name, reg.name);
                    std::println(p_file, "return l | r;");
                    std::println(p_file, "}}");

                    std::println(p_file,
                                 "template<{0}_{1}_ROField Left, {0}_{1}_RWField Right> inline {2} auto operator & (Left left_a, Right right_a)",
                                 peripheral.name,
                                 reg.name,
                                 reg.width <= 4u ? "constexpr" : "");
                    std::println(p_file, "{{");
                    std::println(p_file, "const auto l = static_cast<{0}::{1}::{2}::ROData>(left_a);", peripherial_namespace, peripheral.name, reg.name);
                    std::println(p_file, "const auto r = static_cast<{0}::{1}::{2}::RWData>(right_a);", peripherial_namespace, peripheral.name, reg.name);
                    std::println(p_file, "return l & r;");
                    std::println(p_file, "}}");
                    std::println(p_file,
                                 "template<{0}_{1}_RWField Left, {0}_{1}_ROField Right> inline {2} auto operator & (Left left_a, Right right_a)",
                                 peripheral.name,
                                 reg.name,
                                 reg.width <= 4u ? "constexpr" : "");
                    std::println(p_file, "{{");
                    std::println(p_file, "const auto l = static_cast<{0}::{1}::{2}::RWData>(left_a);", peripherial_namespace, peripheral.name, reg.name);
                    std::println(p_file, "const auto r = static_cast<{0}::{1}::{2}::ROData>(right_a);", peripherial_namespace, peripheral.name, reg.name);
                    std::println(p_file, "return l & r;");
                    std::println(p_file, "}}");

                    std::println(p_file,
                                 "template<{0}_{1}_ROField Left, {0}_{1}_RWField Right> inline {2} auto operator == (Left left_a, Right right_a)",
                                 peripheral.name,
                                 reg.name,
                                 reg.width <= 4u ? "constexpr" : "");
                    std::println(p_file, "{{");
                    if (reg.width <= 4u)
                    {
                        std::println(p_file, "return static_cast<{0}>(left_a) == static_cast<{0}>(right_a);", get_internal_storage_type(reg.width));
                    }
                    else
                    {
                        std::println(p_file, "// TODO: implementation");
                    }
                    std::println(p_file, "}}");
                    std::println(p_file,
                                 "template<{0}_{1}_RWField Left, {0}_{1}_ROField Right> inline {2} auto operator == (Left left_a, Right right_a)",
                                 peripheral.name,
                                 reg.name,
                                 reg.width <= 4u ? "constexpr" : "");
                    std::println(p_file, "{{");
                    if (reg.width <= 4u)
                    {
                        std::println(p_file, "return static_cast<{0}>(left_a) == static_cast<{0}>(right_a);", get_internal_storage_type(reg.width));
                    }
                    else
                    {
                        std::println(p_file, "// TODO: implementation");
                    }
                    std::println(p_file, "}}");

                    std::println(p_file,
                                 "template<{0}_{1}_ROField Left, {0}_{1}_RWField Right> inline {2} auto operator != (Left left_a, Right right_a)",
                                 peripheral.name,
                                 reg.name,
                                 reg.width <= 4u ? "constexpr" : "");
                    std::println(p_file, "{{");
                    if (reg.width <= 4u)
                    {
                        std::println(p_file, "return static_cast<{0}>(left_a) != static_cast<{0}>(right_a);", get_internal_storage_type(reg.width));
                    }
                    else
                    {
                        std::println(p_file, "// TODO: implementation");
                    }
                    std::println(p_file, "}}");
                    std::println(p_file,
                                 "template<{0}_{1}_RWField Left, {0}_{1}_ROField Right> inline {2} auto operator != (Left left_a, Right right_a)",
                                 peripheral.name,
                                 reg.name,
                                 reg.width <= 4u ? "constexpr" : "");
                    std::println(p_file, "{{");
                    if (reg.width <= 4u)
                    {
                        std::println(p_file, "return static_cast<{0}>(left_a) != static_cast<{0}>(right_a);", get_internal_storage_type(reg.width));
                    }
                    else
                    {
                        std::println(p_file, "// TODO: implementation");
                    }
                    std::println(p_file, "}}");
                }
                if ((false == reg.linear.wo.is_empty() || "wo" == reg.looped.access) && (false == reg.linear.rw.is_empty() || "rw" == reg.looped.access))
                {
                    std::println(p_file, "// mixed operators (wo / rw)");
                    std::println(p_file,
                        "inline {3} auto operator | ({0}::{1}::{2}::WOData left_a, {0}::{1}::{2}::RWData right_a)",
                        peripherial_namespace,
                        peripheral.name,
                        reg.name,
                        reg.width <= 4u ? "constexpr" : "");
                    std::println(p_file, "{{");
                    if (reg.width <= 4u)
                    {
                        std::println(p_file,
                            "return static_cast<{0}::{1}::{2}::WOData>(static_cast<{3}>(left_a) | static_cast<{3}>(right_a));",
                            peripherial_namespace,
                            peripheral.name,
                            reg.name,
                            get_internal_storage_type(reg.width));
                    }
                    else
                    {
                        std::println(p_file, "// TODO: implementation");
                    }
                    std::println(p_file, "}}");
                    std::println(p_file,
                        "inline {3} auto operator | ({0}::{1}::{2}::RWData left_a, {0}::{1}::{2}::WOData right_a)",
                        peripherial_namespace,
                        peripheral.name,
                        reg.name,
                        reg.width <= 4u ? "constexpr" : "");
                    std::println(p_file, "{{");
                    if (reg.width <= 4u)
                    {
                        std::println(p_file,
                            "return static_cast<{0}::{1}::{2}::WOData>(static_cast<{3}>(left_a) | static_cast<{3}>(right_a));",
                            peripherial_namespace,
                            peripheral.name,
                            reg.name,
                            get_internal_storage_type(reg.width));
                    }
                    else
                    {
                        std::println(p_file, "// TODO: implementation");
                    }
                    std::println(p_file, "}}");

                    std::println(p_file,
                        "inline {3} auto operator & ({0}::{1}::{2}::WOData left_a, {0}::{1}::{2}::RWData right_a)",
                        peripherial_namespace,
                        peripheral.name,
                        reg.name,
                        reg.width <= 4u ? "constexpr" : "");
                    std::println(p_file, "{{");
                    if (reg.width <= 4u)
                    {
                        std::println(p_file,
                            "return static_cast<{0}::{1}::{2}::WOData>(static_cast<{3}>(left_a) & static_cast<{3}>(right_a));",
                            peripherial_namespace,
                            peripheral.name,
                            reg.name,
                            get_internal_storage_type(reg.width));
                    }
                    else
                    {
                        std::println(p_file, "// TODO: implementation");
                    }
                    std::println(p_file, "}}");
                    std::println(p_file,
                        "inline {3} auto operator & ({0}::{1}::{2}::RWData left_a, {0}::{1}::{2}::WOData right_a)",
                        peripherial_namespace,
                        peripheral.name,
                        reg.name,
                        reg.width <= 4u ? "constexpr" : "");
                    std::println(p_file, "{{");
                    if (reg.width <= 4u)
                    {
                        std::println(p_file,
                            "return static_cast<{0}::{1}::{2}::WOData>(static_cast<{3}>(left_a) & static_cast<{3}>(right_a));",
                            peripherial_namespace,
                            peripheral.name,
                            reg.name,
                            get_internal_storage_type(reg.width));
                    }
                    else
                    {
                        std::println(p_file, "// TODO: implementation");
                    }
                    std::println(p_file, "}}");

                    std::println(p_file,
                        "template<{0}_{1}_WOField Left, {0}_{1}_RWField Right> inline {2} auto operator | (Left left_a, Right right_a)",
                        peripheral.name,
                        reg.name,
                        reg.width <= 4u ? "constexpr" : "");
                    std::println(p_file, "{{");
                    std::println(p_file, "const auto l = static_cast<{0}::{1}::{2}::WOData>(left_a);", peripherial_namespace, peripheral.name, reg.name);
                    std::println(p_file, "const auto r = static_cast<{0}::{1}::{2}::RWData>(right_a);", peripherial_namespace, peripheral.name, reg.name);
                    std::println(p_file, "return l | r;");
                    std::println(p_file, "}}");
                    std::println(p_file,
                        "template<{0}_{1}_RWField Left, {0}_{1}_WOField Right> inline {2} auto operator | (Left left_a, Right right_a)",
                        peripheral.name,
                        reg.name,
                        reg.width <= 4u ? "constexpr" : "");
                    std::println(p_file, "{{");
                    std::println(p_file, "const auto l = static_cast<{0}::{1}::{2}::RWData>(left_a);", peripherial_namespace, peripheral.name, reg.name);
                    std::println(p_file, "const auto r = static_cast<{0}::{1}::{2}::WOData>(right_a);", peripherial_namespace, peripheral.name, reg.name);
                    std::println(p_file, "return l | r;");
                    std::println(p_file, "}}");

                    std::println(p_file,
                        "template<{0}_{1}_WOField Left, {0}_{1}_RWField Right> inline {2} auto operator & (Left left_a, Right right_a)",
                        peripheral.name,
                        reg.name,
                        reg.width <= 4u ? "constexpr" : "");
                    std::println(p_file, "{{");
                    std::println(p_file, "const auto l = static_cast<{0}::{1}::{2}::WOData>(left_a);", peripherial_namespace, peripheral.name, reg.name);
                    std::println(p_file, "const auto r = static_cast<{0}::{1}::{2}::RWData>(right_a);", peripherial_namespace, peripheral.name, reg.name);
                    std::println(p_file, "return l & r;");
                    std::println(p_file, "}}");
                    std::println(p_file,
                        "template<{0}_{1}_RWField Left, {0}_{1}_WOField Right> inline {2} auto operator & (Left left_a, Right right_a)",
                        peripheral.name,
                        reg.name,
                        reg.width <= 4u ? "constexpr" : "");
                    std::println(p_file, "{{");
                    std::println(p_file, "const auto l = static_cast<{0}::{1}::{2}::RWData>(left_a);", peripherial_namespace, peripheral.name, reg.name);
                    std::println(p_file, "const auto r = static_cast<{0}::{1}::{2}::WOData>(right_a);", peripherial_namespace, peripheral.name, reg.name);
                    std::println(p_file, "return l & r;");
                    std::println(p_file, "}}");

                    std::println(p_file,
                        "template<{0}_{1}_WOField Left, {0}_{1}_RWField Right> inline {2} auto operator == (Left left_a, Right right_a)",
                        peripheral.name,
                        reg.name,
                        reg.width <= 4u ? "constexpr" : "");
                    std::println(p_file, "{{");
                    if (reg.width <= 4u)
                    {
                        std::println(p_file, "return static_cast<{0}>(left_a) == static_cast<{0}>(right_a);", get_internal_storage_type(reg.width));
                    }
                    else
                    {
                        std::println(p_file, "// TODO: implementation");
                    }
                    std::println(p_file, "}}");
                    std::println(p_file,
                        "template<{0}_{1}_RWField Left, {0}_{1}_WOField Right> inline {2} auto operator == (Left left_a, Right right_a)",
                        peripheral.name,
                        reg.name,
                        reg.width <= 4u ? "constexpr" : "");
                    std::println(p_file, "{{");
                    if (reg.width <= 4u)
                    {
                        std::println(p_file, "return static_cast<{0}>(left_a) == static_cast<{0}>(right_a);", get_internal_storage_type(reg.width));
                    }
                    else
                    {
                        std::println(p_file, "// TODO: implementation");
                    }
                    std::println(p_file, "}}");

                    std::println(p_file,
                        "template<{0}_{1}_WOField Left, {0}_{1}_RWField Right> inline {2} auto operator != (Left left_a, Right right_a)",
                        peripheral.name,
                        reg.name,
                        reg.width <= 4u ? "constexpr" : "");
                    std::println(p_file, "{{");
                    if (reg.width <= 4u)
                    {
                        std::println(p_file, "return static_cast<{0}>(left_a) != static_cast<{0}>(right_a);", get_internal_storage_type(reg.width));
                    }
                    else
                    {
                        std::println(p_file, "// TODO: implementation");
                    }
                    std::println(p_file, "}}");
                    std::println(p_file,
                        "template<{0}_{1}_RWField Left, {0}_{1}_WOField Right> inline {2} auto operator != (Left left_a, Right right_a)",
                        peripheral.name,
                        reg.name,
                        reg.width <= 4u ? "constexpr" : "");
                    std::println(p_file, "{{");
                    if (reg.width <= 4u)
                    {
                        std::println(p_file, "return static_cast<{0}>(left_a) != static_cast<{0}>(right_a);", get_internal_storage_type(reg.width));
                    }
                    else
                    {
                        std::println(p_file, "// TODO: implementation");
                    }
                    std::println(p_file, "}}");
                }

            }
        }
    }

    for (const auto& bus : udd.buses)
    {
        for (const auto& peripheral : bus.peripherals)
        {
            for (const auto& reg : peripheral.registers)
            {
                for (const auto& flag : reg.linear.ro.flags)
                {
                    std::println(
                        p_file, "#define {0} {1}::{2}::{3}::{4}", flag.name.macro, peripherial_namespace, peripheral.name, reg.name, flag.name.default_);
                }
                for (const auto& flag : reg.linear.ro.enums)
                {
                    for (const auto& en : flag.enums)
                    {
                        std::println(p_file,
                                     "#define {0} {1}::{2}::{3}::{4}::{5}",
                                     en.name.macro,
                                     peripherial_namespace,
                                     peripheral.name,
                                     reg.name,
                                     flag.name.default_,
                                     en.name.default_);
                    }
                }
                for (const auto& field : reg.linear.ro.bitfields)
                {
                    std::println(
                        p_file, "#define {0} {1}::{2}::{3}::{4}", field.name.macro, peripherial_namespace, peripheral.name, reg.name, field.name.default_);
                }

                for (const auto& flag : reg.linear.wo.flags)
                {
                    std::println(
                        p_file, "#define {0} {1}::{2}::{3}::{4}", flag.name.macro, peripherial_namespace, peripheral.name, reg.name, flag.name.default_);
                }
                for (const auto& flag : reg.linear.wo.enums)
                {
                    for (const auto& en : flag.enums)
                    {
                        std::println(p_file,
                                     "#define {0} {1}::{2}::{3}::{4}::{5}",
                                     en.name.macro,
                                     peripherial_namespace,
                                     peripheral.name,
                                     reg.name,
                                     flag.name.default_,
                                     en.name.default_);
                    }
                }
                for (const auto& field : reg.linear.wo.bitfields)
                {
                    std::println(
                        p_file, "#define {0} {1}::{2}::{3}::{4}", field.name.macro, peripherial_namespace, peripheral.name, reg.name, field.name.default_);
                }

                for (const auto& flag : reg.linear.rw.flags)
                {
                    std::println(
                        p_file, "#define {0} {1}::{2}::{3}::{4}", flag.name.macro, peripherial_namespace, peripheral.name, reg.name, flag.name.default_);
                }
                for (const auto& flag : reg.linear.rw.enums)
                {
                    for (const auto& en : flag.enums)
                    {
                        std::println(p_file,
                                     "#define {0} {1}::{2}::{3}::{4}::{5}",
                                     en.name.macro,
                                     peripherial_namespace,
                                     peripheral.name,
                                     reg.name,
                                     flag.name.default_,
                                     en.name.default_);
                    }
                }
                for (const auto& field : reg.linear.rw.bitfields)
                {
                    std::println(
                        p_file, "#define {0} {1}::{2}::{3}::{4}", field.name.macro, peripherial_namespace, peripheral.name, reg.name, field.name.default_);
                }
            }

            for (const auto& instance : peripheral.instances)
            {
                std::print(p_file, "#if defined ");

                for (const auto& variant : instance.variants)
                {
                    std::print(p_file, "{} {} ", variant, &variant != &(instance.variants.back()) ? "||" : "\n");
                }
                std::println(p_file, "#define {0} {1}::{2}::{3}", instance.name.macro, peripherial_namespace, peripheral.name, instance.name.default_);
                std::println(p_file, "#endif");

                for (const auto& pin : instance.pins)
                {
                    std::print(p_file, "#if defined ");
                    for (const auto& variant : pin.variants)
                    {
                        std::print(p_file, "{} {} ", variant, &variant != &(pin.variants.back()) ? "||" : "\n");
                    }

                    std::println(p_file,
                                 "#define {0} {1}::{2}::{3}::{4}",
                                 pin.name.macro,
                                 peripherial_namespace,
                                 peripheral.name,
                                 instance.name.default_,
                                 pin.name.default_);

                    std::println(p_file, "#endif");
                }
            }
        }
    }

    fclose(p_file);

    if (false == format_file_name.empty())
    {
        const auto format_file_data = read_file(format_file_name.data());

        if (false == format_file_data.empty())
        {
            xjson::Document document({ format_file_data.data(), format_file_data.size() });
            if (true == document.is_valid() && true == validate_format_file(document.get_root<xjson::Document::Object>()))
            {
                const auto root = document.get_root<xjson::Document::Object>();

                const auto json_kind = root.get<xjson::Document::Value>("kind");
                const auto json_executable = root.get<xjson::Document::Value>("executable");
                const auto json_config = root.get<xjson::Document::Value>("config");

                if ("clang-format" == json_kind)
                {
                    const std::string executable = { static_cast<std::string_view>(json_executable).data(), json_executable.length };
                    const std::string config = { static_cast<std::string_view>(json_config).data(), json_config.length };

                    const std::string command = "\"\"" + executable + "\" -i --style=file:\"" + config + "\" \"" + hpp_file_name + "\"\"";

                    std::int32_t exit_code = std::system(command.c_str());
                    exit_code = exit_code;
                }
            }
        }
    }

    return 0;
}