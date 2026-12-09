#version 330 core

// declare a UV coordinate in variable
in vec2 uv;

// declare an out vec4 for output color
out vec4 fragColor;

// declare color and depth texture
uniform sampler2D colorTexture;
uniform sampler2D depthTexture;

// declare render mode
uniform int renderFilter;

// declare near and far plane uniform
uniform float nearPlane;
uniform float farPlane;

//--------------Style Rendering Filter---------------

// helper function of linearize depth, source: https://stackoverflow.com/questions/51108596/linearize-depth
float linearizeDepth(float depth) {
    float z = depth * 2.0 - 1.0;
    return (2.0 * nearPlane * farPlane) /
           (farPlane + nearPlane -
            z * (farPlane - nearPlane));
}

const float levels = 10.0;

// source: https://agatedragon.blog/2026/01/02/creating-a-posterisation-shader/
float posterize(float x) {
    float currentLevels = max(levels, 1.0);
	return floor(x * currentLevels) / max(currentLevels, 1.0f);
}

vec3 posterizeRGB(vec3 color) {
    float currentLevels = max(levels, 1.0);
    return floor(color * currentLevels) / currentLevels;
}

vec3 posterizeHSV(vec3 color) {
    // HSV Value
    float lightness = max(max(color.r, color.g), color.b);

    float posterizedLightness = posterize(lightness);

    // Rescale RGB while preserving hue and saturation
    color *= posterizedLightness / max(lightness, 0.0001);

    return clamp(color, 0.0, 1.0);
}

void main() {
    switch (renderFilter) {
        // Color
        case 0: {
            fragColor = texture(colorTexture, uv);
            break;
        }
        // Test

        // ColorInvert
        case 2: {
            fragColor = texture(colorTexture, uv);
            fragColor = 1.0 - fragColor;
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
        // Toon
        case 4: {
            fragColor = texture(colorTexture, uv);
            break;
        }
        // RGB Posterization
        case 5: {
            vec4 pixel = texture(colorTexture, uv);
            fragColor.rgb = posterizeRGB(pixel.rgb);
            fragColor.a = pixel.a;
            break;
        }
        // HSV Posterization
        case 6: {
            vec4 pixel = texture(colorTexture, uv);
            fragColor.rgb = posterizeHSV(pixel.rgb);
            fragColor.a = pixel.a;
            break;
        }
        // Luminance Posterization

        default: {
            fragColor = texture(colorTexture, uv);
            break;
        }
    }
}
