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
#include <string_view>
#include <vector>

// externals
#include <xjson/Document.hpp>

struct UniversalDeviceDescriptor
{
    enum class Access : std::uint32_t
    {
        read = 0x1u,
        write = 0x2u
    };

    struct Bus
    {
        struct Peripheral
        {
            struct Register
            {
                struct Field
                {
                    struct Name
                    {
                        std::string_view default_;
                        std::string_view macro;

                        Name() = default;
                        Name(const xjson::Document::Object& node_a);
                    };
                    struct Enum
                    {
                        struct Name
                        {
                            std::string_view default_;
                            std::string_view macro;

                            Name() = default;
                            Name(const xjson::Document::Object& node_a);
                        };

                        Name name;
                        std::uint32_t value;
                        std::string_view description;

                        Enum() = default;
                        Enum(const xjson::Document::Object& node_a);
                    };

                    Name name;
                    std::string_view description;
                    Access access;
                    std::size_t width = 0u;
                    std::size_t offset = 0u;

                    std::vector<Enum> enums;

                    Field() = default;
                    Field(const xjson::Document::Object& node_a);

                    operator bool() const
                    {
                        return false == this->name.default_.empty();
                    }
                };

                std::string_view name;
                std::string_view description;
                std::size_t width;
                std::size_t offset;

                struct Linear
                {
                    struct Fields
                    {
                        std::vector<Field> flags;
                        std::vector<Field> enums;
                        std::vector<Field> bitfields;

                        bool is_empty() const
                        {
                            return this->flags.empty() && this->enums.empty() && this->bitfields.empty();
                        }
                    };

                    Fields write_access;
                    Fields read_access;
                    Fields read_write_access;

                    bool is_empty() const
                    {
                        return this->write_access.is_empty() && this->read_access.is_empty() && this->read_write_access.is_empty();
                    }
                } linear;
                struct Looped
                {
                    struct Indexer
                    {
                        struct Item
                        {
                            struct Name
                            {
                                std::string_view default_;
                                std::string_view macro;

                                Name() = default;
                                Name(const xjson::Document::Object& node_a);
                            };

                            Name name;
                            std::uint32_t value;

                            std::vector<std::string_view> variants;

                            Item() = default;
                            Item(const xjson::Document::Object& node_a);
                        };

                        std::string_view name;
                        std::vector<Item> items;

                        Indexer() = default;
                        Indexer(const xjson::Document::Object& node_a);

                        operator bool() const
                        {
                            return false == this->name.empty() && false == this->items.empty();
                        }
                    };

                    Access access;
                    std::size_t width = 0u;
                    std::size_t offset = 0u;
                    std::size_t count = 0u;

                    Indexer indexer;
                    std::vector<Field::Enum> enums;

                    Looped() = default;
                    Looped(const xjson::Document::Object& node_a);

                    operator bool() const
                    {
                        return 0u != this->width && 0u != this->count;
                    }
                } looped;

                std::uint32_t read_mask = 0x0u;
                std::uint32_t write_mask = 0x0u;
                std::uint32_t read_write_mask = 0x0u;

                Register() = default;
                Register(const xjson::Document::Object& node_a)
                    : name(node_a.get<xjson::Document::Value>("name"))
                    , description(node_a.get<xjson::Document::Value>("description"))
                {
                    const auto offset_value = node_a.get<xjson::Document::Value>("offset");
                    const auto width_value = node_a.get<xjson::Document::Value>("width");

                    if (std::errc {} != std::from_chars(offset_value.p_data, offset_value.p_data + offset_value.length, this->offset).ec)
                    {
                        this->offset = std::numeric_limits<decltype(this->offset)>::max();
                    }
                    if (std::errc {} != std::from_chars(width_value.p_data, width_value.p_data + width_value.length, this->width).ec)
                    {
                        this->width = std::numeric_limits<decltype(this->width)>::max();
                    }
                }
                Register& operator=(const xjson::Document::Object& node_a)
                {
                    this->name = node_a.get<xjson::Document::Value>("name");
                    this->description = node_a.get<xjson::Document::Value>("description");
                }

                bool is_looped() const
                {
                    return looped;
                }
            };
            struct Instance
            {
                struct Name
                {
                    std::string_view default_;
                    std::string_view macro;

                    Name() = default;
                    Name(const xjson::Document::Object& node_a)
                        : default_(node_a.get<xjson::Document::Value>("default"))
                        , macro(node_a.get<xjson::Document::Value>("macro"))
                    {
                    }
                };

                struct Indexer
                {
                    struct Name
                    {
                        std::string_view default_;
                        std::string_view macro;

                        Name() = default;
                        Name(const xjson::Document::Object& node_a)
                            : default_(node_a.get<xjson::Document::Value>("default"))
                            , macro(node_a.get<xjson::Document::Value>("macro"))
                        {
                        }
                    };

                    Name name;
                    std::uint32_t value;

                    std::vector<std::string_view> variants;

                    Indexer() = default;
                    Indexer(const xjson::Document::Object& node_a);
                };

                Name name;
                std::string_view offset;

                std::vector<std::string_view> variants;
                std::vector<Indexer> indexers;

                Instance() = default;
                Instance(const xjson::Document::Object& node_a);
            };

            std::string_view name;
            std::string_view description;

            std::vector<Register> registers;
            std::vector<Instance> instances;

            bool is_indexed() const
            {
                for (const auto& reg : this->registers)
                {
                    if (false == reg.is_looped())
                    {
                        return false;
                    }
                }

                for (const auto& instance : this->instances)
                {
                    if (true == instance.indexers.empty())
                    {
                        return false;
                    }
                }

                return true;
            }

            Peripheral() = default;
            Peripheral(const xjson::Document::Object& node_a)
                : name(node_a.get<xjson::Document::Value>("name"))
                , description(node_a.get<xjson::Document::Value>("description"))
            {
            }

            Peripheral& operator=(const xjson::Document::Object& node_a)
            {
                this->name = node_a.get<xjson::Document::Value>("name");
                this->description = node_a.get<xjson::Document::Value>("description");

                return *this;
            }
        };

        std::string_view name;
        std::string_view address;

        std::vector<Peripheral> peripherals;

        Bus() = default;
        Bus(const xjson::Document::Object& node_a)
            : name(node_a.get<xjson::Document::Value>("name"))
            , address(node_a.get<xjson::Document::Value>("address"))
        {
        }
    };

    struct MCU
    {
        std::string_view vendor;
        std::string_view family;
        std::string_view rm;

        MCU() = default;
        MCU(const xjson::Document::Object& node_a)
            : vendor(node_a.get<xjson::Document::Value>("vendor"))
            , family(node_a.get<xjson::Document::Value>("family"))
            , rm(node_a.get<xjson::Document::Value>("rm"))
        {
        }

        MCU& operator=(const xjson::Document::Object& node_a)
        {
            this->vendor = node_a.get<xjson::Document::Value>("vendor");
            this->family = node_a.get<xjson::Document::Value>("family");
            this->rm = node_a.get<xjson::Document::Value>("rm");

            return *this;
        }
    } mcu;
    struct CPU
    {
        std::string_view architecture;
        std::string_view name;
        std::string_view revision;
        std::string_view endian;

        CPU() = default;
        CPU(const xjson::Document::Object& node_a)
            : architecture(node_a.get<xjson::Document::Value>("architecture"))
            , name(node_a.get<xjson::Document::Value>("name"))
            , revision(node_a.get<xjson::Document::Value>("revision"))
            , endian(node_a.get<xjson::Document::Value>("endian"))
        {
        }
        CPU& operator=(const xjson::Document::Object& node_a)
        {
            this->name = node_a.get<xjson::Document::Value>("name");
            this->revision = node_a.get<xjson::Document::Value>("revision");
            this->endian = node_a.get<xjson::Document::Value>("endian");

            return *this;
        }
    } cpu;

    std::string_view version;
    std::vector<Bus> buses;
};

constexpr auto operator|(UniversalDeviceDescriptor::Access left_a, UniversalDeviceDescriptor::Access right_a)
{
    using UT = std::underlying_type_t<UniversalDeviceDescriptor::Access>;
    return static_cast<UniversalDeviceDescriptor::Access>(static_cast<UT>(left_a) | static_cast<UT>(right_a));
}

UniversalDeviceDescriptor::Bus::Peripheral::Register::Field::Name::Name(const xjson::Document::Object& node_a)
    : default_(node_a.get<xjson::Document::Value>("default"))
    , macro(node_a.get<xjson::Document::Value>("macro"))
{
}

UniversalDeviceDescriptor::Bus::Peripheral::Register::Field::Enum::Name::Name(const xjson::Document::Object& node_a)
    : default_(node_a.get<xjson::Document::Value>("default"))
    , macro(node_a.get<xjson::Document::Value>("macro"))
{
}

UniversalDeviceDescriptor::Bus::Peripheral::Register::Field::Enum::Enum(const xjson::Document::Object& node_a)
    : name(node_a.get<xjson::Document::Object>("name"))
    , value(node_a.get<xjson::Document::Value>("value"))
    , description(node_a.get<xjson::Document::Value>("description"))
{
    const auto value_value = node_a.get<xjson::Document::Value>("value");

    if (std::errc {} != std::from_chars(value_value.p_data, value_value.p_data + value_value.length, this->value).ec)
    {
        this->value = std::numeric_limits<decltype(this->value)>::max();
    }
}

UniversalDeviceDescriptor::Bus::Peripheral::Register::Field::Field(const xjson::Document::Object& node_a)
    : name(node_a.get<xjson::Document::Object>("name"))
    , description(node_a.get<xjson::Document::Value>("description"))
{
    const auto offset_value = node_a.get<xjson::Document::Value>("offset");
    const auto width_value = node_a.get<xjson::Document::Value>("width");
    const auto access_node = node_a.get<xjson::Document::Value>("access");

    if (std::errc {} != std::from_chars(offset_value.p_data, offset_value.p_data + offset_value.length, this->offset).ec)
    {
        this->offset = std::numeric_limits<decltype(this->offset)>::max();
    }
    if (std::errc {} != std::from_chars(width_value.p_data, width_value.p_data + width_value.length, this->width).ec)
    {
        this->width = std::numeric_limits<decltype(this->width)>::max();
    }

    if ("ro" == access_node)
    {
        this->access = Access::read;
    }
    if ("wo" == access_node)
    {
        this->access = Access::write;
    }
    if ("rw" == access_node)
    {
        this->access = Access::read | Access::write;
    }
}

UniversalDeviceDescriptor::Bus::Peripheral::Register::Looped::Indexer::Item::Name::Name(const xjson::Document::Object& node_a)
    : default_(node_a.get<xjson::Document::Value>("default"))
    , macro(node_a.get<xjson::Document::Value>("macro"))
{
}

UniversalDeviceDescriptor::Bus::Peripheral::Register::Looped::Indexer::Item::Item(const xjson::Document::Object& node_a)
    : name(node_a.get<xjson::Document::Object>("name"))
{
    const auto value_value = node_a.get<xjson::Document::Value>("value");

    if (std::errc {} != std::from_chars(value_value.p_data, value_value.p_data + value_value.length, this->value).ec)
    {
        this->value = std::numeric_limits<decltype(this->value)>::max();
    }
}

UniversalDeviceDescriptor::Bus::Peripheral::Register::Looped::Indexer::Indexer(const xjson::Document::Object& node_a)
    : name(node_a.get<xjson::Document::Value>("name"))
{
}

UniversalDeviceDescriptor::Bus::Peripheral::Instance::Instance(const xjson::Document::Object& node_a)
    : name(node_a.get<xjson::Document::Object>("name"))
    , offset(node_a.get<xjson::Document::Value>("offset"))
{
}

UniversalDeviceDescriptor::Bus::Peripheral::Instance::Indexer::Indexer(const xjson::Document::Object& node_a)
    : name(node_a.get<xjson::Document::Object>("name"))
{
    const auto value_value = node_a.get<xjson::Document::Value>("value");

    if (std::errc {} != std::from_chars(value_value.p_data, value_value.p_data + value_value.length, this->value).ec)
    {
        this->value = std::numeric_limits<decltype(this->value)>::max();
    }
}

UniversalDeviceDescriptor::Bus::Peripheral::Register::Looped::Looped(const xjson::Document::Object& node_a)
{
    const auto access_node = node_a.get<xjson::Document::Value>("access");
    const auto offset_value = node_a.get<xjson::Document::Value>("offset");
    const auto width_value = node_a.get<xjson::Document::Value>("width");
    const auto count_value = node_a.get<xjson::Document::Value>("count");

    if ("ro" == access_node)
    {
        this->access = Access::read;
    }
    if ("wo" == access_node)
    {
        this->access = Access::write;
    }
    if ("rw" == access_node)
    {
        this->access = Access::read | Access::write;
    }

    if (std::errc {} != std::from_chars(offset_value.p_data, offset_value.p_data + offset_value.length, this->offset).ec)
    {
        this->offset = std::numeric_limits<decltype(this->offset)>::max();
    }
    if (std::errc {} != std::from_chars(width_value.p_data, width_value.p_data + width_value.length, this->width).ec)
    {
        this->width = std::numeric_limits<decltype(this->width)>::max();
    }
    if (std::errc {} != std::from_chars(count_value.p_data, count_value.p_data + count_value.length, this->count).ec)
    {
        this->count = std::numeric_limits<decltype(this->count)>::max();
    }
}
