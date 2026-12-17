#version 330 core

in vec3 frag_norm;
in vec3 frag_pos;

uniform vec3 view_pos;
uniform float directional_intensity;
uniform float spot_intensity;
uniform float spot_cutoff;
uniform int lighting_enabled;

out vec4 out_col;

void main() {
        vec3 normal = normalize(frag_norm);
        vec3 view_dir = normalize(view_pos - frag_pos);
        vec3 frag_color = vec3(1.0);

        vec3 directional_dir = normalize(vec3(-0.4, 1.0, 0.5));
        float directional_diffuse = max(dot(normal, directional_dir), 0.0);
        vec3 directional_reflect = reflect(-directional_dir, normal);
        float directional_specular = pow(max(dot(view_dir, directional_reflect), 0.0), 32.0);
        vec3 directional = vec3(0.0);
        if (lighting_enabled != 0) {
                directional = directional_intensity * (0.25 * frag_color * directional_diffuse + 0.35 * vec3(directional_specular));
        }

        vec3 spot_pos = vec3(1.2, 1.5, 1.8);
        vec3 spot_dir = normalize(-spot_pos);
        vec3 spot_to_fragment = normalize(frag_pos - spot_pos);
        float cone = dot(spot_to_fragment, spot_dir);
        float spot_effect = cone >= spot_cutoff ? 1.0 : 0.0;
        vec3 spot_light_dir = normalize(spot_pos - frag_pos);
        float spot_diffuse = max(dot(normal, spot_light_dir), 0.0);
        vec3 spot_reflect = reflect(-spot_light_dir, normal);
        float spot_specular = pow(max(dot(view_dir, spot_reflect), 0.0), 32.0);
        float light_distance = length(spot_pos - frag_pos);
        float attenuation = 1.0 / (1.0 + 0.09 * light_distance + 0.032 * light_distance * light_distance);
        vec3 spot = vec3(0.0);
        if (lighting_enabled != 0) {
                spot = spot_intensity * spot_effect * attenuation * (0.25 * frag_color * spot_diffuse + 0.35 * vec3(spot_specular));
        }

        vec3 ambient = 0.2 * frag_color;
        out_col = vec4(ambient + directional + spot, 1.0);
}
