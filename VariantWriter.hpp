#pragma once

// std
#include <cstdio>
#include <print>
#include <string_view>
#include <vector>

struct VariantWriter
{
    VariantWriter(FILE* p_file_a, const std::vector<std::string_view>& variants_a)
        : p_file(p_file_a)
    {
        if (false == variants_a.empty())
        {
            std::print(this->p_file, "#if");
            for (const auto& variant : variants_a)
            {
                std::print(p_file, " defined({0}){1}", variant, &variant != &(variants_a.back()) ? "||" : "\n");
            }

            this->emited = true;
        }
    }
    ~VariantWriter()
    {
        if (true == this->emited)
        {
            std::println(p_file, "#endif");
        }
    }

private:
    FILE* p_file = nullptr;
    bool emited = false;
};