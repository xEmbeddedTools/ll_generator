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
#include <cstdint>
#include <string_view>
#include <vector>

namespace utils {
class CLIArgs
{
public:
    CLIArgs(std::int32_t argc_a, char* p_argv_a[])
    {
        for (std::int32_t i = 0; i < argc_a; i++)
        {
            std::string_view temp = p_argv_a[i];

            if (temp.length() > 1u && '-' == temp.front())
            {
                this->args.push_back({ .name = temp.substr(1u) });
            }
            else
            {
                if (false == this->args.empty())
                {
                    this->args.back().values.push_back(temp);
                }
                else
                {
                    this->args.push_back({});
                    this->args.back().values.push_back(temp);
                }
            }
        }
    }

    std::vector<std::string_view> get(std::string_view name_a) const
    {
        std::vector<std::string_view> ret;

        for (const auto argument : this->args)
        {
            if (name_a == argument.name)
            {
                for (const auto value : argument.values)
                {
                    ret.push_back(value);
                }
            }
        }

        return ret;
    }

private:
    struct Arg
    {
        std::string_view name;
        std::vector<std::string_view> values;
    };

    std::vector<Arg> args;
};
} // namespace utils