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
#include <string>
#include <vector>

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
        std::string width;
        std::string offset;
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
