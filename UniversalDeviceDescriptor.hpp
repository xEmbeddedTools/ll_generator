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
                        Name(const xjson::Document::Object& node_a)
                            : default_(node_a.get<xjson::Document::Value>("default"))
                            , macro(node_a.get<xjson::Document::Value>("macro"))
                        {
                        }
                    };
                    struct Enum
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
                        std::string_view value;
                        std::string_view description;

                        Enum() = default;
                        Enum(const xjson::Document::Object& node_a)
                            : name(node_a.get<xjson::Document::Object>("name"))
                            , value(node_a.get<xjson::Document::Value>("value"))
                            , description(node_a.get<xjson::Document::Value>("description"))
                        {
                        }
                    };

                    Name name;
                    std::string_view description;
                    std::string_view width;
                    std::string_view offset;
                    std::string_view count;
                    std::string_view access;
                    bool indexed = false;

                    std::vector<Enum> enums;

                    Field() = default;
                    Field(const xjson::Document::Object& node_a)
                        : name(node_a.get<xjson::Document::Object>("name"))
                        , description(node_a.get<xjson::Document::Value>("description"))
                        , width(node_a.get<xjson::Document::Value>("width"))
                        , offset(node_a.get<xjson::Document::Value>("offset"))
                        , count(node_a.get<xjson::Document::Value>("count"))
                        , access(node_a.get<xjson::Document::Value>("access"))
                        , indexed("true" == node_a.get<xjson::Document::Value>("indexed") ? true : false)
                    {
                    }
                };

                std::string_view name;
                std::string_view description;
                std::string_view width;
                std::string_view offset;

                std::vector<Field> fields;

                Register() = default;
                Register(const xjson::Document::Object& node_a)
                    : name(node_a.get<xjson::Document::Value>("name"))
                    , description(node_a.get<xjson::Document::Value>("description"))
                    , width(node_a.get<xjson::Document::Value>("width"))
                    , offset(node_a.get<xjson::Document::Value>("offset"))
                {
                }
                Register& operator=(const xjson::Document::Object& node_a)
                {
                    this->name = node_a.get<xjson::Document::Value>("name");
                    this->description = node_a.get<xjson::Document::Value>("description");
                }
            };
            struct Instance
            {
                struct Pin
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
                    std::string_view value;

                    std::vector<std::string_view> variants;

                    Pin() = default;
                    Pin(const xjson::Document::Object& node_a)
                        : name(node_a.get<xjson::Document::Object>("name"))
                        , value(node_a.get<xjson::Document::Value>("value"))
                    {
                    }
                };

                std::string_view name;
                std::string_view offset;

                std::vector<std::string_view> variants;
                std::vector<Pin> pins;

                Instance() = default;
                Instance(const xjson::Document::Object& node_a)
                    : name(node_a.get<xjson::Document::Value>("name"))
                    , offset(node_a.get<xjson::Document::Value>("offset"))

                {
                }
            };

            std::string_view name;
            std::string_view description;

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

            std::vector<Register> registers;
            std::vector<Instance> instances;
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