#pragma once

#include <glm/glm.hpp>
#include <string>
#include <unordered_map>
#include <vector>

namespace environment {


struct LSystemConfig {
    std::string axiom = "X";
    std::unordered_map<char, std::string> rules{
        {'X', "F[+X][/+X][\\+X]"}
    };

    // branching
    int iterations = 3;
    float angleDegrees = 32.f;
    // initial branch
    float initialLength = 2.4f;
    float initialRadius = 0.18f;
    // branch size reduction
    float lengthDecay = 0.68f;
    float radiusDecay = 0.65f;
    // leaf size
    float leafDiameter = 1.0f;
};

// instanced rendering
struct TreeGeometry {
    std::vector<glm::mat4> branches;
    std::vector<glm::mat4> leaves;
};

std::string expandGrammar(const LSystemConfig &config);
TreeGeometry generateTree(const LSystemConfig &config);

} // namespace environment
