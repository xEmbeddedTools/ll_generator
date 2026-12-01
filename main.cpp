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
#include <thread>
#include <vector>

// externals
#include <xjson/Document.hpp>

// this
#include <UniversalDeviceDescriptor.hpp>
#include <VariantWriter.hpp>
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
std::string get_access(UniversalDeviceDescriptor::Access access_a)
{
    if (UniversalDeviceDescriptor::Access::read == access_a)
    {
        return "ReadAccess";
    }
    if (UniversalDeviceDescriptor::Access::write == access_a)
    {
        return "WriteAccess";
    }
    if ((UniversalDeviceDescriptor::Access::read | UniversalDeviceDescriptor::Access::write) == access_a)
    {
        return "ReadWriteAccess";
    }

    return "";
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

std::string_view get_storage_type(std::size_t width_a)
{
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

std::string get_storage_type_declaration(std::string_view name_a, std::size_t width_a)
{
    if (width_a <= 4u)
    {
        return std::format("enum class {} : {};", name_a, get_storage_type(width_a));
    }
    else
    {
        std::string ret;
        std::format_to(std::back_inserter(ret), "struct {}", name_a);
        std::format_to(std::back_inserter(ret), "{{");
        std::size_t i = 0u;
        while (0u != width_a)
        {
            std::format_to(std::back_inserter(ret), "std::uint32_t _{0};", i);
            width_a -= 4u;
            i++;
        }
        std::format_to(std::back_inserter(ret), "}};");

        return ret;
    }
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
                    const auto indexers = instance.get<xjson::Document::Array>("indexers");

                    if (false == name || false == offset || false == variants || 0u == variants.elements_count)
                    {
                        return false;
                    }

                    if (true == indexers)
                    {
                        if (0u == indexers.elements_count)
                        {
                            return false;
                        }

                        for (std::size_t pin_index = 0u; pin_index < indexers.elements_count; pin_index++)
                        {
                            const auto indexer = indexers.get<xjson::Document::Object>(pin_index);

                            if (false == indexer)
                            {
                                return false;
                            }

                            const auto name = indexer.get<xjson::Document::Object>("name");
                            const auto value = indexer.get<xjson::Document::Value>("value");
                            const auto variants = indexer.get<xjson::Document::Array>("variants");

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
    using namespace std::chrono_literals;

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
                const auto indexers_node = instance_node.get<xjson::Document::Array>("indexers");

                UniversalDeviceDescriptor::Bus::Peripheral::Instance instance(instance_node);

                for (std::size_t variant_index = 0u; variant_index < variants_node.elements_count; variant_index++)
                {
                    instance.variants.push_back(variants_node.get<xjson::Document::Value>(variant_index));
                }

                for (std::size_t indexer_index = 0u; indexer_index < indexers_node.elements_count; indexer_index++)
                {
                    const auto pin_node = indexers_node.get<xjson::Document::Object>(indexer_index);
                    const auto variants_node = pin_node.get<xjson::Document::Array>("variants");

                    UniversalDeviceDescriptor::Bus::Peripheral::Instance::Indexer indexer(pin_node);

                    for (std::size_t variant_index = 0u; variant_index < variants_node.elements_count; variant_index++)
                    {
                        indexer.variants.emplace_back(variants_node.get<xjson::Document::Value>(variant_index));
                    }

                    instance.indexers.emplace_back(indexer);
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

                    if (UniversalDeviceDescriptor::Access::read == field.access)
                    {
                        if (true == field.enums.empty() && 1u == field.width)
                        {
                            reg.linear.read_access.flags.push_back(field);
                            reg.read_mask = reg.read_mask | (1u << field.offset);
                        }
                        else if (true == field.enums.empty() && field.width > 1u)
                        {
                            reg.linear.read_access.bitfields.push_back(field);
                            reg.read_mask = reg.read_mask | (get_bitmask(field.width) << field.offset);
                        }
                        else if (false == field.enums.empty())
                        {
                            reg.linear.read_access.enums.push_back(field);
                            reg.read_mask = reg.read_mask | (get_bitmask(field.width) << field.offset);
                        }
                    }
                    if (UniversalDeviceDescriptor::Access::write == field.access)
                    {
                        if (true == field.enums.empty() && 1u == field.width)
                        {
                            reg.linear.write_access.flags.push_back(field);
                            reg.write_mask = reg.write_mask | (1u << field.offset);
                        }
                        else if (true == field.enums.empty() && field.width > 1u)
                        {
                            reg.linear.write_access.bitfields.push_back(field);
                            reg.write_mask = reg.write_mask | (get_bitmask(field.width) << field.offset);
                        }
                        else if (false == field.enums.empty())
                        {
                            reg.linear.write_access.enums.push_back(field);
                            reg.write_mask = reg.write_mask | (get_bitmask(field.width) << field.offset);
                        }
                    }
                    if ((UniversalDeviceDescriptor::Access::read | UniversalDeviceDescriptor::Access::write) == field.access)
                    {
                        if (true == field.enums.empty() && 1u == field.width)
                        {
                            reg.linear.read_write_access.flags.push_back(field);
                            reg.read_write_mask = reg.read_write_mask | (1u << field.offset);
                        }
                        else if (true == field.enums.empty() && field.width > 1u)
                        {
                            reg.linear.read_write_access.bitfields.push_back(field);
                            reg.read_write_mask = reg.read_write_mask | (get_bitmask(field.width) << field.offset);
                        }
                        else if (false == field.enums.empty())
                        {
                            reg.linear.read_write_access.enums.push_back(field);
                            reg.read_write_mask = reg.read_write_mask | (get_bitmask(field.width) << field.offset);
                        }
                    }
                }

                if (looped_field_node.fields_count > 0u)
                {
                    const auto enums_node = looped_field_node.get<xjson::Document::Array>("enums");
                    const auto indexer_node = looped_field_node.get<xjson::Document::Object>("indexer");

                    UniversalDeviceDescriptor::Bus::Peripheral::Register::Looped looped_register(looped_field_node);

                    std::uint32_t mask = 0u;
                    for (std::size_t enum_index = 0u; enum_index < enums_node.elements_count; enum_index++)
                    {
                        const auto enum_node = enums_node.get<xjson::Document::Object>(enum_index);

                        UniversalDeviceDescriptor::Bus::Peripheral::Register::Field::Enum en(enum_node);
                        looped_register.enums.emplace_back(en);

                        mask = mask | (en.value << looped_register.offset);
                    }

                    for (std::size_t i = 0; i < looped_register.count; i++)
                    {
                        mask = mask | (mask << (i * looped_register.width));
                    }

                    reg.looped = looped_register;

                    if (UniversalDeviceDescriptor::Access::read == looped_register.access)
                    {
                        reg.read_mask = mask;
                    }
                    if (UniversalDeviceDescriptor::Access::write == looped_register.access)
                    {
                        reg.write_mask = mask;
                    }
                    if ((UniversalDeviceDescriptor::Access::read | UniversalDeviceDescriptor::Access::write) == looped_register.access)
                    {
                        reg.read_write_mask = mask;
                    }

                    if (true == indexer_node)
                    {
                        UniversalDeviceDescriptor::Bus::Peripheral::Register::Looped::Indexer looped_register_indexer(indexer_node);

                        const auto items_node = indexer_node.get<xjson::Document::Array>("items");

                        for (std::size_t item_index = 0u; item_index < items_node.elements_count; item_index++)
                        {
                            const auto item_node = items_node.get<xjson::Document::Object>(item_index);

                            UniversalDeviceDescriptor::Bus::Peripheral::Register::Looped::Indexer::Item looped_register_indexer_item(item_node);
                            looped_register_indexer.items.push_back(looped_register_indexer_item);
                        }

                        reg.looped.indexer = looped_register_indexer;
                    }
                }

                std::println(stdout, "{} offset: {}, width: {}", reg.name, reg.offset, reg.width);
                peripheral.registers.emplace_back(reg);
            }

            std::size_t looped_registers_count = 0u;
            for (const auto& reg : peripheral.registers)
            {
                if (true == reg.is_looped())
                {
                    looped_registers_count++;
                }
            }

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
    const auto peripheral_namespace =
        std::format("xmcu::soc::{}::{}::{}::{}::{}", udd.mcu.vendor, udd.cpu.architecture, udd.cpu.name, udd.mcu.family, udd.mcu.rm);

    std::println(p_file, "#pragma once\n");
    std::println(p_file, "{}", r::eula);
    std::println(p_file, "// Generation date: {}", local_time);
    std::println(p_file, "// Generator version: {}", generator_version);
    std::println(p_file, "// UDD version: {}\n", udd.version);

    std::println(p_file, "// std");
    std::println(p_file, "#include <cstdint>");
    std::println(p_file, "#include <type_traits>\n");
    std::println(p_file, "namespace {} {{\n", peripheral_namespace);
    std::println(p_file, "{}", r::non_constructible_class);
    std::println(p_file, "{}", r::bit_functions);
    std::println(p_file, "}}\n");
    std::println(p_file, "namespace {} {{", peripheral_namespace); // namespace begin

    for (const auto& bus : udd.buses)
    {
        std::println(p_file, "// BUS: {}", bus.name);

        for (const auto& peripheral : bus.peripherals)
        {
            std::println(stdout, " - generating {0}", peripheral.name);

            std::println(p_file, "// {}", peripheral.description);
            std::println(p_file, "struct {} : private non_constructible", peripheral.name);
            std::println(p_file, "{{");

            for (const auto& instance : peripheral.instances)
            {
                VariantWriter vw2(p_file, instance.variants);
                {
                    std::println(p_file, "enum class {0} : std::uint32_t;", instance.name.default_);
                }
            }

            if (true == peripheral.is_indexed()) // indexed peripheral
            {
                for (const auto& instance : peripheral.instances)
                {
                    VariantWriter vw1(p_file, instance.variants);
                    {
                        std::println(p_file, "enum class {0} : std::uint32_t", instance.name.default_);
                        std::println(p_file, "{{");
                        for (const auto& indexer : instance.indexers)
                        {
                            VariantWriter vw2(p_file, instance.variants);
                            std::println(p_file, "{}{}", indexer.name.default_, &indexer != &(instance.indexers.back()) ? "," : "");
                        }
                        std::println(p_file, "}};");
                    }
                }

                for (const auto& reg : peripheral.registers)
                {
                    if (false == reg.linear.is_empty())
                    {
                        std::println(p_file, "// {}", reg.description);
                        std::println(p_file, "struct {}", reg.name);
                        std::println(p_file, "{{");

                        // looped flags
                        std::println(p_file,
                                     "enum class {0}Looped : {1}{2}",
                                     get_access(reg.looped.access),
                                     get_storage_type(reg.width),
                                     true == reg.looped.enums.empty() ? ";" : "");
                        if (false == reg.looped.enums.empty())
                        {
                            std::println(p_file, "{{");
                            for (const auto& field : reg.looped.enums)
                            {
                                std::println(p_file, "{0} = {1}u{2}", field.name.default_, field.value, &field != &(reg.looped.enums.back()) ? "," : "");
                            }
                            std::println(p_file, "}};");
                        }

                        std::println(p_file, "using enum {0}Looped;", get_access(reg.looped.access));

                        // (1)
                        if (false == reg.linear.read_access.is_empty() || false == reg.linear.write_access.is_empty() ||
                            false == reg.linear.read_write_access.is_empty())
                        {
                            if (false == reg.linear.read_access.is_empty())
                            {
                                if (false == reg.linear.read_access.flags.empty())
                                {
                                    std::println(p_file, "enum class ReadAccessFlag : {}", get_storage_type(reg.width));
                                    std::println(p_file, "{{");
                                    for (const auto& field : reg.linear.read_access.flags)
                                    {
                                        std::println(p_file,
                                                     "{0} = 0x1u << {1}u{2}",
                                                     field.name.default_,
                                                     field.offset,
                                                     &field != &(reg.linear.read_access.flags.back()) ? "," : "");
                                    }
                                    std::println(p_file, "}};");
                                    std::println(p_file, "using enum ReadAccessFlag;");
                                }
                                if (false == reg.linear.read_access.enums.empty())
                                {
                                    // TODO implement
                                    std::println(p_file, "// NOT IMPLEMENTED IN GENERATOR {}, l: {}", generator_version, __LINE__);
                                }
                                if (false == reg.linear.read_access.bitfields.empty())
                                {
                                    // TODO implement
                                    std::println(p_file, "// NOT IMPLEMENTED IN GENERATOR {}, l: {}", generator_version, __LINE__);
                                }
                            }
                            if (false == reg.linear.write_access.is_empty())
                            {
                                if (false == reg.linear.write_access.flags.empty())
                                {
                                    std::println(p_file, "enum class WriteAccessFlag : {}", get_storage_type(reg.width));
                                    std::println(p_file, "{{");
                                    for (const auto& field : reg.linear.write_access.flags)
                                    {
                                        std::println(p_file,
                                                     "{0} = 0x1u << {1}u{2}",
                                                     field.name.default_,
                                                     field.offset,
                                                     &field != &(reg.linear.write_access.flags.back()) ? "," : "");
                                    }
                                    std::println(p_file, "}};");
                                    std::println(p_file, "using enum WriteAccessFlag;");
                                }
                                if (false == reg.linear.write_access.enums.empty())
                                {
                                    // TODO implement
                                    std::println(p_file, "// NOT IMPLEMENTED IN GENERATOR {}, l: {}", generator_version, __LINE__);
                                }
                                if (false == reg.linear.write_access.bitfields.empty())
                                {
                                    // TODO implement
                                    std::println(p_file, "// NOT IMPLEMENTED IN GENERATOR {}, l: {}", generator_version, __LINE__);
                                }
                            }
                            if (false == reg.linear.read_write_access.is_empty())
                            {
                                if (false == reg.linear.read_write_access.flags.empty())
                                {
                                    std::println(p_file, "enum class ReadWriteAccessFlag : {}", get_storage_type(reg.width));
                                    std::println(p_file, "{{");
                                    for (const auto& field : reg.linear.read_write_access.flags)
                                    {
                                        std::println(p_file,
                                                     "{0} = 0x1u << {1}u{2}",
                                                     field.name.default_,
                                                     field.offset,
                                                     &field != &(reg.linear.read_write_access.flags.back()) ? "," : "");
                                    }
                                    std::println(p_file, "}};");

                                    std::println(p_file, "using enum ReadWriteAccessFlag;");
                                }
                                if (false == reg.linear.read_write_access.enums.empty())
                                {
                                    for (const auto& en : reg.linear.read_write_access.enums)
                                    {
                                        std::println(p_file, "enum class {0} : {1}", en.name.default_, get_storage_type(reg.width));
                                        std::println(p_file, "{{");
                                        for (const auto& field : en.enums)
                                        {
                                            std::println(p_file,
                                                         "{0} = {1}u << {2}u{3} // {4}",
                                                         field.name.default_,
                                                         field.value,
                                                         en.offset,
                                                         &field != &(en.enums.back()) ? "," : "",
                                                         field.description);
                                        }
                                        std::println(p_file, "}};");
                                    }
                                }
                                if (false == reg.linear.read_write_access.bitfields.empty())
                                {
                                    for (const auto& bitfield : reg.linear.read_write_access.bitfields)
                                    {
                                        std::println(p_file, "struct {}", bitfield.name.default_);
                                        std::println(p_file, "{{");
                                        std::println(p_file, "{0}({1} value_a)", bitfield.name.default_, get_storage_type(reg.width));
                                        std::println(p_file, ": value((value_a & 0x{0:X}u) << {1}u)", get_bitmask(bitfield.width), bitfield.offset);
                                        std::println(p_file, "{{");
                                        std::println(p_file, "}}");
                                        std::println(p_file, "operator ReadWriteAccessData() const");
                                        std::println(p_file, "{{");
                                        if (reg.width <= 4u)
                                        {
                                            std::println(p_file, "return static_cast<ReadWriteAccessData>(this->value);");
                                        }
                                        else
                                        {
                                            // TODO: implementation
                                            std::println(p_file, "// NOT IMPLEMENTED IN GENERATOR {}, l: {}", generator_version, __LINE__);
                                        }
                                        std::println(p_file, "}}");
                                        std::println(p_file, "private:");
                                        std::println(p_file, "{0} value;", get_storage_type(reg.width));
                                        std::println(p_file, "}};");
                                    }
                                }
                            }

                            if (false == reg.linear.write_access.is_empty())
                            {
                                std::println(p_file, "template<typename T> static constexpr bool is_write_access_field_v = false;");
                            }
                            if (false == reg.linear.read_access.is_empty())
                            {
                                std::println(p_file, "template<typename T> static constexpr bool is_read_access_field_v = false;");
                            }
                            if (false == reg.linear.read_write_access.is_empty())
                            {
                                std::println(p_file, "template<typename T> static constexpr bool is_read_write_access_field_v = false;");
                            }
                        }

                        if (false == reg.linear.write_access.is_empty())
                        {
                            std::println(p_file, "{0}", get_storage_type_declaration("WriteAccessData", reg.width));
                        }
                        if (false == reg.linear.read_access.is_empty())
                        {
                            std::println(p_file, "{0}", get_storage_type_declaration("ReadAccessData", reg.width));
                        }
                        if (false == reg.linear.read_write_access.is_empty())
                        {
                            std::println(p_file, "{0}", get_storage_type_declaration("ReadWriteAccessData", reg.width));
                        }

                        std::print(p_file, "\n");

                        std::println(p_file, "operator {0} const()", get_storage_type(reg.width));
                        std::println(p_file, "{{");
                        std::println(p_file, "return this->v;");
                        std::println(p_file, "}}");

                        std::println(p_file, "{0}({1}Looped flag_a)", reg.name, get_access(reg.looped.access));
                        std::println(p_file, ": v(static_cast<{0}>(flag_a))", get_storage_type(reg.width));
                        std::println(p_file, "{{");
                        std::println(p_file, "}}");

                        std::println(p_file, "private:");
                        std::println(p_file, "{0} v;", get_storage_type(reg.width));
                        std::println(p_file, "}};");
                    }
                    else // no linear flags in register
                    {
                        std::println(p_file, "// {0}", reg.description);
                        std::println(p_file, "enum class {} : {}", reg.name, get_storage_type(reg.width));
                        std::println(p_file, "{{");
                        if (false == reg.looped.enums.empty())
                        {
                            for (const auto& field : reg.looped.enums)
                            {
                                std::println(p_file, "{0} = {1}u{2}", field.name.default_, field.value, &field != &(reg.looped.enums.back()) ? "," : "");
                            }
                        }
                        std::println(p_file, "}};");
                    }
                }

                std::print(p_file, "\n");
                std::println(p_file, "template<typename Indexer> requires std::is_enum<Indexer>::value");
                std::println(p_file, "struct Object;");
                std::println(p_file, "template<typename Indexer> struct Instance");
                std::println(p_file, "{{");
                for (const auto& reg : peripheral.registers)
                {
                    std::println(p_file, "[[no_unique_address]] struct {0}", reg.name);
                    std::println(p_file, "{{");
                    if ((UniversalDeviceDescriptor::Access::read | UniversalDeviceDescriptor::Access::write) == reg.looped.access ||
                        UniversalDeviceDescriptor::Access::write == reg.looped.access)
                    {
                        std::println(p_file, "auto& operator = ({0}::{1} enum_a)", peripheral.name, reg.name);
                        std::println(p_file, "{{");
                        std::println(
                            p_file, "Instance* p_this = reinterpret_cast<Instance*>(Instance::get_parent_address<&Instance::{0}>(this));", to_lower(reg.name));
                        std::println(p_file, "volatile auto* p_r = p_this->p_object->{0}.get_ptr();", to_lower(reg.name));

                        if (reg.width <= 4u)
                        {
                            std::println(
                                p_file,
                                "bit::flag::set(p_r, static_cast<{2}>(0x{0:X}u) << (p_this->index * {1}), static_cast<{2}>(enum_a) << (p_this->index * {1}u));",
                                get_bitmask(reg.looped.width),
                                reg.looped.width,
                                get_storage_type(reg.width));
                        }
                        else
                        {
                            std::println(p_file, "auto* p_arr = reinterpret_cast<volatile std::uint32_t*>(p_r);");
                            std::println(p_file, "const std::size_t shift = ((p_this->index) % {0}u) * {1}u;", 32u / reg.looped.width, reg.looped.width);
                            std::println(
                                p_file,
                                "bit::flag::set(&(p_arr[(p_this->index * {0}u) / {1}u]), 0x{2:X}u << shift, static_cast<std::uint32_t>(enum_a) << shift);",
                                reg.looped.width,
                                32u - (32u % reg.looped.width),
                                get_bitmask(reg.looped.width));
                        }
                        std::println(p_file, "return *this;");
                        std::println(p_file, "}}");
                    }

                    if ((UniversalDeviceDescriptor::Access::read | UniversalDeviceDescriptor::Access::write) == reg.looped.access ||
                        UniversalDeviceDescriptor::Access::read == reg.looped.access)
                    {
                        std::println(p_file, "operator {0}::{1}() const", peripheral.name, reg.name);
                        std::println(p_file, "{{");
                        std::println(
                            p_file, "Instance* p_this = reinterpret_cast<Instance*>(Instance::get_parent_address<&Instance::{0}>(this));", to_lower(reg.name));
                        std::println(p_file, "volatile auto* p_r = p_this->p_object->{0}.get_ptr();", to_lower(reg.name));
                        if (reg.width <= 4u)
                        {
                            std::println(p_file,
                                         "return static_cast<{6}::{0}{5}{1}{4}>(((*p_r) >> (p_this->index * {2}u)) & 0x{3:X}u);",
                                         reg.name,
                                         false == reg.linear.is_empty() ? get_access(reg.looped.access) : "",
                                         reg.looped.width,
                                         get_bitmask(reg.looped.width),
                                         false == reg.linear.is_empty() ? "Looped" : "",
                                         false == reg.linear.is_empty() ? "::" : "",
                                         peripheral.name);
                        }
                        else
                        {
                            std::println(p_file, "auto* p_arr = reinterpret_cast<volatile std::uint32_t*>(p_r);");
                            std::println(p_file, "const std::size_t shift = ((p_this->index) % {0}u) * {1}u;", 32u / reg.looped.width, reg.looped.width);
                            std::println(p_file,
                                         "return static_cast<{0}::{1}>(p_arr[(p_this->index * {2}u) / {3}u] >> (shift) & 0x{4:X}u);",
                                         peripheral.name,
                                         reg.name,
                                         reg.looped.width,
                                         32u - (32u % reg.looped.width),
                                         get_bitmask(reg.looped.width));
                        }
                        std::println(p_file, "}}");
                    }

                    std::println(p_file, "}}{};", to_lower(reg.name));
                }
                std::println(p_file, "private:");
                std::println(p_file, "Instance(Object<Indexer>* p_object_a, std::size_t index_a)");
                std::println(p_file, ": p_object(p_object_a),");
                std::println(p_file, "index(index_a)");
                std::println(p_file, "{{");
                std::println(p_file, "}}");
                std::println(p_file, " template<auto MemberPtr, typename Child> static uintptr_t get_parent_address(const Child* p_child_a)");
                std::println(p_file, "{{");
                std::println(p_file, "const std::size_t offset = reinterpret_cast<std::size_t>(&(reinterpret_cast<Instance*>(0)->*MemberPtr));");
                std::println(p_file, "return reinterpret_cast<uintptr_t>(p_child_a) - offset;");
                std::println(p_file, "}}");
                std::println(p_file, "Object<Indexer> *p_object = nullptr;");
                std::println(p_file, "std::size_t index;");
                std::println(p_file, "\n");
                std::println(p_file, "friend Object<Indexer>;");
                std::println(p_file, "}};");
                std::print(p_file, "\n");

                // indexed object
                std::println(p_file, "template<typename Indexer> requires std::is_enum<Indexer>::value");
                std::println(p_file, "struct Object");
                std::println(p_file, "{{");
                for (const auto& reg : peripheral.registers)
                {
                    std::println(p_file, "// {}", reg.description);
                    std::println(p_file, "struct {}", reg.name);
                    std::println(p_file, "{{");

                    if (reg.width > 4u)
                    {
                        std::println(p_file, "struct Data");
                        std::println(p_file, "{{");
                        {
                            for (std::size_t w = 0u; w < reg.width; w += 4u)
                            {
                                std::println(p_file, "volatile std::uint32_t _{0};", w / 4u);
                            }
                        }
                        std::println(p_file, "}};");
                    }

                    if (UniversalDeviceDescriptor::Access::write == reg.looped.access || false == reg.linear.write_access.is_empty())
                    {
                        std::println(p_file, "{}", get_storage_type_declaration("WriteAccessData", reg.width));
                    }
                    if (UniversalDeviceDescriptor::Access::read == reg.looped.access || false == reg.linear.read_access.is_empty())
                    {
                        std::println(p_file, "{}", get_storage_type_declaration("ReadAccessData", reg.width));
                    }
                    if ((UniversalDeviceDescriptor::Access::read | UniversalDeviceDescriptor::Access::write) == reg.looped.access ||
                        false == reg.linear.read_write_access.is_empty())
                    {
                        std::println(p_file, "{}", get_storage_type_declaration("ReadWriteAccessData", reg.width));
                    }

                    std::print(p_file, "\n");

                    if (UniversalDeviceDescriptor::Access::write == reg.looped.access || false == reg.linear.write_access.is_empty())
                    {
                        if (UniversalDeviceDescriptor::Access::write == reg.looped.access)
                        {
                            std::println(p_file, "{0}& operator = (WriteAccessData data_a)", reg.name);
                            std::println(p_file, "{{");
                            std::println(p_file, "this->data = static_cast<{0}>(data_a);", get_storage_type(reg.width));
                            std::println(p_file, "return *this;");
                            std::println(p_file, "}}");
                        }

                        if (false == reg.linear.write_access.is_empty())
                        {
                            std::println(p_file, "{1}& operator = ({0}::{1}::WriteAccessData data_a)", peripheral.name, reg.name);
                            std::println(p_file, "{{");
                            std::println(p_file, "this->data = static_cast<{0}>(data_a);", get_storage_type(reg.width));
                            std::println(p_file, "return *this;");
                            std::println(p_file, "}}");
                        }
                    }
                    if ((UniversalDeviceDescriptor::Access::read | UniversalDeviceDescriptor::Access::write) == reg.looped.access ||
                        false == reg.linear.read_write_access.is_empty())
                    {
                        std::println(p_file, "{0}& operator = (ReadWriteAccessData data_a)", reg.name);
                        std::println(p_file, "{{");
                        if (reg.width <= 4u)
                        {
                            std::println(p_file, "this->data = static_cast<{0}>(data_a);", get_storage_type(reg.width));
                        }
                        else
                        {
                            for (std::size_t w = 0u; w < reg.width; w += 4u)
                            {
                                std::println(p_file, "this->data._{0} = data_a._{0};", w / 4u);
                            }
                        }
                        std::println(p_file, "return *this;");
                        std::println(p_file, "}}");

                        if (false == reg.linear.read_write_access.is_empty())
                        {
                            std::println(p_file, "{1}& operator = ({0}::{1}::ReadWriteAccessData data_a)", peripheral.name, reg.name);
                            std::println(p_file, "{{");
                            std::println(p_file, "this->data = static_cast<{0}>(data_a);", get_storage_type(reg.width));
                            std::println(p_file, "return *this;");
                            std::println(p_file, "}}");
                        }
                    }

                    if (UniversalDeviceDescriptor::Access::read == reg.looped.access || false == reg.linear.read_access.is_empty())
                    {
                        std::println(p_file, "operator ReadAccessData() const");
                        std::println(p_file, "{{");
                        if (reg.width <= 4u)
                        {
                            std::println(p_file, "return static_cast<ReadAccessData>(this->data & read_mask);");
                        }
                        else
                        {
                            // TODO: implement more flexible solution
                            std::println(p_file, "return ReadAccessData{{._0 = this->data._0 & read_mask, ._1 = this->data._1 & read_mask}};");
                        }
                        std::println(p_file, "}}");
                    }
                    if (UniversalDeviceDescriptor::Access::write == reg.looped.access || false == reg.linear.write_access.is_empty())
                    {
                        std::println(p_file, "operator WriteAccessData() const");
                        std::println(p_file, "{{");
                        if (reg.width <= 4u)
                        {
                            std::println(p_file, "return static_cast<WriteAccessData>(this->data & write_mask);");
                        }
                        else
                        {
                            // TODO: implement more flexible solution
                            std::println(p_file, "return WriteAccessData{{._0 = this->data._0 & write_mask, ._1 = this->data._1 & write_mask}};");
                        }
                        std::println(p_file, "}}");
                    }
                    if ((UniversalDeviceDescriptor::Access::read | UniversalDeviceDescriptor::Access::write) == reg.looped.access ||
                        false == reg.linear.read_write_access.is_empty())
                    {
                        std::println(p_file, "operator ReadWriteAccessData() const");
                        std::println(p_file, "{{");
                        if (reg.width <= 4u)
                        {
                            std::println(p_file, "return static_cast<ReadWriteAccessData>(this->data & read_write_mask);");
                        }
                        else
                        {
                            // TODO: implement more flexible solution
                            std::println(p_file, "return ReadWriteAccessData{{._0 = this->data._0 & read_write_mask, ._1 = this->data._1 & read_write_mask}};");
                        }
                        std::println(p_file, "}}");
                    }

                    std::println(p_file, "private:");

                    std::println(p_file, "volatile {0}* get_ptr()", reg.width <= 4u ? get_storage_type(reg.width) : "Data");
                    std::println(p_file, "{{");
                    std::println(p_file, "return &(this->data);");
                    std::println(p_file, "}}");

                    if (reg.width <= 4u)
                    {
                        std::println(p_file, "volatile {0} data;", get_storage_type(reg.width));
                    }
                    else
                    {
                        std::println(p_file, "Data data;");
                    }

                    if (0x0u != reg.read_mask)
                    {
                        std::println(p_file, "constexpr static std::uint32_t read_mask = 0x{0:X}u;", reg.read_mask);
                    }
                    if (0x0u != reg.write_mask)
                    {
                        std::println(p_file, "constexpr static std::uint32_t write_mask = 0x{0:X}u;", reg.write_mask);
                    }
                    if (0x0u != reg.read_write_mask)
                    {
                        std::println(p_file, "constexpr static std::uint32_t read_write_mask = 0x{0:X}u;", reg.read_write_mask);
                    }
                    std::println(p_file, "friend Instance<Indexer>;");
                    std::println(p_file, "}}{};", to_lower(reg.name));
                }

                std::print(p_file, "\n");
                std::println(p_file, "Instance<Indexer> operator[](Indexer indexer_a)");
                std::println(p_file, "{{");
                std::println(p_file, "return Instance<Indexer> {{ this, static_cast<std::size_t>(indexer_a) }};");
                std::println(p_file, "}}");

                std::println(p_file, "}};");

                std::println(p_file, "template<typename Instance> static Object<Instance>* get_instance() = delete;");
            }
            else // non indexed peripheral
            {
                for (const auto& reg : peripheral.registers)
                {
                    std::println(p_file, "// {0}", reg.description);
                    std::println(p_file, "struct {0}", reg.name);
                    std::println(p_file, "{{");

                    if (reg.width > 4u && true == reg.is_looped())
                    {
                        std::println(p_file, "{}", get_storage_type_declaration("Data", reg.width));
                    }

                    if (reg.width <= 4u)
                    {
                        if (false == reg.linear.read_access.is_empty() ||
                            (true == reg.is_looped() && UniversalDeviceDescriptor::Access::read == reg.looped.access))
                        {
                            std::println(p_file, "{}", get_storage_type_declaration("ReadAccessData", reg.width));
                        }
                        if (false == reg.linear.write_access.is_empty() ||
                            (true == reg.is_looped() && UniversalDeviceDescriptor::Access::write == reg.looped.access))
                        {
                            std::println(p_file, "{}", get_storage_type_declaration("WriteAccessData", reg.width));
                        }
                        if (false == reg.linear.read_write_access.is_empty() ||
                            (true == reg.is_looped() &&
                             (UniversalDeviceDescriptor::Access::read | UniversalDeviceDescriptor::Access::write) == reg.looped.access))
                        {
                            std::println(p_file, "{}", get_storage_type_declaration("ReadWriteAccessData", reg.width));
                        }
                    }

                    // index register
                    if (true == reg.looped.indexer)
                    {
                        std::println(p_file, "enum class {} : std::uint32_t", reg.looped.indexer.name);
                        std::println(p_file, "{{");
                        for (const auto& en : reg.looped.indexer.items)
                        {
                            std::println(p_file, "{} = {}u{}", en.name.default_, en.value, &en != &(reg.looped.indexer.items.back()) ? "," : "");
                        }
                        std::println(p_file, "}};");

                        // looped flags
                        std::println(p_file, "enum class {0}Looped : {1}", get_access(reg.looped.access), get_storage_type(reg.width));
                        std::println(p_file, "{{");
                        for (const auto& field : reg.looped.enums)
                        {
                            std::println(p_file, "{0} = {1}u{2}", field.name.default_, field.value, &field != &(reg.looped.enums.back()) ? "," : "");
                        }
                        std::println(p_file, "}};");
                        std::println(p_file, "using enum {0}Looped;", get_access(reg.looped.access));

                        std::println(p_file, "struct Indexed");
                        std::println(p_file, "{{");
                        if (UniversalDeviceDescriptor::Access::write == reg.looped.access ||
                            (UniversalDeviceDescriptor::Access::read | UniversalDeviceDescriptor::Access::write) == reg.looped.access)
                        {
                            std::println(p_file, "Indexed operator = ({0}Looped data_a)", get_access(reg.looped.access));
                            std::println(p_file, "{{");
                            std::println(p_file, "volatile auto* p_r = p_parent->get_ptr();");
                            if (reg.width <= 4u)
                            {
                                // TODO: implementation
                                std::println(p_file, "// NOT IMPLEMENTED IN GENERATOR {}, l: {}", generator_version, __LINE__);
                            }
                            else
                            {
                                std::println(p_file, "auto* p_arr = reinterpret_cast<volatile std::uint32_t*>(p_r);");
                                std::println(p_file, "const std::size_t shift = ((this->index) % {0}u) * {1}u;", 32u / reg.looped.width, reg.looped.width);
                                std::println(
                                    p_file,
                                    "bit::flag::set(&(p_arr[(this->index * {0}u) / {1}u]), 0x{2:X}u << shift, static_cast<std::uint32_t>(data_a) << shift);",
                                    reg.looped.width,
                                    32u - (32u % reg.looped.width),
                                    get_bitmask(reg.looped.width));
                            }
                            std::println(p_file, "return *this;");
                            std::println(p_file, "}}");
                        }
                        std::println(p_file, "operator {0}Looped()", get_access(reg.looped.access));
                        std::println(p_file, "{{");
                        std::println(p_file, "volatile auto* p_r = p_parent->get_ptr();");
                        std::println(p_file, "auto* p_arr = reinterpret_cast<volatile std::uint32_t*>(p_r);");
                        std::println(p_file, "const std::size_t shift = ((this->index) % {0}u) * {1}u;", 32u / reg.looped.width, reg.looped.width);
                        std::println(p_file,
                                     "return static_cast<{0}Looped>((p_arr[(this->index * {1}u) / {2}u] >> shift) & 0x{3:X}u);",
                                     get_access(reg.looped.access),
                                     reg.looped.width,
                                     32u - (32u % reg.looped.width),
                                     get_bitmask(reg.looped.width));
                        std::println(p_file, "}}");
                        std::println(p_file, "private:");
                        std::println(p_file, "Indexed({0}* p_parent_a, std::size_t index_a)", reg.name);
                        std::println(p_file, ":p_parent(p_parent_a)");
                        std::println(p_file, ",index(index_a)");
                        std::println(p_file, "{{");
                        std::println(p_file, "}}");
                        std::println(p_file, "{0}* p_parent;", reg.name);
                        std::println(p_file, "std::size_t index;");
                        std::println(p_file, "friend struct {0};", reg.name);
                        std::println(p_file, "}};");

                        std::println(p_file, "Indexed operator[]({0} index_a)", reg.looped.indexer.name);
                        std::println(p_file, "{{");
                        std::println(p_file, "return Indexed{{this, static_cast<std::size_t>(index_a)}};");
                        std::println(p_file, "}}");
                    }

                    if (false == reg.linear.read_access.is_empty() || false == reg.linear.write_access.is_empty() ||
                        false == reg.linear.read_write_access.is_empty())
                    {
                        std::print(p_file, "\n");
                        if (false == reg.linear.read_access.is_empty())
                        {
                            if (false == reg.linear.read_access.flags.empty())
                            {
                                std::println(p_file, "enum class ReadAccessFlag : {}", get_storage_type(reg.width));
                                std::println(p_file, "{{");
                                for (const auto& field : reg.linear.read_access.flags)
                                {
                                    std::println(p_file,
                                                 "{0} = 0x1u << {1}u{2} // {3}",
                                                 field.name.default_,
                                                 field.offset,
                                                 &field != &(reg.linear.read_access.flags.back()) ? "," : "",
                                                 field.description);
                                }
                                std::println(p_file, "}};");
                            }
                            if (false == reg.linear.read_access.enums.empty())
                            {
                                for (const auto& en : reg.linear.read_access.enums)
                                {
                                    std::println(p_file, "// {0}", en.description);
                                    std::println(p_file, "enum class {0} : {1}", en.name.default_, get_storage_type(en.width));
                                    std::println(p_file, "{{");
                                    for (const auto& field : en.enums)
                                    {
                                        std::println(p_file,
                                                     "{0} = {1}u << {2}u{3} // {4}",
                                                     field.name.default_,
                                                     field.value,
                                                     en.offset,
                                                     &field != &(en.enums.back()) ? "," : "",
                                                     field.description);
                                    }
                                    std::println(p_file, "}};");
                                }
                            }
                            if (false == reg.linear.read_access.bitfields.empty())
                            {
                                for (const auto& bitfield : reg.linear.read_access.bitfields)
                                {
                                    std::println(p_file, "// {0}", bitfield.description);
                                    std::println(p_file, "struct {}", bitfield.name.default_);
                                    std::println(p_file, "{{");
                                    std::println(p_file, "operator ReadAccessData() const");
                                    std::println(p_file, "{{");
                                    std::println(p_file, "return static_cast<ReadAccessData>(this->value << {0}u);", bitfield.offset);
                                    std::println(p_file, "}}");
                                    std::println(p_file, "private:");
                                    std::println(p_file, "{0} value;", get_storage_type(reg.width));
                                    std::println(p_file, "}};");
                                }
                            }
                        }
                        if (false == reg.linear.write_access.is_empty())
                        {
                            if (false == reg.linear.write_access.flags.empty())
                            {
                                std::println(p_file, "enum class WriteAccessFlag : {}", get_storage_type(reg.width));
                                std::println(p_file, "{{");
                                for (const auto& field : reg.linear.read_write_access.flags)
                                {
                                    std::println(p_file,
                                                 "{0} = 0x1u << {1}u{2} // {3}",
                                                 field.name.default_,
                                                 field.offset,
                                                 &field != &(reg.linear.read_write_access.flags.back()) ? "," : "",
                                                 field.description);
                                }
                                std::println(p_file, "}};");
                            }
                            if (false == reg.linear.write_access.enums.empty())
                            {
                                for (const auto& en : reg.linear.write_access.enums)
                                {
                                    std::println(p_file, "// {0}", en.description);
                                    std::println(p_file, "enum class {0} : {1}", en.name.default_, get_storage_type(en.width));
                                    std::println(p_file, "{{");
                                    for (const auto& field : en.enums)
                                    {
                                        std::println(p_file,
                                                     "{0} = {1}u << {2}u{3} // {4}",
                                                     field.name.default_,
                                                     field.value,
                                                     en.offset,
                                                     &field != &(en.enums.back()) ? "," : "",
                                                     field.description);
                                    }
                                    std::println(p_file, "}};");
                                }
                            }
                            if (false == reg.linear.write_access.bitfields.empty())
                            {
                                for (const auto& bitfield : reg.linear.write_access.bitfields)
                                {
                                    std::println(p_file, "// {0}", bitfield.description);
                                    std::println(p_file, "struct {}", bitfield.name.default_);
                                    std::println(p_file, "{{");
                                    std::println(p_file, "{0}({1} value_a)", bitfield.name.default_, get_storage_type(reg.width));
                                    std::println(p_file, ": value(value_a)");
                                    std::println(p_file, "{{");
                                    std::println(p_file, "}}");
                                    std::println(p_file, "private:");
                                    std::println(p_file, "{0} value;", get_storage_type(reg.width));
                                    std::println(p_file, "}};");
                                }
                            }
                        }
                        if (false == reg.linear.read_write_access.is_empty())
                        {
                            if (false == reg.linear.read_write_access.flags.empty())
                            {
                                std::println(p_file, "enum class ReadWriteAccessFlag : {}", get_storage_type(reg.width));
                                std::println(p_file, "{{");
                                for (const auto& field : reg.linear.read_write_access.flags)
                                {
                                    std::println(p_file,
                                                 "{0} = 0x1u << {1}u{2} // {3}",
                                                 field.name.default_,
                                                 field.offset,
                                                 &field != &(reg.linear.read_write_access.flags.back()) ? "," : "",
                                                 field.description);
                                }
                                std::println(p_file, "}};");
                            }

                            if (false == reg.linear.read_write_access.enums.empty())
                            {
                                for (const auto& en : reg.linear.read_write_access.enums)
                                {
                                    std::println(p_file, "// {0}", en.description);
                                    std::println(p_file, "enum class {0} : {1}", en.name.default_, get_storage_type(reg.width));
                                    std::println(p_file, "{{");
                                    for (const auto& field : en.enums)
                                    {
                                        std::println(p_file,
                                                     "{0} = {1}u << {2}u{3} // {4}",
                                                     field.name.default_,
                                                     field.value,
                                                     en.offset,
                                                     &field != &(en.enums.back()) ? "," : "",
                                                     field.description);
                                    }
                                    std::println(p_file, "}};");
                                }
                            }
                        }

                        if (false == reg.linear.read_access.flags.empty())
                        {
                            std::println(p_file, "using enum ReadAccessFlag;");
                        }
                        if (false == reg.linear.write_access.flags.empty())
                        {
                            std::println(p_file, "using enum WriteAccessFlag;");
                        }
                        if (false == reg.linear.read_write_access.flags.empty())
                        {
                            std::println(p_file, "using enum ReadWriteAccessFlag;");
                        }

                        std::print(p_file, "\n");
                    }
                    if (reg.width > 4u)
                    {
                        if (false == reg.linear.read_access.is_empty() ||
                            (true == reg.is_looped() && UniversalDeviceDescriptor::Access::read == reg.looped.access))
                        {
                            if (reg.width <= 4u)
                            {
                                std::println(p_file, "enum class ReadAccessData : {};", get_storage_type(reg.width));
                            }
                            else
                            {
                                std::println(p_file, "struct ReadAccessData");
                                std::println(p_file, "{{");
                                std::uint32_t w = reg.width;
                                std::size_t i = 0;
                                while (0u != w)
                                {
                                    std::println(p_file, "std::uint32_t _{0};", i);
                                    w -= 4u;
                                    i++;
                                }

                                w = reg.width;
                                i = 0u;

                                std::println(p_file, "ReadAccessData()");
                                while (0u != w)
                                {
                                    std::println(p_file, "{1}_{0}(0x0u)", i, w >= 4u ? (reg.width == w ? ":" : ",") : "");
                                    w -= 4u;
                                    i++;
                                }
                                std::println(p_file, "{{");
                                std::println(p_file, "}}");

                                w = reg.width;
                                i = 0u;

                                std::println(p_file, "ReadAccessData(");
                                while (0u != w)
                                {
                                    std::println(p_file, "std::uint32_t _{0}_a{1}", i, w > 4u ? "," : "");
                                    w -= 4u;
                                    i++;
                                }
                                std::println(p_file, ")");
                                w = reg.width;
                                i = 0u;
                                while (0u != w)
                                {
                                    std::println(p_file, "{1}_{0}(_{0}_a)", i, w >= 4u ? (reg.width == w ? ":" : ",") : "");
                                    w -= 4u;
                                    i++;
                                }
                                std::println(p_file, "{{");
                                std::println(p_file, "}}");

                                std::println(p_file, "ReadAccessData(const Data& data_a)");
                                w = reg.width;
                                i = 0u;
                                while (0u != w)
                                {
                                    std::println(p_file, "{1}_{0}(data_a._{0})", i, w >= 4u ? (reg.width == w ? ":" : ",") : "");
                                    w -= 4u;
                                    i++;
                                }
                                std::println(p_file, "{{");
                                std::println(p_file, "}}");

                                if (false == reg.linear.read_access.flags.empty() && 8u == reg.width)
                                {
                                    std::println(p_file, "ReadAccessData(ReadAccessFlag flag_a)");
                                    std::println(p_file, ": _0(static_cast<std::uint32_t>(static_cast<std::uint64_t>(flag_a) & 0xFFFFFFFFu))");
                                    std::println(p_file, ", _1((static_cast<std::uint32_t>(static_cast<std::uint64_t>(flag_a) >> 32u) & 0xFFFFFFFFu))");
                                    std::println(p_file, "{{");
                                    std::println(p_file, "}}");
                                }

                                std::println(p_file, "}};");
                            }
                        }
                        if (false == reg.linear.write_access.is_empty() ||
                            (true == reg.is_looped() && UniversalDeviceDescriptor::Access::write == reg.looped.access))
                        {
                            // TODO: implementation
                            std::println(p_file, "// NOT IMPLEMENTED IN GENERATOR {}, l: {}", generator_version, __LINE__);
                        }
                        if (false == reg.linear.read_write_access.is_empty() ||
                            (true == reg.is_looped() &&
                             (UniversalDeviceDescriptor::Access::read | UniversalDeviceDescriptor::Access::write) == reg.looped.access))
                        {
                            if (reg.width <= 4u)
                            {
                                std::println(p_file, "enum class ReadWriteAccessData : {};", get_storage_type(reg.width));
                            }
                            else
                            {
                                std::println(p_file, "struct ReadWriteAccessData");
                                std::println(p_file, "{{");
                                std::uint32_t w = reg.width;
                                std::size_t i = 0;
                                while (0u != w)
                                {
                                    std::println(p_file, "std::uint32_t _{0};", i);
                                    w -= 4u;
                                    i++;
                                }

                                w = reg.width;
                                i = 0u;

                                std::println(p_file, "ReadWriteAccessData()");
                                while (0u != w)
                                {
                                    std::println(p_file, "{1}_{0}(0x0u)", i, w >= 4u ? (reg.width == w ? ":" : ",") : "");
                                    w -= 4u;
                                    i++;
                                }
                                std::println(p_file, "{{");
                                std::println(p_file, "}}");

                                w = reg.width;
                                i = 0u;

                                std::println(p_file, "ReadWriteAccessData(");
                                while (0u != w)
                                {
                                    std::println(p_file, "std::uint32_t _{0}_a{1}", i, w > 4u ? "," : "");
                                    w -= 4u;
                                    i++;
                                }
                                std::println(p_file, ")");
                                w = reg.width;
                                i = 0u;
                                while (0u != w)
                                {
                                    std::println(p_file, "{1}_{0}(_{0}_a)", i, w >= 4u ? (reg.width == w ? ":" : ",") : "");
                                    w -= 4u;
                                    i++;
                                }
                                std::println(p_file, "{{");
                                std::println(p_file, "}}");

                                std::println(p_file, "ReadWriteAccessData(const Data& data_a)");
                                w = reg.width;
                                i = 0u;
                                while (0u != w)
                                {
                                    std::println(p_file, "{1}_{0}(data_a._{0})", i, w >= 4u ? (reg.width == w ? ":" : ",") : "");
                                    w -= 4u;
                                    i++;
                                }
                                std::println(p_file, "{{");
                                std::println(p_file, "}}");

                                if (false == reg.linear.read_write_access.flags.empty() && 8u == reg.width)
                                {
                                    std::println(p_file, "ReadWriteAccessData(ReadWriteAccessFlag flag_a)");
                                    std::println(p_file, ": _0(static_cast<std::uint32_t>(static_cast<std::uint64_t>(flag_a) & 0xFFFFFFFFu))");
                                    std::println(p_file, ", _1((static_cast<std::uint32_t>(static_cast<std::uint64_t>(flag_a) >> 32u) & 0xFFFFFFFFu))");
                                    std::println(p_file, "{{");
                                    std::println(p_file, "}}");
                                }

                                std::println(p_file, "}};");
                            }
                        }
                    }

                    if (false == reg.linear.read_write_access.bitfields.empty())
                    {
                        for (const auto& bitfield : reg.linear.read_write_access.bitfields)
                        {
                            std::println(p_file, "// {0}", bitfield.description);
                            std::println(p_file, "struct {}", bitfield.name.default_);
                            std::println(p_file, "{{");
                            std::println(p_file, "{0}({1} value_a)", bitfield.name.default_, get_storage_type(reg.width));
                            std::println(p_file, ": value((value_a & 0x{0:X}u) << {1}u)", get_bitmask(bitfield.width), bitfield.offset);
                            std::println(p_file, "{{");
                            std::println(p_file, "}}");
                            std::println(p_file, "operator ReadWriteAccessData() const");
                            std::println(p_file, "{{");
                            if (reg.width <= 4u)
                            {
                                std::println(p_file, "return static_cast<ReadWriteAccessData>(this->value);");
                            }
                            else
                            {
                                // TODO: implementation
                                std::println(p_file, "// NOT IMPLEMENTED IN GENERATOR {}, l: {}", generator_version, __LINE__);
                                std::println(p_file, "return ReadWriteAccessData{{}};");
                            }
                            std::println(p_file, "}}");
                            std::println(p_file, "private:");
                            std::println(p_file, "{0} value;", get_storage_type(reg.width));
                            std::println(p_file, "friend {0};", reg.name);
                            std::println(p_file, "}};");
                        }
                    }

                    if (false == reg.linear.read_access.is_empty() || (true == reg.looped && UniversalDeviceDescriptor::Access::read == reg.looped.access))
                    {
                        std::println(p_file, "template<typename T> static constexpr bool is_read_access_field_v = false;");
                    }
                    if (false == reg.linear.write_access.is_empty() || (true == reg.looped && UniversalDeviceDescriptor::Access::write == reg.looped.access))
                    {
                        std::println(p_file, "template<typename T> static constexpr bool is_write_access_field_v = false;");
                    }
                    if (false == reg.linear.read_write_access.is_empty() ||
                        (true == reg.looped && (UniversalDeviceDescriptor::Access::read | UniversalDeviceDescriptor::Access::write) == reg.looped.access))
                    {
                        std::println(p_file, "template<typename T> static constexpr bool is_read_write_access_field_v = false;");
                    }

                    if (false == reg.linear.write_access.is_empty())
                    {
                        if (false == reg.linear.write_access.flags.empty())
                        {
                            std::println(p_file, "{0}& operator = (WriteAccessFlag flag_a)", reg.name);
                            std::println(p_file, "{{");
                            std::println(p_file, "this->data = static_cast<{0}>(flag_a);", get_storage_type(reg.width));
                            std::println(p_file, "return *this;");
                            std::println(p_file, "}}");
                        }
                        if (false == reg.linear.write_access.enums.empty())
                        {
                            for (const auto& en : reg.linear.write_access.enums)
                            {
                                std::println(p_file, "{0}& operator = ({1} flag_a)", reg.name, en.name.default_);
                                std::println(p_file, "{{");
                                std::println(p_file, "this->data = static_cast<{0}>(flag_a);", get_storage_type(reg.width));
                                std::println(p_file, "return *this;");
                                std::println(p_file, "}}");
                            }
                        }
                        if (false == reg.linear.write_access.bitfields.empty())
                        {
                            for (const auto& bitfield : reg.linear.write_access.bitfields)
                            {
                                // TODO: implementation
                                std::println(p_file, "{0}& operator = ({1} bitfield_a)", reg.name, bitfield.name.default_);
                                std::println(p_file, "{{");
                                std::println(p_file, "// NOT IMPLEMENTED IN GENERATOR {}, l: {}", generator_version, __LINE__);
                                std::println(p_file, "return *this;");
                                std::println(p_file, "}}");
                            }
                        }

                        std::println(p_file, "{0}& operator = (WriteAccessData data_a)", reg.name);
                        std::println(p_file, "{{");
                        std::println(p_file, "this->data = static_cast<{0}>(data_a);", get_storage_type(reg.width));
                        std::println(p_file, "return *this;");
                        std::println(p_file, "}}");
                    }
                    if (false == reg.linear.read_write_access.is_empty() ||
                        (false == peripheral.is_indexed() && true == reg.is_looped() &&
                         (UniversalDeviceDescriptor::Access::read | UniversalDeviceDescriptor::Access::write) == reg.looped.access))
                    {
                        if (false == reg.linear.read_write_access.flags.empty())
                        {
                            std::println(p_file, "{0}& operator = (ReadWriteAccessFlag flag_a)", reg.name);
                            std::println(p_file, "{{");
                            if (reg.width <= 4u)
                            {
                                std::println(p_file, "this->data = static_cast<{0}>(flag_a);", get_storage_type(reg.width));
                            }
                            else
                            {
                                std::println(p_file, "this->data._0 = static_cast<std::uint32_t>(static_cast<std::uint64_t>(flag_a) & 0xFFFFFFFFu);");
                                std::println(p_file, "this->data._1 = static_cast<std::uint32_t>(static_cast<std::uint64_t>(flag_a) >> 32u) & 0xFFFFFFFFu;");
                            }
                            std::println(p_file, "return *this;");
                            std::println(p_file, "}}");
                        }
                        if (false == reg.linear.read_write_access.enums.empty())
                        {
                            for (const auto& en : reg.linear.read_write_access.enums)
                            {
                                std::println(p_file, "{0}& operator = ({1} flag_a)", reg.name, en.name.default_);
                                std::println(p_file, "{{");
                                std::println(p_file, "this->data = static_cast<{0}>(flag_a);", get_storage_type(reg.width));
                                std::println(p_file, "return *this;");
                                std::println(p_file, "}}");
                            }
                        }
                        if (false == reg.linear.read_write_access.bitfields.empty())
                        {
                            for (const auto& bitfield : reg.linear.read_write_access.bitfields)
                            {
                                // TODO: implementation
                                std::println(p_file, "{0}& operator = ({1} bitfield_a)", reg.name, bitfield.name.default_);
                                std::println(p_file, "{{");
                                if (reg.width <= 4u)
                                {
                                    std::println(p_file, "this->data = bitfield_a.value;");
                                }
                                else
                                {
                                    std::println(p_file, "// NOT IMPLEMENTED IN GENERATOR {}, l: {}", generator_version, __LINE__);
                                }
                                std::println(p_file, "return *this;");
                                std::println(p_file, "}}");
                            }
                        }

                        std::println(p_file, "{0}& operator = (ReadWriteAccessData data_a)", reg.name);
                        std::println(p_file, "{{");
                        if (reg.width <= 4u)
                        {
                            std::println(p_file, "this->data = static_cast<{0}>(data_a);", get_storage_type(reg.width));
                        }
                        else
                        {
                            for (std::size_t i = 0; i < reg.width / 4u; i++)
                            {
                                std::println(p_file, "this->data._{0} = data_a._{0};", i);
                            }
                        }
                        std::println(p_file, "return *this;");
                        std::println(p_file, "}}");
                    }

                    if (false == reg.linear.read_access.is_empty()) // TODO: add support for >64 bit registers and looped registers
                    {
                        std::println(p_file, "operator ReadAccessData() const");
                        std::println(p_file, "{{");
                        if (reg.width <= 4u)
                        {
                            std::println(p_file, "return static_cast<ReadAccessData>(this->data & read_mask);");
                        }
                        else
                        {
                            std::print(p_file, "return ReadAccessData(");
                            std::uint32_t w = reg.width;
                            std::size_t i = 0;
                            while (0u != w)
                            {
                                std::println(p_file, "this->data._{0} & read_mask{1}", i, w > 4u ? "," : "");
                                w -= 4u;
                                i++;
                            }

                            std::println(p_file, ");");
                        }
                        std::println(p_file, "}}");
                    }
                    if (false == reg.linear.write_access.is_empty()) // TODO: add support for >64 bit registers and looped registers
                    {
                        std::println(p_file, "operator WriteAccessData() const");
                        std::println(p_file, "{{");
                        std::println(p_file, "return static_cast<WriteAccessData>(this->data & write_mask);");
                        std::println(p_file, "}}");
                    }
                    if (false == reg.linear.read_write_access.is_empty())
                    {
                        std::println(p_file, "operator ReadWriteAccessData() const");
                        std::println(p_file, "{{");
                        if (reg.width <= 4u)
                        {
                            std::println(p_file, "return static_cast<ReadWriteAccessData>(this->data & read_write_mask);");
                        }
                        else
                        {
                            std::print(p_file, "return ReadWriteAccessData(");
                            std::uint32_t w = reg.width;
                            std::size_t i = 0;
                            while (0u != w)
                            {
                                std::println(p_file, "this->data._{0} & read_write_mask{1}", i, w > 4u ? "," : "");
                                w -= 4u;
                                i++;
                            }

                            std::println(p_file, ");");
                        }
                        std::println(p_file, "}}");
                    }

                    std::println(p_file, "private:");

                    if (reg.width <= 4u)
                    {
                        std::println(p_file, "volatile {} data;", get_storage_type(reg.width));
                    }
                    else
                    {
                        std::println(p_file, "Data data;");
                    }

                    if (0x0u != reg.read_mask)
                    {
                        std::println(p_file, "constexpr static std::uint32_t read_mask = 0x{0:X}u;", reg.read_mask);
                    }
                    if (0x0u != reg.write_mask)
                    {
                        std::println(p_file, "constexpr static std::uint32_t write_mask = 0x{0:X}u;", reg.write_mask);
                    }
                    if (0x0u != reg.read_write_mask)
                    {
                        std::println(p_file, "constexpr static std::uint32_t read_write_mask = 0x{0:X}u;", reg.read_write_mask);
                    }

                    if (true == reg.is_looped())
                    {
                        std::println(p_file, "volatile {0}* get_ptr()", reg.width <= 4u ? get_storage_type(reg.width) : "Data");
                        std::println(p_file, "{{");
                        std::println(p_file, "return &(this->data);");
                        std::println(p_file, "}}");
                    }

                    std::println(p_file, "}};");
                }
                std::println(p_file, "struct Object");
                std::println(p_file, "{{");

                std::uint32_t offset = 0x0u;
                std::uint32_t idx = 0u;
                for (const auto& reg : peripheral.registers)
                {
                    std::uint32_t padding = reg.offset - offset;

                    if (padding > 0u)
                    {
                        for (; padding >= 4u; padding -= 4u)
                        {
                            std::println(p_file, "const std::uint32_t reserved_{0}; // Reserved", idx);
                            idx++;
                        }

                        if (padding > 0u)
                        {
                            switch (padding)
                            {
                                case 1: {
                                    std::println(p_file, "const std::byte reserved_{0}; // Reserved", idx, padding);
                                }
                                break;
                                case 2: {
                                    std::println(p_file, "const std::uint16_t reserved_{0}; // Reserved", idx);
                                }
                                break;
                                case 3: {
                                    std::println(p_file, "const std::byte reserved_{0}[{1}]; // Reserved", idx, padding);
                                }
                                break;
                                case 4: {
                                    std::println(p_file, "const std::uint32_t reserved_{0}; // Reserved", idx);
                                }
                                break;
                            }
                            idx++;
                        }
                    }

                    std::println(p_file, "{0} {1}; // {2}", reg.name, to_lower(reg.name), reg.description);

                    offset += reg.width;
                }
                std::println(p_file, "}};");
                std::println(p_file, "template<typename Instance> static Object* get_instance() = delete;");
            }

            std::println(p_file, "}};");
        }
    }

    std::print(p_file, "\n");

    for (const auto& bus : udd.buses)
    {
        for (const auto& peripheral : bus.peripherals)
        {
            for (const auto& reg : peripheral.registers)
            {
                if (false == peripheral.is_indexed() &&
                    (false == reg.linear.read_access.is_empty() || (true == reg.looped && UniversalDeviceDescriptor::Access::read == reg.looped.access)))
                {
                    std::println(p_file, "template<> constexpr bool {0}::{1}::is_read_access_field_v<{0}::{1}> = true;", peripheral.name, reg.name);

                    if (true == reg.is_looped() && UniversalDeviceDescriptor::Access::read == reg.looped.access)
                    {
                        std::println(p_file,
                                     "template<> constexpr bool {0}::{1}::is_read_access_field_v<{0}::{1}::ReadAccessLooped> = true;",
                                     peripheral.name,
                                     reg.name);
                    }

                    std::println(
                        p_file, "template<> constexpr bool {0}::{1}::is_read_access_field_v<{0}::{1}::ReadAccessData> = true;", peripheral.name, reg.name);

                    if (false == reg.linear.read_access.flags.empty())
                    {
                        std::println(
                            p_file, "template<> constexpr bool {0}::{1}::is_read_access_field_v<{0}::{1}::ReadAccessFlag> = true;", peripheral.name, reg.name);
                    }
                    if (false == reg.linear.read_access.enums.empty())
                    {
                        for (const auto& en : reg.linear.read_access.enums)
                        {
                            std::println(p_file,
                                         "template<> constexpr bool {0}::{1}::is_read_access_field_v<{0}::{1}::{2}> = true;",
                                         peripheral.name,
                                         reg.name,
                                         en.name.default_);
                        }
                    }
                    if (false == reg.linear.read_access.bitfields.empty())
                    {
                        for (const auto& bitfield : reg.linear.read_access.bitfields)
                        {
                            std::println(p_file,
                                         "template<> constexpr bool {0}::{1}::is_read_access_field_v<{0}::{1}::{2}> = true;",
                                         peripheral.name,
                                         reg.name,
                                         bitfield.name.default_);
                        }
                    }
                }
                if (false == peripheral.is_indexed() &&
                    (false == reg.linear.write_access.is_empty() || (true == reg.looped && UniversalDeviceDescriptor::Access::write == reg.looped.access)))
                {
                    std::println(p_file, "template<> constexpr bool {0}::{1}::is_write_access_field_v<{0}::{1}> = true;", peripheral.name, reg.name);

                    if (true == reg.is_looped() && UniversalDeviceDescriptor::Access::write == reg.looped.access)
                    {
                        std::println(p_file,
                                     "template<> constexpr bool {0}::{1}::is_write_access_field_v<{0}::{1}::WriteAccessLooped> = true;",
                                     peripheral.name,
                                     reg.name);
                    }

                    std::println(
                        p_file, "template<> constexpr bool {0}::{1}::is_write_access_field_v<{0}::{1}::WriteAccessData> = true;", peripheral.name, reg.name);

                    if (false == reg.linear.write_access.enums.empty())
                    {
                        for (const auto& en : reg.linear.write_access.enums)
                        {
                            std::println(p_file,
                                         "template<> constexpr bool {0}::{1}::is_write_access_field_v<{0}::{1}::{2}> = true;",
                                         peripheral.name,
                                         reg.name,
                                         en.name.default_);
                        }
                    }
                    if (false == reg.linear.write_access.bitfields.empty())
                    {
                        for (const auto& bitfield : reg.linear.write_access.bitfields)
                        {
                            std::println(p_file,
                                         "template<> constexpr bool {0}::{1}::is_write_access_field_v<{0}::{1}::{2}> = true;",
                                         peripheral.name,
                                         reg.name,
                                         bitfield.name.default_);
                        }
                    }
                }
                if (false == peripheral.is_indexed() &&
                    (false == reg.linear.read_write_access.is_empty() ||
                     (true == reg.looped && (UniversalDeviceDescriptor::Access::read | UniversalDeviceDescriptor::Access::write) == reg.looped.access)))
                {
                    std::println(p_file, "template<> constexpr bool {0}::{1}::is_read_write_access_field_v<{0}::{1}> = true;", peripheral.name, reg.name);

                    if (true == reg.is_looped() && (UniversalDeviceDescriptor::Access::read | UniversalDeviceDescriptor::Access::write) == reg.looped.access)
                    {
                        std::println(p_file,
                                     "template<> constexpr bool {0}::{1}::is_read_write_access_field_v<{0}::{1}::ReadWriteAccessLooped> = true;",
                                     peripheral.name,
                                     reg.name);
                    }

                    std::println(p_file,
                                 "template<> constexpr bool {0}::{1}::is_read_write_access_field_v<{0}::{1}::ReadWriteAccessData> = true;",
                                 peripheral.name,
                                 reg.name);

                    if (false == reg.linear.read_write_access.flags.empty())
                    {
                        std::println(p_file,
                                     "template<> constexpr bool {0}::{1}::is_read_write_access_field_v<{0}::{1}::ReadWriteAccessFlag> = true;",
                                     peripheral.name,
                                     reg.name);
                    }
                    if (false == reg.linear.read_write_access.enums.empty())
                    {
                        for (const auto& en : reg.linear.read_write_access.enums)
                        {
                            std::println(p_file,
                                         "template<> constexpr bool {0}::{1}::is_read_write_access_field_v<{0}::{1}::{2}> = true;",
                                         peripheral.name,
                                         reg.name,
                                         en.name.default_);
                        }
                    }
                    if (false == reg.linear.read_write_access.bitfields.empty())
                    {
                        for (const auto& bitfield : reg.linear.read_write_access.bitfields)
                        {
                            std::println(p_file,
                                         "template<> constexpr bool {0}::{1}::is_read_write_access_field_v<{0}::{1}::{2}> = true;",
                                         peripheral.name,
                                         reg.name,
                                         bitfield.name.default_);
                        }
                    }
                }

                if (false == reg.linear.read_access.is_empty() ||
                    (false == peripheral.is_indexed() && true == reg.looped && UniversalDeviceDescriptor::Access::read == reg.looped.access))
                {
                    std::println(
                        p_file, "template<typename Field> concept {0}_{1}_ReadAccess = {0}::{1}::is_read_access_field_v<Field>;", peripheral.name, reg.name);
                }
                if (false == reg.linear.write_access.is_empty() ||
                    (false == peripheral.is_indexed() && true == reg.looped && UniversalDeviceDescriptor::Access::write == reg.looped.access))
                {
                    std::println(
                        p_file, "template<typename Field> concept {0}_{1}_WriteAccess = {0}::{1}::is_write_access_field_v<Field>;", peripheral.name, reg.name);
                }
                if (false == reg.linear.read_write_access.is_empty() ||
                    (false == peripheral.is_indexed() && true == reg.looped &&
                     (UniversalDeviceDescriptor::Access::read | UniversalDeviceDescriptor::Access::write) == reg.looped.access))
                {
                    std::println(p_file,
                                 "template<typename Field> concept {0}_{1}_ReadWriteAccess = {0}::{1}::is_read_write_access_field_v<Field>;",
                                 peripheral.name,
                                 reg.name);
                }
            }
        }
    }

    std::println(p_file, "}}"); // namespace end

    for (const auto& bus : udd.buses)
    {
        for (const auto& peripheral : bus.peripherals)
        {
            std::print(p_file, "\n");
            std::println(p_file, "// {0}", peripheral.name);

            for (const auto& instance : peripheral.instances)
            {
                VariantWriter vw2(p_file, instance.variants);
                {
                    if (true == peripheral.is_indexed())
                    {
                        std::println(p_file,
                                     "template<> {0}::{1}::Object<{0}::{1}::{2}>* {0}::{1}::get_instance<{0}::{1}::{2}>()",
                                     peripheral_namespace,
                                     peripheral.name,
                                     instance.name.default_);
                        std::println(p_file, "{{");
                        std::println(p_file,
                                     "return reinterpret_cast<{0}::{1}::Object<{0}::{1}::{4}>*>({2} + {3});",
                                     peripheral_namespace,
                                     peripheral.name,
                                     bus.address,
                                     instance.offset,
                                     instance.name.default_);
                        std::println(p_file, "}};");
                    }
                    else
                    {
                        std::println(p_file,
                                     "template<> {0}::{1}::Object* {0}::{1}::get_instance<{0}::{1}::{2}>()",
                                     peripheral_namespace,
                                     peripheral.name,
                                     instance.name.default_);
                        std::println(p_file, "{{");
                        std::println(p_file,
                                     "return reinterpret_cast<{0}::{1}::Object*>({2} + {3});",
                                     peripheral_namespace,
                                     peripheral.name,
                                     bus.address,
                                     instance.offset);
                        std::println(p_file, "}};");
                    }
                }
            }

            if (false == peripheral.is_indexed())
            {
                for (const auto& reg : peripheral.registers)
                {
                    if (false == reg.linear.read_access.is_empty() ||
                        (false == peripheral.is_indexed() && true == reg.is_looped() && UniversalDeviceDescriptor::Access::read == reg.looped.access))
                    {
                        std::println(p_file,
                                     "template<{0}::{1}_{2}_ReadAccess L> constexpr inline auto operator~(L left_a)",
                                     peripheral_namespace,
                                     peripheral.name,
                                     reg.name);
                        std::println(p_file, "{{");
                        std::println(p_file, "using ReadAccessData = {0}::{1}::{2}::ReadAccessData;", peripheral_namespace, peripheral.name, reg.name);
                        if (reg.width <= 4u)
                        {
                            std::println(p_file, "return static_cast<ReadAccessData>(~static_cast<std::underlying_type_t<L>>(left_a));");
                        }
                        else
                        {
                            std::println(p_file, "ReadAccessData r {{ left_a }};");
                            std::println(p_file, "return ReadAccessData{{~r._0, ~r._1}};"); // TODO: implement more flexible solution
                        }
                        std::println(p_file, "}}");

                        std::println(p_file,
                                     "template<{0}::{1}_{2}_ReadAccess L, {0}::{1}_{2}_ReadAccess R> constexpr inline auto operator | (L left_a, R right_a)",
                                     peripheral_namespace,
                                     peripheral.name,
                                     reg.name);
                        std::println(p_file, "{{");
                        std::println(p_file, "using ReadAccessData = {0}::{1}::{2}::ReadAccessData;", peripheral_namespace, peripheral.name, reg.name);
                        if (reg.width <= 4u)
                        {
                            std::println(p_file,
                                         "return static_cast<ReadAccessData>(static_cast<{3}>(static_cast<ReadAccessData>(left_a)) | "
                                         "static_cast<{3}>(static_cast<ReadAccessData>(right_a)));",
                                         peripheral_namespace,
                                         peripheral.name,
                                         reg.name,
                                         get_storage_type(reg.width));
                        }
                        else
                        {
                            std::println(p_file, "ReadAccessData l {{left_a}};");
                            std::println(p_file, "ReadAccessData r {{right_a}};");
                            std::print(p_file, "return ReadAccessData {{");
                            for (std::size_t i = 0u; i < reg.width / 4u; i++)
                            {
                                std::println(p_file, "l._{0} | r._{0} {1}", i, i + 1u < reg.width / 4u ? "," : "");
                            }
                            std::println(p_file, "}};");
                        }
                        std::println(p_file, "}}");

                        std::println(p_file,
                                     "template<{0}::{1}_{2}_ReadAccess L, {0}::{1}_{2}_ReadAccess R> constexpr inline auto operator & (L left_a, R right_a)",
                                     peripheral_namespace,
                                     peripheral.name,
                                     reg.name);
                        std::println(p_file, "{{");
                        std::println(p_file, "using ReadAccessData = {0}::{1}::{2}::ReadAccessData;", peripheral_namespace, peripheral.name, reg.name);
                        if (reg.width <= 4u)
                        {
                            std::println(p_file,
                                         "return static_cast<ReadAccessData>(static_cast<{3}>(static_cast<ReadAccessData>(left_a)) & "
                                         "static_cast<{3}>(static_cast<ReadAccessData>(right_a)));",
                                         peripheral_namespace,
                                         peripheral.name,
                                         reg.name,
                                         get_storage_type(reg.width));
                        }
                        else
                        {
                            std::println(p_file, "const ReadAccessData l {{left_a}};");
                            std::println(p_file, "const ReadAccessData r {{right_a}};");
                            std::print(p_file, "return ReadAccessData {{");
                            for (std::size_t i = 0u; i < reg.width / 4u; i++)
                            {
                                std::println(p_file, "l._{0} & r._{0} {1}", i, i + 1u < reg.width / 4u ? "," : "");
                            }
                            std::println(p_file, "}};");
                        }

                        std::println(p_file, "}}");

                        std::println(p_file,
                                     "template<{0}::{1}_{2}_ReadAccess L, {0}::{1}_{2}_ReadAccess R> requires(false == std::is_same_v<L,R>) constexpr inline "
                                     "auto operator == (L left_a, R right_a)",
                                     peripheral_namespace,
                                     peripheral.name,
                                     reg.name);
                        std::println(p_file, "{{");
                        std::println(p_file, "using ReadAccessData = {0}::{1}::{2}::ReadAccessData;", peripheral_namespace, peripheral.name, reg.name);
                        if (reg.width <= 4u)
                        {
                            std::println(
                                p_file,
                                "return (static_cast<{3}>(static_cast<ReadAccessData>(left_a)) == static_cast<{3}>(static_cast<ReadAccessData>(right_a)));",
                                peripheral_namespace,
                                peripheral.name,
                                reg.name,
                                get_storage_type(reg.width));
                        }
                        else
                        {
                            std::println(p_file, "const ReadAccessData l {{left_a}};");
                            std::println(p_file, "const ReadAccessData r {{right_a}};");
                            std::print(p_file, "return ");
                            for (std::size_t i = 0u; i < reg.width / 4u; i++)
                            {
                                std::println(p_file, "l._{0} == r._{0} {1}", i, i + 1u < reg.width / 4u ? "&&" : ";");
                            }
                        }
                        std::println(p_file, "}}");
                    }
                    if (false == reg.linear.write_access.is_empty() ||
                        (false == peripheral.is_indexed() && true == reg.is_looped() && UniversalDeviceDescriptor::Access::write == reg.looped.access))
                    {
                        std::println(p_file,
                                     "template<{0}::{1}_{2}_WriteAccess L> constexpr inline auto operator~(L left_a)",
                                     peripheral_namespace,
                                     peripheral.name,
                                     reg.name);
                        std::println(p_file, "{{");
                        std::println(p_file, "using WriteAccessData = {0}::{1}::{2}::WriteAccessData;", peripheral_namespace, peripheral.name, reg.name);
                        if (reg.width <= 4u)
                        {
                            std::println(p_file, "return static_cast<WriteAccessData>(~static_cast<std::underlying_type_t<L>>(left_a));");
                        }
                        else
                        {
                            std::println(p_file, "WriteAccessData r {{ left_a }};");
                            std::println(p_file, "return WriteAccessData{{~r._0, ~r._1}};"); // TODO: implement more flexible solution
                        }
                        std::println(p_file, "}}");

                        std::println(p_file,
                                     "template<{0}::{1}_{2}_WriteAccess L, {0}::{1}_{2}_WriteAccess R> constexpr inline auto operator | (L left_a, R right_a)",
                                     peripheral_namespace,
                                     peripheral.name,
                                     reg.name);
                        std::println(p_file, "{{");
                        std::println(p_file, "using WriteAccessData = {0}::{1}::{2}::WriteAccessData;", peripheral_namespace, peripheral.name, reg.name);
                        if (reg.width <= 4u)
                        {
                            std::println(p_file,
                                         "return static_cast<WriteAccessData>(static_cast<{3}>(static_cast<WriteAccessData>(left_a)) | "
                                         "static_cast<{3}>(static_cast<WriteAccessData>(right_a)));",
                                         peripheral_namespace,
                                         peripheral.name,
                                         reg.name,
                                         get_storage_type(reg.width));
                        }
                        else
                        {
                            // TODO: implementation
                            std::println(p_file, "// NOT IMPLEMENTED IN GENERATOR {}, l: {}", generator_version, __LINE__);
                            std::println(p_file, "return WriteAccessData{{}};");
                        }
                        std::println(p_file, "}}");

                        std::println(p_file,
                                     "template<{0}::{1}_{2}_WriteAccess L, {0}::{1}_{2}_WriteAccess R> requires(false == std::is_same_v<L,R>) constexpr inline "
                                     "auto operator == (L left_a, R right_a)",
                                     peripheral_namespace,
                                     peripheral.name,
                                     reg.name);
                        std::println(p_file, "{{");
                        std::println(p_file, "using WriteAccessData = {0}::{1}::{2}::WriteAccessData;", peripheral_namespace, peripheral.name, reg.name);
                        if (reg.width <= 4u)
                        {
                            std::println(
                                p_file,
                                "return (static_cast<{3}>(static_cast<WriteAccessData>(left_a)) == static_cast<{3}>(static_cast<WriteAccessData>(right_a)));",
                                peripheral_namespace,
                                peripheral.name,
                                reg.name,
                                get_storage_type(reg.width));
                        }
                        else
                        {
                            // TODO: implementation
                            std::println(p_file, "// NOT IMPLEMENTED IN GENERATOR {}, l: {}", generator_version, __LINE__);
                            std::println(p_file, "return false;");
                        }
                        std::println(p_file, "}}");
                    }
                    if (false == reg.linear.read_write_access.is_empty() ||
                        (false == peripheral.is_indexed() && true == reg.is_looped() &&
                         (UniversalDeviceDescriptor::Access::read | UniversalDeviceDescriptor::Access::write) == reg.looped.access))
                    {
                        std::println(p_file,
                                     "template<{0}::{1}_{2}_ReadWriteAccess L> constexpr inline auto operator~(L left_a)",
                                     peripheral_namespace,
                                     peripheral.name,
                                     reg.name);
                        std::println(p_file, "{{");
                        std::println(
                            p_file, "using ReadWriteAccessData = {0}::{1}::{2}::ReadWriteAccessData;", peripheral_namespace, peripheral.name, reg.name);
                        if (reg.width <= 4u)
                        {
                            std::println(p_file, "return static_cast<ReadWriteAccessData>(~static_cast<std::underlying_type_t<L>>(left_a));");
                        }
                        else
                        {
                            std::println(p_file, "ReadWriteAccessData r {{ left_a }};");
                            std::println(p_file, "return ReadWriteAccessData{{~r._0, ~r._1}};"); // TODO: implement more flexible solution
                        }
                        std::println(p_file, "}}");

                        std::println(
                            p_file,
                            "template<{0}::{1}_{2}_ReadWriteAccess L, {0}::{1}_{2}_ReadWriteAccess R> constexpr inline auto operator | (L left_a, R right_a)",
                            peripheral_namespace,
                            peripheral.name,
                            reg.name);
                        std::println(p_file, "{{");
                        std::println(
                            p_file, "using ReadWriteAccessData = {0}::{1}::{2}::ReadWriteAccessData;", peripheral_namespace, peripheral.name, reg.name);
                        if (reg.width <= 4u)
                        {
                            std::println(p_file,
                                         "return static_cast<ReadWriteAccessData>(static_cast<{3}>(static_cast<ReadWriteAccessData>(left_a)) | "
                                         "static_cast<{3}>(static_cast<ReadWriteAccessData>(right_a)));",
                                         peripheral_namespace,
                                         peripheral.name,
                                         reg.name,
                                         get_storage_type(reg.width));
                        }
                        else
                        {
                            std::println(p_file, "const ReadWriteAccessData l {{left_a}};");
                            std::println(p_file, "const ReadWriteAccessData r {{right_a}};");
                            std::print(p_file, "return ReadWriteAccessData{{");

                            for (std::size_t i = 0; i < reg.width / 4u; i++)
                            {
                                std::print(p_file, "l._{0} | r._{0}{1}", i, i + 1u < reg.width / 4u ? "," : "");
                            }
                            std::println(p_file, "}};");
                        }
                        std::println(p_file, "}}");

                        std::println(
                            p_file,
                            "template<{0}::{1}_{2}_ReadWriteAccess L, {0}::{1}_{2}_ReadWriteAccess R> constexpr inline auto operator & (L left_a, R right_a)",
                            peripheral_namespace,
                            peripheral.name,
                            reg.name);
                        std::println(p_file, "{{");
                        std::println(
                            p_file, "using ReadWriteAccessData = {0}::{1}::{2}::ReadWriteAccessData;", peripheral_namespace, peripheral.name, reg.name);
                        if (reg.width <= 4u)
                        {
                            std::println(p_file,
                                         "return static_cast<ReadWriteAccessData>(static_cast<{3}>(static_cast<ReadWriteAccessData>(left_a)) & "
                                         "static_cast<{3}>(static_cast<ReadWriteAccessData>(right_a)));",
                                         peripheral_namespace,
                                         peripheral.name,
                                         reg.name,
                                         get_storage_type(reg.width));
                        }
                        else
                        {
                            std::println(p_file, "const ReadWriteAccessData l {{left_a}};");
                            std::println(p_file, "const ReadWriteAccessData r {{right_a}};");
                            std::print(p_file, "return ReadWriteAccessData{{");

                            for (std::size_t i = 0; i < reg.width / 4u; i++)
                            {
                                std::print(p_file, "l._{0} & r._{0}{1}", i, i + 1u < reg.width / 4u ? "," : "");
                            }
                            std::println(p_file, "}};");
                        }
                        std::println(p_file, "}}");

                        std::println(
                            p_file,
                            "template<{0}::{1}_{2}_ReadWriteAccess L, {0}::{1}_{2}_ReadWriteAccess R> requires(false == std::is_same_v<L,R>) constexpr inline "
                            "auto operator == (L left_a, R right_a)",
                            peripheral_namespace,
                            peripheral.name,
                            reg.name);
                        std::println(p_file, "{{");
                        std::println(
                            p_file, "using ReadWriteAccessData = {0}::{1}::{2}::ReadWriteAccessData;", peripheral_namespace, peripheral.name, reg.name);
                        if (reg.width <= 4u)
                        {
                            std::println(p_file,
                                         "return (static_cast<{3}>(static_cast<ReadWriteAccessData>(left_a)) == "
                                         "static_cast<{3}>(static_cast<ReadWriteAccessData>(right_a)));",
                                         peripheral_namespace,
                                         peripheral.name,
                                         reg.name,
                                         get_storage_type(reg.width));
                        }
                        else
                        {
                            std::println(p_file, "const ReadWriteAccessData l {{left_a}};");
                            std::println(p_file, "const ReadWriteAccessData r {{right_a}};");

                            std::print(p_file, "return ");
                            for (std::size_t i = 0u; i < reg.width / 4u; i++)
                            {
                                std::println(p_file, "l._{0} == r._{0} {1}", i, i + 1u < reg.width / 4u ? "&&" : ";");
                            }
                        }
                        std::println(p_file, "}}");
                    }

                    if (false == reg.linear.read_access.is_empty() && false == reg.linear.read_write_access.is_empty())
                    {
                        std::println(p_file,
                                     "template<{0}::{1}_{2}_ReadAccess L, {0}::{1}_{2}_ReadWriteAccess R> requires(true == std::is_enum_v<L> && true == "
                                     "std::is_enum_v<R>) constexpr inline auto operator | (L left_a, R right_a)",
                                     peripheral_namespace,
                                     peripheral.name,
                                     reg.name);
                        std::println(p_file, "{{");
                        std::println(p_file, "using ReadAccessData = {0}::{1}::{2}::ReadAccessData;", peripheral_namespace, peripheral.name, reg.name);
                        std::println(p_file,
                                     "return static_cast<ReadAccessData>(static_cast<{3}>(static_cast<ReadAccessData>(left_a)) | "
                                     "static_cast<{3}>(static_cast<ReadAccessData>(right_a)));",
                                     peripheral_namespace,
                                     peripheral.name,
                                     reg.name,
                                     get_storage_type(reg.width));
                        std::println(p_file, "}}");
                        std::println(p_file,
                                     "template<{0}::{1}_{2}_ReadAccess L, {0}::{1}_{2}_ReadWriteAccess R> requires(true == std::is_enum_v<L> && true == "
                                     "std::is_enum_v<R>) constexpr inline auto operator & (L left_a, R right_a)",
                                     peripheral_namespace,
                                     peripheral.name,
                                     reg.name);
                        std::println(p_file, "{{");
                        std::println(p_file, "using ReadAccessData = {0}::{1}::{2}::ReadAccessData;", peripheral_namespace, peripheral.name, reg.name);
                        std::println(p_file,
                                     "return static_cast<ReadAccessData>(static_cast<{3}>(static_cast<ReadAccessData>(left_a)) & "
                                     "static_cast<{3}>(static_cast<ReadAccessData>(right_a)));",
                                     peripheral_namespace,
                                     peripheral.name,
                                     reg.name,
                                     get_storage_type(reg.width));
                        std::println(p_file, "}}");

                        std::println(p_file,
                                     "template<{0}::{1}_{2}_ReadWriteAccess L, {0}::{1}_{2}_ReadAccess R>    requires(true == std::is_enum_v<L> && true == "
                                     "std::is_enum_v<R>) constexpr inline auto operator | (L left_a, R right_a)",
                                     peripheral_namespace,
                                     peripheral.name,
                                     reg.name);
                        std::println(p_file, "{{");
                        std::println(p_file, "using ReadAccessData = {0}::{1}::{2}::ReadAccessData;", peripheral_namespace, peripheral.name, reg.name);
                        std::println(p_file,
                                     "return static_cast<ReadAccessData>(static_cast<{3}>(static_cast<ReadAccessData>(left_a)) | "
                                     "static_cast<{3}>(static_cast<ReadAccessData>(right_a)));",
                                     peripheral_namespace,
                                     peripheral.name,
                                     reg.name,
                                     get_storage_type(reg.width));
                        std::println(p_file, "}}");
                        std::println(p_file,
                                     "template<{0}::{1}_{2}_ReadWriteAccess L, {0}::{1}_{2}_ReadAccess R>    requires(true == std::is_enum_v<L> && true == "
                                     "std::is_enum_v<R>) constexpr inline auto operator & (L left_a, R right_a)",
                                     peripheral_namespace,
                                     peripheral.name,
                                     reg.name);
                        std::println(p_file, "{{");
                        std::println(p_file, "using ReadAccessData = {0}::{1}::{2}::ReadAccessData;", peripheral_namespace, peripheral.name, reg.name);
                        std::println(p_file,
                                     "return static_cast<ReadAccessData>(static_cast<{3}>(static_cast<ReadAccessData>(left_a)) & "
                                     "static_cast<{3}>(static_cast<ReadAccessData>(right_a)));",
                                     peripheral_namespace,
                                     peripheral.name,
                                     reg.name,
                                     get_storage_type(reg.width));
                        std::println(p_file, "}}");
                    }
                    if (false == reg.linear.write_access.is_empty() && false == reg.linear.read_write_access.is_empty())
                    {
                        std::println(p_file,
                                     "template<{0}::{1}_{2}_WriteAccess L, {0}::{1}_{2}_ReadWriteAccess R> requires(true == std::is_enum_v<L> && true == "
                                     "std::is_enum_v<R>) constexpr inline auto operator | (L left_a, R right_a)",
                                     peripheral_namespace,
                                     peripheral.name,
                                     reg.name);
                        std::println(p_file, "{{");
                        std::println(p_file, "using WriteAccessData = {0}::{1}::{2}::WriteAccessData;", peripheral_namespace, peripheral.name, reg.name);
                        std::println(p_file,
                                     "return static_cast<WriteAccessData>(static_cast<{3}>(static_cast<WriteAccessData>(left_a)) | "
                                     "static_cast<{3}>(static_cast<WriteAccessData>(right_a)));",
                                     peripheral_namespace,
                                     peripheral.name,
                                     reg.name,
                                     get_storage_type(reg.width));
                        std::println(p_file, "}}");
                        std::println(p_file,
                                     "template<{0}::{1}_{2}_WriteAccess L, {0}::{1}_{2}_ReadWriteAccess R> requires(true == std::is_enum_v<L> && true == "
                                     "std::is_enum_v<R>) constexpr inline auto operator & (L left_a, R right_a)",
                                     peripheral_namespace,
                                     peripheral.name,
                                     reg.name);
                        std::println(p_file, "{{");
                        std::println(p_file, "using WriteAccessData = {0}::{1}::{2}::WriteAccessData;", peripheral_namespace, peripheral.name, reg.name);
                        std::println(p_file,
                                     "return static_cast<WriteAccessData>(static_cast<{3}>(static_cast<WriteAccessData>(left_a)) & "
                                     "static_cast<{3}>(static_cast<WriteAccessData>(right_a)));",
                                     peripheral_namespace,
                                     peripheral.name,
                                     reg.name,
                                     get_storage_type(reg.width));
                        std::println(p_file, "}}");

                        std::println(p_file,
                                     "template<{0}::{1}_{2}_ReadWriteAccess L, {0}::{1}_{2}_WriteAccess R>    requires(true == std::is_enum_v<L> && true == "
                                     "std::is_enum_v<R>) constexpr inline auto operator | (L left_a, R right_a)",
                                     peripheral_namespace,
                                     peripheral.name,
                                     reg.name);
                        std::println(p_file, "{{");
                        std::println(p_file, "using WriteAccessData = {0}::{1}::{2}::WriteAccessData;", peripheral_namespace, peripheral.name, reg.name);
                        std::println(p_file,
                                     "return static_cast<WriteAccessData>(static_cast<{3}>(static_cast<WriteAccessData>(left_a)) | "
                                     "static_cast<{3}>(static_cast<WriteAccessData>(right_a)));",
                                     peripheral_namespace,
                                     peripheral.name,
                                     reg.name,
                                     get_storage_type(reg.width));
                        std::println(p_file, "}}");
                        std::println(p_file,
                                     "template<{0}::{1}_{2}_ReadWriteAccess L, {0}::{1}_{2}_WriteAccess R>    requires(true == std::is_enum_v<L> && true == "
                                     "std::is_enum_v<R>) constexpr inline auto operator & (L left_a, R right_a)",
                                     peripheral_namespace,
                                     peripheral.name,
                                     reg.name);
                        std::println(p_file, "{{");
                        std::println(p_file, "using WriteAccessData = {0}::{1}::{2}::WriteAccessData;", peripheral_namespace, peripheral.name, reg.name);
                        std::println(p_file,
                                     "return static_cast<WriteAccessData>(static_cast<{3}>(static_cast<WriteAccessData>(left_a)) & "
                                     "static_cast<{3}>(static_cast<WriteAccessData>(right_a)));",
                                     peripheral_namespace,
                                     peripheral.name,
                                     reg.name,
                                     get_storage_type(reg.width));
                        std::println(p_file, "}}");
                    }

                    if (true == reg.looped)
                    {
                        if (UniversalDeviceDescriptor::Access::write == reg.looped.access)
                        {
                            // TODO: implementation
                            std::println(p_file, "// NOT IMPLEMENTED IN GENERATOR {}, l: {}", generator_version, __LINE__);
                        }

                        if ((UniversalDeviceDescriptor::Access::read | UniversalDeviceDescriptor::Access::write) == reg.looped.access)
                        {
                            std::println(p_file,
                                         "inline auto operator << ({0}::{1}::{2}::{3}Looped left_a, {0}::{1}::{2}::{4} right_a)",
                                         peripheral_namespace,
                                         peripheral.name,
                                         reg.name,
                                         get_access(reg.looped.access),
                                         reg.looped.indexer.name);
                            std::println(p_file, "{{");
                            std::println(p_file, "{0}::{1}::{2}::{3}Data ret", peripheral_namespace, peripheral.name, reg.name, get_access(reg.looped.access));
                            std::println(p_file, "{{");

                            for (std::size_t w = 0u; w < reg.width; w += 4u)
                            {
                                std::print(p_file, "0x0u{0}", w + 4u < reg.width ? "," : "");
                            }
                            std::print(p_file, "\n");
                            std::println(p_file, "}};");
                            std::println(p_file, " auto* p_arr = reinterpret_cast<std::uint32_t*>(&ret);");
                            std::println(p_file,
                                         "p_arr[(static_cast<std::underlying_type_t<decltype(right_a)>>(right_a) * {0}u) / {1}u] = "
                                         "static_cast<std::uint32_t>(left_a) << (static_cast<std::uint32_t>(right_a) % ({2}u)) * {0}u;",
                                         reg.looped.width,
                                         32u - (32u % reg.looped.width),
                                         32u / reg.looped.width);
                            std::println(p_file, "return ret;");
                            std::println(p_file, "}}");
                        }
                    }
                }
            }
            else // indexed peripheral
            {
                for (const auto& reg : peripheral.registers)
                {
                    for (const auto& instance : peripheral.instances)
                    {
                        VariantWriter vw2(p_file, instance.variants);
                        {
                            if (UniversalDeviceDescriptor::Access::read == reg.looped.access)
                            {
                                std::println(p_file,
                                             "constexpr inline auto operator~({0}::{1}::Object<{0}::{1}::{4}>::{2}::{3}Data left_a)",
                                             peripheral_namespace,
                                             peripheral.name,
                                             reg.name,
                                             get_access(reg.looped.access),
                                             instance.name.default_);
                                std::println(p_file, "{{");
                                std::println(p_file,
                                             "using ReadAccessData = {0}::{1}::Object<{0}::{1}::{4}>::{2}::{3}Data;",
                                             peripheral_namespace,
                                             peripheral.name,
                                             reg.name,
                                             get_access(reg.looped.access),
                                             instance.name.default_);
                                if (reg.width <= 4u)
                                {
                                    std::println(p_file, "return static_cast<ReadAccessData>(~static_cast<std::underlying_type_t<ReadAccessData>>(left_a));");
                                }
                                else
                                {
                                    std::println(p_file, "ReadAccessData r{{left_a}};");
                                    std::println(p_file, "return ReadAccessData{{~r._0, ~r._1}};");
                                }
                                std::println(p_file, "}}");

                                std::println(p_file,
                                             "{0} inline auto operator << ({1}::{2}::{3} left_a, {1}::{2}::{4} right_a)",
                                             true == reg.linear.is_empty() ? "constexpr" : "",
                                             peripheral_namespace,
                                             peripheral.name,
                                             reg.name,
                                             instance.name.default_);
                                std::println(p_file, "{{");
                                if (reg.width <= 4u)
                                {
                                    std::println(p_file,
                                                 "using UL = std::underlying_type<{0}::{1}::{2}{3}>::type;",
                                                 peripheral_namespace,
                                                 peripheral.name,
                                                 reg.name,
                                                 false == reg.linear.is_empty() ? "::ReadAccessLooped" : "");
                                    std::println(p_file,
                                                 "using UR = std::underlying_type<{0}::{1}::{2}>::type;",
                                                 peripheral_namespace,
                                                 peripheral.name,
                                                 instance.name.default_);
                                    std::println(p_file,
                                                 "return static_cast<{0}::{1}::Object<{0}::{1}::{4}>::{2}::{3}Data>(static_cast<UL>(left_a) << "
                                                 "(static_cast<UR>(right_a) * {5}u));",
                                                 peripheral_namespace,
                                                 peripheral.name,
                                                 reg.name,
                                                 get_access(reg.looped.access),
                                                 instance.name.default_,
                                                 reg.looped.width);
                                }
                                else
                                {
                                    // TODO: implementation (rw version is implemented)
                                    std::println(p_file, "// NOT IMPLEMENTED IN GENERATOR {}, l: {}", generator_version, __LINE__);
                                    std::println(p_file,
                                                 "return {0}::{1}::Object<{0}::{1}::{4}>::{2}::{3}Data{{}};",
                                                 peripheral_namespace,
                                                 peripheral.name,
                                                 reg.name,
                                                 get_access(reg.looped.access),
                                                 instance.name.default_);
                                }
                                std::println(p_file, "}}");

                                std::println(p_file,
                                             "constexpr inline auto operator & ({0}::{1}::Object<{0}::{1}::{4}>::{2}::{3}Data left_a, "
                                             "{0}::{1}::Object<{0}::{1}::{4}>::{2}::{3}Data right_a)",
                                             peripheral_namespace,
                                             peripheral.name,
                                             reg.name,
                                             get_access(reg.looped.access),
                                             instance.name.default_);
                                std::println(p_file, "{{");
                                std::println(p_file,
                                             "using UT = std::underlying_type<{0}::{1}::Object<{0}::{1}::{4}>::{2}::{3}Data>::type;",
                                             peripheral_namespace,
                                             peripheral.name,
                                             reg.name,
                                             get_access(reg.looped.access),
                                             instance.name.default_);
                                std::println(
                                    p_file,
                                    "return static_cast<{0}::{1}::Object<{0}::{1}::{4}>::{2}::{3}Data>(static_cast<UT>(left_a) & static_cast<UT>(right_a));",
                                    peripheral_namespace,
                                    peripheral.name,
                                    reg.name,
                                    get_access(reg.looped.access),
                                    instance.name.default_);
                                std::println(p_file, "}}");
                            }
                            if (UniversalDeviceDescriptor::Access::write == reg.looped.access)
                            {
                                std::println(p_file,
                                             "constexpr inline auto operator~({0}::{1}::Object<{0}::{1}::{4}>::{2}::{3}Data left_a)",
                                             peripheral_namespace,
                                             peripheral.name,
                                             reg.name,
                                             get_access(reg.looped.access),
                                             instance.name.default_);
                                std::println(p_file, "{{");
                                std::println(p_file,
                                             "using WriteAccessData = {0}::{1}::Object<{0}::{1}::{4}>::{2}::{3}Data;",
                                             peripheral_namespace,
                                             peripheral.name,
                                             reg.name,
                                             get_access(reg.looped.access),
                                             instance.name.default_);
                                if (reg.width <= 4u)
                                {
                                    std::println(p_file, "return static_cast<WriteAccessData>(~static_cast<std::underlying_type_t<WriteAccessData>>(left_a));");
                                }
                                else
                                {
                                    std::println(p_file, "WriteAccessData r{{left_a}};");
                                    std::println(p_file, "return WriteAccessData{{~r._0, ~r._1}};");
                                }
                                std::println(p_file, "}}");

                                std::println(p_file,
                                             "{0} inline auto operator << ({1}::{2}::{3} left_a, {1}::{2}::{4} right_a)",
                                             true == reg.linear.is_empty() ? "constexpr" : "",
                                             peripheral_namespace,
                                             peripheral.name,
                                             reg.name,
                                             instance.name.default_);
                                std::println(p_file, "{{");
                                if (reg.width <= 4u)
                                {
                                    std::println(p_file,
                                                 "using UL = std::underlying_type<{0}::{1}::{2}{3}>::type;",
                                                 peripheral_namespace,
                                                 peripheral.name,
                                                 reg.name,
                                                 false == reg.linear.is_empty() ? "::WriteAccessLooped" : "");
                                    std::println(p_file,
                                                 "using UR = std::underlying_type<{0}::{1}::{2}>::type;",
                                                 peripheral_namespace,
                                                 peripheral.name,
                                                 instance.name.default_);
                                    std::println(p_file,
                                                 "return static_cast<{0}::{1}::Object<{0}::{1}::{4}>::{2}::{3}Data>(static_cast<UL>(left_a) << "
                                                 "(static_cast<UR>(right_a) * {5}u));",
                                                 peripheral_namespace,
                                                 peripheral.name,
                                                 reg.name,
                                                 get_access(reg.looped.access),
                                                 instance.name.default_,
                                                 reg.looped.width);
                                }
                                else
                                {
                                    // TODO: implementation (rw version is implemented)
                                    std::println(p_file, "// NOT IMPLEMENTED IN GENERATOR {}, l: {}", generator_version, __LINE__);
                                    std::println(p_file,
                                                 "return {0}::{1}::Object<{0}::{1}::{4}>::{2}::{3}Data{{}};",
                                                 peripheral_namespace,
                                                 peripheral.name,
                                                 reg.name,
                                                 get_access(reg.looped.access),
                                                 instance.name.default_);
                                }

                                std::println(p_file, "}}");
                            }
                            if ((UniversalDeviceDescriptor::Access::read | UniversalDeviceDescriptor::Access::write) == reg.looped.access)
                            {
                                std::println(p_file,
                                             "constexpr inline auto operator~({0}::{1}::Object<{0}::{1}::{4}>::{2}::{3}Data left_a)",
                                             peripheral_namespace,
                                             peripheral.name,
                                             reg.name,
                                             get_access(reg.looped.access),
                                             instance.name.default_);
                                std::println(p_file, "{{");
                                std::println(p_file,
                                             "using ReadWriteAccessData = {0}::{1}::Object<{0}::{1}::{4}>::{2}::{3}Data;",
                                             peripheral_namespace,
                                             peripheral.name,
                                             reg.name,
                                             get_access(reg.looped.access),
                                             instance.name.default_);
                                if (reg.width <= 4u)
                                {
                                    std::println(p_file,
                                                 "return static_cast<ReadWriteAccessData>(~static_cast<std::underlying_type_t<ReadWriteAccessData>>(left_a));");
                                }
                                else
                                {
                                    std::println(p_file, "ReadWriteAccessData r{{left_a}};");
                                    std::println(p_file, "return ReadWriteAccessData{{~r._0, ~r._1}};");
                                }
                                std::println(p_file, "}}");

                                std::println(p_file,
                                             "{0} inline auto operator << ({1}::{2}::{3} left_a, {1}::{2}::{4} right_a)",
                                             true == reg.linear.is_empty() ? "constexpr" : "",
                                             peripheral_namespace,
                                             peripheral.name,
                                             reg.name,
                                             instance.name.default_);
                                std::println(p_file, "{{");
                                if (reg.width <= 4u)
                                {
                                    std::println(p_file,
                                                 "using UL = std::underlying_type<{0}::{1}::{2}{3}>::type;",
                                                 peripheral_namespace,
                                                 peripheral.name,
                                                 reg.name,
                                                 false == reg.linear.is_empty() ? "::ReadWriteAccessLooped" : "");
                                    std::println(p_file,
                                                 "using UR = std::underlying_type<{0}::{1}::{2}>::type;",
                                                 peripheral_namespace,
                                                 peripheral.name,
                                                 instance.name.default_);
                                    std::println(p_file,
                                                 "return static_cast<{0}::{1}::Object<{0}::{1}::{4}>::{2}::{3}Data>(static_cast<UL>(left_a) << "
                                                 "(static_cast<UR>(right_a) * {5}u));",
                                                 peripheral_namespace,
                                                 peripheral.name,
                                                 reg.name,
                                                 get_access(reg.looped.access),
                                                 instance.name.default_,
                                                 reg.looped.width);
                                }
                                else
                                {
                                    std::println(p_file,
                                                 "{0}::{1}::Object<{0}::{1}::{4}>::{2}::{3}Data ret",
                                                 peripheral_namespace,
                                                 peripheral.name,
                                                 reg.name,
                                                 get_access(reg.looped.access),
                                                 instance.name.default_);
                                    std::println(p_file, "{{");
                                    for (std::size_t w = 0u; w < reg.width; w += 4u)
                                    {
                                        std::println(p_file, "._{0} = 0x0u{1}", w / 4u, w + 4u < reg.width ? "," : "");
                                    }
                                    std::println(p_file, "}};");
                                    std::println(p_file, " auto* p_arr = reinterpret_cast<std::uint32_t*>(&ret);");
                                    std::println(p_file,
                                                 "p_arr[(static_cast<std::underlying_type_t<decltype(right_a)>>(right_a) * {0}u) / {1}u] = "
                                                 "static_cast<std::uint32_t>(left_a) << (static_cast<std::uint32_t>(right_a) % ({2}u)) * {0}u;",
                                                 reg.looped.width,
                                                 32u - (32u % reg.looped.width),
                                                 32u / reg.looped.width);
                                    std::println(p_file, "return ret;");
                                }

                                std::println(p_file, "}}");

                                std::println(p_file,
                                             "constexpr inline auto operator & ({0}::{1}::Object<{0}::{1}::{4}>::{2}::{3}Data left_a, "
                                             "{0}::{1}::Object<{0}::{1}::{4}>::{2}::{3}Data right_a)",
                                             peripheral_namespace,
                                             peripheral.name,
                                             reg.name,
                                             get_access(reg.looped.access),
                                             instance.name.default_);
                                std::println(p_file, "{{");
                                if (reg.width <= 4u)
                                {
                                    std::println(p_file,
                                                 "using UT = std::underlying_type<{0}::{1}::Object<{0}::{1}::{4}>::{2}::{3}Data>::type;",
                                                 peripheral_namespace,
                                                 peripheral.name,
                                                 reg.name,
                                                 get_access(reg.looped.access),
                                                 instance.name.default_);
                                    std::println(p_file,
                                                 "return static_cast<{0}::{1}::Object<{0}::{1}::{4}>::{2}::{3}Data>(static_cast<UT>(left_a) & "
                                                 "static_cast<UT>(right_a));",
                                                 peripheral_namespace,
                                                 peripheral.name,
                                                 reg.name,
                                                 get_access(reg.looped.access),
                                                 instance.name.default_);
                                }
                                else
                                {
                                    std::println(p_file,
                                                 "{0}::{1}::Object<{0}::{1}::{4}>::{2}::{3}Data ret;",
                                                 peripheral_namespace,
                                                 peripheral.name,
                                                 reg.name,
                                                 get_access(reg.looped.access),
                                                 instance.name.default_);

                                    for (std::size_t w = 0u; w < reg.width; w += 4u)
                                    {
                                        std::println(p_file, "ret._{0} = left_a._{0} & right_a._{0};", w / 4u);
                                    }

                                    std::println(p_file, "return ret;");
                                }
                                std::println(p_file, "}}");
                            }

                            std::println(p_file,
                                         "constexpr inline auto operator | ({0}::{1}::Object<{0}::{1}::{4}>::{2}::{3}Data left_a, "
                                         "{0}::{1}::Object<{0}::{1}::{4}>::{2}::{3}Data right_a)",
                                         peripheral_namespace,
                                         peripheral.name,
                                         reg.name,
                                         get_access(reg.looped.access),
                                         instance.name.default_);
                            std::println(p_file, "{{");
                            if (reg.width <= 4u)
                            {
                                std::println(p_file,
                                             "using UT = std::underlying_type<{0}::{1}::Object<{0}::{1}::{4}>::{2}::{3}Data>::type;",
                                             peripheral_namespace,
                                             peripheral.name,
                                             reg.name,
                                             get_access(reg.looped.access),
                                             instance.name.default_);
                                std::println(
                                    p_file,
                                    "return static_cast<{0}::{1}::Object<{0}::{1}::{4}>::{2}::{3}Data>(static_cast<UT>(left_a) | static_cast<UT>(right_a));",
                                    peripheral_namespace,
                                    peripheral.name,
                                    reg.name,
                                    get_access(reg.looped.access),
                                    instance.name.default_);
                            }
                            else
                            {
                                std::println(p_file,
                                             "{0}::{1}::Object<{0}::{1}::{4}>::{2}::{3}Data ret;",
                                             peripheral_namespace,
                                             peripheral.name,
                                             reg.name,
                                             get_access(reg.looped.access),
                                             instance.name.default_);

                                for (std::size_t w = 0u; w < reg.width; w += 4u)
                                {
                                    std::println(p_file, "ret._{0} = left_a._{0} | right_a._{0};", w / 4u);
                                }

                                std::println(p_file, "return ret;");
                            }
                            std::println(p_file, "}}");
                        }
                    }
                }
            }
        }
    }

    for (const auto& bus : udd.buses)
    {
        for (const auto& peripheral : bus.peripherals)
        {
            std::println(p_file, "// {0}", peripheral.name);

            for (const auto& instance : peripheral.instances)
            {
                VariantWriter vw2(p_file, instance.variants);
                {
                    std::println(p_file, "using {0} = {1}::{2}::{3};", instance.name.macro, peripheral_namespace, peripheral.name, instance.name.default_);
                }
            }

            for (const auto& reg : peripheral.registers)
            {
                if (true == reg.is_looped())
                {
                    for (const auto en : reg.looped.enums)
                    {
                        std::println(p_file,
                                     "constexpr auto {0} = {1}::{2}::{3}::{4};",
                                     en.name.macro,
                                     peripheral_namespace,
                                     peripheral.name,
                                     reg.name,
                                     en.name.default_);
                    }
                }

                for (const auto& flag : reg.linear.read_access.flags)
                {
                    std::println(p_file,
                                 "constexpr auto {0} = {1}::{2}::{3}::{4};",
                                 flag.name.macro,
                                 peripheral_namespace,
                                 peripheral.name,
                                 reg.name,
                                 flag.name.default_);
                }
                for (const auto& flag : reg.linear.write_access.flags)
                {
                    std::println(p_file,
                                 "constexpr auto {0} = {1}::{2}::{3}::{4};",
                                 flag.name.macro,
                                 peripheral_namespace,
                                 peripheral.name,
                                 reg.name,
                                 flag.name.default_);
                }
                for (const auto& flag : reg.linear.read_write_access.flags)
                {
                    std::println(p_file,
                                 "constexpr auto {0} = {1}::{2}::{3}::{4};",
                                 flag.name.macro,
                                 peripheral_namespace,
                                 peripheral.name,
                                 reg.name,
                                 flag.name.default_);
                }

                for (const auto& en : reg.linear.read_access.enums)
                {
                    for (const auto& field : en.enums)
                    {
                        std::println(p_file,
                                     "constexpr auto {0} = {1}::{2}::{3}::{4}::{5};",
                                     field.name.macro,
                                     peripheral_namespace,
                                     peripheral.name,
                                     reg.name,
                                     en.name.default_,
                                     field.name.default_);
                    }
                }
                for (const auto& en : reg.linear.write_access.enums)
                {
                    for (const auto& field : en.enums)
                    {
                        std::println(p_file,
                                     "constexpr auto {0} = {1}::{2}::{3}::{4}::{5};",
                                     field.name.macro,
                                     peripheral_namespace,
                                     peripheral.name,
                                     reg.name,
                                     en.name.default_,
                                     field.name.default_);
                    }
                }
                for (const auto& en : reg.linear.read_write_access.enums)
                {
                    for (const auto& field : en.enums)
                    {
                        std::println(p_file,
                                     "constexpr auto {0} = {1}::{2}::{3}::{4}::{5};",
                                     field.name.macro,
                                     peripheral_namespace,
                                     peripheral.name,
                                     reg.name,
                                     en.name.default_,
                                     field.name.default_);
                    }
                }

                for (const auto& bitfield : reg.linear.read_access.bitfields)
                {
                    std::println(p_file,
                                 "using {0} = {1}::{2}::{3}::{4};",
                                 bitfield.name.macro,
                                 peripheral_namespace,
                                 peripheral.name,
                                 reg.name,
                                 bitfield.name.default_);
                }
                for (const auto& bitfield : reg.linear.write_access.bitfields)
                {
                    std::println(p_file,
                                 "using {0} = {1}::{2}::{3}::{4};",
                                 bitfield.name.macro,
                                 peripheral_namespace,
                                 peripheral.name,
                                 reg.name,
                                 bitfield.name.default_);
                }
                for (const auto& bitfield : reg.linear.read_write_access.bitfields)
                {
                    std::println(p_file,
                                 "using {0} = {1}::{2}::{3}::{4};",
                                 bitfield.name.macro,
                                 peripheral_namespace,
                                 peripheral.name,
                                 reg.name,
                                 bitfield.name.default_);
                }
            }
        }
    }

    fflush(p_file);
    fclose(p_file);

    std::this_thread::sleep_for(100ms);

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