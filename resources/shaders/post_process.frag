#version 330 core

// declare a UV coordinate in variable
in vec2 uv;

// declare an out vec4 for output color
out vec4 fragColor;

// declare color and depth texture
uniform sampler2D colorTexture;
uniform sampler2D depthTexture;

// declare render mode
uniform int renderMode;

// declare near and far plane uniform
uniform float nearPlane;
uniform float farPlane;

// helper function of linearize depth, source: https://stackoverflow.com/questions/51108596/linearize-depth
float linearizeDepth(float depth) {
    float z = depth * 2.0 - 1.0;
    return (2.0 * nearPlane * farPlane) /
           (farPlane + nearPlane -
            z * (farPlane - nearPlane));
}

void main() {
    switch (renderMode) {
        // Color
        case 0: {
            fragColor = texture(colorTexture, uv);
            break;
        }
        // ColorInvert
        case 1: {
            fragColor = texture(colorTexture, uv);
            fragColor = 1.0 - fragColor;
            break;
        }
        // Depth
        case 2: {
            float depth = texture(depthTexture, uv).r;
            fragColor = vec4(vec3(depth), 1.0);
            break;
        }
        // DepthLinear
        case 3: {
            float depth = texture(depthTexture, uv).r;

            // get linear depth
            float linearDepth = linearizeDepth(depth);
            linearDepth /= farPlane; // Normalize to approximately [0, 1]

            fragColor = vec4(vec3(linearDepth), 1.0);
            break;
        }
    }
}
