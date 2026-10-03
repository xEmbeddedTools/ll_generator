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
std::string get_hex_bitmask(std::string_view lengthStr)
{
    std::uint32_t length = 0;
    std::uint32_t mask = 0;

    std::from_chars(lengthStr.data(), lengthStr.data() + lengthStr.size(), length);

    if (length >= 32u)
    {
        mask = 0xFFFFFFFFu;
    }
    else
    {
        mask = (1u << length) - 1u;
    }

    return std::format("0x{:X}", mask);
}
std::uint32_t get_hex_bitmask(std::uint32_t width_a)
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

                    const auto name = instance.get<xjson::Document::Value>("name");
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
                    const auto fields = reg.get<xjson::Document::Array>("fields");

                    if (false == reg || false == name || false == description || false == fields || 0u == fields.elements_count)
                    {
                        return false;
                    }

                    for (std::size_t field_index = 0u; field_index < fields.elements_count; field_index++)
                    {
                        const auto field = fields.get<xjson::Document::Object>(field_index);

                        const auto name = field.get<xjson::Document::Object>("name");
                        const auto description = field.get<xjson::Document::Value>("description");
                        const auto width = field.get<xjson::Document::Value>("width");
                        const auto offset = field.get<xjson::Document::Value>("offset");
                        const auto count = field.get<xjson::Document::Value>("count");
                        const auto access = field.get<xjson::Document::Value>("access");
                        const auto indexed = field.get<xjson::Document::Value>("indexed");
                        const auto enums = field.get<xjson::Document::Array>("enums");

                        // mandatory properties
                        if (false == name || false == description || false == width || false == offset || false == count || false == access || false == indexed)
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

                            if (def.length == 0u && registers.elements_count > 0u && "false" == indexed)
                            {
                                return false;
                            }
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
                                const auto value = en.get<xjson::Document::Value>("value");
                                const auto description = en.get<xjson::Document::Value>("description");

                                if (false == name || false == value || false == description)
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
                const auto fields_node = register_node.get<xjson::Document::Array>("fields");

                UniversalDeviceDescriptor::Bus::Peripheral::Register reg(register_node);

                for (std::size_t field_index = 0u; field_index < fields_node.elements_count; field_index++)
                {
                    const auto field_node = fields_node.get<xjson::Document::Object>(field_index);
                    const auto enums_node = field_node.get<xjson::Document::Array>("enums");

                    UniversalDeviceDescriptor::Bus::Peripheral::Register::Field field(field_node);

                    for (std::size_t enum_index = 0u; enum_index < enums_node.elements_count; enum_index++)
                    {
                        const auto enum_node = enums_node.get<xjson::Document::Object>(enum_index);

                        UniversalDeviceDescriptor::Bus::Peripheral::Register::Field::Enum en(enum_node);
                        field.enums.emplace_back(en);
                    }

                    reg.fields.emplace_back(field);
                }

                peripheral.registers.emplace_back(reg);
            }

            bus.peripherals.emplace_back(peripheral);
        }

        udd.buses.emplace_back(bus);
    }

    // generating hpp file
    char hpp_file_name[_MAX_PATH] = { 0 };
    *std::format_to(hpp_file_name, "{}.hpp", udd_file_name.substr(0, udd_file_name.find('.'))) = '\0';

    FILE* p_file = nullptr;
    errno_t ret = fopen_s(&p_file, hpp_file_name, "wb");

    if (0 != ret)
    {
        return -1;
    }

    const auto now = std::chrono::floor<std::chrono::seconds>(std::chrono::system_clock::now());
    const auto local_time = std::chrono::current_zone()->to_local(now);

    struct HPPFile
    {
        struct Peripheral
        {
            std::string begin;
            std::string end;
            std::vector<std::string> registers;
            std::vector<std::string> operators;
            std::vector<std::string> macros;
            std::vector<std::string> instances;
        };

        std::vector<Peripheral> peripherals;
    };

    std::print(p_file, "#pragma once\n\n");
    std::print(p_file, "{}\n", r::eula);
    std::print(p_file, "// Generation date: {}\n", local_time);
    std::print(p_file, "// Generator version: {}.{}.{}\n", generator_version.major, generator_version.minor, generator_version.path);
    std::print(p_file, "// UDD version: {}\n\n", udd.version);

    std::print(p_file, "// std\n");
    std::print(p_file, "#include <cstdint>\n");
    std::print(p_file, "#include <type_traits>\n\n");
    std::print(p_file, "namespace xmcu {{\n");
    std::print(p_file, "{}\n", r::non_constructible_class);
    std::print(p_file, "}}\n\n");
    std::print(p_file, "namespace xmcu::soc::{}::{}::{}::{}::{} {{\n", udd.mcu.vendor, udd.cpu.architecture, udd.cpu.name, udd.mcu.family, udd.mcu.rm);

    HPPFile file;

    for (const auto& bus : udd.buses)
    {
        for (const auto& peripheral : bus.peripherals)
        {
            HPPFile::Peripheral hpp_peripheral;

            std::format_to(std::back_inserter(hpp_peripheral.begin), "// {}\n", peripheral.description);
            std::format_to(std::back_inserter(hpp_peripheral.begin), "struct {}{{\n", peripheral.name);
            std::format_to(std::back_inserter(hpp_peripheral.end), "\nstruct Peripheral\n");
            std::format_to(std::back_inserter(hpp_peripheral.end), "{{\n");

            for (const auto& instance : peripheral.instances)
            {
                for (const auto& instance : peripheral.instances)
                {
                    std::format_to(std::back_inserter(hpp_peripheral.begin), "#if defined ");
                    for (const auto& variant : instance.variants)
                    {
                        std::format_to(std::back_inserter(hpp_peripheral.begin), "{}", variant);

                        if (&variant != &(instance.variants.back()))
                        {
                            std::format_to(std::back_inserter(hpp_peripheral.begin), " ||");
                        }
                    }
                    std::format_to(std::back_inserter(hpp_peripheral.begin), "\nenum class {}", instance.name);

                    if (false == instance.pins.empty())
                    {
                        std::format_to(std::back_inserter(hpp_peripheral.begin), "\n{{\n");
                        for (const auto& pin : instance.pins)
                        {
                            std::format_to(std::back_inserter(hpp_peripheral.begin), "#if defined ");
                            for (const auto& variant : pin.variants)
                            {
                                std::format_to(std::back_inserter(hpp_peripheral.begin), "{}", variant);

                                if (&variant != &(pin.variants.back()))
                                {
                                    std::format_to(std::back_inserter(hpp_peripheral.begin), " ||");
                                }
                            }

                            std::format_to(std::back_inserter(hpp_peripheral.begin), "\n{} = {}", pin.name.default_, pin.value);

                            if (&pin != &(instance.pins.back()))
                            {
                                std::format_to(std::back_inserter(hpp_peripheral.begin), ",");
                            }
                            std::format_to(std::back_inserter(hpp_peripheral.begin), "\n#endif\n");
                        }
                        std::format_to(std::back_inserter(hpp_peripheral.begin), "}};\n");
                    }
                    else
                    {
                        std::format_to(std::back_inserter(hpp_peripheral.begin), ";\n");
                    }
                    std::format_to(std::back_inserter(hpp_peripheral.begin), "#endif\n");
                    std::format_to(std::back_inserter(hpp_peripheral.begin), "\n");
                }
            }

            for (const auto& reg : peripheral.registers)
            {
                std::format_to(std::back_inserter(hpp_peripheral.end), "{} {}; // {}\n", reg.name, to_lower(reg.name), reg.description);

                std::string hpp_peripheral_register;
                std::format_to(std::back_inserter(hpp_peripheral_register), "// {}\n", reg.description);
                std::format_to(std::back_inserter(hpp_peripheral_register), "struct {}{{\n", reg.name);
                std::format_to(std::back_inserter(hpp_peripheral_register), "enum class Data : std::uint32_t;\n\n", reg.name);

                std::vector<UniversalDeviceDescriptor::Bus::Peripheral::Register::Field> ro_fields[3];
                std::vector<UniversalDeviceDescriptor::Bus::Peripheral::Register::Field> wo_fields[3];
                std::vector<UniversalDeviceDescriptor::Bus::Peripheral::Register::Field> rw_fields[3];

                std::uint32_t read_mask = 0x0u;
                std::uint32_t write_mask = 0x0u;

                for (const auto& field : reg.fields)
                {
                    if ("ro" == field.access)
                    {
                        if ("1" == field.width && true == field.enums.empty())
                        {
                            ro_fields[0].emplace_back(field);
                        }
                        else if (false == field.enums.empty())
                        {
                            ro_fields[1].emplace_back(field);
                        }
                        else
                        {
                            ro_fields[2].emplace_back(field);
                        }
                    }

                    if ("wo" == field.access)
                    {
                        if ("1" == field.width && true == field.enums.empty())
                        {
                            wo_fields[0].emplace_back(field);
                        }
                        else if (false == field.enums.empty())
                        {
                            wo_fields[1].emplace_back(field);
                        }
                        else
                        {
                            wo_fields[2].emplace_back(field);
                        }
                    }

                    if ("rw" == field.access)
                    {
                        if ("1" == field.width && true == field.enums.empty())
                        {
                            rw_fields[0].emplace_back(field);
                        }
                        else if (false == field.enums.empty())
                        {
                            rw_fields[1].emplace_back(field);
                        }
                        else
                        {
                            rw_fields[2].emplace_back(field);
                        }
                    }
                }

                if (false == ro_fields[0].empty() || false == ro_fields[1].empty() || false == ro_fields[2].empty())
                {
                    std::format_to(std::back_inserter(hpp_peripheral_register), "enum class ROData : std::uint32_t;\n", reg.name);

                    for (const auto& field : ro_fields[0])
                    {
                        std::uint32_t offset = 0x0u;
                        std::from_chars(&(field.offset[0]), &(field.offset.back()) + 1u, offset);

                        read_mask = read_mask | (1u << offset);
                        write_mask = write_mask | (1u << offset);
                    }
                    for (const auto& field : ro_fields[1])
                    {
                        std::uint32_t offset = 0x0u;
                        std::from_chars(&(field.offset[0]), &(field.offset.back()) + 1u, offset);

                        for (const auto& e : field.enums)
                        {
                            std::uint32_t value = 0x0u;
                            std::from_chars(&(e.value[0]), &(e.value.back()) + 1u, value);

                            read_mask = read_mask | (value << offset);
                            write_mask = write_mask | (value << offset);
                        }
                    }
                    for (const auto& field : ro_fields[2])
                    {
                        std::uint32_t offset = 0x0u;
                        std::uint32_t width = 0u;

                        std::from_chars(&(field.offset[0]), &(field.offset.back()) + 1u, offset);
                        std::from_chars(&(field.width[0]), &(field.width.back()) + 1u, width);

                        std::uint32_t mask = get_hex_bitmask(width) << offset;

                        read_mask = mask | read_mask;
                        write_mask = mask | write_mask;
                    }
                }
                if (false == wo_fields[0].empty() || false == wo_fields[1].empty() || false == wo_fields[2].empty())
                {
                    std::format_to(std::back_inserter(hpp_peripheral_register), "enum class WOData : std::uint32_t;\n", reg.name);

                    for (const auto& field : wo_fields[0])
                    {
                        std::uint32_t offset = 0x0u;
                        std::from_chars(&(field.offset[0]), &(field.offset.back()) + 1u, offset);

                        read_mask = read_mask | (1u << offset);
                        write_mask = write_mask | (1u << offset);
                    }
                    for (const auto& field : wo_fields[1])
                    {
                        std::uint32_t offset = 0x0u;
                        std::from_chars(&(field.offset[0]), &(field.offset.back()) + 1u, offset);

                        for (const auto& e : field.enums)
                        {
                            std::uint32_t value = 0x0u;
                            std::from_chars(&(e.value[0]), &(e.value.back()) + 1u, value);

                            read_mask = read_mask | (value << offset);
                            write_mask = write_mask | (value << offset);
                        }
                    }
                    for (const auto& field : wo_fields[2])
                    {
                        std::uint32_t offset = 0x0u;
                        std::uint32_t width = 0u;

                        std::from_chars(&(field.offset[0]), &(field.offset.back()) + 1u, offset);
                        std::from_chars(&(field.width[0]), &(field.width.back()) + 1u, width);

                        std::uint32_t mask = get_hex_bitmask(width) << offset;

                        read_mask = mask | read_mask;
                        write_mask = mask | write_mask;
                    }
                }
                if (false == rw_fields[0].empty() || false == rw_fields[1].empty() || false == rw_fields[2].empty())
                {
                    std::format_to(std::back_inserter(hpp_peripheral_register), "enum class RWData : std::uint32_t;\n", reg.name);

                    for (const auto& field : rw_fields[0])
                    {
                        std::uint32_t offset = 0x0u;
                        std::from_chars(&(field.offset[0]), &(field.offset.back()) + 1u, offset);

                        read_mask = read_mask | (1u << offset);
                        write_mask = write_mask | (1u << offset);
                    }
                    for (const auto& field : rw_fields[1])
                    {
                        std::uint32_t offset = 0x0u;
                        std::from_chars(&(field.offset[0]), &(field.offset.back()) + 1u, offset);

                        for (const auto& e : field.enums)
                        {
                            std::uint32_t value = 0x0u;
                            std::from_chars(&(e.value[0]), &(e.value.back()) + 1u, value);

                            read_mask = read_mask | (value << offset);
                            write_mask = write_mask | (value << offset);
                        }
                    }
                    for (const auto& field : rw_fields[2])
                    {
                        std::uint32_t offset = 0x0u;
                        std::uint32_t width = 0u;

                        std::from_chars(&(field.offset[0]), &(field.offset.back()) + 1u, offset);
                        std::from_chars(&(field.width[0]), &(field.width.back()) + 1u, width);

                        std::uint32_t mask = get_hex_bitmask(width) << offset;

                        read_mask = mask | read_mask;
                        write_mask = mask | write_mask;
                    }
                }

                if (false == ro_fields[0].empty() || false == ro_fields[1].empty() || false == ro_fields[2].empty() || false == wo_fields[0].empty() ||
                    false == wo_fields[1].empty() || false == wo_fields[2].empty() || false == rw_fields[0].empty() || false == rw_fields[1].empty() ||
                    false == rw_fields[2].empty())
                {
                    std::string hpp_peripheral_register_operator;
                    std::format_to(std::back_inserter(hpp_peripheral_register_operator), "\n// {}::{} operators\n", peripheral.name, reg.name);

                    if (false == ro_fields[0].empty() || false == ro_fields[1].empty() || false == ro_fields[2].empty())
                    {
                        std::format_to(std::back_inserter(hpp_peripheral_register_operator),
                                       "template<typename Field> concept {}_{}_ROField = xmcu::soc::{}::{}::{}::{}::{}::{}::{}::is_ro_field_v<Field>;\n",
                                       to_upper(peripheral.name),
                                       reg.name,
                                       udd.mcu.vendor,
                                       udd.cpu.architecture,
                                       udd.cpu.name,
                                       udd.mcu.family,
                                       udd.mcu.rm,
                                       peripheral.name,
                                       reg.name);
                    }

                    if (false == wo_fields[0].empty() || false == wo_fields[1].empty() || false == wo_fields[2].empty())
                    {
                        std::format_to(std::back_inserter(hpp_peripheral_register_operator),
                                       "template<typename Field> concept {}_{}_WOField = xmcu::soc::{}::{}::{}::{}::{}::{}::{}::is_wo_field_v<Field>;\n",
                                       to_upper(peripheral.name),
                                       reg.name,
                                       udd.mcu.vendor,
                                       udd.cpu.architecture,
                                       udd.cpu.name,
                                       udd.mcu.family,
                                       udd.mcu.rm,
                                       peripheral.name,
                                       reg.name);
                    }

                    if (false == rw_fields[0].empty() || false == rw_fields[1].empty() || false == rw_fields[2].empty())
                    {
                        std::format_to(std::back_inserter(hpp_peripheral_register_operator),
                                       "template<typename Field> concept {}_{}_RWField = xmcu::soc::{}::{}::{}::{}::{}::{}::{}::is_rw_field_v<Field>;\n",
                                       to_upper(peripheral.name),
                                       reg.name,
                                       udd.mcu.vendor,
                                       udd.cpu.architecture,
                                       udd.cpu.name,
                                       udd.mcu.family,
                                       udd.mcu.rm,
                                       peripheral.name,
                                       reg.name);
                    }

                    std::format_to(std::back_inserter(hpp_peripheral_register_operator), "\n");

                    if (false == wo_fields[0].empty() || false == wo_fields[1].empty() || false == wo_fields[2].empty())
                    {
                        std::format_to(
                            std::back_inserter(hpp_peripheral_register_operator),
                            "template<> constexpr bool "
                            "xmcu::soc::{0}::{1}::{2}::{3}::{4}::{5}::{6}::is_wo_field_v<xmcu::soc::{0}::{1}::{2}::{3}::{4}::{5}::{6}::WOData> = true;\n",
                            udd.mcu.vendor,
                            udd.cpu.architecture,
                            udd.cpu.name,
                            udd.mcu.family,
                            udd.mcu.rm,
                            peripheral.name,
                            reg.name);

                        if (false == wo_fields[0].empty())
                        {
                            std::format_to(std::back_inserter(hpp_peripheral_register_operator),
                                           "template<> constexpr bool "
                                           "xmcu::soc::{0}::{1}::{2}::{3}::{4}::{5}::{6}::is_wo_field_v<xmcu::soc::{0}::{1}::{2}::{3}::{4}::{5}::{6}::"
                                           "WOFlag> = true;\n",
                                           udd.mcu.vendor,
                                           udd.cpu.architecture,
                                           udd.cpu.name,
                                           udd.mcu.family,
                                           udd.mcu.rm,
                                           peripheral.name,
                                           reg.name);
                        }
                        if (false == wo_fields[1].empty())
                        {
                            for (const auto& field : wo_fields[1])
                            {
                                if (false == field.name.default_.empty())
                                {
                                    std::format_to(std::back_inserter(hpp_peripheral_register_operator),
                                                   "template<> constexpr bool "
                                                   "xmcu::soc::{0}::{1}::{2}::{3}::{4}::{5}::{6}::is_rw_field_v<xmcu::soc::{0}::{1}::{2}::{3}::{4}::{5}::{6}::{"
                                                   "7}> = true;\n",
                                                   udd.mcu.vendor,
                                                   udd.cpu.architecture,
                                                   udd.cpu.name,
                                                   udd.mcu.family,
                                                   udd.mcu.rm,
                                                   peripheral.name,
                                                   reg.name,
                                                   field.name.default_);
                                }
                            }
                        }
                        if (false == wo_fields[2].empty())
                        {
                            for (const auto& field : wo_fields[2])
                            {
                                if (false == field.name.default_.empty())
                                {
                                    std::format_to(std::back_inserter(hpp_peripheral_register_operator),
                                                   "template<> constexpr bool "
                                                   "xmcu::soc::{0}::{1}::{2}::{3}::{4}::{5}::{6}::is_wo_field_v<xmcu::soc::{0}::{1}::{2}::{3}::{4}::{5}::{6}::{"
                                                   "7}> = true;\n",
                                                   udd.mcu.vendor,
                                                   udd.cpu.architecture,
                                                   udd.cpu.name,
                                                   udd.mcu.family,
                                                   udd.mcu.rm,
                                                   peripheral.name,
                                                   reg.name,
                                                   to_upper(field.name.default_));
                                }
                            }
                        }
                    }
                    if (false == ro_fields[0].empty() || false == ro_fields[1].empty() || false == ro_fields[2].empty())
                    {
                        std::format_to(
                            std::back_inserter(hpp_peripheral_register_operator),
                            "template<> constexpr bool "
                            "xmcu::soc::{0}::{1}::{2}::{3}::{4}::{5}::{6}::is_ro_field_v<xmcu::soc::{0}::{1}::{2}::{3}::{4}::{5}::{6}::ROData> = true;\n",
                            udd.mcu.vendor,
                            udd.cpu.architecture,
                            udd.cpu.name,
                            udd.mcu.family,
                            udd.mcu.rm,
                            peripheral.name,
                            reg.name);

                        if (false == ro_fields[0].empty())
                        {
                            std::format_to(std::back_inserter(hpp_peripheral_register_operator),
                                           "template<> constexpr bool "
                                           "xmcu::soc::{0}::{1}::{2}::{3}::{4}::{5}::{6}::is_ro_field_v<xmcu::soc::{0}::{1}::{2}::{3}::{4}::{5}::{6}::"
                                           "ROFlag> = true;\n",
                                           udd.mcu.vendor,
                                           udd.cpu.architecture,
                                           udd.cpu.name,
                                           udd.mcu.family,
                                           udd.mcu.rm,
                                           peripheral.name,
                                           reg.name);
                        }
                        if (false == ro_fields[1].empty())
                        {
                            for (const auto& field : ro_fields[1])
                            {
                                if (false == field.name.default_.empty())
                                {
                                    std::format_to(std::back_inserter(hpp_peripheral_register_operator),
                                                   "template<> constexpr bool "
                                                   "xmcu::soc::{0}::{1}::{2}::{3}::{4}::{5}::{6}::is_ro_field_v<xmcu::soc::{0}::{1}::{2}::{3}::{4}::{5}::{6}::{"
                                                   "7}> = true;\n",
                                                   udd.mcu.vendor,
                                                   udd.cpu.architecture,
                                                   udd.cpu.name,
                                                   udd.mcu.family,
                                                   udd.mcu.rm,
                                                   peripheral.name,
                                                   reg.name,
                                                   field.name.default_);
                                }
                            }
                        }
                        if (false == ro_fields[2].empty())
                        {
                            for (const auto& field : ro_fields[2])
                            {
                                if (false == field.name.default_.empty())
                                {
                                    std::format_to(std::back_inserter(hpp_peripheral_register_operator),
                                                   "template<> constexpr bool "
                                                   "xmcu::soc::{0}::{1}::{2}::{3}::{4}::{5}::{6}::is_ro_field_v<xmcu::soc::{0}::{1}::{2}::{3}::{4}::{5}::{6}::{"
                                                   "7}> = true;\n",
                                                   udd.mcu.vendor,
                                                   udd.cpu.architecture,
                                                   udd.cpu.name,
                                                   udd.mcu.family,
                                                   udd.mcu.rm,
                                                   peripheral.name,
                                                   reg.name,
                                                   to_upper(field.name.default_));
                                }
                            }
                        }
                    }
                    if (false == rw_fields[0].empty() || false == rw_fields[1].empty() || false == rw_fields[2].empty())
                    {
                        std::format_to(
                            std::back_inserter(hpp_peripheral_register_operator),
                            "template<> constexpr bool "
                            "xmcu::soc::{0}::{1}::{2}::{3}::{4}::{5}::{6}::is_rw_field_v<xmcu::soc::{0}::{1}::{2}::{3}::{4}::{5}::{6}::RWData> = true;\n",
                            udd.mcu.vendor,
                            udd.cpu.architecture,
                            udd.cpu.name,
                            udd.mcu.family,
                            udd.mcu.rm,
                            peripheral.name,
                            reg.name);

                        if (false == rw_fields[0].empty())
                        {
                            std::format_to(std::back_inserter(hpp_peripheral_register_operator),
                                           "template<> constexpr bool "
                                           "xmcu::soc::{0}::{1}::{2}::{3}::{4}::{5}::{6}::is_rw_field_v<xmcu::soc::{0}::{1}::{2}::{3}::{4}::{5}::{6}::"
                                           "RWFlag> = true;\n",
                                           udd.mcu.vendor,
                                           udd.cpu.architecture,
                                           udd.cpu.name,
                                           udd.mcu.family,
                                           udd.mcu.rm,
                                           peripheral.name,
                                           reg.name);
                        }
                        if (false == rw_fields[1].empty())
                        {
                            for (const auto& field : rw_fields[1])
                            {
                                if (false == field.name.default_.empty())
                                {
                                    std::format_to(std::back_inserter(hpp_peripheral_register_operator),
                                                   "template<> constexpr bool "
                                                   "xmcu::soc::{0}::{1}::{2}::{3}::{4}::{5}::{6}::is_rw_field_v<xmcu::soc::{0}::{1}::{2}::{3}::{4}::{5}::{6}::{"
                                                   "7}> = true;\n",
                                                   udd.mcu.vendor,
                                                   udd.cpu.architecture,
                                                   udd.cpu.name,
                                                   udd.mcu.family,
                                                   udd.mcu.rm,
                                                   peripheral.name,
                                                   reg.name,
                                                   field.name.default_);
                                }
                            }
                        }
                        if (false == rw_fields[2].empty())
                        {
                            for (const auto& field : rw_fields[2])
                            {
                                if (false == field.name.default_.empty())
                                {
                                    std::format_to(std::back_inserter(hpp_peripheral_register_operator),
                                                   "template<> constexpr bool "
                                                   "xmcu::soc::{0}::{1}::{2}::{3}::{4}::{5}::{6}::is_rw_field_v<xmcu::soc::{0}::{1}::{2}::{3}::{4}::{5}::{6}::{"
                                                   "7}> = true;\n",
                                                   udd.mcu.vendor,
                                                   udd.cpu.architecture,
                                                   udd.cpu.name,
                                                   udd.mcu.family,
                                                   udd.mcu.rm,
                                                   peripheral.name,
                                                   reg.name,
                                                   to_upper(field.name.default_));
                                }
                            }
                        }
                    }

                    std::format_to(std::back_inserter(hpp_peripheral_register_operator), "\n");

                    if (false == ro_fields[0].empty() || false == ro_fields[1].empty() || false == ro_fields[2].empty())
                    {
                        std::format_to(std::back_inserter(hpp_peripheral_register_operator),
                                       "template<{0}_{1}_ROField Left, {0}_{1}_ROField Right> inline constexpr auto operator|(Left left_a, Right right_a)\n",
                                       to_upper(peripheral.name),
                                       reg.name);
                        std::format_to(std::back_inserter(hpp_peripheral_register_operator), "{{\n");
                        std::format_to(std::back_inserter(hpp_peripheral_register_operator),
                                       "return static_cast<xmcu::soc::{0}::{1}::{2}::{3}::{4}::{5}::{6}::ROData>(static_cast<std::uint32_t>(left_a) | "
                                       "static_cast<std::uint32_t>(right_a));\n",
                                       udd.mcu.vendor,
                                       udd.cpu.architecture,
                                       udd.cpu.name,
                                       udd.mcu.family,
                                       udd.mcu.rm,
                                       peripheral.name,
                                       reg.name);
                        std::format_to(std::back_inserter(hpp_peripheral_register_operator), "}}\n");

                        std::format_to(std::back_inserter(hpp_peripheral_register_operator),
                                       "template<{0}_{1}_ROField Left, {0}_{1}_ROField Right> inline constexpr auto operator&(Left left_a, Right right_a)\n",
                                       to_upper(peripheral.name),
                                       reg.name);
                        std::format_to(std::back_inserter(hpp_peripheral_register_operator), "{{\n");
                        std::format_to(std::back_inserter(hpp_peripheral_register_operator),
                                       "return static_cast<xmcu::soc::{0}::{1}::{2}::{3}::{4}::{5}::{6}::ROData>(static_cast<std::uint32_t>(left_a) & "
                                       "static_cast<std::uint32_t>(right_a));\n",
                                       udd.mcu.vendor,
                                       udd.cpu.architecture,
                                       udd.cpu.name,
                                       udd.mcu.family,
                                       udd.mcu.rm,
                                       peripheral.name,
                                       reg.name);
                        std::format_to(std::back_inserter(hpp_peripheral_register_operator), "}}\n");

                        std::format_to(std::back_inserter(hpp_peripheral_register_operator),
                                       "template<{0}_{1}_ROField Left, {0}_{1}_ROField Right> inline constexpr auto operator^(Left left_a, Right right_a)\n",
                                       to_upper(peripheral.name),
                                       reg.name);
                        std::format_to(std::back_inserter(hpp_peripheral_register_operator), "{{\n");
                        std::format_to(std::back_inserter(hpp_peripheral_register_operator),
                                       "return static_cast<xmcu::soc::{0}::{1}::{2}::{3}::{4}::{5}::{6}::ROData>(static_cast<std::uint32_t>(left_a) ^ "
                                       "static_cast<std::uint32_t>(right_a));\n",
                                       udd.mcu.vendor,
                                       udd.cpu.architecture,
                                       udd.cpu.name,
                                       udd.mcu.family,
                                       udd.mcu.rm,
                                       peripheral.name,
                                       reg.name);
                        std::format_to(std::back_inserter(hpp_peripheral_register_operator), "}}\n");

                        std::format_to(std::back_inserter(hpp_peripheral_register_operator),
                                       "template<{0}_{1}_ROField Left, {0}_{1}_ROField Right>\n",
                                       to_upper(peripheral.name),
                                       reg.name);
                        std::format_to(std::back_inserter(hpp_peripheral_register_operator), "requires (false == std::is_same_v<Left, Right>)\n");
                        std::format_to(std::back_inserter(hpp_peripheral_register_operator), "inline constexpr bool operator==(Left left_a, Right right_a)\n");
                        std::format_to(std::back_inserter(hpp_peripheral_register_operator), "{{\n");
                        std::format_to(std::back_inserter(hpp_peripheral_register_operator),
                                       "return static_cast<std::uint32_t>(left_a) == "
                                       "static_cast<std::uint32_t>(right_a);\n");
                        std::format_to(std::back_inserter(hpp_peripheral_register_operator), "}}\n");
                    }
                    if (false == wo_fields[0].empty() || false == wo_fields[1].empty() || false == wo_fields[2].empty())
                    {
                        std::format_to(std::back_inserter(hpp_peripheral_register_operator),
                                       "template<{0}_{1}_WOField Left, {0}_{1}_WOField Right> inline constexpr auto operator|(Left left_a, Right right_a)\n",
                                       to_upper(peripheral.name),
                                       reg.name);
                        std::format_to(std::back_inserter(hpp_peripheral_register_operator), "{{\n");
                        std::format_to(std::back_inserter(hpp_peripheral_register_operator),
                                       "return static_cast<xmcu::soc::{0}::{1}::{2}::{3}::{4}::{5}::{6}::WOData>(static_cast<std::uint32_t>(left_a) | "
                                       "static_cast<std::uint32_t>(right_a));\n",
                                       udd.mcu.vendor,
                                       udd.cpu.architecture,
                                       udd.cpu.name,
                                       udd.mcu.family,
                                       udd.mcu.rm,
                                       peripheral.name,
                                       reg.name);
                        std::format_to(std::back_inserter(hpp_peripheral_register_operator), "}}\n");

                        std::format_to(std::back_inserter(hpp_peripheral_register_operator),
                                       "template<{0}_{1}_WOField Left, {0}_{1}_WOField Right> inline constexpr auto operator&(Left left_a, Right right_a)\n",
                                       to_upper(peripheral.name),
                                       reg.name);
                        std::format_to(std::back_inserter(hpp_peripheral_register_operator), "{{\n");
                        std::format_to(std::back_inserter(hpp_peripheral_register_operator),
                                       "return static_cast<xmcu::soc::{0}::{1}::{2}::{3}::{4}::{5}::{6}::WOData>(static_cast<std::uint32_t>(left_a) & "
                                       "static_cast<std::uint32_t>(right_a));\n",
                                       udd.mcu.vendor,
                                       udd.cpu.architecture,
                                       udd.cpu.name,
                                       udd.mcu.family,
                                       udd.mcu.rm,
                                       peripheral.name,
                                       reg.name);
                        std::format_to(std::back_inserter(hpp_peripheral_register_operator), "}}\n");

                        std::format_to(std::back_inserter(hpp_peripheral_register_operator),
                                       "template<{0}_{1}_WOField Left, {0}_{1}_WOField Right>\n",
                                       to_upper(peripheral.name),
                                       reg.name);
                        std::format_to(std::back_inserter(hpp_peripheral_register_operator), "requires (false == std::is_same_v<Left, Right>)\n");
                        std::format_to(std::back_inserter(hpp_peripheral_register_operator), "inline constexpr bool operator==(Left left_a, Right right_a)\n");
                        std::format_to(std::back_inserter(hpp_peripheral_register_operator), "{{\n");
                        std::format_to(std::back_inserter(hpp_peripheral_register_operator),
                                       "return static_cast<std::uint32_t>(left_a) == "
                                       "static_cast<std::uint32_t>(right_a);\n");
                        std::format_to(std::back_inserter(hpp_peripheral_register_operator), "}}\n");
                    }
                    if (false == rw_fields[0].empty() || false == rw_fields[1].empty() || false == rw_fields[2].empty())
                    {
                        std::format_to(std::back_inserter(hpp_peripheral_register_operator),
                                       "template<{0}_{1}_RWField Left, {0}_{1}_RWField Right> inline constexpr auto operator|(Left left_a, Right right_a)\n",
                                       to_upper(peripheral.name),
                                       reg.name);
                        std::format_to(std::back_inserter(hpp_peripheral_register_operator), "{{\n");
                        std::format_to(std::back_inserter(hpp_peripheral_register_operator),
                                       "return static_cast<xmcu::soc::{0}::{1}::{2}::{3}::{4}::{5}::{6}::RWData>(static_cast<std::uint32_t>(left_a) | "
                                       "static_cast<std::uint32_t>(right_a));\n",
                                       udd.mcu.vendor,
                                       udd.cpu.architecture,
                                       udd.cpu.name,
                                       udd.mcu.family,
                                       udd.mcu.rm,
                                       peripheral.name,
                                       reg.name);
                        std::format_to(std::back_inserter(hpp_peripheral_register_operator), "}}\n");

                        std::format_to(std::back_inserter(hpp_peripheral_register_operator),
                                       "template<{0}_{1}_RWField Left, {0}_{1}_RWField Right> inline constexpr auto operator&(Left left_a, Right right_a)\n",
                                       to_upper(peripheral.name),
                                       reg.name);
                        std::format_to(std::back_inserter(hpp_peripheral_register_operator), "{{\n");
                        std::format_to(std::back_inserter(hpp_peripheral_register_operator),
                                       "return static_cast<xmcu::soc::{0}::{1}::{2}::{3}::{4}::{5}::{6}::RWData>(static_cast<std::uint32_t>(left_a) & "
                                       "static_cast<std::uint32_t>(right_a));\n",
                                       udd.mcu.vendor,
                                       udd.cpu.architecture,
                                       udd.cpu.name,
                                       udd.mcu.family,
                                       udd.mcu.rm,
                                       peripheral.name,
                                       reg.name);
                        std::format_to(std::back_inserter(hpp_peripheral_register_operator), "}}\n");

                        std::format_to(std::back_inserter(hpp_peripheral_register_operator),
                                       "template<{0}_{1}_RWField Left, {0}_{1}_RWField Right> inline constexpr auto operator^(Left left_a, Right right_a)\n",
                                       to_upper(peripheral.name),
                                       reg.name);
                        std::format_to(std::back_inserter(hpp_peripheral_register_operator), "{{\n");
                        std::format_to(std::back_inserter(hpp_peripheral_register_operator),
                                       "return static_cast<xmcu::soc::{0}::{1}::{2}::{3}::{4}::{5}::{6}::RWData>(static_cast<std::uint32_t>(left_a) ^ "
                                       "static_cast<std::uint32_t>(right_a));\n",
                                       udd.mcu.vendor,
                                       udd.cpu.architecture,
                                       udd.cpu.name,
                                       udd.mcu.family,
                                       udd.mcu.rm,
                                       peripheral.name,
                                       reg.name);
                        std::format_to(std::back_inserter(hpp_peripheral_register_operator), "}}\n");

                        std::format_to(std::back_inserter(hpp_peripheral_register_operator),
                                       "template<{0}_{1}_RWField Left, {0}_{1}_RWField Right>\n",
                                       to_upper(peripheral.name),
                                       reg.name);
                        std::format_to(std::back_inserter(hpp_peripheral_register_operator), "requires (false == std::is_same_v<Left, Right>)\n");
                        std::format_to(std::back_inserter(hpp_peripheral_register_operator), "inline constexpr bool operator==(Left left_a, Right right_a)\n");
                        std::format_to(std::back_inserter(hpp_peripheral_register_operator), "{{\n");
                        std::format_to(std::back_inserter(hpp_peripheral_register_operator),
                                       "return static_cast<std::uint32_t>(left_a) == "
                                       "static_cast<std::uint32_t>(right_a);\n");
                        std::format_to(std::back_inserter(hpp_peripheral_register_operator), "}}\n");
                    }

                    if ((false == ro_fields[0].empty() || false == ro_fields[1].empty() || false == ro_fields[2].empty()) &&
                        (false == rw_fields[0].empty() || false == rw_fields[1].empty() || false == rw_fields[2].empty()))
                    {
                        std::format_to(std::back_inserter(hpp_peripheral_register_operator),
                                       "template<{0}_{1}_ROField Left, {0}_{1}_RWField Right> inline constexpr auto operator|(Left left_a, Right right_a)\n",
                                       to_upper(peripheral.name),
                                       reg.name);
                        std::format_to(std::back_inserter(hpp_peripheral_register_operator), "{{\n");
                        std::format_to(std::back_inserter(hpp_peripheral_register_operator),
                                       "return static_cast<xmcu::soc::{0}::{1}::{2}::{3}::{4}::{5}::{6}::ROData>(static_cast<std::uint32_t>(left_a) | "
                                       "static_cast<std::uint32_t>(right_a));\n",
                                       udd.mcu.vendor,
                                       udd.cpu.architecture,
                                       udd.cpu.name,
                                       udd.mcu.family,
                                       udd.mcu.rm,
                                       peripheral.name,
                                       reg.name);
                        std::format_to(std::back_inserter(hpp_peripheral_register_operator), "}}\n");
                        std::format_to(std::back_inserter(hpp_peripheral_register_operator),
                                       "template<{0}_{1}_RWField Left, {0}_{1}_ROField Right> inline constexpr auto operator|(Left left_a, Right right_a)\n",
                                       to_upper(peripheral.name),
                                       reg.name);
                        std::format_to(std::back_inserter(hpp_peripheral_register_operator), "{{\n");
                        std::format_to(std::back_inserter(hpp_peripheral_register_operator),
                                       "return static_cast<xmcu::soc::{0}::{1}::{2}::{3}::{4}::{5}::{6}::ROData>(static_cast<std::uint32_t>(left_a) | "
                                       "static_cast<std::uint32_t>(right_a));\n",
                                       udd.mcu.vendor,
                                       udd.cpu.architecture,
                                       udd.cpu.name,
                                       udd.mcu.family,
                                       udd.mcu.rm,
                                       peripheral.name,
                                       reg.name);
                        std::format_to(std::back_inserter(hpp_peripheral_register_operator), "}}\n");
                    }
                    if ((false == wo_fields[0].empty() || false == wo_fields[1].empty() || false == wo_fields[2].empty()) &&
                        (false == rw_fields[0].empty() || false == rw_fields[1].empty() || false == rw_fields[2].empty()))
                    {
                        std::format_to(std::back_inserter(hpp_peripheral_register_operator),
                                       "template<{0}_{1}_WOField Left, {0}_{1}_RWField Right> inline constexpr auto operator|(Left left_a, Right right_a)\n",
                                       to_upper(peripheral.name),
                                       reg.name);
                        std::format_to(std::back_inserter(hpp_peripheral_register_operator), "{{\n");
                        std::format_to(std::back_inserter(hpp_peripheral_register_operator),
                                       "return static_cast<xmcu::soc::{0}::{1}::{2}::{3}::{4}::{5}::{6}::WOData>(static_cast<std::uint32_t>(left_a) | "
                                       "static_cast<std::uint32_t>(right_a));\n",
                                       udd.mcu.vendor,
                                       udd.cpu.architecture,
                                       udd.cpu.name,
                                       udd.mcu.family,
                                       udd.mcu.rm,
                                       peripheral.name,
                                       reg.name);
                        std::format_to(std::back_inserter(hpp_peripheral_register_operator), "}}\n");
                        std::format_to(std::back_inserter(hpp_peripheral_register_operator),
                                       "template<{0}_{1}_RWField Left, {0}_{1}_WOField Right> inline constexpr auto operator|(Left left_a, Right right_a)\n",
                                       to_upper(peripheral.name),
                                       reg.name);
                        std::format_to(std::back_inserter(hpp_peripheral_register_operator), "{{\n");
                        std::format_to(std::back_inserter(hpp_peripheral_register_operator),
                                       "return static_cast<xmcu::soc::{0}::{1}::{2}::{3}::{4}::{5}::{6}::WOData>(static_cast<std::uint32_t>(left_a) | "
                                       "static_cast<std::uint32_t>(right_a));\n",
                                       udd.mcu.vendor,
                                       udd.cpu.architecture,
                                       udd.cpu.name,
                                       udd.mcu.family,
                                       udd.mcu.rm,
                                       peripheral.name,
                                       reg.name);
                        std::format_to(std::back_inserter(hpp_peripheral_register_operator), "}}\n");
                    }

                    hpp_peripheral.operators.emplace_back(hpp_peripheral_register_operator);

                    std::string hpp_macros;
                    std::format_to(std::back_inserter(hpp_macros), "\n// {}::{} macros\n", peripheral.name, reg.name);
                    hpp_peripheral.macros.emplace_back(hpp_macros);
                }

                if (false == ro_fields[0].empty() || false == ro_fields[1].empty() || false == ro_fields[2].empty() || false == wo_fields[0].empty() ||
                    false == wo_fields[1].empty() || false == wo_fields[2].empty() || false == rw_fields[0].empty() || false == rw_fields[1].empty() ||
                    false == rw_fields[2].empty())
                {
                    std::format_to(std::back_inserter(hpp_peripheral_register), "\n");
                }

                if (false == ro_fields[0].empty())
                {
                    std::format_to(std::back_inserter(hpp_peripheral_register), "enum class ROFlag : std::uint32_t\n");
                    std::format_to(std::back_inserter(hpp_peripheral_register), "{{\n");
                    for (const auto& field : ro_fields[0])
                    {
                        std::format_to(std::back_inserter(hpp_peripheral_register), "{} = 0x1u << {}u", field.name.default_, field.offset);

                        if (&field != &(ro_fields[0].back()))
                        {
                            std::format_to(std::back_inserter(hpp_peripheral_register), ",");
                        }

                        std::format_to(std::back_inserter(hpp_peripheral_register), "// {}\n", field.description);

                        if (false == field.name.macro.empty())
                        {
                            std::string macro;
                            std::format_to(std::back_inserter(macro),
                                           "#define {} xmcu::soc::{}::{}::{}::{}::{}::{}::{}::{}\n",
                                           field.name.macro,
                                           udd.mcu.vendor,
                                           udd.cpu.architecture,
                                           udd.cpu.name,
                                           udd.mcu.family,
                                           udd.mcu.rm,
                                           peripheral.name,
                                           reg.name,
                                           field.name.default_);
                            hpp_peripheral.macros.push_back(macro);
                        }
                    }
                    std::format_to(std::back_inserter(hpp_peripheral_register), "}};\n");
                }
                if (false == ro_fields[1].empty())
                {
                    for (const auto& field : ro_fields[1])
                    {
                        if (false == field.name.default_.empty())
                        {
                            std::format_to(std::back_inserter(hpp_peripheral_register), "enum class {} : std::uint32_t\n", field.name.default_);
                            std::format_to(std::back_inserter(hpp_peripheral_register), "{{\n");
                            for (const auto& en : field.enums)
                            {
                                std::format_to(std::back_inserter(hpp_peripheral_register), "{} = {}u << {}u", en.name.default_, en.value, field.offset);

                                if (&en != &(field.enums.back()))
                                {
                                    std::format_to(std::back_inserter(hpp_peripheral_register), ",");
                                }

                                std::format_to(std::back_inserter(hpp_peripheral_register), "// {}\n", en.description);

                                if (false == field.name.macro.empty())
                                {
                                    std::string macro;
                                    std::format_to(std::back_inserter(macro),
                                                   "#define {} xmcu::soc::{}::{}::{}::{}::{}::{}::{}::{}::{}\n",
                                                   en.name.macro,
                                                   udd.mcu.vendor,
                                                   udd.cpu.architecture,
                                                   udd.cpu.name,
                                                   udd.mcu.family,
                                                   udd.mcu.rm,
                                                   peripheral.name,
                                                   reg.name,
                                                   field.name.default_,
                                                   en.name.default_);
                                    hpp_peripheral.macros.push_back(macro);
                                }
                            }
                            std::format_to(std::back_inserter(hpp_peripheral_register), "}};\n");
                        }
                        else if (true == field.indexed && 1u == ro_fields[1].size()) // indexed flag for whole register
                        {
                            std::format_to(std::back_inserter(hpp_peripheral_register), "enum class ROFlag : std::uint32_t\n");
                            std::format_to(std::back_inserter(hpp_peripheral_register), "{{\n");
                            for (const auto& en : field.enums)
                            {
                                std::format_to(std::back_inserter(hpp_peripheral_register), "{} = {}", en.name.default_, en.value);

                                if (&en != &(field.enums.back()))
                                {
                                    std::format_to(std::back_inserter(hpp_peripheral_register), ",");
                                }

                                std::format_to(std::back_inserter(hpp_peripheral_register), "// {}\n", en.description);
                            }
                            std::format_to(std::back_inserter(hpp_peripheral_register), "}};\n");
                            std::format_to(std::back_inserter(hpp_peripheral_register), "using enum ROFlag;\n");

                            // add << operator
                            for (const auto& instance : peripheral.instances)
                            {
                                std::string shift_operator;
                                std::format_to(std::back_inserter(shift_operator),
                                               "inline constexpr auto operator << (xmcu::soc::{2}::{3}::{4}::{5}::{6}::{7}::{9}::ROFlag left_a, "
                                               "xmcu::soc::{2}::{3}::{4}::{5}::{6}::{7}::{8} right_a)\n",
                                               to_upper(peripheral.name),
                                               reg.name,
                                               udd.mcu.vendor,
                                               udd.cpu.architecture,
                                               udd.cpu.name,
                                               udd.mcu.family,
                                               udd.mcu.rm,
                                               peripheral.name,
                                               instance.name,
                                               reg.name);
                                std::format_to(std::back_inserter(shift_operator), "{{\n");
                                std::format_to(std::back_inserter(shift_operator),
                                               "return static_cast<xmcu::soc::{0}::{1}::{2}::{3}::{4}::{5}::{6}::ROData>(static_cast<std::uint32_t>(left_a) << "
                                               "(static_cast<std::uint32_t>(right_a) * {7}u));\n",
                                               udd.mcu.vendor,
                                               udd.cpu.architecture,
                                               udd.cpu.name,
                                               udd.mcu.family,
                                               udd.mcu.rm,
                                               peripheral.name,
                                               reg.name,
                                               field.width);
                                std::format_to(std::back_inserter(shift_operator), "}}\n");

                                hpp_peripheral.operators.push_back(shift_operator);
                            }
                        }
                    }
                }
                if (false == ro_fields[2].empty())
                {
                    for (const auto& field : ro_fields[2])
                    {
                        if (false == field.name.macro.empty())
                        {
                            std::format_to(std::back_inserter(hpp_peripheral_register), "// {}\n", field.description);
                            std::format_to(std::back_inserter(hpp_peripheral_register), "struct {}\n", to_upper(field.name.default_));
                            std::format_to(std::back_inserter(hpp_peripheral_register), "{{\n");
                            std::format_to(std::back_inserter(hpp_peripheral_register),
                                           "{}(std::uint32_t value_a): data(static_cast<ROData>((value_a & mask) << offset)){{}}\n\n",
                                           to_upper(field.name.default_));

                            std::format_to(std::back_inserter(hpp_peripheral_register), "static constexpr std::size_t offset = {}u;\n", field.offset);
                            std::format_to(std::back_inserter(hpp_peripheral_register), "static constexpr std::size_t width = {}u;\n", field.width);
                            std::format_to(
                                std::back_inserter(hpp_peripheral_register), "static constexpr std::size_t mask = {}u;\n", get_hex_bitmask(field.width));

                            std::format_to(std::back_inserter(hpp_peripheral_register), "\n");
                            std::format_to(std::back_inserter(hpp_peripheral_register), "operator ROData() const\n");
                            std::format_to(std::back_inserter(hpp_peripheral_register), "{{\n");
                            std::format_to(std::back_inserter(hpp_peripheral_register), "return this->data;\n");
                            std::format_to(std::back_inserter(hpp_peripheral_register), "}}\n");

                            std::format_to(std::back_inserter(hpp_peripheral_register), "\n");
                            std::format_to(std::back_inserter(hpp_peripheral_register), "operator std::uint32_t() const\n");
                            std::format_to(std::back_inserter(hpp_peripheral_register), "{{\n");
                            std::format_to(std::back_inserter(hpp_peripheral_register), "return static_cast<std::uint32_t>(this->data);\n");
                            std::format_to(std::back_inserter(hpp_peripheral_register), "}}\n");

                            std::format_to(std::back_inserter(hpp_peripheral_register), "private:\n");
                            std::format_to(std::back_inserter(hpp_peripheral_register), "ROData data;\n");
                            std::format_to(std::back_inserter(hpp_peripheral_register), "}};\n");

                            if (false == field.name.macro.empty())
                            {
                                std::string macro;
                                std::format_to(std::back_inserter(macro),
                                               "#define {} xmcu::soc::{}::{}::{}::{}::{}::{}::{}::{}\n",
                                               field.name.macro,
                                               udd.mcu.vendor,
                                               udd.cpu.architecture,
                                               udd.cpu.name,
                                               udd.mcu.family,
                                               udd.mcu.rm,
                                               peripheral.name,
                                               reg.name,
                                               to_upper(field.name.default_));
                                hpp_peripheral.macros.push_back(macro);
                            }
                        }
                        else if (true == field.indexed && 1u == ro_fields[2].size()) // indexed value for whole register
                        {
                        }

                        std::format_to(std::back_inserter(hpp_peripheral_register), "\n\n");
                    }
                }

                bool wodata_assigment_operator_generated = false;
                if (false == wo_fields[0].empty())
                {
                    std::format_to(std::back_inserter(hpp_peripheral_register), "enum class WOFlag : std::uint32_t\n");
                    std::format_to(std::back_inserter(hpp_peripheral_register), "{{\n");
                    for (const auto& field : wo_fields[0])
                    {
                        std::format_to(std::back_inserter(hpp_peripheral_register), "{} = 0x1u << {}u", field.name.default_, field.offset);

                        if (&field != &(wo_fields[0].back()))
                        {
                            std::format_to(std::back_inserter(hpp_peripheral_register), ",");
                        }

                        std::format_to(std::back_inserter(hpp_peripheral_register), "// {}\n", field.description);

                        if (false == field.name.macro.empty())
                        {
                            std::string macro;

                            std::format_to(std::back_inserter(macro),
                                           "#define {} xmcu::soc::{}::{}::{}::{}::{}::{}::{}::{}\n",
                                           field.name.macro,
                                           udd.mcu.vendor,
                                           udd.cpu.architecture,
                                           udd.cpu.name,
                                           udd.mcu.family,
                                           udd.mcu.rm,
                                           peripheral.name,
                                           reg.name,
                                           field.name.default_);
                            hpp_peripheral.macros.push_back(macro);
                        }
                    }
                    std::format_to(std::back_inserter(hpp_peripheral_register), "}};\n");
                }
                if (false == wo_fields[1].empty())
                {
                    for (const auto& field : wo_fields[1])
                    {
                        if (false == field.name.default_.empty())
                        {
                            std::format_to(std::back_inserter(hpp_peripheral_register), "enum class {} : std::uint32_t\n", field.name.default_);
                            std::format_to(std::back_inserter(hpp_peripheral_register), "{{\n");
                            for (const auto& en : field.enums)
                            {
                                std::format_to(std::back_inserter(hpp_peripheral_register), "{} = {}u << {}u", en.name.default_, en.value, field.offset);

                                if (&en != &(field.enums.back()))
                                {
                                    std::format_to(std::back_inserter(hpp_peripheral_register), ",");
                                }

                                std::format_to(std::back_inserter(hpp_peripheral_register), "// {}\n", en.description);

                                if (false == field.name.macro.empty())
                                {
                                    std::string macro;

                                    std::format_to(std::back_inserter(macro),
                                                   "#define {} xmcu::soc::{}::{}::{}::{}::{}::{}::{}::{}::{}\n",
                                                   en.name.macro,
                                                   udd.mcu.vendor,
                                                   udd.cpu.architecture,
                                                   udd.cpu.name,
                                                   udd.mcu.family,
                                                   udd.mcu.rm,
                                                   peripheral.name,
                                                   reg.name,
                                                   field.name.default_,
                                                   en.name.default_);
                                    hpp_peripheral.macros.push_back(macro);
                                }
                            }
                            std::format_to(std::back_inserter(hpp_peripheral_register), "}};\n");
                        }
                        else if (true == field.indexed && 1u == wo_fields[1].size()) // indexed flag for whole register
                        {
                            std::format_to(std::back_inserter(hpp_peripheral_register), "enum class WOFlag : std::uint32_t\n");
                            std::format_to(std::back_inserter(hpp_peripheral_register), "{{\n");
                            for (const auto& en : field.enums)
                            {
                                std::format_to(std::back_inserter(hpp_peripheral_register), "{} = {}", en.name.default_, en.value);

                                if (&en != &(field.enums.back()))
                                {
                                    std::format_to(std::back_inserter(hpp_peripheral_register), ",");
                                }

                                std::format_to(std::back_inserter(hpp_peripheral_register), "// {}\n", en.description);
                            }
                            std::format_to(std::back_inserter(hpp_peripheral_register), "}};\n");
                            std::format_to(std::back_inserter(hpp_peripheral_register), "using enum WOFlag;\n");

                            if (false == wodata_assigment_operator_generated)
                            {
                                std::format_to(std::back_inserter(hpp_peripheral_register), "\n");
                                std::format_to(std::back_inserter(hpp_peripheral_register), "{}& operator = (WOData data_a)\n", reg.name);
                                std::format_to(std::back_inserter(hpp_peripheral_register), "{{\n");
                                std::format_to(std::back_inserter(hpp_peripheral_register), "this->data = static_cast<Data>(data_a);\n");
                                std::format_to(std::back_inserter(hpp_peripheral_register), "return *this;\n");
                                std::format_to(std::back_inserter(hpp_peripheral_register), "}}\n");

                                wodata_assigment_operator_generated = true;
                            }

                            // add << operator
                            for (const auto& instance : peripheral.instances)
                            {
                                std::string shift_operator;
                                std::format_to(std::back_inserter(shift_operator),
                                               "inline constexpr auto operator << (xmcu::soc::{2}::{3}::{4}::{5}::{6}::{7}::{9}::WOFlag left_a, "
                                               "xmcu::soc::{2}::{3}::{4}::{5}::{6}::{7}::{8} right_a)\n",
                                               to_upper(peripheral.name),
                                               reg.name,
                                               udd.mcu.vendor,
                                               udd.cpu.architecture,
                                               udd.cpu.name,
                                               udd.mcu.family,
                                               udd.mcu.rm,
                                               peripheral.name,
                                               instance.name,
                                               reg.name);
                                std::format_to(std::back_inserter(shift_operator), "{{\n");
                                std::format_to(std::back_inserter(shift_operator),
                                               "return static_cast<xmcu::soc::{0}::{1}::{2}::{3}::{4}::{5}::{6}::WOData>(static_cast<std::uint32_t>(left_a) << "
                                               "(static_cast<std::uint32_t>(right_a) * {7}u));\n",
                                               udd.mcu.vendor,
                                               udd.cpu.architecture,
                                               udd.cpu.name,
                                               udd.mcu.family,
                                               udd.mcu.rm,
                                               peripheral.name,
                                               reg.name,
                                               field.width);
                                std::format_to(std::back_inserter(shift_operator), "}}\n");

                                hpp_peripheral.operators.push_back(shift_operator);
                            }
                        }
                    }
                }
                if (false == wo_fields[2].empty())
                {
                    for (const auto& field : wo_fields[2])
                    {
                        if (false == field.name.default_.empty())
                        {
                            std::format_to(std::back_inserter(hpp_peripheral_register), "// {}\n", field.description);
                            std::format_to(std::back_inserter(hpp_peripheral_register), "struct {}\n", to_upper(field.name.default_));
                            std::format_to(std::back_inserter(hpp_peripheral_register), "{{\n");
                            std::format_to(std::back_inserter(hpp_peripheral_register),
                                           "{}(std::uint32_t value_a): data(static_cast<WOData>((value_a & mask) << offset)){{}}\n\n",
                                           to_upper(field.name.default_));

                            std::format_to(std::back_inserter(hpp_peripheral_register), "static constexpr std::size_t offset = {}u;\n", field.offset);
                            std::format_to(std::back_inserter(hpp_peripheral_register), "static constexpr std::size_t width = {}u;\n", field.width);
                            std::format_to(
                                std::back_inserter(hpp_peripheral_register), "static constexpr std::size_t mask = {}u;\n", get_hex_bitmask(field.width));

                            std::format_to(std::back_inserter(hpp_peripheral_register), "\n");
                            std::format_to(std::back_inserter(hpp_peripheral_register), "operator WOData() const\n");
                            std::format_to(std::back_inserter(hpp_peripheral_register), "{{\n");
                            std::format_to(std::back_inserter(hpp_peripheral_register), "return this->data;\n");
                            std::format_to(std::back_inserter(hpp_peripheral_register), "}}\n");

                            std::format_to(std::back_inserter(hpp_peripheral_register), "\n");
                            std::format_to(std::back_inserter(hpp_peripheral_register), "operator std::uint32_t() const\n");
                            std::format_to(std::back_inserter(hpp_peripheral_register), "{{\n");
                            std::format_to(std::back_inserter(hpp_peripheral_register), "return static_cast<std::uint32_t>(this->data);\n");
                            std::format_to(std::back_inserter(hpp_peripheral_register), "}}\n");

                            std::format_to(std::back_inserter(hpp_peripheral_register), "private:\n");
                            std::format_to(std::back_inserter(hpp_peripheral_register), "WOData data;\n");
                            std::format_to(std::back_inserter(hpp_peripheral_register), "}};\n");

                            if (false == field.name.macro.empty())
                            {
                                std::string macro;
                                std::format_to(std::back_inserter(macro),
                                               "#define {} xmcu::soc::{}::{}::{}::{}::{}::{}::{}::{}\n",
                                               field.name.macro,
                                               udd.mcu.vendor,
                                               udd.cpu.architecture,
                                               udd.cpu.name,
                                               udd.mcu.family,
                                               udd.mcu.rm,
                                               peripheral.name,
                                               reg.name,
                                               to_upper(field.name.default_));
                                hpp_peripheral.macros.push_back(macro);
                            }
                        }
                        else if (true == field.indexed && 1u == wo_fields[2].size()) // indexed value for whole register
                        {
                        }

                        std::format_to(std::back_inserter(hpp_peripheral_register), "\n\n");
                    }
                }

                bool rwdata_assigment_operator_generated = false;
                if (false == rw_fields[0].empty())
                {
                    std::format_to(std::back_inserter(hpp_peripheral_register), "enum class RWFlag : std::uint32_t\n");
                    std::format_to(std::back_inserter(hpp_peripheral_register), "{{\n");
                    for (const auto& field : rw_fields[0])
                    {
                        std::format_to(std::back_inserter(hpp_peripheral_register), "{} = 0x1u << {}u", field.name.default_, field.offset);

                        if (&field != &(rw_fields[0].back()))
                        {
                            std::format_to(std::back_inserter(hpp_peripheral_register), ",");
                        }

                        std::format_to(std::back_inserter(hpp_peripheral_register), "// {}\n", field.description);

                        if (false == field.name.macro.empty())
                        {
                            std::string macro;
                            std::format_to(std::back_inserter(macro),
                                           "#define {} xmcu::soc::{}::{}::{}::{}::{}::{}::{}::{}\n",
                                           field.name.macro,
                                           udd.mcu.vendor,
                                           udd.cpu.architecture,
                                           udd.cpu.name,
                                           udd.mcu.family,
                                           udd.mcu.rm,
                                           peripheral.name,
                                           reg.name,
                                           field.name.default_);
                            hpp_peripheral.macros.push_back(macro);
                        }
                    }
                    std::format_to(std::back_inserter(hpp_peripheral_register), "}};\n");
                }
                if (false == rw_fields[1].empty())
                {
                    for (const auto& field : rw_fields[1])
                    {
                        if (false == field.name.default_.empty())
                        {
                            std::format_to(std::back_inserter(hpp_peripheral_register), "enum class {} : std::uint32_t\n", field.name.default_);
                            std::format_to(std::back_inserter(hpp_peripheral_register), "{{\n");
                            for (const auto& en : field.enums)
                            {
                                std::format_to(std::back_inserter(hpp_peripheral_register), "{} = {}u << {}u", en.name.default_, en.value, field.offset);

                                if (&en != &(field.enums.back()))
                                {
                                    std::format_to(std::back_inserter(hpp_peripheral_register), ",");
                                }

                                std::format_to(std::back_inserter(hpp_peripheral_register), "// {}\n", en.description);

                                if (false == field.name.macro.empty())
                                {
                                    std::string macro;

                                    std::format_to(std::back_inserter(macro),
                                                   "#define {} xmcu::soc::{}::{}::{}::{}::{}::{}::{}::{}::{}\n",
                                                   en.name.macro,
                                                   udd.mcu.vendor,
                                                   udd.cpu.architecture,
                                                   udd.cpu.name,
                                                   udd.mcu.family,
                                                   udd.mcu.rm,
                                                   peripheral.name,
                                                   reg.name,
                                                   field.name.default_,
                                                   en.name.default_);
                                    hpp_peripheral.macros.push_back(macro);
                                }
                            }
                            std::format_to(std::back_inserter(hpp_peripheral_register), "}};\n");
                        }
                        else if (true == field.indexed && 1u == rw_fields[1].size()) // indexed flag for whole register
                        {
                            std::format_to(std::back_inserter(hpp_peripheral_register), "enum class RWFlag : std::uint32_t\n");
                            std::format_to(std::back_inserter(hpp_peripheral_register), "{{\n");
                            for (const auto& en : field.enums)
                            {
                                std::format_to(std::back_inserter(hpp_peripheral_register), "{} = {}", en.name.default_, en.value);

                                if (&en != &(field.enums.back()))
                                {
                                    std::format_to(std::back_inserter(hpp_peripheral_register), ",");
                                }

                                std::format_to(std::back_inserter(hpp_peripheral_register), "// {}\n", en.description);
                            }
                            std::format_to(std::back_inserter(hpp_peripheral_register), "}};\n");
                            std::format_to(std::back_inserter(hpp_peripheral_register), "using enum RWFlag;\n");

                            if (false == rwdata_assigment_operator_generated)
                            {
                                std::format_to(std::back_inserter(hpp_peripheral_register), "\n");
                                std::format_to(std::back_inserter(hpp_peripheral_register), "{}& operator = (RWData data_a)\n", reg.name);
                                std::format_to(std::back_inserter(hpp_peripheral_register), "{{\n");
                                std::format_to(std::back_inserter(hpp_peripheral_register), "this->data = static_cast<Data>(data_a);\n");
                                std::format_to(std::back_inserter(hpp_peripheral_register), "return *this;\n");
                                std::format_to(std::back_inserter(hpp_peripheral_register), "}}\n");

                                rwdata_assigment_operator_generated = true;
                            }

                            // add << operator
                            for (const auto& instance : peripheral.instances)
                            {
                                std::string shift_operator;
                                std::format_to(std::back_inserter(shift_operator), "#if defined ");
                                for (const auto& variant : instance.variants)
                                {
                                    std::format_to(std::back_inserter(shift_operator), "{}", variant);

                                    if (&variant != &(instance.variants.back()))
                                    {
                                        std::format_to(std::back_inserter(shift_operator), " ||");
                                    }
                                }
                                std::format_to(std::back_inserter(shift_operator), "\n");

                                std::format_to(std::back_inserter(shift_operator),
                                               "inline constexpr auto operator << (xmcu::soc::{2}::{3}::{4}::{5}::{6}::{7}::{9}::RWFlag left_a, "
                                               "xmcu::soc::{2}::{3}::{4}::{5}::{6}::{7}::{8} right_a)\n",
                                               to_upper(peripheral.name),
                                               reg.name,
                                               udd.mcu.vendor,
                                               udd.cpu.architecture,
                                               udd.cpu.name,
                                               udd.mcu.family,
                                               udd.mcu.rm,
                                               peripheral.name,
                                               instance.name,
                                               reg.name);
                                std::format_to(std::back_inserter(shift_operator), "{{\n");
                                std::format_to(std::back_inserter(shift_operator),
                                               "return static_cast<xmcu::soc::{0}::{1}::{2}::{3}::{4}::{5}::{6}::RWData>(static_cast<std::uint32_t>(left_a) << "
                                               "(static_cast<std::uint32_t>(right_a) * {7}u));\n",
                                               udd.mcu.vendor,
                                               udd.cpu.architecture,
                                               udd.cpu.name,
                                               udd.mcu.family,
                                               udd.mcu.rm,
                                               peripheral.name,
                                               reg.name,
                                               field.width);
                                std::format_to(std::back_inserter(shift_operator), "}}\n");
                                std::format_to(std::back_inserter(shift_operator), "#endif\n");

                                hpp_peripheral.operators.push_back(shift_operator);
                            }
                        }
                    }
                }
                if (false == rw_fields[2].empty())
                {
                    for (const auto& field : rw_fields[2])
                    {
                        if (false == field.name.default_.empty())
                        {
                            std::format_to(std::back_inserter(hpp_peripheral_register), "// {}\n", field.description);
                            std::format_to(std::back_inserter(hpp_peripheral_register), "struct {}\n", to_upper(field.name.default_));
                            std::format_to(std::back_inserter(hpp_peripheral_register), "{{\n");
                            std::format_to(std::back_inserter(hpp_peripheral_register),
                                           "{}(std::uint32_t value_a): data(static_cast<RWData>((value_a & mask) << offset)){{}}\n\n",
                                           to_upper(field.name.default_));

                            std::format_to(std::back_inserter(hpp_peripheral_register), "static constexpr std::size_t offset = {}u;\n", field.offset);
                            std::format_to(std::back_inserter(hpp_peripheral_register), "static constexpr std::size_t width = {}u;\n", field.width);
                            std::format_to(
                                std::back_inserter(hpp_peripheral_register), "static constexpr std::size_t mask = {}u;\n", get_hex_bitmask(field.width));

                            std::format_to(std::back_inserter(hpp_peripheral_register), "\n");
                            std::format_to(std::back_inserter(hpp_peripheral_register), "operator RWData() const\n");
                            std::format_to(std::back_inserter(hpp_peripheral_register), "{{\n");
                            std::format_to(std::back_inserter(hpp_peripheral_register), "return this->data;\n");
                            std::format_to(std::back_inserter(hpp_peripheral_register), "}}\n");

                            std::format_to(std::back_inserter(hpp_peripheral_register), "\n");
                            std::format_to(std::back_inserter(hpp_peripheral_register), "operator std::uint32_t() const\n");
                            std::format_to(std::back_inserter(hpp_peripheral_register), "{{\n");
                            std::format_to(std::back_inserter(hpp_peripheral_register), "return static_cast<std::uint32_t>(this->data);\n");
                            std::format_to(std::back_inserter(hpp_peripheral_register), "}}\n");

                            std::format_to(std::back_inserter(hpp_peripheral_register), "private:\n");
                            std::format_to(std::back_inserter(hpp_peripheral_register), "RWData data;\n");
                            std::format_to(std::back_inserter(hpp_peripheral_register), "}};\n");

                            if (false == field.name.macro.empty())
                            {
                                std::string macro;
                                std::format_to(std::back_inserter(macro),
                                               "#define {} xmcu::soc::{}::{}::{}::{}::{}::{}::{}::{}\n",
                                               field.name.macro,
                                               udd.mcu.vendor,
                                               udd.cpu.architecture,
                                               udd.cpu.name,
                                               udd.mcu.family,
                                               udd.mcu.rm,
                                               peripheral.name,
                                               reg.name,
                                               to_upper(field.name.default_));
                                hpp_peripheral.macros.push_back(macro);
                            }
                        }
                        else if (true == field.indexed && 1u == rw_fields[2].size()) // indexed value for whole register
                        {
                        }

                        std::format_to(std::back_inserter(hpp_peripheral_register), "\n\n");
                    }
                }

                if (false == ro_fields[0].empty())
                {
                    std::format_to(std::back_inserter(hpp_peripheral_register), "using enum ROFlag;\n");
                }
                if (false == wo_fields[0].empty())
                {
                    std::format_to(std::back_inserter(hpp_peripheral_register), "using enum WOFlag;\n");
                }
                if (false == rw_fields[0].empty())
                {
                    std::format_to(std::back_inserter(hpp_peripheral_register), "using enum RWFlag;\n");
                }

                if (false == ro_fields[0].empty())
                {
                    // no = operators for read only data
                }
                if (false == ro_fields[1].empty())
                {
                    // no = operators for read only data
                }
                if (false == wo_fields[2].empty())
                {
                    // no = operators for read only data
                }

                if (false == wo_fields[0].empty())
                {
                    std::format_to(std::back_inserter(hpp_peripheral_register), "\n");
                    std::format_to(std::back_inserter(hpp_peripheral_register), "{}& operator = (WOData data_a)\n", reg.name);
                    std::format_to(std::back_inserter(hpp_peripheral_register), "{{\n");
                    std::format_to(std::back_inserter(hpp_peripheral_register), "this->data = static_cast<Data>(data_a);\n");
                    std::format_to(std::back_inserter(hpp_peripheral_register), "return *this;\n");
                    std::format_to(std::back_inserter(hpp_peripheral_register), "}}\n");

                    std::format_to(std::back_inserter(hpp_peripheral_register), "\n");
                    std::format_to(std::back_inserter(hpp_peripheral_register), "{}& operator = (WOFlag flag_a)\n", reg.name);
                    std::format_to(std::back_inserter(hpp_peripheral_register), "{{\n");
                    std::format_to(std::back_inserter(hpp_peripheral_register), "this->data = static_cast<Data>(flag_a);\n");
                    std::format_to(std::back_inserter(hpp_peripheral_register), "return *this;\n");
                    std::format_to(std::back_inserter(hpp_peripheral_register), "}}\n");

                    wodata_assigment_operator_generated = true;
                }
                if (false == wo_fields[1].empty())
                {
                    bool b = false;
                    for (const auto& field : wo_fields[1])
                    {
                        if (false == field.name.default_.empty())
                        {
                            std::format_to(std::back_inserter(hpp_peripheral_register), "\n");
                            std::format_to(std::back_inserter(hpp_peripheral_register), "{}& operator = ({} field_a)\n", reg.name, field.name.default_);
                            std::format_to(std::back_inserter(hpp_peripheral_register), "{{\n");
                            std::format_to(std::back_inserter(hpp_peripheral_register), "this->data = static_cast<Data>(field_a);\n");
                            std::format_to(std::back_inserter(hpp_peripheral_register), "return *this;\n");
                            std::format_to(std::back_inserter(hpp_peripheral_register), "}}\n");
                            b = true;
                        }
                    }

                    if (false == wodata_assigment_operator_generated && true == b)
                    {
                        std::format_to(std::back_inserter(hpp_peripheral_register), "\n");
                        std::format_to(std::back_inserter(hpp_peripheral_register), "{}& operator = (WOData data_a)\n", reg.name);
                        std::format_to(std::back_inserter(hpp_peripheral_register), "{{\n");
                        std::format_to(std::back_inserter(hpp_peripheral_register), "this->data = static_cast<Data>(data_a);\n");
                        std::format_to(std::back_inserter(hpp_peripheral_register), "return *this;\n");
                        std::format_to(std::back_inserter(hpp_peripheral_register), "}}\n");

                        wodata_assigment_operator_generated = true;
                    }
                }
                if (false == wo_fields[2].empty())
                {
                    bool b = false;
                    for (const auto& field : wo_fields[2])
                    {
                        if (false == field.name.default_.empty())
                        {
                            std::format_to(std::back_inserter(hpp_peripheral_register), "\n");
                            std::format_to(
                                std::back_inserter(hpp_peripheral_register), "{}& operator = ({} field_a)\n", reg.name, to_upper(field.name.default_));
                            std::format_to(std::back_inserter(hpp_peripheral_register), "{{\n");
                            std::format_to(std::back_inserter(hpp_peripheral_register), "this->data = static_cast<Data>(static_cast<WOData>(field_a));\n");
                            std::format_to(std::back_inserter(hpp_peripheral_register), "return *this;\n");
                            std::format_to(std::back_inserter(hpp_peripheral_register), "}}\n");
                            b = true;
                        }
                    }

                    if (false == wodata_assigment_operator_generated && true == b)
                    {
                        std::format_to(std::back_inserter(hpp_peripheral_register), "\n");
                        std::format_to(std::back_inserter(hpp_peripheral_register), "{}& operator = (WOData data_a)\n", reg.name);
                        std::format_to(std::back_inserter(hpp_peripheral_register), "{{\n");
                        std::format_to(std::back_inserter(hpp_peripheral_register), "this->data = static_cast<Data>(data_a);\n");
                        std::format_to(std::back_inserter(hpp_peripheral_register), "return *this;\n");
                        std::format_to(std::back_inserter(hpp_peripheral_register), "}}\n");

                        wodata_assigment_operator_generated = true;
                    }
                }

                if (false == rw_fields[0].empty())
                {
                    std::format_to(std::back_inserter(hpp_peripheral_register), "\n");
                    std::format_to(std::back_inserter(hpp_peripheral_register), "{}& operator = (RWData data_a)\n", reg.name);
                    std::format_to(std::back_inserter(hpp_peripheral_register), "{{\n");
                    std::format_to(std::back_inserter(hpp_peripheral_register), "this->data = static_cast<Data>(data_a);\n");
                    std::format_to(std::back_inserter(hpp_peripheral_register), "return *this;\n");
                    std::format_to(std::back_inserter(hpp_peripheral_register), "}}\n");

                    std::format_to(std::back_inserter(hpp_peripheral_register), "\n");
                    std::format_to(std::back_inserter(hpp_peripheral_register), "{}& operator = (RWFlag flag_a)\n", reg.name);
                    std::format_to(std::back_inserter(hpp_peripheral_register), "{{\n");
                    std::format_to(std::back_inserter(hpp_peripheral_register), "this->data = static_cast<Data>(flag_a);\n");
                    std::format_to(std::back_inserter(hpp_peripheral_register), "return *this;\n");
                    std::format_to(std::back_inserter(hpp_peripheral_register), "}}\n");

                    rwdata_assigment_operator_generated = true;
                }
                if (false == rw_fields[1].empty())
                {
                    bool b = false;
                    for (const auto& field : rw_fields[1])
                    {
                        if (false == field.name.default_.empty())
                        {
                            std::format_to(std::back_inserter(hpp_peripheral_register), "\n");
                            std::format_to(std::back_inserter(hpp_peripheral_register), "{}& operator = ({} field_a)\n", reg.name, field.name.default_);
                            std::format_to(std::back_inserter(hpp_peripheral_register), "{{\n");
                            std::format_to(std::back_inserter(hpp_peripheral_register), "this->data = static_cast<Data>(field_a);\n");
                            std::format_to(std::back_inserter(hpp_peripheral_register), "return *this;\n");
                            std::format_to(std::back_inserter(hpp_peripheral_register), "}}\n");
                            b = true;
                        }
                    }

                    if (false == rwdata_assigment_operator_generated && true == b)
                    {
                        std::format_to(std::back_inserter(hpp_peripheral_register), "\n");
                        std::format_to(std::back_inserter(hpp_peripheral_register), "{}& operator = (RWData data_a)\n", reg.name);
                        std::format_to(std::back_inserter(hpp_peripheral_register), "{{\n");
                        std::format_to(std::back_inserter(hpp_peripheral_register), "this->data = static_cast<Data>(data_a);\n");
                        std::format_to(std::back_inserter(hpp_peripheral_register), "return *this;\n");
                        std::format_to(std::back_inserter(hpp_peripheral_register), "}}\n");

                        rwdata_assigment_operator_generated = true;
                    }
                }
                if (false == rw_fields[2].empty())
                {
                    bool b = false;
                    for (const auto& field : rw_fields[2])
                    {
                        if (false == field.name.default_.empty())
                        {
                            std::format_to(std::back_inserter(hpp_peripheral_register), "\n");
                            std::format_to(
                                std::back_inserter(hpp_peripheral_register), "{}& operator = ({} field_a)\n", reg.name, to_upper(field.name.default_));
                            std::format_to(std::back_inserter(hpp_peripheral_register), "{{\n");
                            std::format_to(std::back_inserter(hpp_peripheral_register), "this->data = static_cast<Data>(static_cast<RWData>(field_a));\n");
                            std::format_to(std::back_inserter(hpp_peripheral_register), "return *this;\n");
                            std::format_to(std::back_inserter(hpp_peripheral_register), "}}\n");

                            b = true;
                        }
                    }

                    if (false == rwdata_assigment_operator_generated && true == b)
                    {
                        std::format_to(std::back_inserter(hpp_peripheral_register), "\n");
                        std::format_to(std::back_inserter(hpp_peripheral_register), "{}& operator = (RWData data_a)\n", reg.name);
                        std::format_to(std::back_inserter(hpp_peripheral_register), "{{\n");
                        std::format_to(std::back_inserter(hpp_peripheral_register), "this->data = static_cast<Data>(data_a);\n");
                        std::format_to(std::back_inserter(hpp_peripheral_register), "return *this;\n");
                        std::format_to(std::back_inserter(hpp_peripheral_register), "}}\n");

                        rwdata_assigment_operator_generated = true;
                    }
                }

                if (false == wo_fields[0].empty() || false == wo_fields[1].empty() || false == wo_fields[2].empty() || false == rw_fields[0].empty() ||
                    false == rw_fields[1].empty() || false == rw_fields[2].empty())
                {
                    std::format_to(std::back_inserter(hpp_peripheral_register), "\n");
                    std::format_to(std::back_inserter(hpp_peripheral_register), "{}& operator = (Data data_a)\n", reg.name);
                    std::format_to(std::back_inserter(hpp_peripheral_register), "{{\n");
                    std::format_to(std::back_inserter(hpp_peripheral_register), "this->data = data_a;\n");
                    std::format_to(std::back_inserter(hpp_peripheral_register), "return *this;\n");
                    std::format_to(std::back_inserter(hpp_peripheral_register), "}}\n");

                    std::format_to(std::back_inserter(hpp_peripheral_register), "\n");
                    std::format_to(std::back_inserter(hpp_peripheral_register), "operator Data()\n");
                    std::format_to(std::back_inserter(hpp_peripheral_register), "{{\n");
                    std::format_to(std::back_inserter(hpp_peripheral_register), "return this->data;\n");
                    std::format_to(std::back_inserter(hpp_peripheral_register), "}}\n");
                }

                if (false == ro_fields[0].empty() || false == ro_fields[1].empty() || false == ro_fields[2].empty() || false == rw_fields[0].empty() ||
                    false == rw_fields[1].empty() || false == rw_fields[2].empty())
                {
                    std::format_to(std::back_inserter(hpp_peripheral_register), "\n");
                    std::format_to(std::back_inserter(hpp_peripheral_register), "operator Data() const\n");
                    std::format_to(std::back_inserter(hpp_peripheral_register), "{{\n");
                    std::format_to(std::back_inserter(hpp_peripheral_register), "return this->data;\n");
                    std::format_to(std::back_inserter(hpp_peripheral_register), "}}\n");
                }

                if (false == ro_fields[0].empty() || false == ro_fields[1].empty() || false == ro_fields[2].empty() || false == wo_fields[0].empty() ||
                    false == wo_fields[1].empty() || false == wo_fields[2].empty() || false == rw_fields[0].empty() || false == rw_fields[1].empty() ||
                    false == rw_fields[2].empty())
                {
                    std::format_to(std::back_inserter(hpp_peripheral_register), "\n");
                }

                if (false == ro_fields[0].empty() || false == ro_fields[1].empty() || false == ro_fields[2].empty())
                {
                    std::format_to(std::back_inserter(hpp_peripheral_register), "template<typename T> static constexpr bool is_ro_field_v = false;\n");
                }
                if (false == wo_fields[0].empty() || false == wo_fields[1].empty() || false == wo_fields[2].empty())
                {
                    std::format_to(std::back_inserter(hpp_peripheral_register), "template<typename T> static constexpr bool is_wo_field_v = false;\n");
                }
                if (false == rw_fields[0].empty() || false == rw_fields[1].empty() || false == rw_fields[2].empty())
                {
                    std::format_to(std::back_inserter(hpp_peripheral_register), "template<typename T> static constexpr bool is_rw_field_v = false;\n");
                }

                std::format_to(std::back_inserter(hpp_peripheral_register), "\n");

                std::format_to(std::back_inserter(hpp_peripheral_register), "static constexpr std::uint32_t read_mask = 0x{:X}u\n;", read_mask);
                std::format_to(std::back_inserter(hpp_peripheral_register), "static constexpr std::uint32_t write_mask = 0x{:X}u\n;", write_mask);

                std::format_to(std::back_inserter(hpp_peripheral_register), "private:\n");
                std::format_to(std::back_inserter(hpp_peripheral_register), "Data data;\n");
                std::format_to(std::back_inserter(hpp_peripheral_register), "}};\n", reg.name);

                hpp_peripheral.registers.emplace_back(hpp_peripheral_register);
            }

            std::format_to(std::back_inserter(hpp_peripheral.end), "}};\n");

            std::format_to(std::back_inserter(hpp_peripheral.end),
                           "\ntemplate<typename Instance> static [[nodiscard]] constexpr Peripheral* obtain() = delete;\n\n");
            std::format_to(std::back_inserter(hpp_peripheral.end), "}};\n");

            for (const auto& instance : peripheral.instances)
            {
                std::string hpp_instance;
                std::format_to(std::back_inserter(hpp_instance), "#if defined ");
                for (const auto& variant : instance.variants)
                {
                    std::format_to(std::back_inserter(hpp_instance), "{}", variant);

                    if (&variant != &(instance.variants.back()))
                    {
                        std::format_to(std::back_inserter(hpp_instance), " ||");
                    }
                }
                std::format_to(std::back_inserter(hpp_instance),
                               "\ntemplate<> [[nodiscard]] constexpr xmcu::soc::{0}::{1}::{2}::{3}::{4}::{5}::Peripheral* "
                               "xmcu::soc::{0}::{1}::{2}::{3}::{4}::{5}::obtain<xmcu::soc::{0}::{1}::{2}::{3}::{4}::{5}::{6}>(){{return "
                               "reinterpret_cast<xmcu::soc::{0}::{1}::{2}::{3}::{4}::{5}::Peripheral*>({7}u + {8}u);}}\n",
                               udd.mcu.vendor,
                               udd.cpu.architecture,
                               udd.cpu.name,
                               udd.mcu.family,
                               udd.mcu.rm,
                               peripheral.name,
                               instance.name,
                               bus.address,
                               instance.offset);
                std::format_to(std::back_inserter(hpp_instance), "#endif");
                hpp_peripheral.instances.push_back(hpp_instance);
            }

            file.peripherals.emplace_back(hpp_peripheral);
        }
    }

    for (const auto& hpp_peripheral : file.peripherals)
    {
        std::print(p_file, "{}", hpp_peripheral.begin);

        for (const auto& hpp_register : hpp_peripheral.registers)
        {
            std::print(p_file, "{}", hpp_register);
        }

        std::print(p_file, "{}", hpp_peripheral.end);
    }

    std::print(p_file, "}}\n\n");

    for (const auto& hpp_peripheral : file.peripherals)
    {
        for (const auto& hpp_instance : hpp_peripheral.instances)
        {
            std::print(p_file, "{}", hpp_instance);
        }
        std::print(p_file, "\n");
        for (const auto& hpp_operator : hpp_peripheral.operators)
        {
            std::print(p_file, "{}", hpp_operator);
        }

        for (const auto& hpp_macro : hpp_peripheral.macros)
        {
            std::print(p_file, "{}", hpp_macro);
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