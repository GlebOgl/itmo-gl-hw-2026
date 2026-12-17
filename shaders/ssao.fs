#version 330 core

in vec2 tex_coord;

uniform sampler2D depth_map;
uniform mat4 inverse_projection;
uniform mat4 projection;
uniform vec3 samples[64];
uniform int sample_count;
uniform float radius;
uniform float bias;

out float ao_value;

vec3 reconstruct_position(vec2 uv, float depth)
{
    vec4 clip_position = vec4(uv * 2.0 - 1.0, depth * 2.0 - 1.0, 1.0);
    vec4 view_position = inverse_projection * clip_position;
    return view_position.xyz / view_position.w;
}

float random_angle(vec2 coordinate)
{
    return fract(sin(dot(coordinate, vec2(12.9898, 78.233))) * 43758.5453) * 6.2831853;
}

void main()
{
    float depth = texture(depth_map, tex_coord).r;
    if (depth >= 1.0) {
        ao_value = 1.0;
        return;
    }

    vec3 position = reconstruct_position(tex_coord, depth);
    vec3 normal = normalize(cross(dFdx(position), dFdy(position)));
    if (dot(normal, -position) < 0.0)
        normal = -normal;

    vec3 helper = abs(normal.z) < 0.999 ? vec3(0.0, 0.0, 1.0) : vec3(1.0, 0.0, 0.0);
    vec3 base_tangent = normalize(cross(helper, normal));
    vec3 base_bitangent = cross(normal, base_tangent);
    float angle = random_angle(gl_FragCoord.xy);
    vec3 tangent = base_tangent * cos(angle) + base_bitangent * sin(angle);
    vec3 bitangent = -base_tangent * sin(angle) + base_bitangent * cos(angle);
    mat3 basis = mat3(tangent, bitangent, normal);

    float occlusion = 0.0;
    for (int i = 0; i < sample_count; ++i) {
        vec3 sample_position = position + basis * samples[i] * radius;
        vec4 projected = projection * vec4(sample_position, 1.0);
        projected.xyz /= projected.w;
        vec2 sample_uv = projected.xy * 0.5 + 0.5;
        if (sample_uv.x < 0.0 || sample_uv.x > 1.0 || sample_uv.y < 0.0 || sample_uv.y > 1.0)
            continue;

        float sample_depth = texture(depth_map, sample_uv).r;
        vec3 actual_position = reconstruct_position(sample_uv, sample_depth);
        float range_weight = smoothstep(0.0, 1.0, radius / max(abs(position.z - actual_position.z), 0.0001));
        occlusion += (actual_position.z >= sample_position.z + bias ? 1.0 : 0.0) * range_weight;
    }

    ao_value = pow(clamp(1.0 - occlusion / float(sample_count), 0.0, 1.0), 1.5);
}