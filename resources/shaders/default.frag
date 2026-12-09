#version 330 core

struct Light {
    int type;
    vec3 color;
    vec3 pos;
    vec3 dir;
    vec3 function;
    float angle;
    float penumbra;
};

// window lights
uniform vec3 uEmissive;
uniform float uNightFactor;

uniform Light uLights[8];
uniform int uLightCount;

uniform vec3 uCameraPos;
uniform vec3 uAmbient;
uniform vec3 uDiffuse;
uniform vec3 uSpecular;

uniform float uKa;
uniform float uKd;
uniform float uKs;
uniform float uShininess;

in vec3 vNormal;
in vec3 vWorldPos;

out vec4 fragColor;

in vec2 vUV;

uniform sampler2D uNormalMap;
uniform bool uUseNormalMap;
uniform float uNormalStrength;
uniform vec2 uUVRepeat;

uniform sampler2D uColorMap;
uniform bool uUseColorMap;
uniform vec2 uColorRepeat;
uniform sampler2D uMudMap;
uniform bool uUseMudMap;

vec3 getSurfaceNormal() {
    vec3 N = normalize(vNormal);
    if (!gl_FrontFacing) N = -N;
    if (!uUseNormalMap) return N;

    vec2 uv = vUV * uUVRepeat;

    vec3 dpdx = dFdx(vWorldPos);
    vec3 dpdy = dFdy(vWorldPos);
    vec2 duvdx = dFdx(uv);
    vec2 duvdy = dFdy(uv);

    float det = duvdx.x * duvdy.y - duvdx.y * duvdy.x;
    if (abs(det) < 0.0000001) return N;

    vec3 T = (dpdx * duvdy.y - dpdy * duvdx.y) / det;
    vec3 B = (dpdy * duvdx.x - dpdx * duvdy.x) / det;

    T = normalize(T - dot(T, N) * N);

    float handedness = dot(cross(N, T), B) < 0.0 ? -1.0 : 1.0;
    B = normalize(cross(N, T)) * handedness;

    mat3 TBN = mat3(T, B, N);

    vec3 mappedNormal = texture(uNormalMap, uv).rgb * 2.0 - 1.0;
    mappedNormal.xy *= uNormalStrength;

    return normalize(TBN * mappedNormal);
}

//--------------Shadow---------------
const int MAX_LIGHTS = 8;
vec3 N = normalize(vNormal);

// declare enable shadow boolean
uniform bool enableShadow;

// declare 2D shadow map data
uniform sampler2DArray shadowMaps;
uniform int shadowBaseLayers[MAX_LIGHTS]; // layer mapping

// directional / spot light shadow data
uniform mat4 lightSpaceMatrices[MAX_LIGHTS];

// point light shadow data
uniform vec3 lightPos[MAX_LIGHTS];
uniform float farPlane[MAX_LIGHTS];

float getShadow2D(int index, float NL) {
    // perform perspective divide
    vec4 fragPosLightSpace = lightSpaceMatrices[index] * vec4(vWorldPos, 1.0);
    vec3 projCoords = fragPosLightSpace.xyz / fragPosLightSpace.w;
    projCoords = projCoords * 0.5 + 0.5;

    // do not calculate shadow for far surface
    if (projCoords.z > 1.0) {
        return 0.0;
    }

    // calculate bias
    float bias = max(0.005 * (1.0 - NL), 0.0005);

    // PCF
    float currentDepth = projCoords.z;
    float shadow = 0.0;
    vec2 texelSize = 1.0 / vec2(textureSize(shadowMaps, 0).xy);
    for (int x = -1; x <= 1; ++x) {
        for (int y = -1; y <= 1; ++y) {
            vec2 uv = projCoords.xy + vec2(x, y) * texelSize;
            float pcfDepth = texture(shadowMaps, vec3(uv, float(shadowBaseLayers[index]))).r;
            shadow += currentDepth - bias > pcfDepth ? 1.0 : 0.0;
        }
    }
    shadow /= 9.0;
    return shadow;
}

vec3 cubeDirectionToUV(vec3 dir){
    vec3 absDir = abs(dir);

    float majorAxis;
    vec2 uv;
    int face;
    if (absDir.x >= absDir.y && absDir.x >= absDir.z) {
        majorAxis = absDir.x;
        if (dir.x > 0.0) {
            face = 0; // +X
            uv = vec2(-dir.z, -dir.y);
        } else {
            face = 1; // -X
            uv = vec2(dir.z, -dir.y);
        }
    } else if (absDir.y >= absDir.z) {
        majorAxis = absDir.y;
        if (dir.y > 0.0) {
            face = 2; // +Y
            uv = vec2(dir.x, dir.z);
        } else {
            face = 3; // -Y
            uv = vec2(dir.x, -dir.z);
        }
    } else {
        majorAxis = absDir.z;
        if (dir.z > 0.0) {
            face = 4; // +Z
            uv = vec2(dir.x, -dir.y);
        } else {
            face = 5; // -Z
            uv = vec2(-dir.x, -dir.y);
        }
    }

    // Convert to [0, 1]
    uv = uv / majorAxis;
    uv = uv * 0.5 + 0.5;

    return vec3(uv, float(face));
}

float samplePointShadowMap(vec3 direction, int baseLayer) {
    // inside of light
    if (dot(direction, direction) < 1e-12) {
        return 1.0;
    }

    // get coordinate and layer
    vec3 coords = cubeDirectionToUV(direction);
    int face = int(coords.z);
    int layer = baseLayer + face;

    return texture(shadowMaps, vec3(coords.xy, float(layer))).r;
}

vec3 sampleOffsetDirections[20] = vec3[]
(
   vec3( 1,  1,  1), vec3( 1, -1,  1), vec3(-1, -1,  1), vec3(-1,  1,  1),
   vec3( 1,  1, -1), vec3( 1, -1, -1), vec3(-1, -1, -1), vec3(-1,  1, -1),
   vec3( 1,  1,  0), vec3( 1, -1,  0), vec3(-1, -1,  0), vec3(-1,  1,  0),
   vec3( 1,  0,  1), vec3(-1,  0,  1), vec3( 1,  0, -1), vec3(-1,  0, -1),
   vec3( 0,  1,  1), vec3( 0, -1,  1), vec3( 0, -1, -1), vec3( 0,  1, -1)
);

float getShadowCube(int index) {
    // get current depth
    vec3 fragToLight = vWorldPos - lightPos[index];
    float currentDepth = length(fragToLight);

    // outside light radius
    if (currentDepth >= farPlane[index]) return 0.0;

    // PCF
    float shadow = 0.0;
    float bias = 0.05;
    float diskRadius = 0.01;
    for (int j = 0; j < 20; ++j) {
        vec3 sampleDirection = fragToLight + sampleOffsetDirections[j] * diskRadius;
        // get closest depth
        float closestDepth = samplePointShadowMap(sampleDirection, shadowBaseLayers[index]);
        closestDepth *= farPlane[index];
        // get shadow value with bias
        shadow += currentDepth - bias > closestDepth ? 1.0 : 0.0;
    }
    shadow /= 20.0;
    return shadow;
}

//--------------Style Rendering Filter---------------
// declare render filter
uniform int renderFilter;

const int FILTER_TOON = 4;

float toonDiffuse(float NL) {
    if (NL > 0.8) return 1.0;
    if (NL > 0.5) return 0.7;
    if (NL > 0.2) return 0.4;
    return 0.15;
}

float toonSpecular(float intensity) {
    return step(0.5, intensity);
}

void main() {
    vec3 N= getSurfaceNormal();
    vec3 V=normalize(uCameraPos-vWorldPos);

    vec3 diffuseColor=uDiffuse;
    vec3 ambientColor=uAmbient;

    if(uUseColorMap) {
        vec3 texColor=texture(uColorMap,vUV*uColorRepeat).rgb;
        if(uUseMudMap) {
            vec3 mudColor=texture(uMudMap,vUV*uColorRepeat).rgb;
            float pattern=sin(vWorldPos.x*0.45+sin(vWorldPos.z*0.31))
                          *cos(vWorldPos.z*0.37);

            float mudAmount=smoothstep(0.1,0.6,pattern);

            texColor=mix(texColor,mudColor,mudAmount);
        }
        diffuseColor=texColor;

        float ambientLevel=max(max(uAmbient.r,uAmbient.g),uAmbient.b);
        ambientColor=texColor*ambientLevel;
    }

    vec3 color=uKa*ambientColor;

    for (int i = 0; i < uLightCount; i++) {
        Light light = uLights[i];
        vec3 L;
        float attenuation = 1.0;

        if (light.type == 1) {
            L = normalize(-light.dir);
        } else {
            vec3 offset = light.pos - vWorldPos;
            float d = length(offset);
            L = normalize(offset);

            float denominator = light.function.x + light.function.y * d + light.function.z * d * d;

            attenuation = min(1.0, 1.0 / max(denominator, 0.00001));

            if (light.type == 2) {
                float cosTheta = clamp(dot(-L, normalize(light.dir)), -1.0, 1.0);
                float theta = acos(cosTheta);
                float inner = max(0.0, light.angle - light.penumbra);

                if (theta >= light.angle) {
                    attenuation = 0.0;
                } else if (theta > inner) {
                    float t = (theta - inner) / max(light.penumbra, 0.00001);
                    float smoothFactor = t * t * (3.0 - 2.0 * t);
                    attenuation *= 1.0 - smoothFactor;
                }
            }
        }

        float NL = clamp(dot(N, L), 0.0, 1.0);

        float diffuse = NL;
        float specular = 0.0;

        if (diffuse > 0.0) {
            vec3 R = reflect(-L, N);
            float specAngle = max(dot(R, V), 0.0);
            specular = pow(specAngle, max(uShininess, 0.00001));
        }

        // apply style rendering filter
        if (renderFilter == FILTER_TOON) {
            diffuse = toonDiffuse(NL);
            specular = toonSpecular(specular);
        }

        vec3 contribution=uKd*diffuseColor*diffuse+uKs*uSpecular*specular;

        vec3 lightVal = attenuation * light.color * contribution;

        // add shadow to result
        float shadow = 0.0;
        if (enableShadow) {
            if (shadowBaseLayers[i] != -1) {
                if (uLights[i].type == 0) {
                    shadow = getShadowCube(i);
                } else {
                    shadow = getShadow2D(i, NL);
                }
            }
        }

        color += (1 - shadow) * lightVal;
    }

    color += uEmissive * uNightFactor;
    fragColor = vec4(clamp(color, 0.0, 1.0), 1.0);
}