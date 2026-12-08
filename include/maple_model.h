#pragma once

#include <string>
#include <vector>

struct ImportedTree
{
    std::string name;

    // Each vertex contains X, Y, Z, U, V.
    std::vector<float> bark;
    std::vector<float> foliage;
};

std::vector<ImportedTree> loadMapleModels(
    const std::string& path,
    const std::vector<std::string>& names
);
