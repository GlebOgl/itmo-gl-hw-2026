#version 330 core

in vec2 tex_coord;

uniform sampler2D scene_color;
uniform sampler2D ao_texture;
uniform sampler2D depth_map;
uniform mat4 inverse_projection;
uniform int filter_radius;
uniform float filter_sharpness;
uniform int show_ao;
uniform vec2 texel_size;

out vec4 out_color;

float view_depth(vec2 uv)
{
    float depth = texture(depth_map, uv).r;
    vec4 clip_position = vec4(uv * 2.0 - 1.0, depth * 2.0 - 1.0, 1.0);
    vec4 view_position = inverse_projection * clip_position;
    return view_position.z / view_position.w;
}

void main()
{
    float center_ao = texture(ao_texture, tex_coord).r;
    if (show_ao != 0) {
        out_color = vec4(vec3(center_ao), 1.0);
        return;
    }

    float center_depth = view_depth(tex_coord);
    float filtered_ao = 0.0;
    float total_weight = 0.0;
    for (int y = -4; y <= 4; ++y) {
        for (int x = -4; x <= 4; ++x) {
            if (abs(x) > filter_radius || abs(y) > filter_radius)
                continue;

            vec2 offset = vec2(x, y);
            vec2 sample_uv = clamp(tex_coord + offset * texel_size, vec2(0.0), vec2(1.0));
            float sample_depth = view_depth(sample_uv);
            float spatial_weight = exp(-dot(offset, offset) / (2.0 * max(float(filter_radius * filter_radius), 1.0)));
            float depth_weight = exp(-abs(center_depth - sample_depth) * filter_sharpness);
            float weight = spatial_weight * depth_weight;
            filtered_ao += texture(ao_texture, sample_uv).r * weight;
            total_weight += weight;
        }
    }

    filtered_ao /= max(total_weight, 0.0001);
    vec3 color = texture(scene_color, tex_coord).rgb * filtered_ao;
    out_color = vec4(color, 1.0);
}