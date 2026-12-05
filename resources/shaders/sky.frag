#version 330 core

in vec2 vNDC;
out vec4 fragColor;

uniform mat4 uInvProjection;
uniform mat4 uInvView;
uniform sampler2D uCloudTexture;
uniform vec3 uSkyColor;
uniform vec3 uSunDirection;
uniform vec3 uSunColor;
uniform float uSunIntensity;
uniform float uCloudTime;

void main() {
    vec4 viewPos = uInvProjection * vec4(vNDC, 1.0, 1.0);
    vec3 viewDir = normalize(viewPos.xyz / viewPos.w);
    vec3 ray = normalize(mat3(uInvView) * viewDir);

    float elevation = max(ray.y, 0.0);
    vec3 zenithColor = uSkyColor * vec3(0.5, 0.7, 1.0);
    vec3 color = mix(uSkyColor, zenithColor, elevation);

    // Sun
    float sunDot = dot(ray, normalize(uSunDirection));
    float sunDisk = smoothstep(0.997, 0.9985, sunDot);
    float sunGlow = pow(max(sunDot, 0.0), 64.0);
    color += uSunColor * uSunIntensity * (sunDisk * 1.5 + sunGlow * 0.25);

    // Clouds
    if (ray.y > 0.001) {
        vec2 uv = ray.xz / max(ray.y, 0.08) * 0.15;
        uv += vec2(uCloudTime, uCloudTime * 0.3);

        float density = texture(uCloudTexture, uv).r;
        float horizonFade = smoothstep(0.001, 0.1, ray.y);
        float cloudAlpha = density * horizonFade;

        vec3 cloudColor = mix(vec3(0.08, 0.09, 0.14), vec3(1.0, 0.98, 0.95), uSunIntensity);

        color = mix(color, cloudColor, cloudAlpha);
    }

    fragColor = vec4(color, 1.0);
}