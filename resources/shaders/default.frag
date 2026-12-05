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

        float diffuse = max(dot(N, L), 0.0);
        float specular = 0.0;

        if (diffuse > 0.0) {
            vec3 R = reflect(-L, N);
            float specAngle = max(dot(R, V), 0.0);
            specular = pow(specAngle, max(uShininess, 0.00001));
        }

        vec3 contribution=uKd*diffuseColor*diffuse+uKs*uSpecular*specular;

        color += attenuation * light.color * contribution;
    }

    fragColor = vec4(clamp(color, 0.0, 1.0), 1.0);
}