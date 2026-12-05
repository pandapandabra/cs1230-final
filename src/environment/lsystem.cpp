#include "environment/lsystem.h"

#include <glm/gtc/matrix_transform.hpp>
#include <cmath>
#include <stdexcept>

namespace environment {

std::string expandGrammar(const LSystemConfig &config) {
    if (config.iterations < 0 || config.iterations > 8) {
        throw std::invalid_argument("L-system iterations must be between 0 and 8");
    }

    std::string current = config.axiom;
    constexpr size_t maxSymbols = 1000000;
    if (current.size() > maxSymbols) {
        throw std::length_error("L-system grammar is too large");
    }

    for (int i = 0; i < config.iterations; ++i) {
        std::string next;
        for (char symbol : current) {
            auto rule = config.rules.find(symbol);
            if (rule != config.rules.end()) {
                if (rule->second.size() > maxSymbols - next.size()) {
                    throw std::length_error("L-system grammar is too large");
                }
                next += rule->second;
            } else {
                if (next.size() >= maxSymbols) {
                    throw std::length_error("L-system grammar is too large");
                }
                next += symbol;
            }
        }
        current = std::move(next);
    }
    return current;
}

TreeGeometry generateTree(const LSystemConfig &config) {
    if (!std::isfinite(config.angleDegrees) ||
        !(config.initialLength > 0.f) || !(config.initialRadius > 0.f) ||
        !(config.lengthDecay > 0.f && config.lengthDecay <= 1.f) ||
        !(config.radiusDecay > 0.f && config.radiusDecay <= 1.f) ||
        !(config.leafDiameter > 0.f)) {
        throw std::invalid_argument("Invalid L-system dimensions or angle");
    }

    struct Turtle {
        glm::vec3 position{0.f};
        glm::mat4 orientation{1.f};
        float length;
        float radius;
    };

    Turtle turtle{{0.f, 0.f, 0.f}, glm::mat4(1.f),
                  config.initialLength, config.initialRadius};
    std::vector<Turtle> stack;
    TreeGeometry result;
    const float angle = glm::radians(config.angleDegrees);

    for (char symbol : expandGrammar(config)) {
        switch (symbol) {
        case 'F': {
            glm::vec3 direction = glm::vec3(turtle.orientation[1]);
            glm::vec3 midpoint = turtle.position + 0.5f * turtle.length * direction;
            // Project 5 cylinders have height and diameter 1, centered at the origin.
            glm::mat4 model = glm::translate(glm::mat4(1.f), midpoint)
                            * turtle.orientation;
            result.branches.push_back(glm::scale(model, glm::vec3(
                2.f * turtle.radius, turtle.length, 2.f * turtle.radius)));
            turtle.position += turtle.length * direction;
            break;
        }
        case 'X': {
            glm::mat4 model = glm::translate(glm::mat4(1.f), turtle.position);
            result.leaves.push_back(glm::scale(model, glm::vec3(config.leafDiameter)));
            break;
        }
        case '[':
            stack.push_back(turtle);
            turtle.length *= config.lengthDecay;
            turtle.radius *= config.radiusDecay;
            break;
        case ']':
            if (stack.empty()) throw std::invalid_argument("Unmatched ]");
            turtle = stack.back();
            stack.pop_back();
            break;
        case '+': turtle.orientation = glm::rotate(turtle.orientation, angle, glm::vec3(0,0,1)); break;
        case '-': turtle.orientation = glm::rotate(turtle.orientation, -angle, glm::vec3(0,0,1)); break;
        case '&': turtle.orientation = glm::rotate(turtle.orientation, angle, glm::vec3(1,0,0)); break;
        case '^': turtle.orientation = glm::rotate(turtle.orientation, -angle, glm::vec3(1,0,0)); break;
        case '/': turtle.orientation = glm::rotate(turtle.orientation, glm::radians(120.f), glm::vec3(0,1,0)); break;
        case '\\': turtle.orientation = glm::rotate(turtle.orientation, glm::radians(-120.f), glm::vec3(0,1,0)); break;
        default: break;
        }
    }

    if (!stack.empty()) throw std::invalid_argument("Unmatched [");
    return result;
}

} // namespace environment
