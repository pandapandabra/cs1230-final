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

vec3 grayscale(vec3 color) {
    float gray = dot(color, vec3(0.2126, 0.7152, 0.0722));

    return vec3(gray);
}

vec3 blackAndWhite(vec3 color) {
    float gray = dot(color, vec3(0.2126, 0.7152, 0.0722));

    return vec3(round(gray));
}

const float levels = 10.0;

// source: https://agatedragon.blog/2026/01/02/creating-a-posterisation-shader/
float posterize(float x) {
    float n = max(levels - 1.0, 1.0);
	return round(x * n) / n;
}

float getLuminance(vec3 color) {
    return dot(color, vec3(0.2126, 0.7152, 0.0722));
}

vec3 posterizeRGB(vec3 color) {
    float n = max(levels - 1.0, 1.0);
    return round(color * n) / n;
}

vec3 posterizeHSV(vec3 color) {
    // HSV Value
    float lightness = max(max(color.r, color.g), color.b);

    float posterizedLightness = posterize(lightness);

    // Rescale RGB while preserving hue and saturation
    color *= posterizedLightness / max(lightness, 0.0001);

    return clamp(color, 0.0, 1.0);
}

vec3 posterizeLuminance(vec3 color) {
    float luminance = getLuminance(color);

    float quantized = posterize(luminance);

    color *= quantized / max(luminance, 0.0001);

    return clamp(color, 0.0, 1.0);
}

vec3 posterizeGrayscale(vec3 color) {
    float gray = getLuminance(color);
    float n = max(levels - 1.0, 1.0);

    return vec3(round(gray * n) / n);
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
        case 7: {
            vec4 pixel = texture(colorTexture, uv);
            fragColor.rgb = posterizeLuminance(pixel.rgb);
            fragColor.a = pixel.a;
            break;
        }
        // Grayscale
        case 8: {
            vec4 pixel = texture(colorTexture, uv);
            fragColor.rgb = grayscale(pixel.rgb);
            fragColor.a = pixel.a;
            break;
        }
        // BlackWhite
        case 9: {
            vec4 pixel = texture(colorTexture, uv);
            fragColor.rgb = blackAndWhite(pixel.rgb);
            fragColor.a = pixel.a;
            break;
        }
        // Grayscale Posterization
        case 10: {
            vec4 pixel = texture(colorTexture, uv);
            fragColor.rgb = posterizeGrayscale(pixel.rgb);
            fragColor.a = pixel.a;
            break;
        }
        default: {
            fragColor = texture(colorTexture, uv);
            break;
        }
    }
}
