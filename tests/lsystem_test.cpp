#include "environment/lsystem.h"
#include <cassert>
#include <cmath>
#include <iostream>
#include <stdexcept>

int main() {
    using namespace environment;
    LSystemConfig config;
    for (int depth = 0, leaves = 1; depth <= 5; ++depth, leaves *= 3) {
        config.iterations = depth;
        TreeGeometry tree = generateTree(config);
        assert(tree.branches.size() == static_cast<size_t>((leaves - 1) / 2));
        assert(tree.leaves.size() == static_cast<size_t>(leaves));
        std::cout << depth << ": " << tree.branches.size()
                  << " branches, " << tree.leaves.size() << " leaves\n";
    }

    config.iterations = 2;
    auto tree = generateTree(config);
    // The trunk starts at the origin, and its top is one initialLength above ground.
    auto bottom = tree.branches[0] * glm::vec4(0,-0.5f,0,1);
    auto top = tree.branches[0] * glm::vec4(0,0.5f,0,1);
    assert(glm::length(glm::vec3(bottom)) < 1e-5f);
    assert(std::abs(top.y - config.initialLength) < 1e-5f);

    // All three child branches begin at the trunk's top.
    for (size_t i = 1; i <= 3; ++i) {
        auto start = tree.branches[i] * glm::vec4(0,-0.5f,0,1);
        assert(glm::length(glm::vec3(start-top)) < 1e-5f);
    }
    config.angleDegrees = 0;
    auto straight = generateTree(config);
    assert(std::abs(straight.branches[1][3].x) < 1e-5f);
    config.angleDegrees = 45;
    assert(std::abs(generateTree(config).branches[1][3].x) > 0.1f);

    config.rules = {{'X', "F[+X][-X]"}};
    auto binary = generateTree(config);
    assert(binary.branches.size() == 3 && binary.leaves.size() == 4);

    config.rules = {{'X', "F]"}};
    bool rejected = false;
    try { generateTree(config); } catch (const std::invalid_argument &) { rejected = true; }
    assert(rejected);
    std::cout << "All L-system tests passed.\n";
}
