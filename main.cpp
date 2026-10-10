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
    const auto peripherial_namespace =
        std::format("xmcu::soc::{}::{}::{}::{}::{}", udd.mcu.vendor, udd.cpu.architecture, udd.cpu.name, udd.mcu.family, udd.mcu.rm);

    struct HPPPeripheral
    {
        struct Register
        {
            struct Flag
            {
                std::string_view name;
                std::string_view macro;
                std::string_view description;
                std::string_view offset;
            };
            struct Enum
            {
                struct Value
                {
                    std::string_view name;
                    std::string_view macro;
                    std::string_view description;
                    std::string_view value;
                };

                std::string_view name;
                std::string_view macro;
                std::string_view description;
                std::string_view width;
                std::string_view offset;
                bool indexed = false;

                std::vector<Value> values;
            };
            struct Range
            {
                std::string_view name;
                std::string_view macro;
                std::string_view description;
                std::string_view offset;
                std::string_view width;
                bool indexed = false;
            };

            struct
            {
                std::vector<Flag> flags;
                std::vector<Enum> enums;
                std::vector<Range> ranges;

                bool is_empty() const
                {
                    return this->flags.empty() && this->enums.empty() && this->ranges.empty();
                }
            } ro;
            struct
            {
                std::vector<Flag> flags;
                std::vector<Enum> enums;
                std::vector<Range> ranges;

                bool is_empty() const
                {
                    return this->flags.empty() && this->enums.empty() && this->ranges.empty();
                }
            } wo;
            struct
            {
                std::vector<Flag> flags;
                std::vector<Enum> enums;
                std::vector<Range> ranges;

                bool is_empty() const
                {
                    return this->flags.empty() && this->enums.empty() && this->ranges.empty();
                }
            } rw;

            std::string name;
            std::string description;
            bool indexed = false;
        };
        struct Instance
        {
            struct Pin
            {
                std::string_view name;
                std::string_view macro;
                std::string_view value;

                std::vector<std::string_view> variants;
            };

            struct Address
            {
                std::string_view bus;
                std::string_view offset;
            };

            std::string_view name;
            std::vector<std::string_view> variants;
            std::vector<Pin> pins;
            Address address;
        };

        std::string_view name;
        std::string_view description;

        std::vector<Register> registers;
        std::vector<Instance> instances;
        bool indexed = false;
    };

    std::vector<HPPPeripheral> hpp_peripherals;

    std::print(p_file, "#pragma once\n\n");
    std::print(p_file, "{}\n", r::eula);
    std::print(p_file, "// Generation date: {}\n", local_time);
    std::print(p_file, "// Generator version: {}.{}.{}\n", generator_version.major, generator_version.minor, generator_version.path);
    std::print(p_file, "// UDD version: {}\n\n", udd.version);

    std::print(p_file, "// std\n");
    std::print(p_file, "#include <cstdint>\n");
    std::print(p_file, "#include <type_traits>\n\n");
    std::print(p_file, "namespace {} {{\n", peripherial_namespace);
    std::print(p_file, "{}\n", r::non_constructible_class);
    std::print(p_file, "{}\n", r::bit_functions);
    std::print(p_file, "}}\n\n");
    std::print(p_file, "namespace {} {{\n", peripherial_namespace);

    for (const auto& bus : udd.buses)
    {
        for (const auto& peripheral : bus.peripherals)
        {
            HPPPeripheral hpp_peripheral { .name = peripheral.name, .description = peripheral.description };
            for (const auto& reg : peripheral.registers)
            {
                HPPPeripheral::Register hpp_register;

                hpp_register.description = reg.description;
                hpp_register.name = reg.name;
                hpp_register.indexed = 1u == reg.fields.size() && true == reg.fields[0].indexed;

                for (const auto& field : reg.fields)
                {
                    if ("ro" == field.access)
                    {
                        if (false == field.enums.empty())
                        {
                            HPPPeripheral::Register::Enum hpp_enum { .name = field.name.default_,
                                                                     .macro = field.name.macro,
                                                                     .description = field.description,
                                                                     .width = field.width,
                                                                     .offset = field.offset };

                            for (const auto& en : field.enums)
                            {
                                hpp_enum.values.push_back(
                                    HPPPeripheral::Register::Enum::Value { .name = en.name.default_, .macro = en.name.macro, .value = en.value });
                            }

                            hpp_register.ro.enums.push_back(hpp_enum);
                        }
                        else
                        {
                            if ("1" == field.width)
                            {
                                hpp_register.ro.flags.push_back(HPPPeripheral::Register::Flag {
                                    .name = field.name.default_, .macro = field.name.macro, .description = field.description, .offset = field.offset });
                            }
                            else
                            {
                                hpp_register.ro.ranges.push_back(HPPPeripheral::Register::Range { .name = field.name.default_,
                                                                                                  .macro = field.name.macro,
                                                                                                  .description = field.description,
                                                                                                  .offset = field.offset,
                                                                                                  .width = field.width });
                            }
                        }
                    }

                    if ("wo" == field.access)
                    {
                        if (false == field.enums.empty())
                        {
                            HPPPeripheral::Register::Enum hpp_enum { .name = field.name.default_,
                                                                     .macro = field.name.macro,
                                                                     .description = field.description,
                                                                     .width = field.width,
                                                                     .offset = field.offset };

                            for (const auto& en : field.enums)
                            {
                                hpp_enum.values.push_back(
                                    HPPPeripheral::Register::Enum::Value { .name = en.name.default_, .macro = en.name.macro, .value = en.value });
                            }

                            hpp_register.wo.enums.push_back(hpp_enum);
                        }
                        else
                        {
                            if ("1" == field.width)
                            {
                                hpp_register.wo.flags.push_back(HPPPeripheral::Register::Flag {
                                    .name = field.name.default_, .macro = field.name.macro, .description = field.description, .offset = field.offset });
                            }
                            else
                            {
                                hpp_register.wo.ranges.push_back(HPPPeripheral::Register::Range { .name = field.name.default_,
                                                                                                  .macro = field.name.macro,
                                                                                                  .description = field.description,
                                                                                                  .offset = field.offset,
                                                                                                  .width = field.width });
                            }
                        }
                    }

                    if ("rw" == field.access)
                    {
                        if (false == field.enums.empty())
                        {
                            HPPPeripheral::Register::Enum hpp_enum { .name = field.name.default_,
                                                                     .macro = field.name.macro,
                                                                     .description = field.description,
                                                                     .width = field.width,
                                                                     .offset = field.offset };

                            for (const auto& en : field.enums)
                            {
                                hpp_enum.values.push_back(HPPPeripheral::Register::Enum::Value {
                                    .name = en.name.default_, .macro = en.name.macro, .description = en.description, .value = en.value });
                            }

                            hpp_register.rw.enums.push_back(hpp_enum);
                        }
                        else
                        {
                            if ("1" == field.width)
                            {
                                hpp_register.rw.flags.push_back(HPPPeripheral::Register::Flag {
                                    .name = field.name.default_, .macro = field.name.macro, .description = field.description, .offset = field.offset });
                            }
                            else
                            {
                                hpp_register.rw.ranges.push_back(HPPPeripheral::Register::Range { .name = field.name.default_,
                                                                                                  .macro = field.name.macro,
                                                                                                  .description = field.description,
                                                                                                  .offset = field.offset,
                                                                                                  .width = field.width });
                            }
                        }
                    }
                }
                hpp_peripheral.registers.emplace_back(hpp_register);
            }

            for (const auto& instance : peripheral.instances)
            {
                HPPPeripheral::Instance hpp_instance;

                hpp_instance.name = instance.name;
                hpp_instance.variants = instance.variants;
                hpp_instance.address.bus = bus.address;
                hpp_instance.address.offset = instance.offset;

                if (false == instance.pins.empty())
                {
                    for (const auto& pin : instance.pins)
                    {
                        hpp_instance.pins.emplace_back(
                            HPPPeripheral::Instance::Pin { .name = pin.name.default_, .macro = pin.name.macro, .value = pin.value, .variants = pin.variants });
                    }
                }

                hpp_peripheral.instances.emplace_back(hpp_instance);
            }

            std::uint32_t indexed_registers = 0u;
            for (const auto& hpp_register : hpp_peripheral.registers)
            {
                if (true == hpp_register.indexed)
                {
                    indexed_registers++;
                }
            }

            if (hpp_peripheral.registers.size() == indexed_registers)
            {
                hpp_peripheral.indexed = true;
            }

            hpp_peripherals.emplace_back(hpp_peripheral);
        }
    }

    for (const auto& hpp_peripheral : hpp_peripherals)
    {
        std::print(p_file, "\n// {}\n", hpp_peripheral.description);
        std::print(p_file, "struct {} : private non_constructible\n", hpp_peripheral.name);
        std::print(p_file, "{{\n");

        for (const auto& hpp_instance : hpp_peripheral.instances)
        {
            if (true == hpp_instance.pins.empty())
            {
                std::print(p_file, "#if defined ");

                for (const auto& hpp_variant : hpp_instance.variants)
                {
                    std::print(p_file, "{} ", hpp_variant);

                    if (&hpp_variant != &(hpp_instance.variants.back()))
                    {
                        std::print(p_file, "|| ");
                    }
                }

                std::print(p_file, "\n");

                std::print(p_file, "enum class {} : std::uint32_t;\n", hpp_instance.name);
                std::print(p_file, "#endif\n");
            }
            else
            {
                std::print(p_file, "#if defined ");

                for (const auto& hpp_variant : hpp_instance.variants)
                {
                    std::print(p_file, "{} ", hpp_variant);

                    if (&hpp_variant != &(hpp_instance.variants.back()))
                    {
                        std::print(p_file, "|| ");
                    }
                }

                std::print(p_file, "\n");

                std::print(p_file, "enum class {} : std::uint32_t\n", hpp_instance.name);
                std::print(p_file, "{{\n");
                for (const auto& hpp_pin : hpp_instance.pins)
                {
                    std::print(p_file, "#if defined ");

                    for (const auto& hpp_variant : hpp_pin.variants)
                    {
                        std::print(p_file, "{} ", hpp_variant);

                        if (&hpp_variant != &(hpp_pin.variants.back()))
                        {
                            std::print(p_file, "|| ");
                        }
                    }

                    std::print(p_file, "\n");

                    std::print(p_file, "{} = {}{}\n", hpp_pin.name, hpp_pin.value, &(hpp_pin) != &(hpp_instance.pins.back()) ? "," : "");
                    std::print(p_file, "#endif\n");
                }
                std::print(p_file, "}};\n");
                std::print(p_file, "#endif\n");
            }
        }

        std::print(p_file, "\n");

        for (const auto& hpp_register : hpp_peripheral.registers)
        {
            if (false == hpp_register.indexed)
            {
                std::print(p_file, "struct {}\n", hpp_register.name);
                std::print(p_file, "{{\n");

                std::print(p_file, "{}\n", r::declaration::default_storage);

                if (false == hpp_register.wo.is_empty())
                {
                    std::print(p_file, "{}\n", r::declaration::write_only_storage);
                }
                if (false == hpp_register.ro.is_empty())
                {
                    std::print(p_file, "{}\n", r::declaration::read_only_storage);
                }
                if (false == hpp_register.rw.is_empty())
                {
                    std::print(p_file, "{}\n", r::declaration::read_write_storage);
                }

                if (false == hpp_register.wo.is_empty() || false == hpp_register.ro.is_empty() || false == hpp_register.rw.is_empty())
                {
                    std::print(p_file, "\n");
                }

                if (false == hpp_register.wo.flags.empty())
                {
                    std::print(p_file, "{}\n", r::declaration::write_only_flag);
                    std::print(p_file, "{{\n");
                    for (const auto& hpp_flag : hpp_register.wo.flags)
                    {
                        std::print(p_file,
                                   "{} = 0x1u << {}u{} // {}\n",
                                   hpp_flag.name,
                                   hpp_flag.offset,
                                   &hpp_flag != &hpp_register.wo.flags.back() ? "," : "",
                                   hpp_flag.description);
                    }
                    std::print(p_file, "}};\n");
                }
                if (false == hpp_register.ro.flags.empty())
                {
                    std::print(p_file, "{}\n", r::declaration::read_only_flag);
                    std::print(p_file, "{{\n");
                    for (const auto& hpp_enum_field : hpp_register.ro.flags)
                    {
                        std::print(p_file,
                                   "{} = 0x1u << {}u{} // {}\n",
                                   hpp_enum_field.name,
                                   hpp_enum_field.offset,
                                   &hpp_enum_field != &hpp_register.ro.flags.back() ? "," : "",
                                   hpp_enum_field.description);
                    }

                    std::print(p_file, "}};\n");
                }
                if (false == hpp_register.rw.flags.empty())
                {
                    std::print(p_file, "{}\n", r::declaration::read_write_flag);
                    std::print(p_file, "{{\n");
                    for (const auto& hpp_enum_field : hpp_register.rw.flags)
                    {
                        std::print(p_file,
                                   "{} = 0x1u << {}u{} // {}\n",
                                   hpp_enum_field.name,
                                   hpp_enum_field.offset,
                                   &hpp_enum_field != &hpp_register.rw.flags.back() ? "," : "",
                                   hpp_enum_field.description);
                    }

                    std::print(p_file, "}};\n");
                }

                if (false == hpp_register.wo.flags.empty() || false == hpp_register.ro.flags.empty() || false == hpp_register.rw.flags.empty())
                {
                    std::print(p_file, "\n");
                }

                if (false == hpp_register.wo.enums.empty())
                {
                    for (const auto& hpp_enum : hpp_register.wo.enums)
                    {
                        std::print(p_file, "// {}\n", hpp_enum.description);
                        std::print(p_file, "enum class {} : std::uint32_t\n", hpp_enum.name);
                        std::print(p_file, "{{\n");
                        for (const auto& hpp_enum_value : hpp_enum.values)
                        {
                            std::print(p_file,
                                       "{} = {} << {}u{} // {}\n",
                                       hpp_enum_value.name,
                                       hpp_enum_value.value,
                                       hpp_enum.offset,
                                       &hpp_enum_value != &hpp_enum.values.back() ? "," : "",
                                       hpp_enum.description);
                        }
                        std::print(p_file, "}};\n");
                    }
                }
                if (false == hpp_register.ro.enums.empty())
                {
                    for (const auto& hpp_enum : hpp_register.ro.enums)
                    {
                        std::print(p_file, "// {}\n", hpp_enum.description);
                        std::print(p_file, "enum class {} : std::uint32_t\n", hpp_enum.name);
                        std::print(p_file, "{{\n");
                        for (const auto& hpp_enum_value : hpp_enum.values)
                        {
                            std::print(p_file,
                                       "{} = {} << {}u{} // {}\n",
                                       hpp_enum_value.name,
                                       hpp_enum_value.value,
                                       hpp_enum.offset,
                                       &hpp_enum_value != &hpp_enum.values.back() ? "," : "",
                                       hpp_enum.description);
                        }

                        std::print(p_file, "}};\n");
                    }
                }
                if (false == hpp_register.rw.enums.empty())
                {
                    for (const auto& hpp_enum : hpp_register.rw.enums)
                    {
                        std::print(p_file, "// {}\n", hpp_enum.description);
                        std::print(p_file, "enum class {} : std::uint32_t\n", hpp_enum.name);
                        std::print(p_file, "{{\n");
                        for (const auto& hpp_enum_value : hpp_enum.values)
                        {
                            std::print(p_file,
                                       "{} = {} << {}u{} // {}\n",
                                       hpp_enum_value.name,
                                       hpp_enum_value.value,
                                       hpp_enum.offset,
                                       &hpp_enum_value != &hpp_enum.values.back() ? "," : "",
                                       hpp_enum.description);
                        }

                        std::print(p_file, "}};\n");
                    }
                }

                if (false == hpp_register.wo.enums.empty() || false == hpp_register.ro.enums.empty() || false == hpp_register.rw.enums.empty())
                {
                    std::print(p_file, "\n");
                }

                if (false == hpp_register.wo.ranges.empty())
                {
                    for (const auto& hpp_range : hpp_register.wo.ranges)
                    {
                        std::print(p_file, "// {}\n", hpp_range.description);
                        std::print(p_file, "struct {}\n", hpp_range.name);
                        std::print(p_file, "{{\n");
                        std::print(p_file, "{}(std::uint32_t value_a) : data(static_cast<WOData>((value_a & mask) << offset)){{}}", hpp_range.name);
                        std::print(p_file, "static constexpr std::size_t offset = {}u;\n", hpp_range.offset);
                        std::print(p_file, "static constexpr std::size_t width = {}u;\n", hpp_range.width);
                        std::print(p_file, "static constexpr std::size_t mask = {}u;\n", get_hex_bitmask(hpp_range.width));
                        std::print(p_file, "\n");
                        std::print(p_file, "operator WOData() const\n");
                        std::print(p_file, "{{\n");
                        std::print(p_file, "return this->data;\n");
                        std::print(p_file, "}}\n");
                        std::print(p_file, "operator std::uint32_t() const\n");
                        std::print(p_file, "{{\n");
                        std::print(p_file, "return static_cast<std::uint32_t>(this->data);\n");
                        std::print(p_file, "}}\n");
                        std::print(p_file, "private:\n");
                        std::print(p_file, "{} data;\n", r::type::write_only_storage);
                        std::print(p_file, "}};\n");
                    }
                }
                if (false == hpp_register.ro.ranges.empty())
                {
                    for (const auto& hpp_range : hpp_register.ro.ranges)
                    {
                        std::print(p_file, "// {}\n", hpp_range.description);
                        std::print(p_file, "struct {}\n", hpp_range.name);
                        std::print(p_file, "{{\n");
                        std::print(p_file, "static constexpr std::size_t offset = {}u;\n", hpp_range.offset);
                        std::print(p_file, "static constexpr std::size_t width = {}u;\n", hpp_range.width);
                        std::print(p_file, "static constexpr std::size_t mask = {}u;\n", get_hex_bitmask(hpp_range.width));
                        std::print(p_file, "\n");
                        std::print(p_file, "operator ROData() const\n");
                        std::print(p_file, "{{\n");
                        std::print(p_file, "return this->data;\n");
                        std::print(p_file, "}}\n");
                        std::print(p_file, "operator std::uint32_t() const\n");
                        std::print(p_file, "{{\n");
                        std::print(p_file, "return static_cast<std::uint32_t>(this->data);\n");
                        std::print(p_file, "}}\n");

                        std::print(p_file, "private:\n");
                        std::print(p_file, "{} data;\n", r::type::read_only_storage);
                        std::print(p_file, "}};\n");
                    }
                }
                if (false == hpp_register.rw.ranges.empty())
                {
                    for (const auto& hpp_range : hpp_register.rw.ranges)
                    {
                        std::print(p_file, "// {}\n", hpp_range.description);
                        std::print(p_file, "struct {}\n", hpp_range.name);
                        std::print(p_file, "{{\n");
                        std::print(p_file, "{}(std::uint32_t value_a) : data(static_cast<RWData>((value_a & mask) << offset)){{}}", hpp_range.name);
                        std::print(p_file, "static constexpr std::size_t offset = {}u;\n", hpp_range.offset);
                        std::print(p_file, "static constexpr std::size_t width = {}u;\n", hpp_range.width);
                        std::print(p_file, "static constexpr std::size_t mask = {}u;\n", get_hex_bitmask(hpp_range.width));
                        std::print(p_file, "\n");
                        std::print(p_file, "operator RWData() const\n");
                        std::print(p_file, "{{\n");
                        std::print(p_file, "return this->data;\n");
                        std::print(p_file, "}}\n");
                        std::print(p_file, "operator std::uint32_t() const\n");
                        std::print(p_file, "{{\n");
                        std::print(p_file, "return static_cast<std::uint32_t>(this->data);\n");
                        std::print(p_file, "}}\n");
                        std::print(p_file, "private:\n");
                        std::print(p_file, "{} data;\n", r::type::read_write_storage);
                        std::print(p_file, "}};\n");
                    }
                }

                if (false == hpp_register.wo.is_empty() || false == hpp_register.rw.is_empty())
                {
                    std::print(p_file, "\n");
                    std::print(p_file, "operator std::uint32_t() const\n");
                    std::print(p_file, "{{\n");
                    std::print(p_file, "return static_cast<std::uint32_t>(this->data);\n");
                    std::print(p_file, "}}\n");
                    std::print(p_file, "\n");
                }

                if (false == hpp_register.wo.ranges.empty() || false == hpp_register.ro.ranges.empty() || false == hpp_register.rw.ranges.empty())
                {
                    std::print(p_file, "\n");
                }

                if (false == hpp_register.wo.is_empty())
                {
                    std::print(p_file, "{}& operator = (WOData data_a)\n", hpp_register.name);
                    std::print(p_file, "{{\n");
                    std::print(p_file, "this->data = static_cast<Data>(data_a);\n");
                    std::print(p_file, "return *this;\n");
                    std::print(p_file, "}}\n");

                    if (false == hpp_register.wo.flags.empty())
                    {
                        std::print(p_file, "{}& operator = (WOFlag flag_a)\n", hpp_register.name);
                        std::print(p_file, "{{\n");
                        std::print(p_file, "this->data = static_cast<Data>(flag_a);\n");
                        std::print(p_file, "return *this;\n");
                        std::print(p_file, "}}\n");
                    }
                    if (false == hpp_register.wo.enums.empty())
                    {
                        for (const auto& hpp_enum : hpp_register.wo.enums)
                        {
                            std::print(p_file, "{}& operator = ({} range_a)\n", hpp_register.name, hpp_enum.name);
                            std::print(p_file, "{{\n");
                            std::print(p_file, "this->data = static_cast<Data>(static_cast<WOData>(range_a));\n");
                            std::print(p_file, "return *this;\n");
                            std::print(p_file, "}}\n");
                            std::print(p_file, "\n");
                        }
                    }
                    if (false == hpp_register.wo.ranges.empty())
                    {
                        for (const auto& hpp_range : hpp_register.wo.ranges)
                        {
                            std::print(p_file, "{}& operator = ({} range_a)\n", hpp_register.name, hpp_range.name);
                            std::print(p_file, "{{\n");
                            std::print(p_file, "this->data = static_cast<Data>(static_cast<WOData>(range_a));\n");
                            std::print(p_file, "return *this;\n");
                            std::print(p_file, "}}\n");
                            std::print(p_file, "\n");
                        }
                    }
                }
                if (false == hpp_register.rw.is_empty())
                {
                    std::print(p_file, "{}& operator = (RWData data_a)\n", hpp_register.name);
                    std::print(p_file, "{{\n");
                    std::print(p_file, "this->data = static_cast<Data>(data_a);\n");
                    std::print(p_file, "return *this;\n");
                    std::print(p_file, "}}\n");

                    if (false == hpp_register.rw.flags.empty())
                    {
                        std::print(p_file, "{}& operator = (RWFlag flag_a)\n", hpp_register.name);
                        std::print(p_file, "{{\n");
                        std::print(p_file, "this->data = static_cast<Data>(flag_a);\n");
                        std::print(p_file, "return *this;\n");
                        std::print(p_file, "}}\n");
                    }
                    if (false == hpp_register.rw.enums.empty())
                    {
                        for (const auto& hpp_enum : hpp_register.rw.enums)
                        {
                            std::print(p_file, "{}& operator = ({} range_a)\n", hpp_register.name, hpp_enum.name);
                            std::print(p_file, "{{\n");
                            std::print(p_file, "this->data = static_cast<Data>(static_cast<RWData>(range_a));\n");
                            std::print(p_file, "return *this;\n");
                            std::print(p_file, "}}\n");
                            std::print(p_file, "\n");
                        }
                    }
                    if (false == hpp_register.rw.ranges.empty())
                    {
                        for (const auto& hpp_range : hpp_register.rw.ranges)
                        {
                            std::print(p_file, "{}& operator = ({} range_a)\n", hpp_register.name, hpp_range.name);
                            std::print(p_file, "{{\n");
                            std::print(p_file, "this->data = static_cast<Data>(static_cast<RWData>(range_a));\n");
                            std::print(p_file, "return *this;\n");
                            std::print(p_file, "}}\n");
                            std::print(p_file, "\n");
                        }
                    }
                }

                if (false == hpp_register.wo.is_empty() || false == hpp_register.rw.is_empty())
                {
                    std::print(p_file, "\n");
                }

                if (false == hpp_register.wo.flags.empty())
                {
                    std::print(p_file, "using enum {};\n", r::type::write_only_flag);
                }
                if (false == hpp_register.ro.flags.empty())
                {
                    std::print(p_file, "using enum {};\n", r::type::read_only_flag);
                }
                if (false == hpp_register.rw.flags.empty())
                {
                    std::print(p_file, "using enum {};\n", r::type::read_write_flag);
                }

                if (false == hpp_register.wo.flags.empty() || false == hpp_register.ro.flags.empty() || false == hpp_register.rw.flags.empty())
                {
                    std::print(p_file, "\n");
                }

                if (false == hpp_register.wo.is_empty())
                {
                    std::print(p_file, "template<typename T> static constexpr bool is_wo_field_v = false;\n");
                }
                if (false == hpp_register.ro.is_empty())
                {
                    std::print(p_file, "template<typename T> static constexpr bool is_ro_field_v = false;\n");
                }
                if (false == hpp_register.rw.is_empty())
                {
                    std::print(p_file, "template<typename T> static constexpr bool is_rw_field_v = false;\n");
                }

                std::print(p_file, "private:\n");
                std::print(p_file, "{} data;\n", r::type::default_storage);
                std::print(p_file, "}};\n");
            }
            else
            {
                if (false == hpp_register.wo.enums.empty())
                {
                    for (const auto& hpp_enum : hpp_register.wo.enums)
                    {
                        std::print(p_file, "// {}\n", hpp_register.description);
                        std::print(p_file, "enum class {} : std::uint32_t\n", hpp_register.name);
                        std::print(p_file, "{{\n");
                        for (const auto& hpp_enum_value : hpp_enum.values)
                        {
                            std::print(p_file,
                                       "{} = {}{} // {}\n",
                                       hpp_enum_value.name,
                                       hpp_enum_value.value,
                                       &hpp_enum_value != &hpp_enum.values.back() ? "," : "",
                                       hpp_enum_value.description);
                        }
                        std::print(p_file, "}};\n");
                    }
                }
                if (false == hpp_register.ro.enums.empty())
                {
                    for (const auto& hpp_enum : hpp_register.ro.enums)
                    {
                        std::print(p_file, "// {}\n", hpp_register.description);
                        std::print(p_file, "enum class {} : std::uint32_t\n", hpp_register.name);
                        std::print(p_file, "{{\n");
                        for (const auto& hpp_enum_value : hpp_enum.values)
                        {
                            std::print(p_file,
                                       "{} = {}{} // {}\n",
                                       hpp_enum_value.name,
                                       hpp_enum_value.value,
                                       &hpp_enum_value != &hpp_enum.values.back() ? "," : "",
                                       hpp_enum_value.description);
                        }

                        std::print(p_file, "}};\n");
                    }
                }
                if (false == hpp_register.rw.enums.empty())
                {
                    for (const auto& hpp_enum : hpp_register.rw.enums)
                    {
                        std::print(p_file, "// {}\n", hpp_register.description);
                        std::print(p_file, "enum class {} : std::uint32_t\n", hpp_register.name);
                        std::print(p_file, "{{\n");
                        for (const auto& hpp_enum_value : hpp_enum.values)
                        {
                            std::print(p_file,
                                       "{} = {}{} // {}\n",
                                       hpp_enum_value.name,
                                       hpp_enum_value.value,
                                       &hpp_enum_value != &hpp_enum.values.back() ? "," : "",
                                       hpp_enum_value.description);
                        }

                        std::print(p_file, "}};\n");
                    }
                }
            }
        }

        std::print(p_file, "\n");
        if (true == hpp_peripheral.indexed)
        {
            std::print(p_file, "template<typename Pin>\n");
            std::print(p_file, "requires std::is_enum<Pin>::value\n");
            std::print(p_file, "struct Peripheral;");
            std::print(p_file, "\n");
            std::print(p_file, "template<typename Pin>\n");
            std::print(p_file, "struct Instance\n");
            std::print(p_file, "{{\n");
            for (const auto& hpp_register : hpp_peripheral.registers)
            {
                std::print(p_file, "[[no_unique_address]] struct\n");
                std::print(p_file, "{{\n");
                if (false == hpp_register.wo.flags.empty())
                {
                }

                if (false == hpp_register.wo.enums.empty())
                {
                }

                if (false == hpp_register.rw.enums.empty())
                {
                    for (const auto& rw_enum : hpp_register.rw.enums)
                    {
                        std::print(p_file, "auto& operator = ({} enum_a)\n", hpp_register.name);
                        std::print(p_file, "{{\n");
                        std::print(p_file,
                                   "Instance* p_this = reinterpret_cast<Instance*>(Instance::get_parent_address<&Instance::{}>(this));\n",
                                   to_lower(hpp_register.name));
                        std::print(p_file,
                                   "volatile typename gpio::Peripheral<Pin>::{}::{}* p_r = p_this->p_peripheral->{}.get_ptr();\n",
                                   hpp_register.name,
                                   r::type::default_storage,
                                   to_lower(hpp_register.name));
                        std::print(p_file,
                                   "bit::flag::set(reinterpret_cast<volatile std::uint32_t*>(p_r), {0} << (p_this->index * {1}u), "
                                   "static_cast<std::uint32_t>(enum_a) << "
                                   "(p_this->index * {1}u));\n",
                                   get_hex_bitmask(rw_enum.width),
                                   rw_enum.width);
                        std::print(p_file, "return *this;\n");
                        std::print(p_file, "}}\n");

                        std::print(p_file, "operator {}() const\n", hpp_register.name);
                        std::print(p_file, "{{\n");
                        std::print(p_file,
                                   "Instance* p_this = reinterpret_cast<Instance*>(Instance::get_parent_address<&Instance::{}>(this));\n",
                                   to_lower(hpp_register.name));
                        std::print(p_file,
                                   "volatile typename gpio::Peripheral<Pin>::{}::{}* p_r = p_this->p_peripheral->{};\n",
                                   hpp_register.name,
                                   r::type::default_storage,
                                   to_lower(hpp_register.name));
                        std::print(p_file,
                                   "return static_cast<gpio::{}>((static_cast<std::uint32_t>(*p_r) >> (p_this->index * {}u)) & {}u);",
                                   hpp_register.name,
                                   rw_enum.width,
                                   get_hex_bitmask(rw_enum.width));

                        std::print(p_file, "}}\n");
                    }
                }

                std::print(p_file, "}}{};\n\n", to_lower(hpp_register.name));
            }

            std::print(p_file, "private:\n");
            std::print(p_file, "Instance(Peripheral<Pin>* p_peripheral_a, std::size_t index_a)\n");
            std::print(p_file, ": p_peripheral(p_peripheral_a)\n");
            std::print(p_file, ", index(index_a)\n");
            std::print(p_file, "{{\n");
            std::print(p_file, "}}\n");
            std::print(p_file, "\n");

            std::print(p_file, "template<auto MemberPtr, typename Child> static uintptr_t get_parent_address(const Child* child_ptr_a)\n");
            std::print(p_file, "{{\n");
            std::print(p_file, "const std::size_t offset = reinterpret_cast<std::size_t>(&(reinterpret_cast<Instance*>(0)->*MemberPtr));\n");
            std::print(p_file, "return reinterpret_cast<uintptr_t>(child_ptr_a) - offset;\n");
            std::print(p_file, "\n");
            std::print(p_file, "}}\n");

            std::print(p_file, "\n");
            std::print(p_file, "Peripheral<Pin>* p_peripheral = nullptr;\n");
            std::print(p_file, "std::size_t index = 0u;\n");
            std::print(p_file, "\n");
            std::print(p_file, "friend Peripheral<Pin>;\n");
            std::print(p_file, "}};\n");
            std::print(p_file, "\n");
            std::print(p_file, "template<typename Pin>\n");
            std::print(p_file, "requires std::is_enum<Pin>::value\n");
        }
        std::print(p_file, "struct Peripheral\n");
        std::print(p_file, "{{\n");

        for (const auto& hpp_register : hpp_peripheral.registers)
        {
            if (false == hpp_register.indexed)
            {
                std::print(p_file, "{} {}; // {}\n", hpp_register.name, to_lower(hpp_register.name), hpp_register.description);
            }
            else
            {
                std::print(p_file, "struct {}\n", hpp_register.name);
                std::print(p_file, "{{\n");
                std::print(p_file, "{}\n", r::declaration::default_storage);

                if (false == hpp_register.wo.is_empty())
                {
                    std::print(p_file, "{}\n", r::declaration::write_only_storage);
                }
                if (false == hpp_register.ro.is_empty())
                {
                    std::print(p_file, "{}\n", r::declaration::read_only_storage);
                }
                if (false == hpp_register.rw.is_empty())
                {
                    std::print(p_file, "{}\n", r::declaration::read_write_storage);
                }

                std::print(p_file, "\n");
                std::print(p_file, "operator Data() const\n");
                std::print(p_file, "{{\n");
                std::print(p_file, "return this->data;\n");
                std::print(p_file, "}}\n");
                std::print(p_file, "\n");

                if (false == hpp_register.wo.is_empty() || false == hpp_register.rw.is_empty())
                {
                    std::print(p_file, "\n");
                    std::print(p_file, "operator std::uint32_t() const\n");
                    std::print(p_file, "{{\n");
                    std::print(p_file, "return static_cast<std::uint32_t>(this->data);\n");
                    std::print(p_file, "}}\n");
                    std::print(p_file, "\n");
                }

                if (false == hpp_register.wo.is_empty())
                {
                    std::print(p_file, "template<typename T> static constexpr bool is_wo_field_v = false;\n");
                }
                if (false == hpp_register.ro.is_empty())
                {
                    std::print(p_file, "template<typename T> static constexpr bool is_ro_field_v = false;\n");
                }
                if (false == hpp_register.rw.is_empty())
                {
                    std::print(p_file, "constexpr {} operator = (RWData data_a)\n", hpp_register.name);
                    std::print(p_file, "{{\n");
                    std::print(p_file, "this->data = static_cast<Data>(data_a);\n");
                    std::print(p_file, "return *this;\n");
                    std::print(p_file, "}}\n");
                    std::print(p_file, "template<typename T> static constexpr bool is_rw_field_v = false;\n");
                }

                std::print(p_file, "private:\n");
                std::print(p_file, "volatile Data* get_ptr()\n");
                std::print(p_file, "{{\n");
                std::print(p_file, "return &(this->data);\n");
                std::print(p_file, "}}\n");
                std::print(p_file, "\n");
                std::print(p_file, "volatile Data data;\n");
                std::print(p_file, "\n");
                std::print(p_file, "friend Instance<Pin>;\n");
                std::print(p_file, "}}{}; // {}\n", to_lower(hpp_register.name), hpp_register.description);
                std::print(p_file, "\n");
            }
        }

        if (true == hpp_peripheral.indexed)
        {
            std::print(p_file, "Instance<Pin> operator[](Pin pin_a)\n");
            std::print(p_file, "{{\n");
            std::print(p_file, "return Instance<Pin>{{this, static_cast<std::size_t>(pin_a)}};\n");
            std::print(p_file, "}}\n");
            std::print(p_file, "const Instance<Pin> operator[](Pin pin_a) const\n");
            std::print(p_file, "{{\n");
            std::print(p_file, "return Instance<Pin>{{this, static_cast<std::size_t>(pin_a)}};\n");
            std::print(p_file, "}}\n");
        }

        std::print(p_file, "}};\n");
        std::print(p_file, "\n");

        if (true == hpp_peripheral.indexed)
        {
            std::print(p_file, "template<typename Pin> static constexpr Peripheral<Pin>* create() = delete;\n");
        }
        else
        {
            std::print(p_file, "template<typename Instance> static constexpr Peripheral* create() = delete;\n");
        }

        std::print(p_file, "}};\n");
    }

    std::print(p_file, "\n}}\n\n");

    for (const auto& hpp_peripheral : hpp_peripherals)
    {
        for (const auto& hpp_instance : hpp_peripheral.instances)
        {
            std::print(p_file, "\n");
            std::print(p_file, "// {} instances \n", hpp_peripheral.name);
            std::print(p_file, "#if defined ");
            for (const auto& variant : hpp_instance.variants)
            {
                std::print(p_file, "{} {}", variant, &variant != &(hpp_instance.variants.back()) ? "||" : "\n");
            }
            if (true == hpp_peripheral.indexed)
            {
                std::print(p_file,
                           "template<> static constexpr {0}::{1}::Peripheral<{0}::{1}::{2}>* {0}::{1}::create<{0}::{1}::{2}>()\n",
                           peripherial_namespace,
                           hpp_peripheral.name,
                           hpp_instance.name);
                std::print(p_file, "{{\n");
                std::print(p_file,
                           "return reinterpret_cast<{0}::{1}::Peripheral<{0}::{1}::{2}>*>({3}u + {4}u);\n",
                           peripherial_namespace,
                           hpp_peripheral.name,
                           hpp_instance.name,
                           hpp_instance.address.bus,
                           hpp_instance.address.offset);
                std::print(p_file, "}}\n");
            }
            else
            {
                std::print(p_file,
                           "template<> static constexpr {0}::{1}::Peripheral* {0}::{1}::create<{0}::{1}::{2}>()\n",
                           peripherial_namespace,
                           hpp_peripheral.name,
                           hpp_instance.name);
                std::print(p_file, "{{\n");
                std::print(p_file,
                           "return reinterpret_cast<{0}::{1}::Peripheral*>({2}u + {3}u);\n",
                           peripherial_namespace,
                           hpp_peripheral.name,
                           hpp_instance.address.bus,
                           hpp_instance.address.offset);
                std::print(p_file, "}}\n");
            }
            std::print(p_file, "#endif\n");
        }

        for (const auto& hpp_register : hpp_peripheral.registers)
        {
            if (false == hpp_register.indexed)
            {
                if (false == hpp_register.wo.is_empty())
                {
                    std::print(p_file, "template<typename Field>\n");
                    std::print(p_file,
                               "concept {0}_{1}_WOField = {2}::{0}::{1}::is_wo_field_v<Field>;\n",
                               hpp_peripheral.name,
                               hpp_register.name,
                               peripherial_namespace);
                }
                if (false == hpp_register.ro.is_empty())
                {
                    std::print(p_file, "template<typename Field>\n");
                    std::print(p_file,
                               "concept {0}_{1}_ROField = {2}::{0}::{1}::is_ro_field_v<Field>;\n",
                               hpp_peripheral.name,
                               hpp_register.name,
                               peripherial_namespace);
                }
                if (false == hpp_register.rw.is_empty())
                {
                    std::print(p_file, "template<typename Field>\n");
                    std::print(p_file,
                               "concept {0}_{1}_RWField = {2}::{0}::{1}::is_rw_field_v<Field>;\n",
                               hpp_peripheral.name,
                               hpp_register.name,
                               peripherial_namespace);
                }

                if (false == hpp_register.wo.is_empty())
                {
                    std::print(p_file,
                               "template<> constexpr bool {0}::{1}::{2}::is_wo_field_v<{0}::{1}::{2}::{3}> = true;\n",
                               peripherial_namespace,
                               hpp_peripheral.name,
                               hpp_register.name,
                               r::type::write_only_storage);
                    std::print(p_file,
                               "template<> constexpr bool {0}::{1}::{2}::is_wo_field_v<{0}::{1}::{2}> = true;\n",
                               peripherial_namespace,
                               hpp_peripheral.name,
                               hpp_register.name);
                }
                if (false == hpp_register.ro.is_empty())
                {
                    std::print(p_file,
                               "template<> constexpr bool {0}::{1}::{2}::is_ro_field_v<{0}::{1}::{2}::{3}> = true;\n",
                               peripherial_namespace,
                               hpp_peripheral.name,
                               hpp_register.name,
                               r::type::read_only_storage);
                }
                if (false == hpp_register.rw.is_empty())
                {
                    std::print(p_file,
                               "template<> constexpr bool {0}::{1}::{2}::is_rw_field_v<{0}::{1}::{2}::{3}> = true;\n",
                               peripherial_namespace,
                               hpp_peripheral.name,
                               hpp_register.name,
                               r::type::read_write_storage);
                    std::print(p_file,
                               "template<> constexpr bool {0}::{1}::{2}::is_rw_field_v<{0}::{1}::{2}> = true;\n",
                               peripherial_namespace,
                               hpp_peripheral.name,
                               hpp_register.name);
                }

                if (false == hpp_register.wo.flags.empty())
                {
                    std::print(p_file,
                               "template<> constexpr bool {0}::{1}::{2}::is_wo_field_v<{0}::{1}::{2}::{3}> = true;\n",
                               peripherial_namespace,
                               hpp_peripheral.name,
                               hpp_register.name,
                               r::type::write_only_flag);
                }
                if (false == hpp_register.ro.flags.empty())
                {
                    std::print(p_file,
                               "template<> constexpr bool {0}::{1}::{2}::is_ro_field_v<{0}::{1}::{2}::{3}> = true;\n",
                               peripherial_namespace,
                               hpp_peripheral.name,
                               hpp_register.name,
                               r::type::read_only_flag);
                }
                if (false == hpp_register.rw.flags.empty())
                {
                    std::print(p_file,
                               "template<> constexpr bool {0}::{1}::{2}::is_rw_field_v<{0}::{1}::{2}::{3}> = true;\n",
                               peripherial_namespace,
                               hpp_peripheral.name,
                               hpp_register.name,
                               r::type::read_write_flag);
                }

                std::print(p_file, "\n");
                std::print(p_file, "// {}::{} operators\n", hpp_peripheral.name, hpp_register.name);

                if (false == hpp_register.wo.enums.empty())
                {
                    for (const auto& http_enum : hpp_register.wo.enums)
                    {
                        std::print(p_file,
                                   "template<> constexpr bool {0}::{1}::{2}::is_wo_field_v<{0}::{1}::{2}::{3}> = true;\n",
                                   peripherial_namespace,
                                   hpp_peripheral.name,
                                   hpp_register.name,
                                   http_enum.name);
                    }
                }
                if (false == hpp_register.ro.enums.empty())
                {
                    for (const auto& http_enum : hpp_register.ro.enums)
                    {
                        std::print(p_file,
                                   "template<> constexpr bool {0}::{1}::{2}::is_ro_field_v<{0}::{1}::{2}::{3}> = true;\n",
                                   peripherial_namespace,
                                   hpp_peripheral.name,
                                   hpp_register.name,
                                   http_enum.name);
                    }
                }
                if (false == hpp_register.rw.enums.empty())
                {
                    for (const auto& http_enum : hpp_register.rw.enums)
                    {
                        std::print(p_file,
                                   "template<> constexpr bool {0}::{1}::{2}::is_rw_field_v<{0}::{1}::{2}::{3}> = true;\n",
                                   peripherial_namespace,
                                   hpp_peripheral.name,
                                   hpp_register.name,
                                   http_enum.name);
                    }
                }

                if (false == hpp_register.wo.ranges.empty())
                {
                    for (const auto& hpp_range : hpp_register.wo.ranges)
                    {
                        std::print(p_file,
                                   "template<> constexpr bool {0}::{1}::{2}::is_wo_field_v<{0}::{1}::{2}::{3}> = true;\n",
                                   peripherial_namespace,
                                   hpp_peripheral.name,
                                   hpp_register.name,
                                   hpp_range.name);
                    }
                }
                if (false == hpp_register.ro.ranges.empty())
                {
                    for (const auto& hpp_range : hpp_register.ro.ranges)
                    {
                        std::print(p_file,
                                   "template<> constexpr bool {0}::{1}::{2}::is_ro_field_v<{0}::{1}::{2}::{3}> = true;\n",
                                   peripherial_namespace,
                                   hpp_peripheral.name,
                                   hpp_register.name,
                                   hpp_range.name);
                    }
                }
                if (false == hpp_register.rw.ranges.empty())
                {
                    for (const auto& hpp_range : hpp_register.rw.ranges)
                    {
                        std::print(p_file,
                                   "template<> constexpr bool {0}::{1}::{2}::is_rw_field_v<{0}::{1}::{2}::{3}> = true;\n",
                                   peripherial_namespace,
                                   hpp_peripheral.name,
                                   hpp_register.name,
                                   hpp_range.name);
                    }
                }

                if (false == hpp_register.wo.is_empty() || false == hpp_register.ro.is_empty() || false == hpp_register.rw.is_empty())
                {
                    std::print(p_file, "\n");
                }

                if (false == hpp_register.wo.is_empty())
                {
                    std::print(p_file,
                               "template<{0}_{1}_WOField Left, {0}_{1}_WOField Right> inline constexpr auto operator|(Left left_a, Right right_a)\n",
                               hpp_peripheral.name,
                               hpp_register.name);
                    std::print(p_file, "{{\n");
                    std::print(p_file,
                               "return static_cast<{}::{}::{}::{}>(static_cast<std::uint32_t>(left_a) | static_cast<std::uint32_t>(right_a));",
                               peripherial_namespace,
                               hpp_peripheral.name,
                               hpp_register.name,
                               r::type::write_only_storage);
                    std::print(p_file, "}}\n");

                    std::print(p_file,
                               "template<{0}_{1}_WOField Left, {0}_{1}_WOField Right> inline constexpr auto operator&(Left left_a, Right right_a)\n",
                               hpp_peripheral.name,
                               hpp_register.name);
                    std::print(p_file, "{{\n");
                    std::print(p_file,
                               "return static_cast<{}::{}::{}::{}>(static_cast<std::uint32_t>(left_a) & static_cast<std::uint32_t>(right_a));",
                               peripherial_namespace,
                               hpp_peripheral.name,
                               hpp_register.name,
                               r::type::write_only_storage);
                    std::print(p_file, "}}\n");

                    std::print(p_file, "template<{0}_{1}_WOField Left, {0}_{1}_WOField Right>\n", hpp_peripheral.name, hpp_register.name);
                    std::print(p_file, "requires(false == std::is_same_v<Left, Right>)\n");
                    std::print(p_file, "inline constexpr bool operator==(Left left_a, Right right_a)\n");
                    std::print(p_file, "{{\n");
                    std::print(p_file,
                               "return static_cast<std::uint32_t>(left_a) == static_cast<std::uint32_t>(right_a);",
                               peripherial_namespace,
                               hpp_peripheral.name,
                               hpp_register.name);
                    std::print(p_file, "}}\n");
                    std::print(p_file, "template<{0}_{1}_WOField Left, {0}_{1}_WOField Right>\n", hpp_peripheral.name, hpp_register.name);
                    std::print(p_file, "requires(false == std::is_same_v<Left, Right>)\n");
                    std::print(p_file, "inline constexpr bool operator!=(Left left_a, Right right_a)\n");
                    std::print(p_file, "{{\n");
                    std::print(p_file,
                               "return static_cast<std::uint32_t>(left_a) != static_cast<std::uint32_t>(right_a);",
                               peripherial_namespace,
                               hpp_peripheral.name,
                               hpp_register.name);
                    std::print(p_file, "}}\n");
                }
                if (false == hpp_register.ro.is_empty())
                {
                    std::print(p_file,
                               "template<{0}_{1}_ROField Left, {0}_{1}_ROField Right> inline constexpr auto operator|(Left left_a, Right right_a)\n",
                               hpp_peripheral.name,
                               hpp_register.name);
                    std::print(p_file, "{{\n");
                    std::print(p_file,
                               "return static_cast<{}::{}::{}::{}>(static_cast<std::uint32_t>(left_a) | static_cast<std::uint32_t>(right_a));",
                               peripherial_namespace,
                               hpp_peripheral.name,
                               hpp_register.name,
                               r::type::read_only_storage);
                    std::print(p_file, "}}\n");

                    std::print(p_file,
                               "template<{0}_{1}_ROField Left, {0}_{1}_ROField Right> inline constexpr auto operator&(Left left_a, Right right_a)\n",
                               hpp_peripheral.name,
                               hpp_register.name);
                    std::print(p_file, "{{\n");
                    std::print(p_file,
                               "return static_cast<{}::{}::{}::{}>(static_cast<std::uint32_t>(left_a) & static_cast<std::uint32_t>(right_a));",
                               peripherial_namespace,
                               hpp_peripheral.name,
                               hpp_register.name,
                               r::type::read_write_storage);
                    std::print(p_file, "}}\n");

                    std::print(p_file, "template<{0}_{1}_ROField Left, {0}_{1}_ROField Right>\n", hpp_peripheral.name, hpp_register.name);
                    std::print(p_file, "requires(false == std::is_same_v<Left, Right>)\n");
                    std::print(p_file, "inline constexpr bool operator==(Left left_a, Right right_a)\n");
                    std::print(p_file, "{{\n");
                    std::print(p_file,
                               "return static_cast<std::uint32_t>(left_a) == static_cast<std::uint32_t>(right_a);",
                               peripherial_namespace,
                               hpp_peripheral.name,
                               hpp_register.name);
                    std::print(p_file, "}}\n");
                    std::print(p_file, "template<{0}_{1}_ROField Left, {0}_{1}_ROField Right>\n", hpp_peripheral.name, hpp_register.name);
                    std::print(p_file, "requires(false == std::is_same_v<Left, Right>)\n");
                    std::print(p_file, "inline constexpr bool operator!=(Left left_a, Right right_a)\n");
                    std::print(p_file, "{{\n");
                    std::print(p_file,
                               "return static_cast<std::uint32_t>(left_a) != static_cast<std::uint32_t>(right_a);",
                               peripherial_namespace,
                               hpp_peripheral.name,
                               hpp_register.name);
                    std::print(p_file, "}}\n");
                }
                if (false == hpp_register.rw.is_empty())
                {
                    std::print(p_file,
                               "template<{0}_{1}_RWField Left, {0}_{1}_RWField Right> inline constexpr auto operator|(Left left_a, Right right_a)\n",
                               hpp_peripheral.name,
                               hpp_register.name);
                    std::print(p_file, "{{\n");
                    std::print(p_file,
                               "return static_cast<{}::{}::{}::{}>(static_cast<std::uint32_t>(left_a) | static_cast<std::uint32_t>(right_a));",
                               peripherial_namespace,
                               hpp_peripheral.name,
                               hpp_register.name,
                               r::type::read_write_storage);
                    std::print(p_file, "}}\n");

                    std::print(p_file,
                               "template<{0}_{1}_RWField Left, {0}_{1}_RWField Right> inline constexpr auto operator&(Left left_a, Right right_a)\n",
                               hpp_peripheral.name,
                               hpp_register.name);
                    std::print(p_file, "{{\n");
                    std::print(p_file,
                               "return static_cast<{}::{}::{}::{}>(static_cast<std::uint32_t>(left_a) & static_cast<std::uint32_t>(right_a));",
                               peripherial_namespace,
                               hpp_peripheral.name,
                               hpp_register.name,
                               r::type::read_write_storage);
                    std::print(p_file, "}}\n");

                    std::print(p_file, "template<{0}_{1}_RWField Left, {0}_{1}_RWField Right>\n", hpp_peripheral.name, hpp_register.name);
                    std::print(p_file, "requires(false == std::is_same_v<Left, Right>)\n");
                    std::print(p_file, "inline constexpr bool operator==(Left left_a, Right right_a)\n");
                    std::print(p_file, "{{\n");
                    std::print(p_file,
                               "return static_cast<std::uint32_t>(left_a) == static_cast<std::uint32_t>(right_a);",
                               peripherial_namespace,
                               hpp_peripheral.name,
                               hpp_register.name);
                    std::print(p_file, "}}\n");
                    std::print(p_file, "template<{0}_{1}_RWField Left, {0}_{1}_RWField Right>\n", hpp_peripheral.name, hpp_register.name);
                    std::print(p_file, "requires(false == std::is_same_v<Left, Right>)\n");
                    std::print(p_file, "inline constexpr bool operator!=(Left left_a, Right right_a)\n");
                    std::print(p_file, "{{\n");
                    std::print(p_file,
                               "return static_cast<std::uint32_t>(left_a) != static_cast<std::uint32_t>(right_a);",
                               peripherial_namespace,
                               hpp_peripheral.name,
                               hpp_register.name);
                    std::print(p_file, "}}\n");
                }

                if (false == hpp_register.wo.is_empty() && false == hpp_register.rw.is_empty())
                {
                    std::print(p_file,
                               "template<{0}_{1}_RWField Left, {0}_{1}_WOField Right> inline constexpr auto operator|(Left left_a, Right right_a)\n",
                               hpp_peripheral.name,
                               hpp_register.name);
                    std::print(p_file, "{{\n");
                    std::print(p_file,
                               "return static_cast<{}::{}::{}::{}>(static_cast<std::uint32_t>(left_a) | static_cast<std::uint32_t>(right_a));",
                               peripherial_namespace,
                               hpp_peripheral.name,
                               hpp_register.name,
                               r::type::write_only_storage);
                    std::print(p_file, "}}\n");
                    std::print(p_file,
                               "template<{0}_{1}_WOField Left, {0}_{1}_RWField Right> inline constexpr auto operator|(Left left_a, Right right_a)\n",
                               hpp_peripheral.name,
                               hpp_register.name);
                    std::print(p_file, "{{\n");
                    std::print(p_file,
                               "return static_cast<{}::{}::{}::{}>(static_cast<std::uint32_t>(left_a) | static_cast<std::uint32_t>(right_a));",
                               peripherial_namespace,
                               hpp_peripheral.name,
                               hpp_register.name,
                               r::type::write_only_storage);
                    std::print(p_file, "}}\n");
                }

                if (false == hpp_register.ro.is_empty() && false == hpp_register.rw.is_empty())
                {
                    std::print(p_file, "// WO | RW mixed operators\n");
                    std::print(p_file,
                               "template<{0}_{1}_RWField Left, {0}_{1}_ROField Right> inline constexpr auto operator|(Left left_a, Right right_a)\n",
                               hpp_peripheral.name,
                               hpp_register.name);
                    std::print(p_file, "{{\n");
                    std::print(p_file,
                               "return static_cast<{}::{}::{}::{}>(static_cast<std::uint32_t>(left_a) | static_cast<std::uint32_t>(right_a));",
                               peripherial_namespace,
                               hpp_peripheral.name,
                               hpp_register.name,
                               r::type::read_only_storage);
                    std::print(p_file, "}}\n");
                    std::print(p_file,
                               "template<{0}_{1}_ROField Left, {0}_{1}_RWField Right> inline constexpr auto operator|(Left left_a, Right right_a)\n",
                               hpp_peripheral.name,
                               hpp_register.name);
                    std::print(p_file, "{{\n");
                    std::print(p_file,
                               "return static_cast<{}::{}::{}::{}>(static_cast<std::uint32_t>(left_a) | static_cast<std::uint32_t>(right_a));",
                               peripherial_namespace,
                               hpp_peripheral.name,
                               hpp_register.name,
                               r::type::read_only_storage);
                    std::print(p_file, "}}\n");
                }

                if (false == hpp_register.wo.is_empty() || false == hpp_register.ro.is_empty() || false == hpp_register.rw.is_empty())
                {
                    std::print(p_file, "\n");
                    std::print(p_file, "// {}::{} macros\n", hpp_peripheral.name, hpp_register.name);
                }

                if (false == hpp_register.wo.is_empty())
                {
                    for (const auto& flag : hpp_register.wo.flags)
                    {
                        std::print(p_file, "#define {} {}::{}::{}::{}\n", flag.macro, peripherial_namespace, hpp_peripheral.name, hpp_register.name, flag.name);
                    }
                    for (const auto& hpp_enum : hpp_register.wo.enums)
                    {
                        for (const auto& value : hpp_enum.values)
                        {
                            std::print(p_file,
                                       "#define {} {}::{}::{}::{}::{}\n",
                                       value.macro,
                                       peripherial_namespace,
                                       hpp_peripheral.name,
                                       hpp_register.name,
                                       hpp_enum.name,
                                       value.name);
                        }
                    }
                    for (const auto& hpp_range : hpp_register.wo.ranges)
                    {
                        std::print(p_file,
                                   "#define {} {}::{}::{}::{}\n",
                                   hpp_range.macro,
                                   peripherial_namespace,
                                   hpp_peripheral.name,
                                   hpp_register.name,
                                   hpp_range.name);
                    }
                }
                if (false == hpp_register.ro.is_empty())
                {
                    for (const auto& flag : hpp_register.ro.flags)
                    {
                        std::print(p_file, "#define {} {}::{}::{}::{}\n", flag.macro, peripherial_namespace, hpp_peripheral.name, hpp_register.name, flag.name);
                    }
                    for (const auto& hpp_enum : hpp_register.ro.enums)
                    {
                        for (const auto& value : hpp_enum.values)
                        {
                            std::print(p_file,
                                       "#define {} {}::{}::{}::{}::{}\n",
                                       value.macro,
                                       peripherial_namespace,
                                       hpp_peripheral.name,
                                       hpp_register.name,
                                       hpp_enum.name,
                                       value.name);
                        }
                    }
                    for (const auto& hpp_range : hpp_register.ro.ranges)
                    {
                        std::print(p_file,
                                   "#define {} {}::{}::{}::{}\n",
                                   hpp_range.macro,
                                   peripherial_namespace,
                                   hpp_peripheral.name,
                                   hpp_register.name,
                                   hpp_range.name);
                    }
                }
                if (false == hpp_register.rw.is_empty())
                {
                    for (const auto& flag : hpp_register.rw.flags)
                    {
                        std::print(p_file, "#define {} {}::{}::{}::{}\n", flag.macro, peripherial_namespace, hpp_peripheral.name, hpp_register.name, flag.name);
                    }
                    for (const auto& hpp_enum : hpp_register.rw.enums)
                    {
                        for (const auto& value : hpp_enum.values)
                        {
                            std::print(p_file,
                                       "#define {} {}::{}::{}::{}::{}\n",
                                       value.macro,
                                       peripherial_namespace,
                                       hpp_peripheral.name,
                                       hpp_register.name,
                                       hpp_enum.name,
                                       value.name);
                        }
                    }
                    for (const auto& hpp_range : hpp_register.rw.ranges)
                    {
                        std::print(p_file,
                                   "#define {} {}::{}::{}::{}\n",
                                   hpp_range.macro,
                                   peripherial_namespace,
                                   hpp_peripheral.name,
                                   hpp_register.name,
                                   hpp_range.name);
                    }
                }
            }
            else // whole register is indexed
            {
                if (false == hpp_register.wo.is_empty())
                {
                    for (const auto& hpp_instance : hpp_peripheral.instances)
                    {
                        std::print(p_file, "#if defined ");

                        for (const auto& variant : hpp_instance.variants)
                        {
                            std::print(p_file, "{} {}", variant, &variant != &(hpp_instance.variants.back()) ? "||" : "\n");
                        }

                        std::print(p_file, "template<typename Field>\n");
                        std::print(p_file,
                                   "concept {0}_{1}_WOField_{3} = {2}::{0}::Peripheral<{2}::{0}::{3}>::{1}::is_wo_field_v<Field>;\n",
                                   hpp_peripheral.name,
                                   hpp_register.name,
                                   peripherial_namespace,
                                   hpp_instance.name);
                        std::print(p_file,
                                   "template<> template<> constexpr bool "
                                   "{0}::{1}::Peripheral<{0}::{1}::{2}>::{3}::is_wo_field_v<{0}::{1}::Peripheral<{0}::{1}::{2}>::{3}::{4}> = true;\n",
                                   peripherial_namespace,
                                   hpp_peripheral.name,
                                   hpp_instance.name,
                                   hpp_register.name,
                                   r::type::write_only_storage);
                        std::print(p_file,
                                   "template<> template<> constexpr bool "
                                   "{0}::{1}::Peripheral<{0}::{1}::{2}>::{3}::is_wo_field_v<{0}::{1}::Peripheral<{0}::{1}::{2}>::{3}> = true;\n",
                                   peripherial_namespace,
                                   hpp_peripheral.name,
                                   hpp_instance.name,
                                   hpp_register.name);

                        std::print(p_file,
                                   "template<{0}_{1}_WOField_{2} Left, {0}_{1}_WOField_{2} Right> inline constexpr auto operator|(Left left_a, Right "
                                   "right_a){{return static_cast<{3}::{0}::Peripheral<{3}::{0}::{2}>::{1}::{4}>(static_cast<std::uint32_t>(left_a) | "
                                   "static_cast<std::uint32_t>(right_a));}}\n",
                                   hpp_peripheral.name,
                                   hpp_register.name,
                                   hpp_instance.name,
                                   peripherial_namespace,
                                   r::type::write_only_storage);

                        std::print(p_file,
                                   "constexpr inline {3}::{0}::Peripheral<{3}::{0}::{2}>::{1}::{4} operator << ({3}::{0}::{1} left_a, {3}::{0}::{2} "
                                   "right_a){{return {{}};\n}}\n",
                                   hpp_peripheral.name,
                                   hpp_register.name,
                                   hpp_instance.name,
                                   peripherial_namespace,
                                   r::type::write_only_storage);

                        std::print(p_file, "#endif\n");
                    }
                }
                if (false == hpp_register.ro.is_empty())
                {
                    for (const auto& hpp_instance : hpp_peripheral.instances)
                    {
                        std::print(p_file, "#if defined ");

                        for (const auto& variant : hpp_instance.variants)
                        {
                            std::print(p_file, "{} {}", variant, &variant != &(hpp_instance.variants.back()) ? "||" : "\n");
                        }

                        std::print(p_file, "template<typename Field>\n");
                        std::print(p_file,
                                   "concept {0}_{1}_ROField_{3} = {2}::{0}::Peripheral<{2}::{0}::{3}>::{1}::is_ro_field_v<Field>;\n",
                                   hpp_peripheral.name,
                                   hpp_register.name,
                                   peripherial_namespace,
                                   hpp_instance.name);
                        std::print(p_file,
                                   "template<> template<> constexpr bool "
                                   "{0}::{1}::Peripheral<{0}::{1}::{2}>::{3}::is_ro_field_v<{0}::{1}::Peripheral<{0}::{1}::{2}>::{3}::{4}> = true;\n",
                                   peripherial_namespace,
                                   hpp_peripheral.name,
                                   hpp_instance.name,
                                   hpp_register.name,
                                   r::type::read_only_storage);
                        std::print(p_file,
                                   "template<{0}_{1}_ROField_{2} Left, {0}_{1}_ROField_{2} Right> inline constexpr auto operator|(Left left_a, Right "
                                   "right_a){{return static_cast<{3}::{0}::Peripheral<{3}::{0}::{2}>::{1}::{4}>(static_cast<std::uint32_t>(left_a) | "
                                   "static_cast<std::uint32_t>(right_a));}}\n",
                                   hpp_peripheral.name,
                                   hpp_register.name,
                                   hpp_instance.name,
                                   peripherial_namespace,
                                   r::type::read_only_storage);

                        std::print(p_file, "#endif\n");
                    }
                }

                if (false == hpp_register.rw.is_empty())
                {
                    for (const auto& hpp_instance : hpp_peripheral.instances)
                    {
                        std::print(p_file, "#if defined ");

                        for (const auto& variant : hpp_instance.variants)
                        {
                            std::print(p_file, "{} {}", variant, &variant != &(hpp_instance.variants.back()) ? "||" : "\n");
                        }

                        std::print(p_file, "template<typename Field>\n");
                        std::print(p_file,
                                   "concept {0}_{1}_RWField_{3} = {2}::{0}::Peripheral<{2}::{0}::{3}>::{1}::is_rw_field_v<Field>;\n",
                                   hpp_peripheral.name,
                                   hpp_register.name,
                                   peripherial_namespace,
                                   hpp_instance.name);
                        std::print(p_file,
                                   "template<> template<> constexpr bool "
                                   "{0}::{1}::Peripheral<{0}::{1}::{2}>::{3}::is_rw_field_v<{0}::{1}::Peripheral<{0}::{1}::{2}>::{3}::{4}> = true;\n",
                                   peripherial_namespace,
                                   hpp_peripheral.name,
                                   hpp_instance.name,
                                   hpp_register.name,
                                   r::type::read_write_storage);
                        std::print(p_file,
                                   "template<> template<> constexpr bool "
                                   "{0}::{1}::Peripheral<{0}::{1}::{2}>::{3}::is_rw_field_v<{0}::{1}::Peripheral<{0}::{1}::{2}>::{3}> = true;\n",
                                   peripherial_namespace,
                                   hpp_peripheral.name,
                                   hpp_instance.name,
                                   hpp_register.name);

                        std::print(p_file,
                                   "template<{0}_{1}_RWField_{2} Left, {0}_{1}_RWField_{2} Right> inline constexpr auto operator|(Left left_a, Right "
                                   "right_a){{return static_cast<{3}::{0}::Peripheral<{3}::{0}::{2}>::{1}::{4}>(static_cast<std::uint32_t>(left_a) | "
                                   "static_cast<std::uint32_t>(right_a));}}\n",
                                   hpp_peripheral.name,
                                   hpp_register.name,
                                   hpp_instance.name,
                                   peripherial_namespace,
                                   r::type::read_write_storage);
                        std::print(p_file,
                                   "template<{0}_{1}_RWField_{2} Left, {0}_{1}_RWField_{2} Right> inline constexpr auto operator&(Left left_a, Right "
                                   "right_a){{return static_cast<{3}::{0}::Peripheral<{3}::{0}::{2}>::{1}::{4}>(static_cast<std::uint32_t>(left_a) & "
                                   "static_cast<std::uint32_t>(right_a));}}\n",
                                   hpp_peripheral.name,
                                   hpp_register.name,
                                   hpp_instance.name,
                                   peripherial_namespace,
                                   r::type::read_write_storage);

                        std::print(p_file,
                                   "constexpr inline {3}::{0}::Peripheral<{3}::{0}::{2}>::{1}::{5} operator << ({3}::{0}::{1} left_a, {3}::{0}::{2} "
                                   "right_a){{return static_cast<{3}::{0}::Peripheral<{3}::{0}::{2}>::{1}::{5}>(static_cast<std::uint32_t>(left_a) << "
                                   "(static_cast<std::uint32_t>(right_a) * {4}u));\n}}\n",
                                   hpp_peripheral.name,
                                   hpp_register.name,
                                   hpp_instance.name,
                                   peripherial_namespace,
                                   // TODO: hardcode
                                   hpp_register.rw.enums[0].width,
                                   r::type::read_write_storage);

                        std::print(p_file, "#endif\n");
                    }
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