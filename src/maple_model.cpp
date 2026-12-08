#include "maple_model.h"

#include <assimp/Importer.hpp>
#include <assimp/scene.h>
#include <assimp/postprocess.h>
#include <assimp/material.h>

#include <glm/glm.hpp>

#include <iostream>
#include <stdexcept>
#include <limits>
#include <algorithm>

namespace
{
    void collectGeometry(
        const aiScene* scene,
        const aiNode* node,
        const aiMatrix4x4& parent,
        const std::string& target,
        bool selected,
        ImportedTree& tree)
    {
        aiMatrix4x4 transform =
            parent * node->mTransformation;

        if (target == node->mName.C_Str())
            selected = true;

        if (selected)
        {
            for (unsigned int i = 0;
                 i < node->mNumMeshes; i++)
            {
                const aiMesh* mesh =
                    scene->mMeshes[node->mMeshes[i]];

                aiString materialName;

                scene->mMaterials[
                    mesh->mMaterialIndex
                ]->Get(
                    AI_MATKEY_NAME,
                    materialName
                );

                std::string material =
                    materialName.C_Str();

                std::vector<float>* output = nullptr;

                if (material == "Bark_Mat")
                    output = &tree.bark;
                else if (material == "Cluster_Mat")
                    output = &tree.foliage;
                else
                    continue;

                if (!mesh->HasTextureCoords(0))
                {
                    throw std::runtime_error(
                        "Missing UV coordinates: "
                        + target
                    );
                }

                for (unsigned int f = 0;
                     f < mesh->mNumFaces; f++)
                {
                    const aiFace& face = mesh->mFaces[f];

                    if (face.mNumIndices != 3)
                        continue;

                    for (unsigned int j = 0; j < 3; j++)
                    {
                        unsigned int index =
                            face.mIndices[j];

                        aiVector3D position =
                            transform *
                            mesh->mVertices[index];

                        aiVector3D uv =
                            mesh->mTextureCoords[0][index];

                        output->insert(
                            output->end(),
                            {
                                position.x,
                                position.y,
                                position.z,
                                uv.x,
                                uv.y
                            }
                        );
                    }
                }
            }
        }

        for (unsigned int i = 0;
             i < node->mNumChildren; i++)
        {
            collectGeometry(
                scene,
                node->mChildren[i],
                transform,
                target,
                selected,
                tree
            );
        }
    }

    void normalizeTree(ImportedTree& tree)
    {
        float inf =
            std::numeric_limits<float>::infinity();

        glm::vec3 minimum(inf);
        glm::vec3 maximum(-inf);

        auto calculateBounds =
            [&](const std::vector<float>& data)
        {
            for (size_t i = 0;
                 i + 4 < data.size(); i += 5)
            {
                glm::vec3 p(
                    data[i],
                    data[i + 1],
                    data[i + 2]
                );

                minimum = glm::min(minimum, p);
                maximum = glm::max(maximum, p);
            }
        };

        calculateBounds(tree.bark);
        calculateBounds(tree.foliage);

        float height = maximum.y - minimum.y;

        if (height <= 0.0001f)
        {
            throw std::runtime_error(
                "Invalid tree dimensions: " + tree.name
            );
        }

        // Find the center of the lower trunk.
        glm::vec3 root(0.0f);
        int count = 0;

        for (size_t i = 0;
             i + 4 < tree.bark.size(); i += 5)
        {
            if (tree.bark[i + 1] <
                minimum.y + height * 0.08f)
            {
                root.x += tree.bark[i];
                root.z += tree.bark[i + 2];
                count++;
            }
        }

        if (count > 0)
        {
            root.x /= count;
            root.z /= count;
        }
        else
        {
            root.x = (minimum.x + maximum.x) * 0.5f;
            root.z = (minimum.z + maximum.z) * 0.5f;
        }

        root.y = minimum.y;

        // Normalize height to one world unit.
        auto normalize =
            [&](std::vector<float>& data)
        {
            for (size_t i = 0;
                 i + 4 < data.size(); i += 5)
            {
                data[i] =
                    (data[i] - root.x) / height;

                data[i + 1] =
                    (data[i + 1] - root.y) / height;

                data[i + 2] =
                    (data[i + 2] - root.z) / height;
            }
        };

        normalize(tree.bark);
        normalize(tree.foliage);

        std::cout
            << "Imported tree: " << tree.name
            << " | Original height: " << height
            << " | Triangles: "
            << (tree.bark.size() +
                tree.foliage.size()) / 15
            << '\n';
    }
}

std::vector<ImportedTree> loadMapleModels(
    const std::string& path,
    const std::vector<std::string>& names)
{
    Assimp::Importer importer;

    const aiScene* scene = importer.ReadFile(
        path,
        aiProcess_Triangulate |
        aiProcess_JoinIdenticalVertices |
        aiProcess_ValidateDataStructure
    );

    if (!scene || !scene->mRootNode)
    {
        throw std::runtime_error(
            std::string("Assimp import failed: ")
            + importer.GetErrorString()
        );
    }

    std::vector<ImportedTree> models;

    for (const std::string& name : names)
    {
        ImportedTree tree;
        tree.name = name;

        collectGeometry(
            scene,
            scene->mRootNode,
            aiMatrix4x4(),
            name,
            false,
            tree
        );

        if (tree.bark.empty() ||
            tree.foliage.empty())
        {
            throw std::runtime_error(
                "Tree geometry not found: " + name
            );
        }

        normalizeTree(tree);

        models.push_back(std::move(tree));
    }

    return models;
}
