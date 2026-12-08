#pragma once
#include <memory>
#include <string>

bool importedWorldHas(const std::string& key);

class WorldModels {
public:
    WorldModels();
    ~WorldModels();
    bool has(const std::string& key) const;
    void draw(unsigned int shaderID) const;
    void drawDepth(unsigned int shaderID) const;
    void destroy();
private:
    struct Impl;
    std::unique_ptr<Impl> impl;
};
